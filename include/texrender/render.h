/// @file
/// @brief Public API for rendering a single TeX math expression in memory.

#ifndef TEXRENDER_RENDER_H_
#define TEXRENDER_RENDER_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#if defined(TEXRENDER_SHARED) && defined(_WIN32)
#ifdef TeXRender_EXPORTS
#define TEXRENDER_API __declspec(dllexport)
#else
#define TEXRENDER_API __declspec(dllimport)
#endif
#elif defined(TEXRENDER_SHARED) && defined(__GNUC__)
#define TEXRENDER_API __attribute__((visibility("default")))
#else
#define TEXRENDER_API
#endif

/// @brief Formula rendering, image data and diagnostics.
namespace texrender {

/// @brief Encoding of the data returned in Image::bytes.
enum class Format {
  kPng,   ///< Lossless raster image with alpha support.
  kJpeg,  ///< Lossy raster image with an opaque background.
  kSvg    ///< Self-contained UTF-8 vector document with glyph outlines.
};

/// @brief Opaque RGB color with channel values from 0 to 255.
struct Color {
  std::uint8_t r;  ///< Red intensity.
  std::uint8_t g;  ///< Green intensity.
  std::uint8_t b;  ///< Blue intensity.
};

/// @brief Variable and digit styles. Normal preserves math typography.
enum class FontStyle { kNormal, kBold, kItalic, kBoldItalic };
/// @brief Inline or display layout for operators, fractions and tags.
enum class FormulaStyle { kLine, kBlock };

/// @brief Layout and color settings shared by all output formats.
struct Options {
  int font_size = 32;    ///< Base font size in pixels, from 8 to 256 inclusive.
  int padding = 4;       ///< Pixels added on each side, from 0 to 1024 inclusive.
  Color color{0, 0, 0};  ///< Foreground color of glyphs and rules.

  /// Background color. If unset, PNG and SVG are transparent and JPEG is white.
  std::optional<Color> background;
  FontStyle font_style = FontStyle::kNormal;
  FormulaStyle formula_style = FormulaStyle::kLine;
};

/// @brief Owned encoded image and its layout metrics in pixels.
///
/// For the same formula and options, all formats have identical metrics.
struct Image {
  std::vector<std::uint8_t> bytes;  ///< Complete encoded file, not raw pixels.
  int width;                       ///< Canvas width including padding.
  int height;                      ///< Canvas height including padding.

  /// Distance from the top edge to the main formula baseline, including padding.
  /// To align with text at baseline Y, draw the image at Y minus this value.
  int baseline;
};

/// @brief Failure categories for programmatic error handling.
enum class ErrorCode {
  kEmpty,           ///< Input is empty or contains only whitespace.
  kUnknownCommand,  ///< The command name is not supported.
  kSyntax,          ///< Malformed expression or unsupported input character.
  kLimit,           ///< Input length, nesting or image size exceeds a limit.
  kInvalidOption,   ///< Invalid format, style, font size or padding.
  kEncoding         ///< Image generation or encoding failed.
};

/// @brief Diagnostic returned instead of a partial image.
struct Error {
  ErrorCode code;       ///< Machine-readable failure category.
  std::string message;  ///< Human-readable explanation.

  /// Zero-based byte offset in the original UTF-8 input, if known.
  /// An offset equal to the input length denotes the end of the expression.
  std::optional<std::size_t> position;
};

/// @brief Either a complete Image or an Error, both owning their data.
using Result = std::variant<Image, Error>;

/// @brief Render one math expression without file or network access.
///
/// @param[in] formula UTF-8 math body without enclosing dollar signs, a
///     preamble or environments. The input is borrowed only during this call.
/// @param[in] format Encoding to use for the returned image.
/// @param[in] options Layout and colors. Omit to use the defaults in Options.
/// @return An Image on success or an Error on failure.
///
/// @par Limits
/// Input is limited to 4096 bytes and 32 nesting levels. The canvas including
/// padding may span at most 8192 pixels per side and 16,777,216 pixels in total.
/// Encoded output is limited to 32 MiB. Exceeding a limit yields ErrorCode::kLimit.
///
/// @note Independent calls may run concurrently. A failed call does not affect
/// subsequent calls.
/// @throws std::bad_alloc If a C++ allocation fails.
[[nodiscard]] TEXRENDER_API Result Render(std::string_view formula, Format format,
                                          Options options = {});
}  // namespace texrender
#undef TEXRENDER_API
#endif
