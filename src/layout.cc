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
struct Context {
  int em;
  Measure measure;
  bool block = false;
  Context Script() const { return {Smaller(em), measure}; }
};
Box Typeset(const Node& node, Context ctx);

Box Row(const Node& node, Context ctx) {
  using enum MathClass;
  const int em = ctx.em;
  Box result;
  int cursor = 0, left = 0, space = 0;
  MathClass previous = Open;
  bool tight = false;
  for (const auto& child : node.children) {
    space += child.space_mu;
    if (child.kind == Kind::kSpace) continue;
    auto current = child.math_class;
    if (current == Binary &&
        (previous == Open || previous == Relation || previous == Binary ||
         previous == Punctuation || previous == Operator))
      current = Ordinary;
    if (!result.shapes.empty()) {
      int gap = node.kind == Kind::kText ? std::max(1, em / 14)
                                         : Gap(previous, current, em);
      if (tight || child.tight_dots) gap = std::max(1, gap / 2);
      if (child.kind == Kind::kPmod) gap = Mu(ctx.block ? 18 : 8, em);
      cursor += gap;
    }
    tight = child.tight_dots;
    cursor += Mu(space, em);
    space = 0;
    left = std::min(left, cursor);
    auto part = Typeset(child, ctx);
    int advance = part.width;
    result.Place(std::move(part), cursor, 0);
    cursor += advance;
    previous = child.kind == Kind::kDelimited ? Close : current;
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
Box Delimit(Box body, int left, int right, Context ctx) {
  Box result;
  // Center both sides on the fraction axis, including scripts and limits.
  const int axis = -ctx.em / 4;
  const int radius = std::max(axis - body.top, body.bottom - axis);
  const int height = std::clamp(2 * radius, ctx.em, 8192);
  const int gap = std::max(1, ctx.em / 11);
  auto side = [&](int symbol, int x) {
    if (!symbol) return;
    auto glyph = ctx.measure(symbol, ctx.em, height);
    const int y = axis - (glyph.top + glyph.bottom) / 2;
    result.Place(std::move(glyph), x, y);
  };
  side(left, 0);
  result.Place(std::move(body), result.width + (left ? gap : 0), 0);
  side(right, result.width + gap);
  return result;
}
Box Base(const Node& node, Context ctx) {
  const auto [em, measure, block] = ctx;
  if (node.kind == Kind::kGlyph) {
    const int large = block ? em * 3 / 2 : em * 5 / 4;
    return measure(node.symbol, node.large ? large : em, 0);
  }
  if (node.kind == Kind::kRow || node.kind == Kind::kText)
    return Row(node, ctx);
  Box result;
  if (node.kind == Kind::kDelimited)
    return Delimit(Typeset(node.children[1], ctx), node.children[0].symbol,
                   node.children[2].symbol, ctx);
  if (node.kind == Kind::kPmod) {
    result.Place(measure('(', em, 0), 0, 0);
    result.Place(Typeset(node.children[0], ctx),
                 result.width + Gap(MathClass::Open, MathClass::Ordinary, em), 0);
    result.Place(Typeset(node.children[1], ctx), result.width + Mu(6, em), 0);
    result.Place(measure(')', em, 0),
                 result.width + Gap(MathClass::Ordinary, MathClass::Close, em), 0);
    return result;
  }
  if (node.kind == Kind::kPrimes) {
    // The font's prime already sits above the x-height.
    for (int i = 0; i < node.primes; ++i)
      result.Place(measure(U'′', em, 0), result.width + (i ? 1 : 0), 0);
    return result;
  }
  const int rule = std::max(1, (em + 12) / 24);
  const int gap = std::max(1, em / 8);
  if (node.kind == Kind::kAccent) {
    auto body = Typeset(node.children[0], ctx);
    auto mark = measure(node.symbol, em, 0);
    if (node.symbol == U'→' && body.width > mark.width) {
      // Latin Modern's arrow shaft is 40/1000 em thick, centered at 250/1000.
      // Extend the shaft through its rounded end without scaling the tip.
      const int extra = body.width - mark.width;
      const int thickness = std::max(1, (em + 12) / 25);
      const int top = -(em + 2 * thickness + 2) / 4;
      Box arrow;
      arrow.Place(std::move(mark), extra, 0);
      arrow.shapes.push_back({0, top, extra + thickness, top + thickness});
      mark = std::move(arrow);
    }
    const int width = std::max(body.width, mark.width);
    const int y = body.top - std::max(1, em / 16) - mark.bottom;
    const int x = (width - body.width) / 2;
    const int mx = (width - mark.width) / 2;
    result.Place(std::move(body), x, 0);
    result.Place(std::move(mark), mx, y);
    return result;
  }
  if (node.kind == Kind::kBoxed || node.kind == Kind::kOverline ||
      node.kind == Kind::kUnderline) {
    const bool frame = node.kind == Kind::kBoxed;
    const int inset = gap + rule;
    result.Place(Typeset(node.children[0], ctx), frame ? inset : 0, 0);
    if (frame) result.width += inset;
    const int w = result.width;
    if (node.kind != Kind::kUnderline) {
      result.top -= inset;
      result.shapes.push_back({0, result.top, w, result.top + rule});
    }
    if (node.kind != Kind::kOverline) {
      result.bottom += inset;
      result.shapes.push_back({0, result.bottom - rule, w, result.bottom});
    }
    if (frame) {
      result.shapes.push_back({0, result.top + rule, rule, result.bottom - rule});
      result.shapes.push_back({w - rule, result.top + rule, w, result.bottom - rule});
    }
    return result;
  }
  if (node.kind == Kind::kFraction || node.kind == Kind::kBinomial) {
    const bool display = node.fraction_style
                             ? *node.fraction_style == FormulaStyle::kBlock
                             : block;
    const Context part{display ? em : Smaller(em), measure};
    auto num = Typeset(node.children[0], part);
    auto den = Typeset(node.children[1], part);
    const bool binomial = node.kind == Kind::kBinomial;
    int width = std::max(num.width, den.width) + (binomial ? 0 : 2 * gap);
    int y = -em / 4 - rule / 2;
    int nx = (width - num.width) / 2, ny = y - gap - num.bottom;
    int dx = (width - den.width) / 2, dy = y + rule + gap - den.top;
    result.Place(std::move(num), nx, ny);
    result.Place(std::move(den), dx, dy);
    result.width = width;
    if (binomial) return Delimit(std::move(result), '(', ')', ctx);
    result.shapes.push_back({0, y, width, y + rule});
  } else {
    auto body = Typeset(node.children[0], ctx);
    int y = body.top - gap - rule;
    auto root = measure(U'√', em, body.bottom - y + gap);
    int start = 0;
    if (!node.degree.empty()) {
      auto degree = Typeset(node.degree.front(), ctx.Script().Script());
      // The top-left third of the Latin Modern radical is clear of ink.
      // Tuck the degree above the hook, even for a single narrow digit.
      const int inset = root.width / 3;
      start = std::max(0, degree.width - inset);
      const int dx = start + inset - degree.width;
      const int dy = y + (body.bottom - y) / 3 - degree.bottom;
      result.Place(std::move(degree), dx, dy);
    }
    int edge = start + root.width, offset = y - root.top;
    result.Place(std::move(root), start, offset);
    result.Place(std::move(body), edge + gap, 0);
    result.width += gap;
    result.shapes.push_back({edge - rule, y, result.width, y + rule});
  }
  return result;
}
Box Typeset(const Node& node, Context ctx) {
  Box box = Base(node, ctx);
  if (node.upper.empty() && node.lower.empty()) return box;
  const int em = ctx.em;
  const Context script_ctx = ctx.Script();
  if (ctx.block && node.limits) {
    Box upper, lower;
    if (!node.upper.empty()) upper = Typeset(node.upper.front(), script_ctx);
    if (!node.lower.empty()) lower = Typeset(node.lower.front(), script_ctx);
    const int width = std::max({upper.width, box.width, lower.width});
    const int gap = std::max(1, em / 8);
    const int above = box.top - gap - upper.bottom;
    const int below = box.bottom + gap - lower.top;
    Box result;
    auto center = [&](Box& part, int y) {
      int x = (width - part.width) / 2;
      result.Place(std::move(part), x, y);
    };
    center(box, 0);
    if (!upper.shapes.empty()) center(upper, above);
    if (!lower.shapes.empty()) center(lower, below);
    return result;
  }
  const int x = box.width + std::max(1, em / 16);
  // Use common baselines for ordinary glyphs. Allow extra clearance for
  // tall bases and scripts extending beyond the usual ascender/descender.
  const int rise = std::max((em + 1) / 2, -box.top - em / 4);
  const int drop = std::max((em + 2) / 4, box.bottom);
  const int script_em = script_ctx.em;
  int upper_bottom = 0;
  if (!node.upper.empty()) {
    const auto& upper = node.upper.front();
    bool primes = upper.kind == Kind::kPrimes;
    auto script =
        Typeset(upper, primes ? Context{em, ctx.measure} : script_ctx);
    int y = primes ? std::min(0, box.top - script.top)
                   : -rise - std::max(0, script.bottom - script_em / 5);
    upper_bottom = y + script.bottom;
    box.Place(std::move(script), x, y);
  }
  if (!node.lower.empty()) {
    auto script = Typeset(node.lower.front(), script_ctx);
    int y = drop + std::max(0, -script.top - (3 * script_em + 3) / 4);
    // A pair of 5 px scripts can otherwise share a pixel row after rounding.
    if (!node.upper.empty()) y = std::max(y, upper_bottom + 1 - script.top);
    box.Place(std::move(script), x, y);
  }
  return box;
}
}  // namespace

Box Layout(const Formula& formula, const Options& options, Measure measure) {
  const Context ctx{options.font_size, measure,
                    options.formula_style == FormulaStyle::kBlock};
  Box box = Typeset(formula.body, ctx);
  if (formula.tag) {
    auto tag = Typeset(*formula.tag, ctx);
    int y = ctx.block ? (box.top + box.bottom - tag.top - tag.bottom) / 2 : 0;
    box.Place(std::move(tag), box.width + ctx.em, y);
  }
  return box;
}
}  // namespace texrender::internal
