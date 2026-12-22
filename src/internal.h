#ifndef TEXRENDER_INTERNAL_H_
#define TEXRENDER_INTERNAL_H_
#include "texrender/render.h"

namespace texrender::internal {
extern const unsigned char kFont[];
constexpr std::size_t kMaxBytes = 32 * 1024 * 1024;
constexpr bool Fits(std::size_t used, std::size_t extra) {
  return used <= kMaxBytes && extra <= kMaxBytes - used;
}
constexpr bool ValidCanvas(int width, int height) {
  return width > 0 && height > 0 && width <= 8192 && height <= 8192 &&
         width * height <= 16777216;
}

enum class Kind {
  kGlyph, kRow, kFraction, kRoot, kText, kSpace, kPrimes, kPmod, kDelimited,
  kBinomial, kBoxed, kOverline, kUnderline, kAccent
};
enum class MathClass {
  Ordinary,
  Binary,
  Relation,
  Operator,
  Open,
  Close,
  Punctuation
};
struct Node {
  Kind kind = Kind::kGlyph;
  MathClass math_class = MathClass::Ordinary;
  bool large = false;
  bool limits = false;
  bool tight_dots = false;
  std::optional<FormulaStyle> fraction_style;
  int symbol = 0;
  int space_mu = 0;
  int primes = 0;
  std::vector<Node> children;
  // One optional node per slot, stored by value.
  std::vector<Node> upper, lower, degree;
};
struct Formula {
  Node body;
  std::optional<Node> tag;
};
std::variant<Formula, Error> Parse(std::string_view input, FontStyle style);

// Ink rectangles use exclusive right and bottom coordinates.
struct Shape {
  int left, top, right, bottom;
  int glyph = 0;     // Zero denotes a solid rule.
  int x = 0, y = 0;  // Origin of the untrimmed glyph.
  float sx = 0, sy = 0;
};
struct Box {
  int width = 0, top = 0, bottom = 0;
  std::vector<Shape> shapes;
  void Place(Box child, int dx, int dy);
};
using Measure = Box (*)(int symbol, int em, int stretch);
Box Layout(const Formula& formula, const Options& options, Measure measure);
}  // namespace texrender::internal
#endif
