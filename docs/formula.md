# Supported formula syntax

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

## How expressions are parsed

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

## Limits

Input is limited to 4,096 bytes and 32 nesting levels. The canvas, including
padding, is limited to 8,192 pixels per side and 16,777,216 pixels in total.
Encoded output is limited to 32 MiB. These limits apply to all three formats.
