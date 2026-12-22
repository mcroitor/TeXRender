# Use the C++ API

[Install TeXRender](build.md) and set `CMAKE_PREFIX_PATH` to its installation
prefix when configuring your project.

In your own `CMakeLists.txt`, link the exported target to your application:

```cmake
find_package(TeXRender 1.0.7 EXACT CONFIG REQUIRED)
target_link_libraries(editor PRIVATE TeXRender::TeXRender)
```

## Render a formula

`texrender::Render(formula, format, options)` takes a [UTF-8 math expression](formula.md),
a required `texrender::Format` (`kSvg`, `kPng`, or `kJpeg`), and optional
`texrender::Options`. It returns `texrender::Result`, a variant of `Image` and `Error`.

```cpp
#include <texrender/render.h>
#include <iostream>
int main() {
  texrender::Options options;
  options.font_style = texrender::FontStyle::kBoldItalic;
  options.formula_style = texrender::FormulaStyle::kBlock;
  auto result = texrender::Render(R"(\sum_{i=1}^{n}\sqrt[i+1]{x_i}\tag{A.1})",
                                  texrender::Format::kPng, options);
  if (auto* e = std::get_if<texrender::Error>(&result)) {
    std::cerr << e->message;
    if (e->position) std::cerr << " at byte " << *e->position;
    return 1;
  }
  const auto& image = std::get<texrender::Image>(result);
  std::cout << image.width << 'x' << image.height << " baseline " << image.baseline;
}
```

`image.bytes` owns the complete encoded file. Width, height, and baseline are
in pixels and match across formats for the same formula and settings. To align
the formula with a text baseline at `y`, draw its top edge at `y - image.baseline`.

## Rendering options

| `texrender::Options` field | Values | Default |
|---|---|---|
| `font_size` | 8–256 pixels | `32` |
| `padding` | 0–1024 pixels per side | `4` |
| `color` | `texrender::Color{r, g, b}` with 8-bit channels | Black |
| `background` | Optional `texrender::Color` | Unset: transparent for SVG and PNG, white for JPEG |
| `font_style` | `FontStyle::kNormal`, `kBold`, `kItalic`, `kBoldItalic` | `kNormal` |
| `formula_style` | `FormulaStyle::kLine`, `kBlock` | `kLine` |

The styles are independent. Include both in editor cache keys. Strip Markdown
delimiters before calling `Render`; select `kLine` for `$...$` and `kBlock`
for `$$...$$`. A tag contributes to the canvas, but `baseline` always refers
to the body. See [formula layout](formula.md#layout-and-tags).

Four-field aggregate initialization remains valid. Rebuild consumers when
upgrading from 1.0.4 because `Options` has grown and is passed by value.

## Errors

On failure, `Render` returns an `Error` instead of a partial image. When known,
`position` is a zero-based byte offset in the original input. An offset equal
to the input length means the parser reached the end of the expression.

| `texrender::ErrorCode` | Meaning |
|---|---|
| `kEmpty` | Empty or whitespace-only input |
| `kUnknownCommand` | Unrecognized command name |
| `kSyntax` | Malformed expression or unsupported character |
| `kLimit` | Input, nesting, canvas, or output limit exceeded |
| `kInvalidOption` | Invalid format, style, font size, or padding |
| `kEncoding` | Image generation or encoding failed |
