#include <utility>

#include "internal.h"

namespace texrender::internal {
namespace {
constexpr std::pair<std::string_view, int> kSymbols[] = {
    {"alpha", U'α'},  {"beta", U'β'},   {"gamma", U'γ'}, {"pi", U'π'},
    {"theta", U'θ'},  {"Delta", U'Δ'},  {"pm", U'±'},    {"cdot", U'⋅'},
    {"times", U'×'},  {"leq", U'≤'},    {"geq", U'≥'},   {"neq", U'≠'},
    {"approx", U'≈'}, {"dots", U'…'},   {"sum", U'∑'},   {"int", U'∫'},
    {"prod", U'∏'},   {"bigcap", U'⋂'}, {"bigcup", U'⋃'}};
bool Letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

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
    while (!End() && !At('}')) {
      Node& atom = row.children.emplace_back();
      if (!Atom(atom, depth)) return false;
      Skip();
      while (At('^') || At('_')) {
        auto& slot = At('^') ? atom.upper : atom.lower;
        if (!slot.empty()) return Fail("Duplicate script");
        ++pos_;
        Skip();
        if (!Argument(slot.emplace_back(), depth + 1, false)) return false;
        Skip();
      }
    }
    return !row.children.empty() || Fail("Empty group");
  }
  bool Argument(Node& node, int depth, bool braces) {
    Skip();
    if (depth > 32) return Fail("Nesting exceeds 32", ErrorCode::kLimit);
    if (!At('{')) {
      if (braces) return Fail("Expected braced argument");
      return Atom(node, depth);
    }
    ++pos_;
    if (!Row(node, depth)) return false;
    if (!At('}')) return Fail("Missing closing brace");
    ++pos_;
    return true;
  }
  bool Atom(Node& node, int depth) {
    if (End()) return Fail("Expected symbol");
    if (At('{')) return Argument(node, depth + 1, true);
    if (At('\\')) {
      const auto start = pos_++;
      while (!End() && Letter(input_[pos_])) ++pos_;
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
      for (auto [key, value] : kSymbols) {
        if (key == name) {
          node.symbol = value;
          return true;
        }
      }
      pos_ = start;
      return Fail("Unknown command: \\" + std::string(name),
                  ErrorCode::kUnknownCommand);
    }
    const char c = input_[pos_];
    if (!Letter(c) && !(c >= '0' && c <= '9') &&
        std::string_view(".,+-=()").find(c) == std::string_view::npos)
      return Fail("Expected a supported symbol");
    node.symbol = c == '-' ? U'−' : c;
    ++pos_;
    return true;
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
