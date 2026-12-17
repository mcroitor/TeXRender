#include <algorithm>
#include <utility>

#include "commands.h"

namespace texrender::internal {
namespace {
bool Letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool Digit(char c) { return c >= '0' && c <= '9'; }

// Unicode encodes some mathematical capitals in Letterlike Symbols.
int Styled(char c, std::string_view style) {
  const bool capital = c >= 'A' && c <= 'Z';
  const int index = capital ? c - 'A' : c - 'a' + 26;
  if (style == "mathcal")
    return capital ? U"𝒜ℬ𝒞𝒟ℰℱ𝒢ℋℐ𝒥𝒦ℒℳ𝒩𝒪𝒫𝒬ℛ𝒮𝒯𝒰𝒱𝒲𝒳𝒴𝒵"[index] : 0;
  if (style == "mathbb") {
    if (capital) return U"𝔸𝔹ℂ𝔻𝔼𝔽𝔾ℍ𝕀𝕁𝕂𝕃𝕄ℕ𝕆ℙℚℝ𝕊𝕋𝕌𝕍𝕎𝕏𝕐ℤ"[index];
    return Digit(c) ? 0x1d7d8 + c - '0' : 0x1d538 + index;
  }
  if (style == "mathbf") return Digit(c) ? 0x1d7ce + c - '0' : 0x1d400 + index;
  return c;
}

int Variable(char c, FontStyle style) {
  if (style == FontStyle::kBold) return Styled(c, "mathbf");
  if (Digit(c))
    return style == FontStyle::kBoldItalic ? Styled(c, "mathbf") : c;
  const int index = c <= 'Z' ? c - 'A' : c - 'a' + 26;
  if (style == FontStyle::kBoldItalic) return 0x1d468 + index;
  return c == 'h' ? 0x210e : 0x1d434 + index;
}

bool SetSymbol(Node& node, const SymbolDefinition& symbol, FontStyle style) {
  node.symbol = symbol.codepoint;
  // Positions in the Unicode math Greek alphabets. Leave holes for
  // non-variable symbols (nabla and partial differential).
  constexpr std::u32string_view greek =
      U"ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡϴΣΤΥΦΧΨΩ αβγδεζηθικλμνξοπρςστυφχψω ϵϑϰϕϱϖ";
  if (style != FontStyle::kNormal) {
    const auto index = greek.find(symbol.codepoint);
    if (index != greek.npos) {
      int first = style == FontStyle::kBold     ? 0x1d6a8
                  : style == FontStyle::kItalic ? 0x1d6e2
                                                : 0x1d71c;
      node.symbol = first + static_cast<int>(index);
    }
  }
  node.math_class = symbol.math_class;
  node.limits = symbol.variant == Variant::LargeLimits;
  node.large = node.limits || symbol.variant == Variant::Integral;
  node.tight_dots = symbol.variant == Variant::TightDots;
  return true;
}

class Parser {
 public:
  Parser(std::string_view input, FontStyle style)
      : input_(input), style_(style) {}
  std::variant<Formula, Error> Run() {
    if (input_.size() > 4096)
      return Error{ErrorCode::kLimit, "Input exceeds 4096 bytes", 4096};
    Skip();
    if (End()) return Error{ErrorCode::kEmpty, "Empty formula", 0};
    Formula root;
    if (AtTag() && !Tag(root)) return std::move(error_);
    if (!Row(root.body, 0)) return std::move(error_);
    if (AtTag() && !Tag(root)) return std::move(error_);
    if (!End())
      return Error{ErrorCode::kSyntax, "Unexpected input after formula", pos_};
    return root;
  }

 private:
  bool End() const { return pos_ == input_.size(); }
  bool At(char c) const { return !End() && input_[pos_] == c; }
  void Skip() {
    while (At(' ') || At('\t') || At('\r') || At('\n')) ++pos_;
  }
  bool Fail(std::string message, ErrorCode code = ErrorCode::kSyntax) {
    error_ = {code, std::move(message), pos_};
    return false;
  }
  bool AtTag() const {
    const auto tail = input_.substr(pos_);
    return tail.starts_with("\\tag") && (tail.size() == 4 || !Letter(tail[4]));
  }
  bool Tag(Formula& formula) {
    if (formula.tag) return Fail("Duplicate tag");
    pos_ += 4;
    Skip();
    if (!At('{')) return Fail("Expected braced tag");
    ++pos_;
    auto& text = formula.tag.emplace();
    text.kind = Kind::kText;
    text.children.emplace_back().symbol = '(';
    bool space = false;
    while (!End() && !At('}')) {
      char c = input_[pos_];
      if (c == ' ') {
        space = text.children.size() > 1;
      } else {
        constexpr std::string_view signs = ".,:-+/*'";
        if (!Letter(c) && !Digit(c) && signs.find(c) == signs.npos)
          return Fail("Invalid tag character");
        auto& glyph = text.children.emplace_back();
        glyph.symbol = c;
        glyph.space_mu = space ? 6 : 0;
        space = false;
      }
      ++pos_;
    }
    if (End()) return Fail("Missing closing brace");
    if (text.children.size() == 1) return Fail("Empty tag");
    text.children.emplace_back().symbol = ')';
    ++pos_;
    Skip();
    if (AtTag()) return Fail("Duplicate tag");
    return true;
  }
  bool Row(Node& row, int depth, bool degree = false) {
    row.kind = Kind::kRow;
    Skip();
    bool visible = false;
    int brackets = 0;
    auto closing_degree = [&] {
      if (!degree) return false;
      if (At(']') && brackets == 0) return true;
      if (At('[')) ++brackets;
      if (At(']')) --brackets;
      return false;
    };
    while (!End() && !At('}')) {
      if ((depth == 0 && AtTag()) || closing_degree()) break;
      Node& atom = row.children.emplace_back();
      if (!Atom(atom, depth)) return false;
      Skip();
      if (atom.kind == Kind::kSpace) continue;
      visible = true;
      while (At('^') || At('_') || At('\'')) {
        auto& slot = At('_') ? atom.lower : atom.upper;
        if (!slot.empty()) return Fail("Duplicate script");
        if (At('\'')) {
          Node& marks = slot.emplace_back();
          marks.kind = Kind::kPrimes;
          while (At('\'')) {
            ++marks.primes;
            ++pos_;
            Skip();
          }
          continue;
        }
        ++pos_;
        Skip();
        if (closing_degree()) return Fail("Expected script");
        if (!Argument(slot.emplace_back(), depth + 1, false)) return false;
        Skip();
      }
    }
    return visible || Fail("Empty group");
  }
  bool Argument(Node& node, int depth, bool braces) {
    Skip();
    if (depth > 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
    if (!At('{')) {
      if (braces) return Fail("Expected braced argument");
      if (!Atom(node, depth)) return false;
      return node.kind != Kind::kSpace || Fail("Expected script");
    }
    ++pos_;
    if (!Row(node, depth)) return false;
    if (!At('}')) return Fail("Missing closing brace");
    ++pos_;
    return true;
  }
  bool Text(Node& node, std::string_view style, int depth) {
    Skip();
    if (depth >= 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
    if (!At('{')) return Fail("Expected braced argument");
    ++pos_;
    node.kind = Kind::kText;
    if (style == "operatorname") node.math_class = MathClass::Operator;
    Skip();
    while (!End() && !At('}')) {
      char c = input_[pos_];
      if (!Letter(c) && !Digit(c))
        return Fail("Expected Latin letter or digit");
      int symbol = Styled(c, style);
      if (!symbol) return Fail("Expected uppercase Latin letter");
      node.children.emplace_back().symbol = symbol;
      ++pos_;
      Skip();
    }
    if (End()) return Fail("Missing closing brace");
    if (node.children.empty()) return Fail("Empty group");
    ++pos_;
    return true;
  }
  bool Atom(Node& node, int depth) {
    if (End()) return Fail("Expected symbol");
    if (At('{')) return Argument(node, depth + 1, true);
    if (At('\\')) {
      const auto start = pos_++;
      while (!End() && Letter(input_[pos_])) ++pos_;
      if (pos_ == start + 1 && !End()) ++pos_;
      auto name = input_.substr(start + 1, pos_ - start - 1);
      if (name.empty()) {
        pos_ = start;
        return Fail("Expected command name");
      }
      if (name == "frac" || name == "sqrt") {
        node.kind = name == "frac" ? Kind::kFraction : Kind::kRoot;
        Skip();
        if (node.kind == Kind::kRoot && At('[')) {
          if (depth >= 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
          ++pos_;
          if (!Row(node.degree.emplace_back(), depth + 1, true)) return false;
          if (!At(']')) return Fail("Missing closing bracket");
          ++pos_;
        }
        if (!Argument(node.children.emplace_back(), depth + 1, true))
          return false;
        return node.kind == Kind::kRoot ||
               Argument(node.children.emplace_back(), depth + 1, true);
      }
      if (name == "operatorname" || name == "mathrm" || name == "mathbf" ||
          name == "mathbb" || name == "mathcal")
        return Text(node, name, depth);
      for (const auto& symbol : catalog::symbols)
        if (symbol.name == name) return SetSymbol(node, symbol, style_);
      for (auto [key, value] : catalog::spaces) {
        if (key == name) {
          node.kind = Kind::kSpace;
          node.space_mu = value;
          return true;
        }
      }
      for (auto function : catalog::functions) {
        if (name != function) continue;
        node.kind = Kind::kText;
        node.math_class = MathClass::Operator;
        node.limits = std::ranges::find(catalog::limit_functions, name) !=
                      std::end(catalog::limit_functions);
        for (char c : name) node.children.emplace_back().symbol = c;
        if (name == "limsup" || name == "liminf") node.children[3].space_mu = 2;
        return true;
      }
      pos_ = start;
      if (name == "tag") return Fail("Tag must be outside the expression");
      if (!Letter(name.front())) return Fail("Expected command name");
      return Fail("Unknown command: \\" + std::string(name),
                  ErrorCode::kUnknownCommand);
    }
    const char c = input_[pos_];
    if (Letter(c) || Digit(c)) {
      node.symbol = Variable(c, style_);
      ++pos_;
      return true;
    }
    for (const auto& symbol : catalog::literals) {
      if (symbol.name.front() == c) {
        ++pos_;
        return SetSymbol(node, symbol, style_);
      }
    }
    return Fail("Expected a supported symbol");
  }
  std::string_view input_;
  FontStyle style_;
  std::size_t pos_ = 0;
  Error error_{};
};
}  // namespace
std::variant<Formula, Error> Parse(std::string_view input, FontStyle style) {
  return Parser(input, style).Run();
}
}  // namespace texrender::internal
