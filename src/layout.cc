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
bool Wide(int symbol) {
  return std::u32string_view(U"+−=±⋅×≤≥≠≈").find(symbol) !=
         std::u32string_view::npos;
}
Box Base(const Node& node, int em, Measure measure) {
  if (node.kind == Kind::kGlyph) {
    bool large = std::u32string_view(U"∑∫∏⋂⋃").find(node.symbol) !=
                 std::u32string_view::npos;
    return measure(node.symbol, large ? em * 5 / 4 : em, 0);
  }
  Box result;
  if (node.kind == Kind::kRow) {
    bool previous_wide = false;
    for (const auto& child : node.children) {
      bool wide = Wide(child.symbol);
      int gap = std::max(1, em / ((previous_wide || wide) ? 5 : 11));
      int x = result.shapes.empty() ? 0 : result.width + gap;
      result.Place(Layout(child, em, measure), x, 0);
      previous_wide = wide;
    }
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
    auto script = Layout(node.upper.front(), script_em, measure);
    int y = -rise - std::max(0, script.bottom - script_em / 5);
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
