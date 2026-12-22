# Supported formula syntax

Pass **one UTF-8 math body** such as `E=mc^2`, without `$` delimiters.
The API and CLI accept the same subset of TeX:
260 named commands (including aliases) and 12 single-character commands.

## Supported elements

| Element                     | Accepted input                                          | Example                          |
| --------------------------- | ------------------------------------------------------- | -------------------------------- |
| Variables                   | ASCII letters `A`–`Z`, `a`–`z`, rendered in math italic | `mc`                             |
| Numbers and punctuation     | Digits `0`–`9`, period `.`, comma `,`                   | `3.14`, `x_{1,2}`                |
| Operators and relations     | `+`, `-`, `*`, `/`, `!`, `=`, `<`, `>`, `:`             | `a/b`, `n!`, `x<0`, `f:A\to B`   |
| Delimiters and separators  | `(`, `)`, `[`, `]`, `\|` (literal bar), `;`             | `[a,b]`, `(a;b)`                 |
| Primes                      | One or more apostrophes after a base                    | `f'(x)`, `f''(x)`, `f_i'`        |
| Grouping                    | Nonempty `{...}`; braces are not printed                | `{a+b}^2`                        |
| Superscripts and subscripts | `^`, `_`                                                | `x^2`, `a_i`, `a_i^2`, `x^{n+1}` |
| Fractions | `\frac`, `\dfrac`, `\tfrac` | `\frac{1}{1+\frac1x}`, `\dfrac29` |
| Binomial coefficients | `\binom`, `\dbinom`, `\tbinom` | `\binom{n}{k}`, `\tbinom nk` |
| Frames and lines | `\boxed`, `\overline`, `\underline` | `\boxed{x=42}`, `\overline{AB}`, `\underline{x_i}` |
| Accents | `\hat`, `\bar`, `\vec`, `\tilde` | `\hat x`, `\bar{y}`, `\vec v_i`, `\tilde z` |
| Time derivatives | `\dot`, `\ddot` | `m\ddot x+c\dot x+kx=0` |
| Extensible right arrow | `\overrightarrow` | `\overrightarrow{AB}` |
| Roots | `\sqrt` followed by an optional degree and one argument | `\sqrt m`, `\sqrt[n+1]{\frac{a}{b}}` |
| Equation tags | One `\tag{caption}` before or after the body | `E=mc^2\tag{1}` |

## Fractions, binomial coefficients and decorations

`\frac` and `\binom` follow the surrounding style. A binomial stacks
two arguments between automatically sized parentheses without a rule.
`\dfrac` and `\dbinom` use full-size arguments at the current font size;
`\tfrac` and `\tbinom` use reduced arguments. The override applies only
to that fraction or binomial. For example:

```latex
\boxed{\binom{n}{k}=\dfrac{n!}{k!(n-k)!}}
\dbinom{n+1}{k}=\tbinom{n}{k}+\tbinom{n}{k-1}
```

`\boxed` frames the whole argument. `\overline` and `\underline` span
its full width. `\overrightarrow` extends the shaft of a right arrow
to cover a wide argument while keeping its tip at the current font size.
Other accents use fixed-width marks centered over the argument:
compare `\bar{AB}` with `\overline{AB}`. Use `\vec{x_i}` to include
the index under the accent or `\vec{x}_i` to attach it afterward.
The same grouping rules apply to `\dot` and `\ddot`: `\dot x_i` places
one dot over `x`, while `\ddot{x_i}` centers two dots over the whole group.

## Short arguments and probability

Each argument of a fraction, binomial, decoration, `\sqrt` or `\pmod` can be a nonempty
braced expression or one visible symbol, including a command with its
required arguments. Spacing alone and `\tag` cannot serve as arguments.
Each argument counts toward the nesting limit, even without braces.

| Input | Equivalent input |
| --- | --- |
| `\frac 1 2`, `\frac12` | `\frac{1}{2}` |
| `\frac2{19}`, `\frac{12}9` | `\frac{2}{19}`, `\frac{12}{9}` |
| `\frac xy`, `\frac\mu2` | `\frac{x}{y}`, `\frac{\mu}{2}` |
| `\frac123`, `\frac29.` | `\frac{1}{2}3`, `\frac{2}{9}.` |
| `x^\frac29`, `\frac12^2` | `x^{\frac{2}{9}}`, `{\frac{1}{2}}^2` |
| `\sqrt m`, `\sqrt[3]2` | `\sqrt{m}`, `\sqrt[3]{2}` |
| `\sqrt x^2`, `\sqrt\frac12` | `{\sqrt{x}}^2`, `\sqrt{\frac{1}{2}}` |

Use braces for a power inside the denominator: `\frac1{2^2}`.
`\Pr` is equivalent to `\operatorname{Pr}`, including in `\Pr_i` in
either mode. Supply the event parentheses yourself.

```tex
\mathbb E X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad

\Pr(X>0)\ge\frac{\mu^2}{\mathbb E X^2}\ge\frac29.
```

## Modular arithmetic and ceilings

- `17\bmod 5=2` prints upright `mod` with binary operator spacing.
  `\bmod` takes no arguments.
- `a\equiv b\pmod n` prints a parenthesized modulus. Use braces for
  expressions such as `x\equiv y\pmod{2^k+1}`. The gap before the opening
  parenthesis is 8 mu in line mode or 18 mu in block mode, omitted at the
  start of a row. The gap after `mod` is 6 mu. One mu is 1/18 of the
  current em. Explicit spacing adds to these gaps.
- `\lceil` and `\rceil` are independent, fixed-size delimiters:
  `\lceil\frac{n}{k}\rceil`, `\lceil n/k\rceil\bmod m`.

## Automatically sized delimiters

Use `\left` and `\right` to size a pair around a nonempty expression.
The renderer scales the glyphs vertically around the fraction axis.
Plain delimiters keep their usual size. For example, `\lceil\sqrt m\rceil`
uses fixed corners, while `\left\lceil\sqrt m\right\rceil` adjusts them.

Both commands need a delimiter. Use `(`, `)`, `[`, `]`, `\{`, `\}`,
`\langle`, `\rangle`, `\lfloor`, `\rfloor`, `\lceil`, `\rceil`, `|`,
`\vert`, `\|` or `\Vert`. The aliases `\lbrace`, `\rbrace`, `\lbrack`,
`\rbrack`, `\lvert`, `\rvert`, `\lVert` and `\rVert` also work.
The sides may differ, as in `\left[0,1\right)`. A dot hides that side
without adding space. Pairs may nest within the 32-level limit and must
close in the same group. A following script applies to the whole pair.

```tex
\left\{\left[\frac{a}{b}\right]\right\}\quad\left.\frac12\right|_0^1
```

![Nested and one-sided delimiters](examples/delimiters.png)

```tex
O\left(L^2\sum_{r\ge 0}(r+1)(7/9)^r\right)
+O\left(n^2(7/9)^{\lfloor n/(4L)\rfloor}\right)=O(M).
```

![Automatically sized parentheses in block mode](examples/complexity.png)

## Supported symbols

| Symbol group    | Commands                                          | Rendered symbols, in order |
| --------------- | ------------------------------------------------- | -------------------------- |
| Lowercase Greek | `\alpha` `\beta` `\gamma` `\delta` `\epsilon` `\zeta` `\eta` `\theta` | α β γ δ ϵ ζ η θ |
|                 | `\iota` `\kappa` `\lambda` `\mu` `\nu` `\xi` `\pi` `\rho` | ι κ λ μ ν ξ π ρ |
|                 | `\sigma` `\tau` `\upsilon` `\phi` `\chi` `\psi` `\omega` | σ τ υ ϕ χ ψ ω |
| Uppercase Greek | `\Gamma` `\Delta` `\Theta` `\Lambda` `\Xi` `\Pi` `\Sigma` `\Upsilon` `\Phi` `\Psi` `\Omega` | Γ Δ Θ Λ Ξ Π Σ Υ Φ Ψ Ω |
| Variants        | `\varepsilon` `\vartheta` `\varpi` `\varrho` `\varsigma` `\varphi` | ε ϑ ϖ ϱ ς φ |
| Arithmetic      | `\pm` `\mp` `\cdot` `\times` `\div` `\ast` `\star` `\circ` | ± ∓ ⋅ × ÷ ∗ ⋆ ∘ |
|                 | `\oplus` `\ominus` `\otimes` `\odot` | ⊕ ⊖ ⊗ ⊙ |
| Relations       | `\leq` `\geq` `\neq` `\approx` `\le` `\ge` `\ne` | ≤ ≥ ≠ ≈ ≤ ≥ ≠ |
|                 | `\equiv` `\sim` `\simeq` `\cong` `\ll` `\gg` `\propto` | ≡ ∼ ≃ ≅ ≪ ≫ ∝ |
|                 | `\parallel` `\perp` `\mid` | ∥ ⊥ ∣ |
| Calculus and geometry | `\infty` `\partial` `\nabla` `\angle` `\triangle` | ∞ ∂ ∇ ∠ △ |
| Sets            | `\in` `\notin` `\ni` `\subset` `\supset` `\subseteq` `\supseteq` | ∈ ∉ ∋ ⊂ ⊃ ⊆ ⊇ |
|                 | `\cup` `\cap` `\setminus` `\emptyset` `\varnothing` | ∪ ∩ ∖ ∅ ∅ |
| Logic           | `\forall` `\exists` `\nexists` `\neg` `\land` `\lor` | ∀ ∃ ∄ ¬ ∧ ∨ |
|                 | `\top` `\bot` `\vdash` `\models` | ⊤ ⊥ ⊢ ⊨ |
| Arrows          | `\to` `\rightarrow` `\leftarrow` `\leftrightarrow` `\mapsto` `\uparrow` `\downarrow` | → → ← ↔ ↦ ↑ ↓ |
|                 | `\Rightarrow` `\Leftarrow` `\Leftrightarrow` `\implies` `\iff` | ⇒ ⇐ ⇔ ⟹ ⟺ |
| Ellipsis | `\dots` `\ldots` `\cdots` `\vdots` `\ddots` `\iddots` | … … ⋯ ⋮ ⋱ ⋰ |
| Semantic dots | `\dotsc` `\dotso` `\dotsb` `\dotsm` `\dotsi` | … … ⋯ ⋯ ⋯ |
| Delimiters | `\langle` `\rangle` `\lfloor` `\rfloor` `\lceil` `\rceil` | ⟨ ⟩ ⌊ ⌋ ⌈ ⌉ |
| | `\lVert` `\rVert` `\vert` `\Vert` | double, double, single, double bar |
| | `\lbrace` `\rbrace` `\lbrack` `\rbrack` | { } [ ] |
| Relations | `\therefore` `\because` `\nmid` `\nparallel` | ∴ ∵ ∤ ∦ |
| | `\prec` `\succ` `\preceq` `\succeq` | ≺ ≻ ⪯ ⪰ |
| | `\subsetneq` `\supsetneq` `\nsubseteq` `\nsupseteq` | ⊊ ⊋ ⊈ ⊉ |
| | `\coloneqq` `\eqqcolon` | ≔ ≕ |
| Operations | `\bullet` `\diamond` `\wedge` `\vee` `\lnot` `\uplus` `\sqcup` `\sqcap` | ∙ ⋄ ∧ ∨ ¬ ⊎ ⊔ ⊓ |
| Arrows | `\longrightarrow` `\longleftarrow` `\longleftrightarrow` | ⟶ ⟵ ⟷ |
| | `\Longrightarrow` `\Longleftarrow` `\Longleftrightarrow` `\longmapsto` | ⟹ ⟸ ⟺ ⟼ |
| | `\nearrow` `\searrow` `\swarrow` `\nwarrow` `\hookrightarrow` `\hookleftarrow` `\gets` | ↗ ↘ ↙ ↖ ↪ ↩ ← |
| Letters | `\aleph` `\hbar` `\ell` `\imath` `\jmath` `\Re` `\Im` `\wp` | ℵ ℏ ℓ ı ȷ ℜ ℑ ℘ |
| Other | `\complement` `\prime` `\degree` `\square` `\blacksquare` `\checkmark` | ∁ ′ ° □ ■ ✓ |
| Large operators | `\sum` `\int` `\prod` `\bigcap` `\bigcup`         | ∑ ∫ ∏ ⋂ ⋃                  |
| | `\iint` `\iiint` `\oint` `\coprod` | ∬ ∭ ∮ ∐ |
| | `\bigwedge` `\bigvee` `\bigoplus` `\bigotimes` `\bigsqcup` `\biguplus` | ⋀ ⋁ ⨁ ⨂ ⨆ ⨄ |

`\dots` always gives low dots. Literal `...` gives three separate periods.
Use `\int\dotsi\int` for tighter spacing around centered dots.

Use the commands in the middle column, **not the Unicode symbols** shown on
the right. For example, write `\alpha\leq\pi`, not `α≤π`.

Use `\{`, `\}`, `\%`, `\#`, `\&`, `\_` for literal special characters.
Write `|x|` or `\lvert x\rvert` for single bars and `\|x\|` for double bars.

## Functions and alphabets

`sin(x)` renders three italic variables. `\sin(x)` renders an upright
function name. The entire name is one base for scripts, with spacing
before an unparenthesized argument: `\sin^2 x`, `\log_2 n`,
`\lim_{x\to 0}\frac{\sin x}{x}`.

```tex
\sin \cos \tan \cot \sec \csc \tg \ctg
\arcsin \arccos \arctan \sinh \cosh \tanh \coth
\log \ln \lg \exp \Pr
\lim \limsup \liminf \max \min \sup \inf \det \gcd \arg \deg
```

Use `\operatorname{rank}(A)` for a custom upright function.
`\mathrm{kg}`, `\mathbf{v}` and `\mathbb{R}` select upright, bold and
double-struck letters. These four commands take a nonempty braced sequence
of ASCII letters and digits. `\mathcal{O}` accepts only `A`–`Z`.
Only `\mathbb` also accepts a single unbraced ASCII letter or digit:
`\mathbb EX` means `\mathbb{E}X`, and `\mathbb E^2` means `\mathbb{E}^2`.
Separate command names from following letters: `\mathbbE`, `\fracxy`,
`\PrX`, `\bmodn` and `\pmodn` are unknown commands.

Normal uses italic Latin variables and the Greek forms shown above.
Bold uses upright bold variables, Italic uses math italic for both alphabets,
and BoldItalic uses bold italic. Digits remain upright, bold in the two bold
styles. This applies inside scripts, fractions and roots. Explicit alphabets,
function names, tags and non-variable symbols keep their own styles.

## Layout and tags

`line` places scripts to the right. `block` enlarges large operators and
centers limits above and below them, except for integrals, whose limits
stay on the right. `\lim`, `\limsup`, `\liminf`, `\min`, `\max`, `\sup`
and `\inf` also center their limits in block mode. A block fraction uses
full-size inline arguments. Groups and radicands inherit the mode. Scripts
and limits use reduced inline sizes down to 5 px.

The optional root degree is a nonempty math expression, drawn at the second
script size. Nested brackets and roots work: `\sqrt[\sqrt[3]{n}]{x}`.
`\sqrt[2]{x}` prints the 2 explicitly.

Place one `\tag{A.2}` at either end of a nonempty formula, outside groups
and scripts. Use ASCII letters, digits, spaces and `.,:-+/*'`. Spaces are
trimmed and collapsed. Empty captions, control characters, commands and
nested braces are invalid. The upright caption appears in parentheses 1 em
to the right, on the body baseline in line mode or vertically centered
against the body in block mode. The caller supplies the number.

## Explicit spacing

Spacing adds to the automatic gap, in units of the current font size.
`\,`, `\:`, `\;` and `\!` add 3/18, 4/18, 5/18 and −3/18 em respectively.
Backslash followed by an ASCII space adds 1/3 em. `\quad` adds 1 em and
`\qquad` adds 2 em. A group must contain more than spacing alone.

```tex
\int_0^\pi \sin x\,dx=2
\forall x\in\mathbb{R},\quad x^2\geq 0
```

## How expressions are parsed

- **Command names are case-sensitive.** A backslash consumes all consecutive
  ASCII letters or one nonletter. Write `\alpha x` for α followed by x; `\alphax` is an unknown
  command. Spaces, tabs, CR, and LF between tokens produce no visible space
  or line break.
- **Braces group expressions.** Parentheses are printed symbols, not grouping
  instructions. Use `\sqrt{x^2}` to put the exponent inside the root.
  Roots and fractions can be nested.
- **A script applies to the preceding base.** Each base accepts at most one
  subscript and one superscript, in either order. `a_i^2` and `a^2_i` are
  equivalent. `x^2^3` is invalid; use `x^{2^3}` for a nested exponent.
  Consecutive primes occupy the superscript slot: use `{f''}^2` to raise
  the second derivative to a power.
- **An unbraced script consumes one symbol or one command with its arguments.**
  In `x^12`, only `1` is raised. Use `x^{12}` to raise both digits.
  `x^\frac{3}{2}` and `x^{\frac{3}{2}}` are equivalent.

TeXRender does not evaluate expressions or parse Markdown. Full TeX documents,
macros, environments, matrices, multiline layout, automatic numbering,
and unlisted commands such as `\middle` are unsupported.

## Limits

Input is limited to 4,096 bytes and 32 nesting levels. The canvas, including
padding, is limited to 8,192 pixels per side and 16,777,216 pixels in total.
Encoded output is limited to 32 MiB. These limits apply to all three formats.
