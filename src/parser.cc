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
  if (style.empty() && Letter(c)) return c == 'h' ? 0x210e : 0x1d434 + index;
  return c;
}

bool SetSymbol(Node& node, const SymbolDefinition& symbol) {
  node.symbol = symbol.codepoint;
  node.math_class = symbol.math_class;
  node.large = symbol.large;
  return true;
}

class Parser {
 public:
  explicit Parser(std::string_view input) : input_(input) {}
  std::variant<Node, Error> Run() {
    if (input_.size() > 4096)
      return Error{ErrorCode::kLimit, "Input exceeds 4096 bytes", 4096};
    Skip();
    if (End()) return Error{ErrorCode::kEmpty, "Empty formula", 0};
    Node root;
    if (!Row(root, 0)) return std::move(error_);
    if (!End())
      return Error{ErrorCode::kSyntax, "Unexpected closing brace", pos_};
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
  bool Row(Node& row, int depth) {
    row.kind = Kind::kRow;
    Skip();
    bool visible = false;
    while (!End() && !At('}')) {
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
        if (!Argument(node.children.emplace_back(), depth + 1, true))
          return false;
        return node.kind == Kind::kRoot ||
               Argument(node.children.emplace_back(), depth + 1, true);
      }
      if (name == "operatorname" || name == "mathrm" || name == "mathbf" ||
          name == "mathbb" || name == "mathcal")
        return Text(node, name, depth);
      for (const auto& symbol : catalog::symbols)
        if (symbol.name == name) return SetSymbol(node, symbol);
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
        for (char c : name) node.children.emplace_back().symbol = c;
        if (name == "limsup" || name == "liminf") node.children[3].space_mu = 2;
        return true;
      }
      pos_ = start;
      if (!Letter(name.front())) return Fail("Expected command name");
      return Fail("Unknown command: \\" + std::string(name),
                  ErrorCode::kUnknownCommand);
    }
    const char c = input_[pos_];
    if (Letter(c) || Digit(c)) {
      node.symbol = Styled(c, {});
      ++pos_;
      return true;
    }
    for (const auto& symbol : catalog::literals) {
      if (symbol.name.front() == c) {
        ++pos_;
        return SetSymbol(node, symbol);
      }
    }
    return Fail("Expected a supported symbol");
  }
  std::string_view input_;
  std::size_t pos_ = 0;
  Error error_{};
};
}  // namespace
std::variant<Node, Error> Parse(std::string_view input) {
  return Parser(input).Run();
}
}  // namespace texrender::internal
