#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <locale>
#include <sstream>
#include <utility>

#include "internal.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

namespace texrender {
namespace {
using namespace internal;
const stbtt_fontinfo* Font() {
  static const auto font = [] {
    stbtt_fontinfo info{};
    stbtt_InitFont(&info, kFont, 0);
    return info;
  }();
  return &font;
}

Box MeasureGlyph(int symbol, int em, int stretch) {
  Shape s{};
  s.glyph = stbtt_FindGlyphIndex(Font(), symbol);
  s.sx = stbtt_ScaleForMappingEmToPixels(Font(), em);
  s.sy = stretch ? stbtt_ScaleForMappingEmToPixels(Font(), stretch) : s.sx;
  int left;
  stbtt_GetGlyphBitmapBox(Font(), s.glyph, s.sx, s.sy, &left, &s.top, &s.right,
                          &s.bottom);
  s.x = -left;
  s.right -= left;
  return {s.right, s.top, s.bottom, {s}};
}

std::string Hex(Color c) {
  char out[8];
  std::snprintf(out, sizeof(out), "#%02x%02x%02x", unsigned(c.r), unsigned(c.g),
                unsigned(c.b));
  return out;
}
Error TooLarge() {
  return {ErrorCode::kLimit, "Image exceeds output limits", {}};
}
Error Encoding() { return {ErrorCode::kEncoding, "Image encoding failed", {}}; }

Result Svg(const Box& box, Image image, const Options& options) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out.precision(9);
  out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << image.width
      << "\" height=\"" << image.height << "\" viewBox=\"0 0 " << image.width
      << " " << image.height << "\">";
  if (options.background)
    out << "<rect width=\"100%\" height=\"100%\" fill=\""
        << Hex(*options.background) << "\"/>";
  out << "<g fill=\"" << Hex(options.color) << "\" transform=\"translate("
      << options.padding << " " << image.baseline << ")\">";
  for (const auto& s : box.shapes) {
    if (!s.glyph) {
      out << "<rect x=\"" << s.left << "\" y=\"" << s.top << "\" width=\""
          << s.right - s.left << "\" height=\"" << s.bottom - s.top << "\"/>";
      continue;
    }
    stbtt_vertex* points = nullptr;
    int count = stbtt_GetGlyphShape(Font(), s.glyph, &points);
    if (count <= 0) return Encoding();
    struct Outline {
      stbtt_vertex* data;
      ~Outline() { stbtt_FreeShape(Font(), data); }
    } outline{points};
    out << "<path transform=\"translate(" << s.x << " " << s.y << ") scale("
        << s.sx << " " << -s.sy << ")\" d=\"";
    for (int i = 0; i < count; ++i) {
      const auto& p = points[i];
      switch (p.type) {
        case STBTT_vmove:
          out << "M";
          break;
        case STBTT_vline:
          out << "L";
          break;
        case STBTT_vcurve:
          out << "Q" << p.cx << " " << p.cy << " ";
          break;
        case STBTT_vcubic:
          out << "C" << p.cx << " " << p.cy << " " << p.cx1 << " " << p.cy1
              << " ";
          break;
        default:
          return Encoding();
      }
      out << p.x << " " << p.y;
    }
    out << "Z\"/>";
    if (out.tellp() > static_cast<std::streamoff>(kMaxBytes)) return TooLarge();
  }
  out << "</g></svg>";
  if (!out) return Encoding();
  auto text = out.view();
  if (!Fits(0, text.size())) return TooLarge();
  image.bytes.assign(text.begin(), text.end());
  return image;
}

struct Sink {
  std::vector<std::uint8_t>& bytes;
  bool overflow = false;
  bool failed = false;
  static void Write(void* context, void* data, int size) noexcept {
    auto& sink = *static_cast<Sink*>(context);
    if (sink.failed || sink.overflow || size == 0) return;
    if (size < 0 || !Fits(sink.bytes.size(), size)) {
      sink.overflow = true;
      return;
    }
    auto* first = static_cast<std::uint8_t*>(data);
    try {
      sink.bytes.insert(sink.bytes.end(), first, first + size);
    } catch (...) {
      sink.failed = true;
    }
  }
};

Result Raster(const Box& box, Image image, const Options& options, bool jpeg) {
  const int width = image.width, height = image.height;
  const int channels = jpeg ? 3 : 4;
  std::vector<unsigned char> mask(width * height);
  std::vector<unsigned char> glyph;
  for (auto s : box.shapes) {
    int w = s.right - s.left, h = s.bottom - s.top;
    int start = (s.top + image.baseline) * width + s.left + options.padding;
    if (s.glyph) {
      // Negative spacing can overlap ink. Composite instead of erasing it.
      glyph.resize(w * h);
      stbtt_MakeGlyphBitmap(Font(), glyph.data(), w, h, w, s.sx, s.sy, s.glyph);
      for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j) {
          auto& pixel = mask[start + i * width + j];
          pixel += (255 - pixel) * glyph[i * w + j] / 255;
        }
    } else {
      for (int i = 0; i < h; ++i)
        std::fill_n(mask.data() + start + i * width, w, 255);
    }
  }
  const Color fg = options.color;
  const Color bg = options.background.value_or(Color{255, 255, 255});
  const bool transparent = !jpeg && !options.background;
  std::vector<unsigned char> pixels(mask.size() * channels);
  auto dst = pixels.begin();
  for (int alpha : mask) {
    auto blend = [=](int a, int b) {
      return transparent ? a : (a * alpha + b * (255 - alpha) + 127) / 255;
    };
    *dst++ = blend(fg.r, bg.r);
    *dst++ = blend(fg.g, bg.g);
    *dst++ = blend(fg.b, bg.b);
    if (!jpeg) *dst++ = transparent ? alpha : 255;
  }
  Sink sink{image.bytes};
  int ok =
      jpeg ? stbi_write_jpg_to_func(Sink::Write, &sink, width, height, channels,
                                    pixels.data(), 95)
           : stbi_write_png_to_func(Sink::Write, &sink, width, height, channels,
                                    pixels.data(), width * channels);
  if (sink.overflow) return TooLarge();
  if (!ok || sink.failed || image.bytes.empty()) return Encoding();
  return image;
}
}  // namespace

Result Render(std::string_view formula, Format format, Options options) {
  if (options.font_size < 8 || options.font_size > 256 || options.padding < 0 ||
      options.padding > 1024 || options.font_style < FontStyle::kNormal ||
      options.font_style > FontStyle::kBoldItalic ||
      options.formula_style < FormulaStyle::kLine ||
      options.formula_style > FormulaStyle::kBlock ||
      (format != Format::kSvg && format != Format::kPng &&
       format != Format::kJpeg))
    return Error{ErrorCode::kInvalidOption,
                 "Invalid format, style, font size or padding",
                 {}};
  auto parsed = internal::Parse(formula, options.font_style);
  if (auto error = std::get_if<Error>(&parsed)) return *error;
  auto box = internal::Layout(std::get<internal::Formula>(parsed), options,
                              MeasureGlyph);
  int top = std::min(0, box.top), bottom = std::max(0, box.bottom);
  Image image{{},
              box.width + 2 * options.padding,
              bottom - top + 2 * options.padding,
              options.padding - top};
  if (!internal::ValidCanvas(image.width, image.height)) return TooLarge();
  for (const auto& s : box.shapes) {
    if (s.left < 0 || s.right > box.width || s.top < top || s.bottom > bottom ||
        s.left >= s.right || s.top >= s.bottom || (!s.glyph && s.sx != 0))
      return Encoding();
  }
  if (format == Format::kSvg) return Svg(box, std::move(image), options);
  return Raster(box, std::move(image), options, format == Format::kJpeg);
}
}  // namespace texrender
