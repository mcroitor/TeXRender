#include <texrender/render.h>

#include <barrier>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <thread>

#include "commands.h"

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
  Bad("'x", ErrorCode::kSyntax, 0);
  Bad("x''^2", ErrorCode::kSyntax, 3);
  Bad("\\mathcal{a}", ErrorCode::kSyntax, 9);
  Bad("\\operatorname{}", ErrorCode::kSyntax, 14);
  Bad("\\mathrm{a+b}", ErrorCode::kSyntax, 9);
  Bad("\\quad", ErrorCode::kSyntax, 5);
  Bad("x^\\!", ErrorCode::kSyntax, 4);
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
       {"E=mc^2",
        "a_i^2+b_i^2=c_i^2",
        "(x^2)^\\frac{3}{2}=x^3",
        "x_{1,2}=\\frac{-b\\pm\\sqrt{b^2-4ac}}{2a}",
        "\\frac{1}{1+\\frac{1}{x}}",
        "\\sqrt{\\frac{\\alpha^2+\\beta^2}{\\pi}}",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,+-=()",
        "\\gamma\\theta\\Delta\\cdot\\times\\leq\\geq\\neq\\approx\\dots",
        R"(\sin^2 x+\cos^2 x=1)",
        R"(\lim_{x\to 0}\frac{\sin x}{x}=1)",
        R"(e^{i\pi}+1=0)",
        R"(\sum_{n=1}^{\infty}\frac{1}{n^2}=\frac{\pi^2}{6})",
        R"(\int_0^{\pi}\sin x\,dx=2)",
        R"(\frac{\partial f}{\partial x}=2x)",
        R"(\forall x\in\mathbb{R},\quad x^2\geq 0)",
        R"(A\cap(B\cup C)=(A\cap B)\cup(A\cap C))",
        R"(\neg(A\land B)\equiv\neg A\lor\neg B)",
        R"(f:A\to B,\quad x\mapsto x^2)",
        R"(T(n)=\mathcal{O}(n\log n))",
        R"(P(A\cup B)=P(A)+P(B)-P(A\cap B))",
        R"(\lambda=\frac{c}{\nu})",
        R"(n!=\prod_{i=1}^{n}i)",
        R"(17\bmod 5=2)",
        R"(a_i\bmod n)",
        R"((a+b)\bmod m)",
        R"(\frac12\bmod n)",
        R"(17\equiv 2\pmod{5})",
        R"(a\equiv b\pmod n)",
        R"(a^{p-1}\equiv 1\pmod{p})",
        R"(x\equiv y\pmod{2^k+1})",
        R"(\lceil x\rceil)",
        R"(\lceil n/k\rceil)",
        R"(\lceil\frac{n}{k}\rceil)",
        R"(\lceil\log_2 n\rceil)",
        R"(\lceil n/2\rceil+\lfloor n/2\rfloor=n)",
        R"(\lceil n/k\rceil\bmod m)",
        R"(f''(x):[a;b],|x|<a/b*c>0\{\}\%\#\&\_)",
        R"(\operatorname{rank}(A)+\log_2 n+\mathbf{v}\,\mathrm{kg})"}) {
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
void Vocabulary() {
  std::set<std::string_view> names = {"sqrt",         "frac",   "tag",
                                      "operatorname", "mathbb", "mathcal",
                                      "mathrm",       "mathbf"};
  CHECK(names.insert("bmod").second);
  CHECK(names.insert("pmod").second);
  CHECK(names.insert("left").second);
  CHECK(names.insert("right").second);
  Options block;
  block.formula_style = FormulaStyle::kBlock;
  for (auto name : {"frac", "binom"}) {
    const auto base = std::string(name) + "12";
    const auto line = Good("\\" + base);
    const auto display = Good("\\" + base, Format::kSvg, block);
    CHECK(display.height > line.height);
    CHECK(Good("\\d" + base).bytes == display.bytes);
    CHECK(Good("\\t" + base, Format::kSvg, block).bytes == line.bytes);
  }
  for (auto name : {"binom", "dbinom", "tbinom", "dfrac", "tfrac"}) {
    CHECK(names.insert(name).second);
    const auto cmd = "\\" + std::string(name);
    CHECK(Good(cmd + " nk").bytes == Good(cmd + "{n}{k}").bytes);
    Bad(cmd + "1", ErrorCode::kSyntax, cmd.size() + 1);
  }
  const auto x = Good("x");
  for (auto name : {"boxed", "overline", "underline", "hat", "bar", "vec",
                    "tilde", "dot", "ddot", "overrightarrow"}) {
    CHECK(names.insert(name).second);
    const auto cmd = "\\" + std::string(name);
    const auto marked = Good(cmd + " x");
    CHECK(marked.bytes == Good(cmd + "{x}").bytes);
    CHECK(marked.height > x.height);
    if (cmd == "\\underline") CHECK(marked.baseline == x.baseline);
    else CHECK(marked.baseline > x.baseline);
    Bad(cmd, ErrorCode::kSyntax, cmd.size());
    Bad(cmd + "{}", ErrorCode::kSyntax, cmd.size() + 1);
  }
  Good("a\\bmod b");
  Good("\\pmod{n}");
  for (auto symbol : catalog::symbols) {
    CHECK(names.insert(symbol.name).second);
    Good("\\" + std::string(symbol.name));
  }
  for (auto function : catalog::functions) {
    CHECK(names.insert(function).second);
    Good("\\" + std::string(function) + "_i^2 x");
  }
  for (auto space : catalog::spaces) {
    CHECK(names.insert(space.first).second);
    Good("x\\" + std::string(space.first) + " y");
  }
  int named = 0;
  for (auto name : names) {
    if (name.size() == 1) continue;
    ++named;
    Bad("\\" + std::string(name) + "xyz", ErrorCode::kUnknownCommand, 0);
  }
  CHECK(named == 260 && names.size() == 272);
  for (auto [a, b] : {std::pair{"\\dots", "\\ldots"},
                      {"\\dotsc", "\\dotso"},
                      {"\\dotsm", "\\cdots"},
                      {"\\dotsb", "\\cdots"},
                      {"\\vert", "|"},
                      {"\\Vert", "\\|"},
                      {"\\lnot", "\\neg"},
                      {"\\wedge", "\\land"},
                      {"\\vee", "\\lor"},
                      {"\\gets", "\\leftarrow"}})
    CHECK(Good(std::string("x") + a + " y").bytes ==
          Good(std::string("x") + b + " y").bytes);
  CHECK(Good("...").bytes != Good("\\dots").bytes);
  CHECK(Good("\\int\\dotsi\\int").width < Good("\\int\\cdots\\int").width);
  std::string alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  Good("\\mathcal{" + alphabet + "}");
  alphabet += "abcdefghijklmnopqrstuvwxyz0123456789";
  for (std::string style : {"\\mathbf", "\\mathbb", "\\mathrm"})
    Good(style + "{" + alphabet + "}");
  CHECK(Good("\\sin").bytes == Good("\\mathrm{sin}").bytes);
  CHECK(Good("\\sin").bytes != Good("sin").bytes);
  CHECK(Good("\\sin^2 x").bytes == Good("\\operatorname{sin}^2 x").bytes);
  CHECK(Good("\\le\\ne\\ge\\to").bytes ==
        Good("\\leq\\neq\\geq\\rightarrow").bytes);
  CHECK(Good("f''_i").bytes == Good("f_i''").bytes);
  CHECK(Good("f''").width > Good("f'").width);
  Options o;
  o.font_size = 36;
  o.padding = 0;
  auto width = [&](std::string s) { return Good(s, Format::kSvg, o).width; };
  CHECK(width("x\\,y") == width("xy") + 6);
  CHECK(width("x\\:y") == width("xy") + 8);
  CHECK(width("x\\;y") == width("xy") + 10);
  CHECK(width("x\\!y") == width("xy") - 6);
  CHECK(width("x\\quad y") == width("xy") + 36);
  CHECK(width("x\\qquad y") == width("xy") + 72);
  CHECK(width("\\sin x") > width("\\mathrm{sin}x"));
  Good("i\\!\\!\\!\\!\\!x", Format::kPng, o);
}

void Arguments() {
  CHECK(Good("x^\\sqrt[3]{y}").bytes == Good("x^{\\sqrt[3]{y}}").bytes);
  CHECK(Good("\\sqrt[2]{x}").bytes != Good("\\sqrt{x}").bytes);
  CHECK(Good("\\sqrt[n+123]{x}").width > Good("\\sqrt{x}").width);
  Good(R"(\sqrt [\sqrt[3]{n}+[i+1]]{x}_i)");
  Good(R"(\sqrt[\alpha]{1+\sqrt[3]{x}})");
  CHECK(Good("x\\tag{ Eq.   7 }").bytes == Good("\\tag{Eq. 7}x").bytes);
  Good("x\\tag{A-3,+/:'*}");
  for (auto [text, pos] : {std::pair{"\\sqrt[]{x}", 6},
                           {"\\sqrt[ ]{x}", 7},
                           {"\\sqrt[3{x}", 10},
                           {"\\sqrt[3]", 8},
                           {"\\sqrt[3]{}", 9},
                           {"\\tag{1}", 7},
                           {"x\\tag{}", 6},
                           {"x\\tag{ }", 7},
                           {"x\\tag{1}\\tag{2}", 8},
                           {"\\tag{1}x\\tag{2}", 8},
                           {"x+\\tag{1}y", 9},
                           {"x^{\\tag{1}}", 3},
                           {"\\sqrt{x\\tag{1}}", 7},
                           {"x\\tag{1}^2", 8},
                           {"x\\tag{a\tb}", 7},
                           {"x\\tag{{a}}", 6},
                           {"x\\tag{\\pi}", 6},
                           {"x\\tag{α}", 6},
                           {"x+α", 2}})
    Bad(text, ErrorCode::kSyntax, pos);
  Bad("\\tagx", ErrorCode::kUnknownCommand, 0);
  Bad("x\\tag{" + std::string(1000, 'W') + "}", ErrorCode::kLimit, {});
  Bad("\\sqrt[" + std::string(1000, 'W') + "]{x}", ErrorCode::kLimit, {});
  Bad(std::string(32, '{') + "\\sqrt[n]{x}" + std::string(32, '}'),
      ErrorCode::kLimit, 37);
  Options o{32, 4, {0, 0, 0}, {}};
  o.font_style = static_cast<FontStyle>(-1);
  Bad("x", ErrorCode::kInvalidOption, {}, o);
  o = {};
  o.formula_style = static_cast<FormulaStyle>(2);
  Bad("x", ErrorCode::kInvalidOption, {}, o);
}

void ShortArguments() {
  for (auto [short_form, full] : {
           std::pair{R"(\mathbb EX)", R"(\mathbb{E}X)"},
           {R"(\mathbb E^2)", R"(\mathbb{E}^2)"},
           {R"(\mathbb 2x)", R"(\mathbb{2}x)"},
           {R"(\frac29)", R"(\frac{2}{9})"},
           {R"(\frac2{19})", R"(\frac{2}{19})"},
           {R"(\frac{12}9)", R"(\frac{12}{9})"},
           {R"(\frac 1 2)", R"(\frac{1}{2})"},
           {R"(\frac xy)", R"(\frac{x}{y})"},
           {R"(\frac\mu2)", R"(\frac{\mu}{2})"},
           {R"(\frac123)", R"(\frac{1}{2}3)"},
           {R"(\frac29.)", R"(\frac{2}{9}.)"},
           {R"(x^\frac29)", R"(x^{\frac{2}{9}})"},
           {R"(\frac12^2)", R"({\frac{1}{2}}^2)"},
           {R"(\frac\sqrt[3]{x}\frac12)", R"(\frac{\sqrt[3]{x}}{\frac{1}{2}})"},
           {R"(\pmod\frac12)", R"(\pmod{\frac{1}{2}})"},
           {R"(\pmod n^2)", R"(\pmod{n}^2)"}})
    CHECK(Good(short_form).bytes == Good(full).bytes);
  for (auto [text, pos] : {
           std::pair{"\\pmod", 5}, {"\\pmod{}", 6}, {"\\pmod{ }", 7},
           {"\\pmod{n", 7}, {"\\frac2", 6}, {"\\frac{}2", 6},
           {"\\mathbb", 7}, {"\\mathbb{}", 8}, {"\\mathbb +", 8},
           {"\\frac2\\,", 8}, {"\\pmod\\tag{1}", 5}, {"\\sqrt", 5},
           {"\\mathrm x", 8}, {"\\operatorname x", 14}})
    Bad(text, ErrorCode::kSyntax, pos);
  for (auto name : {"bmodn", "pmodn", "PrX", "pr", "mathbbE", "fracxy"})
    Bad(std::string("x+\\") + name, ErrorCode::kUnknownCommand, 2);
  std::string nested = "1";
  for (int i = 0; i < 32; ++i) nested = "\\frac1" + nested;
  Good(nested);
  Bad("\\frac1" + nested, ErrorCode::kLimit, 32 * 6 + 5);

  Options o;
  o.font_size = 36;
  o.padding = 0;
  auto width = [&](std::string s) { return Good(s, Format::kSvg, o).width; };
  CHECK(width("a\\bmod b") == width("a+b") - width("+") + width("\\mathrm{mod}"));
  for (auto mode : {FormulaStyle::kLine, FormulaStyle::kBlock}) {
    o.formula_style = mode;
    int group = width("\\pmod n");
    CHECK(group == width("(\\mathrm{mod}n)") - 3 + 12);
    CHECK(width("a\\pmod n") == width("a") + group +
          (mode == FormulaStyle::kLine ? 16 : 36));
    CHECK(width("a\\,\\pmod n") == width("a\\pmod n") + 6);
  }
}

void Delimiters() {
  for (auto [a, b] : {
           std::pair{R"(\lceil\sqrt m\rceil)", R"(\lceil\sqrt{m}\rceil)"},
           {R"(\sqrt2^3)", R"(\sqrt{2}^3)"},
           {R"(\sqrt[3]\frac12)", R"(\sqrt[3]{\frac12})"},
           {R"(\sqrt\left(x+y\right))", R"(\sqrt{\left(x+y\right)})"},
           {R"(\left.x\right.)", "x"},
           {R"(\left|x\right|)", R"(\left\vert x\right\vert)"},
           {R"(\left\|x\right\|)", R"(\left\Vert x\right\Vert)"}})
    CHECK(Good(a).bytes == Good(b).bytes);
  Good(R"(\left\{\left[\left(x\rightarrow y\right)\right]\right\}^2)");
  Good(R"(\left.\frac12\right|_0^1)");
  Good(R"(\left\langle x\right.)");
  Good(R"(\sqrt[\left[n+1\right]]m)");
  for (auto [text, pos] : {
           std::pair{"\\left", 5}, {"\\left(x", 7}, {"\\left(x\\right", 13},
           {"x\\right)", 1}, {"\\left(\\right)", 6}, {"\\left+x\\right)", 5},
           {"\\left({x\\right)}", 8}, {"\\sqrt\\quad", 10}})
    Bad(text, ErrorCode::kSyntax, pos);
  std::string nested = "x";
  for (int i = 0; i < 32; ++i) nested = "\\left(" + nested + "\\right)";
  Good(nested);
  Bad("\\left(" + nested + "\\right)", ErrorCode::kLimit, 32 * 6 + 5);
}

void Probability(Options o) {
  const char* compact = R"(\mathbb E X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad

\Pr(X>0)\ge\frac{\mu^2}{\mathbb E X^2}\ge\frac29.)";
  const char* full = R"(\mathbb{E} X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad
\operatorname{Pr}(X>0)\ge\frac{\mu^2}{\mathbb{E} X^2}\ge\frac{2}{9}.)";
  CHECK(Good("\\Pr_i", Format::kSvg, o).bytes ==
        Good("\\operatorname{Pr}_i", Format::kSvg, o).bytes);
  auto reference = Good(full, Format::kSvg, o);
  for (auto fmt : {Format::kSvg, Format::kPng, Format::kJpeg}) {
    auto a = Good(compact, fmt, o), b = Good(full, fmt, o);
    CHECK(a.bytes == b.bytes);
    for (auto* image : {&a, &b})
      CHECK(image->width == reference.width && image->height == reference.height &&
            image->baseline == reference.baseline);
  }
}

void Styles() {
  const char* formulas[] = {
      R"(\lceil\sqrt m\rceil)",
      R"(O\left(L^2\sum_{r\ge 0}(r+1)(7/9)^r\right)
+O\left(n^2(7/9)^{\lfloor n/(4L)\rfloor}\right)=O(M).)",
      R"(a_1,a_2,\ldots,a_n)",
      R"(1+2+\cdots+n=\frac{n(n+1)}{2})",
      R"(\vdots\quad\ddots\quad\iddots)",
      R"(\lfloor n/2\rfloor+\lceil n/2\rceil=n)",
      R"(\lVert x\rVert^2=\langle x,x\rangle)",
      R"(A\coloneqq B\sqcup C)",
      R"(\boxed{\binom nk=\dfrac{n!}{k!(n-k)!}})",
      R"(\dbinom{n+1}k=\tbinom nk+\binom n{k-1})",
      R"(\overline{\hat x+\bar y}=\underline{\tfrac{\vec v_i}{\tilde z^2}})",
      R"(\ddot x+\dot x_i=\overrightarrow{AB}+\overrightarrow{\frac{a}{b}})",
      R"(\bigoplus_{i=1}^{n}V_i)",
      R"(\iint_D f(x,y)\,dx\,dy)",
      R"(\sqrt{\frac{\alpha^2+\beta^2}{\pi}})",
      R"(\sqrt[3]{x^2+1}\tag{1})",
      R"(\sqrt[n+1]{1+\sqrt[3]{x}}\tag{2.1})",
      R"(\sqrt[\frac{n+1}{2}]{a_{i+1}^2+b_i^2})",
      R"(\tag{A.3}\lim_{x\to0}\frac{\sin x}{x}=1)",
      R"(x+\alpha_2+\Delta+\mathrm{kg}+\mathbf{v}+\mathbb{R}+\mathcal{O})",
      R"(\sum_{i=1}^{n}\sqrt[i+1]{x_i}=a_1+\cdots+a_n\tag{A.4})"};
  std::set<std::string> variants;
  std::barrier start(8);
  std::vector<std::jthread> workers;
  for (auto font : {FontStyle::kNormal, FontStyle::kBold, FontStyle::kItalic,
                    FontStyle::kBoldItalic}) {
    Options o;
    o.font_style = font;
    auto sample = Good("x+\\alpha_2+\\Delta", Format::kSvg, o);
    variants.emplace(sample.bytes.begin(), sample.bytes.end());
    Good(R"(h\phi\varphi\epsilon\varepsilon\varsigma\Delta)", Format::kSvg, o);
    for (auto fixed : {R"(\nabla\sin\operatorname{rank}\tag{A.1})",
                       R"(\mathrm{h2}\mathbf{x}\mathbb{R}\mathcal{O})"})
      CHECK(Good(fixed, Format::kSvg, o).bytes == Good(fixed).bytes);
    for (auto mode : {FormulaStyle::kLine, FormulaStyle::kBlock}) {
      o.formula_style = mode;
      Probability(o);
      for (auto text : formulas) {
        auto svg = Good(text, Format::kSvg, o);
        for (auto fmt : {Format::kPng, Format::kJpeg}) {
          auto img = Good(text, fmt, o);
          CHECK(svg.width == img.width && svg.height == img.height &&
                svg.baseline == img.baseline);
        }
      }
      auto text = std::string(formulas[std::size(formulas) - 1]);
      auto ref = Good(text, Format::kPng, o);
      workers.emplace_back([o, text, ref, &start] {
        start.arrive_and_wait();
        for (int i = 0; i < 20; ++i)
          CHECK(Good(text, Format::kPng, o).bytes == ref.bytes);
      });
    }
  }
  CHECK(variants.size() == 4);
}
}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 || argc == 3) {
    Options o;
    if (argc == 3) {
      o.font_style = FontStyle::kBoldItalic;
      o.formula_style = FormulaStyle::kBlock;
    }
    for (auto [format, name] : {std::pair{Format::kSvg, "svg"},
                                {Format::kPng, "png"},
                                {Format::kJpeg, "jpeg"}}) {
      auto image = Good(argv[1], format, o);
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
  ShortArguments();
  Delimiters();
  Vocabulary();
  Arguments();
  Styles();
}
