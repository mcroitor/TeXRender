#include <texrender/render.h>

#include <cstdlib>
#include <fstream>
#include <iostream>

#include "internal.h"

namespace {
using namespace texrender;
using namespace texrender::internal;
#define CHECK(expr)                             \
  do {                                          \
    if (!(expr)) {                              \
      std::cerr << __LINE__ << ": " #expr "\n"; \
      std::exit(1);                             \
    }                                           \
  } while (false)

Image Good(std::string text, Format format = Format::kSvg,
           Options options = {}) {
  auto result = Render(text, format, options);
  if (auto* e = std::get_if<Error>(&result)) {
    std::cerr << text << ": " << e->message << '\n';
    std::exit(1);
  }
  return std::get<Image>(std::move(result));
}
void Bad(std::string_view text, ErrorCode code, std::optional<std::size_t> pos,
         Options options = {}) {
  auto result = Render(text, Format::kPng, options);
  auto* error = std::get_if<Error>(&result);
  CHECK(error && error->code == code && error->position == pos &&
        !error->message.empty());
  CHECK(Good("x").width > 0);
}
void Limits() {
  Bad(" \t", ErrorCode::kEmpty, 0);
  Bad("x+\\alphaz", ErrorCode::kUnknownCommand, 2);
  Bad("x^2^3", ErrorCode::kSyntax, 3);
  Bad("a_i_j", ErrorCode::kSyntax, 3);
  Bad("x^", ErrorCode::kSyntax, 2);
  Bad("x{}", ErrorCode::kSyntax, 2);
  Bad("{x", ErrorCode::kSyntax, 2);
  Bad("x}", ErrorCode::kSyntax, 1);
  Bad("x\xff", ErrorCode::kSyntax, 1);
  Bad(std::string("x\0y", 3), ErrorCode::kSyntax, 1);
  Bad("\\frac{1}", ErrorCode::kSyntax, 8);
  Good(std::string(4095, ' ') + "x");
  Bad(std::string(4097, 'x'), ErrorCode::kLimit, 4096);
  Good(std::string(32, '{') + "x" + std::string(32, '}'));
  Bad(std::string(33, '{') + "x" + std::string(33, '}'), ErrorCode::kLimit, 32);
  Bad(std::string(4096, 'W'), ErrorCode::kLimit, {});
  Options o;
  o.font_size = 8;
  o.padding = 0;
  Good("x", Format::kPng, o);
  o.font_size = 7;
  Bad("x", ErrorCode::kInvalidOption, {}, o);
  o.font_size = 257;
  Bad("x", ErrorCode::kInvalidOption, {}, o);
  o.font_size = 256;
  o.padding = 1024;
  Good("x", Format::kSvg, o);
  for (int p : {-1, 1025}) {
    o.padding = p;
    Bad("x", ErrorCode::kInvalidOption, {}, o);
  }
  CHECK(ValidCanvas(8192, 2048) && ValidCanvas(2048, 8192));
  CHECK(!ValidCanvas(8193, 1) && !ValidCanvas(1, 8193) &&
        !ValidCanvas(4096, 4097));
  CHECK(Fits(1, 33554431) && !Fits(1, 33554432));
}
void Examples() {
  for (auto text :
       {"E=mc^2", "a_i^2+b_i^2=c_i^2", "(x^2)^\\frac{3}{2}=x^3",
        "x_{1,2}=\\frac{-b\\pm\\sqrt{b^2-4ac}}{2a}",
        "\\frac{1}{1+\\frac{1}{x}}", "\\sqrt{\\frac{\\alpha^2+\\beta^2}{\\pi}}",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,+-=()",
        "\\gamma\\theta\\Delta\\cdot\\times\\leq\\geq\\neq\\approx\\dots"}) {
    auto svg = Good(text);
    CHECK(svg.baseline > 0 && svg.height >= svg.baseline);
    for (auto format : {Format::kJpeg, Format::kPng}) {
      auto image = Good(text, format);
      CHECK(image.bytes.size() > 20 && image.width == svg.width &&
            image.height == svg.height && image.baseline == svg.baseline);
    }
  }
  CHECK(Good("x^\\frac{3}{2}").bytes == Good("x^{\\frac{3}{2}}").bytes);
  CHECK(Good("a^2_i").bytes == Good(" a _ i \t^ 2").bytes);
  for (std::string op : {"\\int", "\\sum", "\\prod", "\\bigcap", "\\bigcup"}) {
    auto plain = Good(op);
    auto upper = Good(op + "^n"), lower = Good(op + "_i");
    auto both = Good(op + "^n_i");
    CHECK(upper.width > plain.width && lower.width > plain.width);
    CHECK(both.width == std::max(upper.width, lower.width));
    CHECK(both.bytes == Good(op + "_i^n").bytes);
  }
}
}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) {
    for (auto [format, name] : {std::pair{Format::kSvg, "svg"},
                                {Format::kPng, "png"},
                                {Format::kJpeg, "jpeg"}}) {
      auto image = Good(argv[1], format);
      std::ofstream file(name, std::ios::binary);
      file.write(reinterpret_cast<const char*>(image.bytes.data()),
                 image.bytes.size());
      file.close();
      CHECK(file.good());
    }
    return 0;
  }
  Limits();
  Examples();
}
