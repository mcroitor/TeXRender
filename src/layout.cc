#include <algorithm>
#include <utility>

#include "internal.h"

namespace texrender::internal {
void Box::Place(Box child, int dx, int dy) {
  if (shapes.empty()) {
    top = child.top + dy;
    bottom = child.bottom + dy;
  }
  top = std::min(top, child.top + dy);
  bottom = std::max(bottom, child.bottom + dy);
  width = std::max(width, child.width + dx);
  for (auto s : child.shapes) {
    s.left += dx;
    s.right += dx;
    s.x += dx;
    s.top += dy;
    s.bottom += dy;
    s.y += dy;
    shapes.push_back(s);
  }
}
namespace {
int Smaller(int em) { return std::max(5, (em * 7 + 5) / 10); }
int Mu(int units, int em) { return (units * em + (units < 0 ? -9 : 9)) / 18; }
int Gap(MathClass left, MathClass right, int em) {
  using enum MathClass;
  if (left == Relation || right == Relation) return Mu(5, em);
  if (left == Binary || right == Binary) return Mu(4, em);
  if (left == Punctuation || (left == Operator && right != Open) ||
      (right == Operator && left != Open))
    return Mu(3, em);
  return std::max(1, em / 11);
}
Box Row(const Node& node, int em, Measure measure) {
  using enum MathClass;
  Box result;
  int cursor = 0, left = 0, space = 0;
  MathClass previous = Open;
  for (const auto& child : node.children) {
    space += child.space_mu;
    if (child.kind == Kind::kSpace) continue;
    auto current = child.math_class;
    if (current == Binary &&
        (previous == Open || previous == Relation || previous == Binary ||
         previous == Punctuation || previous == Operator))
      current = Ordinary;
    if (!result.shapes.empty())
      cursor += node.kind == Kind::kText ? std::max(1, em / 14)
                                         : Gap(previous, current, em);
    cursor += Mu(space, em);
    space = 0;
    left = std::min(left, cursor);
    auto part = Layout(child, em, measure);
    int advance = part.width;
    result.Place(std::move(part), cursor, 0);
    cursor += advance;
    previous = current;
  }
  // Signed advances may run backwards. Keep the full ink extent in the box.
  result.width = std::max(result.width, cursor + Mu(space, em));
  if (left < 0) {
    Box shifted;
    shifted.Place(std::move(result), -left, 0);
    return shifted;
  }
  return result;
}
Box Base(const Node& node, int em, Measure measure) {
  if (node.kind == Kind::kGlyph)
    return measure(node.symbol, node.large ? em * 5 / 4 : em, 0);
  if (node.kind == Kind::kRow || node.kind == Kind::kText)
    return Row(node, em, measure);
  Box result;
  if (node.kind == Kind::kPrimes) {
    // The font's prime already sits above the x-height.
    for (int i = 0; i < node.primes; ++i)
      result.Place(measure(U'′', em, 0), result.width + (i ? 1 : 0), 0);
    return result;
  }
  const int rule = std::max(1, (em + 12) / 24);
  const int gap = std::max(1, em / 8);
  if (node.kind == Kind::kFraction) {
    auto num = Layout(node.children[0], Smaller(em), measure);
    auto den = Layout(node.children[1], Smaller(em), measure);
    int width = std::max(num.width, den.width) + 2 * gap;
    int y = -em / 4 - rule / 2;
    int nx = (width - num.width) / 2, ny = y - gap - num.bottom;
    int dx = (width - den.width) / 2, dy = y + rule + gap - den.top;
    result.Place(std::move(num), nx, ny);
    result.Place(std::move(den), dx, dy);
    result.width = width;
    result.shapes.push_back({0, y, width, y + rule});
  } else {
    auto body = Layout(node.children[0], em, measure);
    int y = body.top - gap - rule;
    auto root = measure(U'√', em, body.bottom - y + gap);
    int edge = root.width, offset = y - root.top;
    result.Place(std::move(root), 0, offset);
    result.Place(std::move(body), edge + gap, 0);
    result.width += gap;
    result.shapes.push_back({edge - rule, y, result.width, y + rule});
  }
  return result;
}
}  // namespace

Box Layout(const Node& node, int em, Measure measure) {
  Box box = Base(node, em, measure);
  const int x = box.width + std::max(1, em / 16);
  // Use common baselines for ordinary glyphs. Allow extra clearance for
  // tall bases and scripts extending beyond the usual ascender/descender.
  const int rise = std::max((em + 1) / 2, -box.top - em / 4);
  const int drop = std::max((em + 2) / 4, box.bottom);
  const int script_em = Smaller(em);
  int upper_bottom = 0;
  if (!node.upper.empty()) {
    const auto& upper = node.upper.front();
    bool primes = upper.kind == Kind::kPrimes;
    auto script = Layout(upper, primes ? em : script_em, measure);
    int y = primes ? std::min(0, box.top - script.top)
                   : -rise - std::max(0, script.bottom - script_em / 5);
    upper_bottom = y + script.bottom;
    box.Place(std::move(script), x, y);
  }
  if (!node.lower.empty()) {
    auto script = Layout(node.lower.front(), script_em, measure);
    int y = drop + std::max(0, -script.top - (3 * script_em + 3) / 4);
    // A pair of 5 px scripts can otherwise share a pixel row after rounding.
    if (!node.upper.empty()) y = std::max(y, upper_bottom + 1 - script.top);
    box.Place(std::move(script), x, y);
  }
  return box;
}
}  // namespace texrender::internal
