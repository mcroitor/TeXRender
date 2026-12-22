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

void Word(Node& node, std::string_view text, MathClass math_class) {
  node.kind = Kind::kText;
  node.math_class = math_class;
  for (char c : text) node.children.emplace_back().symbol = c;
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
  bool AtCommand(std::string_view command) const {
    const auto tail = input_.substr(pos_);
    return tail.starts_with(command) &&
           (tail.size() == command.size() || !Letter(tail[command.size()]));
  }
  bool AtTag() const { return AtCommand("\\tag"); }
  std::string_view CommandName() {
    const auto start = ++pos_;
    while (!End() && Letter(input_[pos_])) ++pos_;
    if (pos_ == start && !End()) ++pos_;
    return input_.substr(start, pos_ - start);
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
  enum class RowEnd { Normal, Degree, Right };
  bool Row(Node& row, int depth, RowEnd end = RowEnd::Normal) {
    row.kind = Kind::kRow;
    Skip();
    bool visible = false;
    int brackets = 0;
    auto closing_degree = [&] {
      if (end != RowEnd::Degree) return false;
      if (At(']') && brackets == 0) return true;
      if (At('[')) ++brackets;
      if (At(']')) --brackets;
      return false;
    };
    while (!End() && !At('}')) {
      if ((depth == 0 && AtTag()) || closing_degree()) break;
      if (end == RowEnd::Right && AtCommand("\\right")) break;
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
        if (!Argument(slot.emplace_back(), depth + 1)) return false;
        Skip();
      }
    }
    return visible || Fail("Empty group");
  }
  bool Argument(Node& node, int depth) {
    Skip();
    if (depth > 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
    if (!At('{')) {
      if (!Atom(node, depth)) return false;
      return node.kind != Kind::kSpace || Fail("Expected visible argument");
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
    node.kind = Kind::kText;
    if (!At('{')) {
      if (style != "mathbb") return Fail("Expected braced argument");
      if (End() || (!Letter(input_[pos_]) && !Digit(input_[pos_])))
        return Fail("Expected Latin letter or digit");
      node.children.emplace_back().symbol = Styled(input_[pos_++], style);
      return true;
    }
    ++pos_;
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
  bool Delimiter(Node& node) {
    Skip();
    if (At('.')) {
      ++pos_;  // Zero symbol denotes an invisible side.
      return true;
    }
    if (!End() && std::string_view("()[]|").find(input_[pos_]) !=
                      std::string_view::npos) {
      node.symbol = input_[pos_++];
      return true;
    }
    if (At('\\')) {
      const auto start = pos_;
      const auto name = CommandName();
      for (const auto& symbol : catalog::symbols) {
        if (symbol.name != name) continue;
        if (symbol.math_class == MathClass::Open ||
            symbol.math_class == MathClass::Close ||
            symbol.codepoint == U'|' || symbol.codepoint == U'‖') {
          node.symbol = symbol.codepoint;
          return true;
        }
        break;
      }
      pos_ = start;
    }
    return Fail("Expected delimiter");
  }
  bool Atom(Node& node, int depth) {
    if (End()) return Fail("Expected symbol");
    if (At('{')) return Argument(node, depth + 1);
    if (At('\\')) {
      const auto start = pos_;
      auto name = CommandName();
      if (name.empty()) {
        pos_ = start;
        return Fail("Expected command name");
      }
      if (name == "left") {
        if (depth >= 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
        node.kind = Kind::kDelimited;
        node.math_class = MathClass::Open;
        node.children.resize(3);
        if (!Delimiter(node.children[0]) ||
            !Row(node.children[1], depth + 1, RowEnd::Right))
          return false;
        if (!AtCommand("\\right")) return Fail("Missing \\right");
        CommandName();
        return Delimiter(node.children[2]);
      }
      if (name == "right") {
        pos_ = start;
        return Fail("Unexpected \\right");
      }
      if (name == "bmod") {
        Word(node, "mod", MathClass::Binary);
        return true;
      }
      if (name == "pmod") {
        node.kind = Kind::kPmod;
        node.math_class = MathClass::Close;
        Word(node.children.emplace_back(), "mod", MathClass::Ordinary);
        return Argument(node.children.emplace_back(), depth + 1);
      }
      if (name == "frac" || name == "dfrac" || name == "tfrac" ||
          name == "binom" || name == "dbinom" || name == "tbinom") {
        node.kind = name.ends_with("binom") ? Kind::kBinomial : Kind::kFraction;
        if (name.front() == 'd') node.fraction_style = FormulaStyle::kBlock;
        if (name.front() == 't') node.fraction_style = FormulaStyle::kLine;
        return Argument(node.children.emplace_back(), depth + 1) &&
               Argument(node.children.emplace_back(), depth + 1);
      }
      if (name == "boxed" || name == "overline" || name == "underline") {
        node.kind = name == "boxed" ? Kind::kBoxed
                    : name == "overline" ? Kind::kOverline : Kind::kUnderline;
        return Argument(node.children.emplace_back(), depth + 1);
      }
      if (name == "hat" || name == "bar" || name == "vec" || name == "tilde") {
        node.kind = Kind::kAccent;
        node.symbol = name == "hat" ? U'\u0302' : name == "bar" ? U'\u0304'
                    : name == "vec" ? U'\u20D7' : U'\u0303';
        return Argument(node.children.emplace_back(), depth + 1);
      }
      if (name == "sqrt") {
        node.kind = Kind::kRoot;
        Skip();
        if (At('[')) {
          if (depth >= 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
          ++pos_;
          if (!Row(node.degree.emplace_back(), depth + 1, RowEnd::Degree))
            return false;
          if (!At(']')) return Fail("Missing closing bracket");
          ++pos_;
        }
        return Argument(node.children.emplace_back(), depth + 1);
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
        Word(node, name, MathClass::Operator);
        node.limits = std::ranges::find(catalog::limit_functions, name) !=
                      std::end(catalog::limit_functions);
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
