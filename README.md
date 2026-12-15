# TeXRender

TeXRender is a static C++20 library that renders one TeX-style math expression
into a self-contained SVG, PNG, or JPEG in memory. It returns the image dimensions
and baseline so you can align the formula with surrounding text. The `texrender`
command-line tool uses the same API.

The library runs headlessly with an embedded math font. Rendering requires no
TeX installation, browser, external processes, network access, or temporary files.

## Supported formula syntax

Pass **one UTF-8 math body** such as `E=mc^2`, without `$` delimiters.
The API and CLI accept the same subset of TeX. The tables below list the
complete input alphabet and all 21 supported commands in version 1.

| Element | Accepted input | Example |
|---|---|---|
| Variables | ASCII letters `A`–`Z`, `a`–`z`, rendered in math italic | `mc` |
| Numbers and punctuation | Digits `0`–`9`, period `.`, comma `,` | `3.14`, `x_{1,2}` |
| Operators and equality | `+`, `-`, `=` | `a-b+c=0` |
| Visible parentheses | `(`, `)` | `(a+b)` |
| Grouping | Nonempty `{...}`; braces are not printed | `{a+b}^2` |
| Superscripts and subscripts | `^`, `_` | `x^2`, `a_i`, `a_i^2`, `x^{n+1}` |
| Fractions | `\frac{numerator}{denominator}` | `\frac{1}{1+\frac{1}{x}}` |
| Square roots | `\sqrt{expression}` | `\sqrt{\frac{a}{b}}` |

| Symbol group | Commands | Rendered symbols, in order |
|---|---|---|
| Greek letters | `\alpha` `\beta` `\gamma` `\pi` `\theta` `\Delta` | α β γ π θ Δ |
| Arithmetic | `\pm` `\cdot` `\times` | ± ⋅ × |
| Relations | `\leq` `\geq` `\neq` `\approx` | ≤ ≥ ≠ ≈ |
| Ellipsis | `\dots` | … |
| Large operators | `\sum` `\int` `\prod` `\bigcap` `\bigcup` | ∑ ∫ ∏ ⋂ ⋃ |

Use the commands in the middle column, **not the Unicode symbols** shown on
the right. For example, write `\alpha\leq\pi`, not `α≤π`.

### How expressions are parsed

- **Command names are case-sensitive.** A backslash consumes all consecutive
  ASCII letters. Write `\alpha x` for α followed by x; `\alphax` is an unknown
  command. Spaces, tabs, CR, and LF between tokens produce no visible space
  or line break.
- **Braces group expressions.** Parentheses are printed symbols, not grouping
  instructions. Fractions require two braced arguments and square roots require
  one. Both can be nested.
- **A script applies to the preceding base.** Each base accepts at most one
  subscript and one superscript, in either order. `a_i^2` and `a^2_i` are
  equivalent. `x^2^3` is invalid; use `x^{2^3}` for a nested exponent.
- **An unbraced script consumes one symbol or one command with its arguments.**
  In `x^12`, only `1` is raised. Use `x^{12}` to raise both digits.
  `x^\frac{3}{2}` and `x^{\frac{3}{2}}` are equivalent.
- **Large operators use inline limits.** All five accept zero, one, or two
  limits, placed at the lower and upper right, as in `\sum_{i=1}^{n}a_i`
  and `\int_0^1 x^2 dx`. Script sizes decrease to 5 px; deeper levels are
  distinguished by position.

TeXRender does not evaluate expressions or parse Markdown. Full TeX documents,
macros, environments, matrices, multiline layout, indexed roots (`\sqrt[3]{x}`),
and unlisted commands such as `\sin`, `\left`, and `\right` are unsupported.
Literal `*`, `/`, `<`, and `>` are also outside the input alphabet.

### Limits

Input is limited to 4,096 bytes and 32 nesting levels. The canvas, including
padding, is limited to 8,192 pixels per side and 16,777,216 pixels in total.
Encoded output is limited to 32 MiB. These limits apply to all three formats.

## Build and install

The commands below require CMake 3.22 or later, Ninja, and `g++`. Tests also
require Python 3.9 or later. To build without tests, add `-DBUILD_TESTING=OFF`
to the configure command and skip `ctest`. All build resources are included
in the source tree, so the build can run offline.

### Linux x86-64

Tested on Ubuntu 26.04 with GCC 15.2 and CMake 4.2.3. Run in Bash:

```sh
for mode in Debug Release; do
  cmake -S . -B "build/$mode" -G Ninja -DCMAKE_BUILD_TYPE="$mode" -DCMAKE_CXX_COMPILER=g++
  cmake --build "build/$mode"
  ctest --test-dir "build/$mode" --output-on-failure --no-tests=error
done
cmake --install build/Release --prefix "$PWD/install-linux"
```

### Windows x86-64

Tested with MSYS2 UCRT64, MinGW-w64 GCC 16.2, and CMake 4.5.1. Run in
PowerShell with `C:\msys64\ucrt64\bin` and Python on `PATH`:

```powershell
foreach ($mode in 'Debug','Release') {
  cmake -S . -B "build/$mode" -G Ninja "-DCMAKE_BUILD_TYPE=$mode" -DCMAKE_CXX_COMPILER=g++
  cmake --build "build/$mode"
  ctest --test-dir "build/$mode" --output-on-failure --no-tests=error
}
cmake --install build/Release --prefix "$PWD/install-windows"
```

### Runtime dependencies

- **Linux CLI:** the system loader, `libc`, `libm`, `libgcc_s.so.1`, and
  `libstdc++.so.6`.
- **Windows CLI:** system Kernel32 and UCRT, plus `libstdc++-6.dll`,
  `libgcc_s_seh-1.dll`, and `libwinpthread-1.dll` from UCRT64. Place these
  three DLLs next to the executable or on `PATH`.

TeXRender itself is static and has no separate runtime DLL. Your application's
runtime dependencies depend on how you link it. Use a package built for your
platform, compiler, and C runtime.

## Use the C++ API

You can move the entire installation directory. Set `CMAKE_PREFIX_PATH` to
its new location when configuring your application. To verify the installation,
build the CLI as a standalone consumer from the project root:

```sh
cmake -S cli -B demo -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/new/prefix
cmake --build demo
```

In your own `CMakeLists.txt`, link the exported target to your application:

```cmake
find_package(TeXRender CONFIG REQUIRED)
target_link_libraries(editor PRIVATE TeXRender::TeXRender)
```

```cpp
#include <texrender/render.h>
#include <iostream>
int main() {
  auto result = texrender::Render(R"(\sqrt{x^2+1})", texrender::Format::kPng);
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

On failure, `Render` returns an `Error` instead of a partial image. When known,
`position` is a zero-based byte offset in the original input. An offset equal
to the input length means the parser reached the end of the expression.

| `texrender::ErrorCode` | Meaning |
|---|---|
| `kEmpty` | Empty or whitespace-only input |
| `kUnknownCommand` | Unrecognized command name |
| `kSyntax` | Malformed expression or unsupported character |
| `kLimit` | Input, nesting, canvas, or output limit exceeded |
| `kInvalidOption` | Invalid format, font size, or padding |
| `kEncoding` | Image generation or encoding failed |

## Command-line usage

Run these examples from the installed `bin` directory in Bash:

```sh
./texrender --format svg 'E=mc^2'
./texrender --format png --size 48 --padding 8 --color '#183153' --background transparent --output formula.png '\sum_{i=1}^{n}a_i'
./texrender --format jpeg --background '#FFFFFF' --output formula.jpg '\int_0^1 x^2 dx'
```

| Option | Accepted values | Default |
|---|---|---|
| `--format` | `svg`, `png`, `jpeg` | Required, regardless of file extension |
| `--size` | Integer from 8 to 256 px | `32` |
| `--padding` | Integer from 0 to 1024 px per side | `4` |
| `--color` | `#RRGGBB` | `#000000` |
| `--background` | `#RRGGBB` or `transparent` | Transparent for SVG and PNG; white for JPEG |
| `--output` | File path | Standard output |

Pass exactly one formula. Use `--` before a formula starting with `--`.
Without `--output`, the CLI writes only the encoded image bytes to stdout.
With `--output`, it opens the file only after rendering succeeds and leaves
stdout empty. In PowerShell, use `.\texrender.exe` and prefer `--output` for
files because older shells can re-encode redirected binary data.

Diagnostics go to stderr. Exit codes are `0` for success, `2` for argument
errors, `3` for rendering errors, and `4` for write errors.

## Authors

- Croitor Mihail <mcroitor@gmail.com>
- GPT-6.3 Astra

## Releases and continuous integration

Each pull request merged into `main` produces a [GitHub Release](https://github.com/mcroitor/TeXRender/releases)
after the merged commit passes both platform jobs. The first tag is `1.0.0`.
Each subsequent release increments the patch number of the highest `X.Y.Z`
tag, for example `1.0.1` and `1.0.2`. The release contains the Linux and
Windows packages and `SHA256SUMS`. The CMake package version matches the tag.
To reproduce a versioned build locally, pass `-DTEXRENDER_VERSION=X.Y.Z`
when configuring CMake, replacing `X.Y.Z` with the release number.

Direct pushes, open pull requests, and manual runs only verify and package
the code. Re-running a merge workflow reuses its tag and skips publication
if the release already exists.

[GitHub Actions](https://github.com/mcroitor/TeXRender/actions/workflows/ci.yml)
runs on pushes to `main`, pull requests targeting `main`, and manual runs.
Each platform builds and tests Debug and Release and runs the image and layout
checks in `tests/gallery.py`. Linux also runs AddressSanitizer and
UndefinedBehaviorSanitizer and links a loadable module against the extracted package.

Open a run and scroll to **Artifacts**. Downloads are available for 14 days:

| Artifact | Contents |
|---|---|
| `TeXRender-linux-x86_64.tar.gz` | Linux Release installation |
| `TeXRender-windows-ucrt64-x86_64.zip` | Windows Release installation for MSYS2 UCRT64 |
| `TeXRender-gallery-Linux`, `TeXRender-gallery-Windows-UCRT64` | Six formulas in SVG, PNG, and JPEG, plus a preview sheet per platform |

Each package contains the static library, CLI, public header, CMake package
files, and licenses. See [runtime dependencies](#runtime-dependencies) for the
required system libraries. Before upload, CI extracts the archive to a new
location, builds the CLI against the extracted package, and compares its
output with the installed CLI in all three formats.

To repeat the packaging check from the repository root after building Release,
run `python3 .github/package.py build/Release build/dist` (use `python` on
Windows). The verified archive is written to `build/dist`.

## Licenses and resources

TeXRender is distributed under the [MIT License](LICENSE).

- `stb_truetype.h` and `stb_image_write.h` come from `nothings/stb` revision
  `21866938dc8288aec83f31bb02e655a0d3847cd7` under the [MIT license](third_party/stb-LICENSE).
  Local C++20 changes use typed pointers when growing PNG buffers and reusing
  rasterizer edges.
- Latin Modern Math 1.959 © 2012–2014 B. Jackowski, P. Strzelczyk, and
  P. Pianowski is distributed under the GUST Font License / LPPL 1.3c+.
  The library embeds the original OTF. `share/TeXRender` includes the
  [original GUST archive](https://www.gust.org.pl/projects/e-foundry/lm-math/download/latinmodern-math-1959.zip).
  The archive omits the presentation listed in its manifest, and the two
  Word example filenames lack the `tg_` prefix listed there.
