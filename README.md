# TeXRender

TeXRender is a C++20 library that renders one TeX-style math expression
into a self-contained SVG, PNG, or JPEG in memory. It returns the image dimensions
and baseline so you can align the formula with surrounding text. The `texrender`
command-line tool uses the same API.

The library runs headlessly with an embedded math font. Rendering requires no
TeX installation, browser, external processes, network access, or temporary files.

The current [formula syntax](docs/formula.md) supports 260 named commands,
including `\bmod`, `\pmod`, `\Pr` and automatically sized `\left…\right`
delimiters. Short forms include `\mathbb E`, `\frac29` and `\sqrt m`.

## Version 1.0.7

Use `\binom`, `\dbinom` and `\tbinom` for binomial coefficients and
`\dfrac` and `\tfrac` to choose a fraction style within a formula.
Decorate expressions with `\boxed`, `\overline`, `\underline`, `\hat`,
`\bar`, `\vec`, `\tilde`, `\dot` and `\ddot`. Use `\overrightarrow`
for a right arrow that grows with the expression underneath it.
The public C++ API is unchanged from 1.0.6.

```latex
\boxed{\binom{n}{k}=\dfrac{n!}{k!(n-k)!}}
m\ddot x+c\dot x+kx=0
\overrightarrow{AB}+\overrightarrow{BC}=\overrightarrow{AC}
```

## Version 1.0.5

This release supports 240 named commands, indexed roots, explicit equation
tags, four font styles and inline or block layout. Existing source using
the default options keeps its previous appearance. **Rebuild applications
with the library:** the two new fields change the ABI of `Options`, which
is passed by value.

## Documentation

- [Build and install](docs/build.md) — Linux and Windows, static and shared libraries, release packages.
- [Formula syntax](docs/formula.md) — supported commands, examples, and limits.
- [C++ API](docs/api.md) — CMake integration, rendering options, results, and errors.

## Command-line usage

Run these examples from the installed `bin` directory in Bash:

```sh
./texrender --help
./texrender 'E=mc^2'
./texrender --formula-style block --font-style bold-italic --output result.svg '\sum_{i=1}^{n}\sqrt[i+1]{x_i}\tag{A.1}'
./texrender --format png --size 48 --padding 8 --color '#183153' --background transparent --output formula.png '\sum_{i=1}^{n}a_i'
./texrender --format jpeg --background '#FFFFFF' --output formula.jpg '\int_0^1 x^2 dx'
```

| Option | Accepted values | Default |
|---|---|---|
| `--format` | `svg`, `png`, `jpeg` | `svg`, regardless of file extension |
| `--font-style` | `normal`, `bold`, `italic`, `bold-italic` | `normal` |
| `--formula-style` | `line`, `block` | `line` |
| `--size` | Integer from 8 to 256 px | `32` |
| `--padding` | Integer from 0 to 1024 px per side | `4` |
| `--color` | `#RRGGBB` | `#000000` |
| `--background` | `#RRGGBB` or `transparent` | Transparent for SVG and PNG; white for JPEG |
| `--output` | File path | Standard output |

Run `texrender` with no arguments or with `--help` to print help to stdout.
To render an image, pass exactly one formula. Use `--` before a formula starting with `--`.
Without `--output`, the CLI writes only the encoded image bytes to stdout.
With `--output`, it opens the file only after rendering succeeds and leaves
stdout empty. In PowerShell, use `.\texrender.exe` and prefer `--output` for
files because older shells can re-encode redirected binary data.

Diagnostics go to stderr. Exit codes are `0` for success, `2` for argument
errors, `3` for rendering errors, and `4` for write errors.

## Authors

- Croitor Mihail <mcroitor@gmail.com>
- GPT-6.3 Astra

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
