"""External acceptance checks. Run with Python + Pillow and rsvg-convert."""
import io
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageStat

if not __debug__:
    raise SystemExit("Python assertions must be enabled")
exe, directory = sys.argv[1:]
root = Path(directory)
root.mkdir(parents=True, exist_ok=True)
probability = r"""\mathbb E X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad

\Pr(X>0)\ge\frac{\mu^2}{\mathbb E X^2}\ge\frac29."""
complexity = r"""O\left(L^2\sum_{r\ge 0}(r+1)(7/9)^r\right)
+O\left(n^2(7/9)^{\lfloor n/(4L)\rfloor}\right)=O(M)."""
ceilings = [
    r"\lceil x\rceil", r"\lceil n/k\rceil", r"\lceil\frac{n}{k}\rceil",
    r"\lceil\log_2 n\rceil", r"\lceil n/2\rceil+\lfloor n/2\rfloor=n",
    r"\lceil n/k\rceil\bmod m",
]
formulas = [
    "E=mc^2", "a_i^2+b_i^2=c_i^2", r"(x^2)^\frac{3}{2}=x^3",
    r"x_{1,2}=\frac{-b\pm\sqrt{b^2-4ac}}{2a}",
    r"\frac{1}{1+\frac{1}{x}}", r"\sqrt{\frac{\alpha^2+\beta^2}{\pi}}",
    r"\sin^2 x+\cos^2 x=1", r"\lim_{x\to 0}\frac{\sin x}{x}=1",
    r"e^{i\pi}+1=0", r"\sum_{n=1}^{\infty}\frac{1}{n^2}=\frac{\pi^2}{6}",
    r"\int_0^{\pi}\sin x\,dx=2", r"\frac{\partial f}{\partial x}=2x",
    r"\forall x\in\mathbb{R},\quad x^2\geq 0",
    r"A\cap(B\cup C)=(A\cap B)\cup(A\cap C)",
    r"\neg(A\land B)\equiv\neg A\lor\neg B", r"f:A\to B,\quad x\mapsto x^2",
    r"T(n)=\mathcal{O}(n\log n)", r"P(A\cup B)=P(A)+P(B)-P(A\cap B)",
    r"\lambda=\frac{c}{\nu}", r"n!=\prod_{i=1}^{n}i",
    r"f''(x)+\operatorname{rank}(A)+\log_2 n", r"x\!y+\mathbf{v}\,\mathrm{kg}",
    r"17\bmod 5=2", r"a_i\bmod n", r"(a+b)\bmod m",
    r"17\equiv 2\pmod{5}", r"a\equiv b\pmod n",
    r"a^{p-1}\equiv 1\pmod{p}", r"x\equiv y\pmod{2^k+1}",
    *ceilings, probability, complexity, r"\lceil\sqrt m\rceil",
    r"\boxed{\binom nk=\dfrac{n!}{k!(n-k)!}}",
    r"\dbinom{n+1}k=\tbinom nk+\binom n{k-1}",
    r"\overline{\hat x+\bar y}=\underline{\tfrac{\vec v_i}{\tilde z^2}}",
    r"\ddot x+\dot x_i=\overrightarrow{AB}+\overrightarrow{BC}",
    r"\left\{\left[\frac{a}{b}\right]\right\}\quad\left.\frac12\right|_0^1",
]


def render(expr, fmt, *args):
    return subprocess.check_output([exe, "--format", fmt, *args, expr])


def decode(data, fmt):
    if fmt == "svg":
        for el in ET.fromstring(data).iter():
            assert el.tag.split("}")[-1] in ("svg", "g", "path", "rect")
        assert b"href" not in data and b"url(" not in data
        data = subprocess.check_output(["rsvg-convert"], input=data)
    im = Image.open(io.BytesIO(data))
    assert im.format == ("JPEG" if fmt == "jpeg" else "PNG")
    return im.convert("RGBA")


def white(im):
    flattened = Image.new("RGB", im.size, "white")
    flattened.paste(im, mask=im.getchannel("A"))
    return flattened


def bounds(expr, *args):
    # Each group of ink is measured by the independent SVG renderer.
    doc = ET.fromstring(render(expr, "svg", *args))
    result = []
    children = list(doc[0])
    for child in children:
        doc[0][:] = [child]
        result.append(decode(ET.tostring(doc), "svg").getbbox())
    return result


for opening, closing in [("(", ")"), ("[", "]"), (r"\{", r"\}"),
                         (r"\langle", r"\rangle"), (r"\lceil", r"\rceil"),
                         (r"\lfloor", r"\rfloor"), (r"\vert", r"\vert"),
                         (r"\Vert", r"\Vert")]:
    expr = rf"\left{opening}\frac12\right{closing}"
    left, *body, right = bounds(expr, "--formula-style", "block", "--padding", "0")
    assert left[2] < min(p[0] for p in body)
    assert right[0] > max(p[2] for p in body)
    for side in (left, right):
        assert side[1] <= min(p[1] for p in body)
        assert side[3] >= max(p[3] for p in body)
        assert side[3] - side[1] > 32

for delimiter, left in [(r"\lceil", True), (r"\rceil", False)]:
    alpha = decode(render(delimiter, "png", "--size", "64"), "png").getchannel("A")
    ink = alpha.crop(alpha.getbbox())
    w, h = ink.size
    # The horizontal stroke is at the top; the stem is on the outer edge.
    assert ink.crop((0, 0, w, h//2)).getbbox()[2] == w
    stem = ink.crop((0, h//2, w, h)).getbbox()
    assert stem[2] < w//2 if left else stem[0] > w//2

for size in ("8", "64"):
    for mode in ("line", "block"):
        args = ("--size", size, "--formula-style", mode, "--padding")
        for expr in ceilings[:4]:
            opening, *body, closing = bounds(expr, *args, "0")
            assert opening[2] <= min(p[0] for p in body)
            assert closing[0] >= max(p[2] for p in body)
        for expr in (*ceilings, probability, complexity, r"\lceil\sqrt m\rceil"):
            for fmt in ("png", "svg"):
                bare = decode(render(expr, fmt, *args, "0"), fmt)
                padded = decode(render(expr, fmt, *args, "4"), fmt)
                l, t, r, b = padded.getbbox()
                assert min(l, t, padded.width-r, padded.height-b) >= 4
                crop = padded.crop((4, 4, padded.width-4, padded.height-4))
                assert bare.size == crop.size
                assert bare.getchannel("A").tobytes() == crop.getchannel("A").tobytes()

for size in ("32", "64"):
    for expr, stride, direction in (("a_i^2+b_i^2=c_i^2", 4, -1),
                                    ("x_a+x_b+x_c", 3, 1)):
        paths = ET.fromstring(render(expr, "svg", "--size", size))[0]
        ys = [int(re.match(r"translate\(-?\d+ (-?\d+)\)", p.get("transform"))[1])
              for p in paths]
        shifts = [ys[i+1] - ys[i] for i in range(0, len(ys), stride)]
        assert len(shifts) == 3 and all(direction*y > 0 for y in shifts)
        assert max(shifts) - min(shifts) <= 1, (expr, size, shifts)

# At small sizes two nested scripts reach the minimum em.
for size in ("8", "9", "10"):
    for expr in ("x^{x^{x^p_T}}", "x^{x^{x_T^p}}"):
        *_, upper, lower = bounds(expr, "--size", size)
        assert upper[3] < lower[1], (expr, size, upper, lower)

for op in (r"\sum", r"\int", r"\prod", r"\bigcap", r"\bigcup", "x"):
    base, upper, lower = bounds(op + "^n_i")
    assert base[2] <= min(upper[0], lower[0])
    assert upper[3] < lower[1] and upper[1] < base[1] and lower[3] > base[3]
    assert upper[3]-upper[1] < base[3]-base[1]
    for suffix, part in (("^n", upper), ("_i", lower)):
        single, script = bounds(op + suffix)
        assert script[0]-single[2] == part[0]-base[2]
        assert script[1]-single[1] == part[1]-base[1]
for mark, direction in (("^", -1), ("_", 1)):
    expr = "x@{x@{x@x}}".replace("@", mark)
    args = ("--size", "8")
    paths = ET.fromstring(render(expr, "svg", *args))[0]
    scales = [float(re.search(r"scale\((\S+)", p.get("transform"))[1]) for p in paths]
    assert [round(s*1000) for s in scales] == [8, 6, 5, 5]
    ink = bounds(expr, *args)
    for first, second in zip(ink, ink[1:]):
        assert second[0] >= first[2] and direction*(second[1]-first[1]) > 0
for expr in (r"\sin^2_i", r"\log^2_i", r"\lim^2_i", r"\operatorname{rank}^2_i"):
    *letters, upper, lower = bounds(expr)
    assert max(p[2] for p in letters) <= min(upper[0], lower[0])
    assert upper[1] < min(p[1] for p in letters) and upper[3] < lower[1]
    assert lower[3] > max(p[3] for p in letters)
base, first, second = bounds("f''")
assert base[2] <= first[0] and first[2] <= second[0]
assert first[3] == second[3] < base[3]
num, den, line = bounds(r"\frac{a}{b}")
for part in (num, den):
    assert abs(part[0]+part[2]-line[0]-line[2]) <= 2
assert num[3] < line[1] and den[1] > line[3]
for size in ("8", "32", "256"):
    args = ("--size", size, "--padding", "0")
    left, num, den, right = bounds(r"\binom nk", *args)
    assert left[2] < min(num[0], den[0]) and max(num[2], den[2]) < right[0]
    assert num[3] < den[1]
    for cmd in ("hat", "bar", "vec", "tilde", "overline", "dot", "ddot"):
        base, accent = bounds("\\" + cmd + " x", *args)
        assert accent[3] < base[1]
        assert abs(accent[0]+accent[2]-base[0]-base[2]) <= 3
    a, b, c, tip, shaft = bounds(r"\overrightarrow{ABC}", *args)
    assert max(tip[3], shaft[3]) < min(a[1], b[1], c[1])
    assert shaft[0] <= a[0] and tip[2] >= c[2] and shaft[2] >= tip[0]
    assert tip[1] <= shaft[1] < shaft[3] <= tip[3]
    base, line = bounds(r"\underline g", *args)
    assert base[3] < line[1]
    base, top, bottom, left, right = bounds(r"\boxed g", *args)
    assert top[3] < base[1] and base[3] < bottom[1]
    assert left[2] < base[0] and base[2] < right[0]
sign, a, b, bar = bounds(r"\sqrt{ab}")
assert bar[0] <= sign[2] and bar[2] >= b[2] and bar[3] < min(a[1], b[1])
base, num, den, line, neighbor = bounds(r"x^\frac{3}{2}x")
assert den[3] < base[3] and line[0] >= base[2] and line[2] <= neighbor[0]

for fmt in ("png", "jpeg", "svg"):
    colored = decode(render("E", fmt, "--size", "64", "--color", "#183153",
                            "--padding", "12", "--background", "#ccddff"), fmt)
    assert colored.width > 48 and colored.height > 50
    assert all(abs(a-b) < 6 for a, b in zip(colored.getpixel((0, 0)), (204, 221, 255, 255)))
    pixels = colored.get_flattened_data() if hasattr(colored, "get_flattened_data") else colored.getdata()
    assert min(sum(abs(a-b) for a, b in zip(px, (24, 49, 83, 255)))
               for px in pixels) < 10
    default = decode(render("E", fmt), fmt)
    padded = decode(render("E", fmt, "--padding", "12"), fmt)
    assert padded.size == (default.width+16, default.height+16)

stride = max(decode(render(expr, "png"), "png").width for expr in formulas) + 20
sheet = Image.new("RGB", (3*stride, 100*len(formulas)), "white")
for i, expr in enumerate(formulas):
    for j, fmt in enumerate(("svg", "png", "jpeg")):
        data = render(expr, fmt)
        (root / f"{i+1}.{fmt}").write_bytes(data)
        im = decode(data, fmt)
        if fmt != "jpeg":
            l, t, r, b = im.getbbox()
            assert min(l, t, im.width-r, im.height-b) >= 4
        else:
            assert min(im.getpixel((0, 0))) > 245
        flat = white(im)
        if not j:
            reference = flat
        assert flat.size == reference.size
        error = max(ImageStat.Stat(ImageChops.difference(reference, flat)).mean)
        assert error < 6, (expr, fmt, error)
        sheet.paste(flat, (j*stride+10, i*100+(100-flat.height)//2))
    print(i+1, expr, flat.size)
sheet.save(root.parent / "gallery-preview.png")

block = ("--formula-style", "block")
for op in (r"\sum", r"\prod", r"\bigoplus", r"\coprod", r"\lim", r"\max"):
    *base, upper, lower = bounds(op + "^n_i", *block)
    middle = min(p[0] for p in base) + max(p[2] for p in base)
    for part in (upper, lower):
        assert abs(part[0] + part[2] - middle) <= 2, (op, base, part)
    assert upper[3] < min(p[1] for p in base)
    assert lower[1] > max(p[3] for p in base)
for op in (r"\int", r"\iint", r"\iiint", r"\oint", r"\sin", "x"):
    *base, upper, lower = bounds(op + "^n_i", *block)
    assert max(p[2] for p in base) < min(upper[0], lower[0])
left, dots, right = bounds(r"\int\dotsi\int")
assert left[2] < dots[0] and dots[2] < right[0]

for args in ((), block):
    body = r"\frac{1}{1+\frac{1}{x}}"
    plain = ET.fromstring(render(body, "svg", *args))
    tagged = ET.fromstring(render(body + r"\tag{1}", "svg", *args))
    # Child coordinates are relative to the formula baseline.
    assert [p.attrib for p in plain[0]] == [p.attrib for p in tagged[0][:-3]]
    assert len(tagged[0]) == len(plain[0]) + 3
    if not args:
        assert all(" 0) scale" in p.get("transform") for p in tagged[0][-3:])
    parts = bounds(body + r"\tag{1}", *args)
    expression, tag = parts[:-3], parts[-3:]
    assert abs(tag[0][0] - max(p[2] for p in expression) - 32) <= 1
    if args:
        def center(group):
            return (min(p[1] for p in group) + max(p[3] for p in group)) / 2
        assert abs(center(expression) - center(tag)) <= 1
    frac = ET.fromstring(render(r"\frac{x}{\frac{a}{b}}", "svg", *args))
    sizes = [round(float(re.search(r"scale\((\S+)", p.get("transform"))[1])*1000)
             for p in frac[0] if p.get("transform")]
    assert sizes == ([32, 22, 22] if args else [22, 15, 15])

for size in ("8", "16", "64", "256"):
    args = (*block, "--size", size, "--padding", "0")
    *degree, sign, x, bar = bounds(r"\sqrt[n+123]{x}", *args)
    assert max(p[2] for p in degree) <= (sign[0] + sign[2]) / 2
    assert max(p[3] for p in degree) <= (sign[1] + sign[3]) / 2
    assert bar[0] <= sign[2] and bar[2] >= x[2] and bar[3] < x[1]
    for expr in (r"\sqrt[n+123]{x}", r"\sum_{i=1}^{n}",
                 r"\frac{1}{1+\frac{1}{x}}\tag{A.1}"):
        for bg in ((), ("--background", "#ffffff")):
            reference = None
            for fmt in ("svg", "png", "jpeg"):
                im = decode(render(expr, fmt, *args, *bg), fmt)
                flat = white(im)
                if not bg and fmt != "jpeg":
                    padded = decode(render(expr, fmt, *args[:-1], "4"), fmt)
                    l, t, r, b = padded.getbbox()
                    assert min(l, t, padded.width-r, padded.height-b) >= 4
                assert flat.getextrema()[0][0] < 180
                if reference is None:
                    reference = flat
                assert flat.size == reference.size
                error = max(ImageStat.Stat(ImageChops.difference(reference, flat)).mean)
                assert error < 15, (size, expr, fmt, error)

styles = ("normal", "bold", "italic", "bold-italic")
sample = r"\sum_{i=1}^n\sqrt[i+1]{x_i+\alpha_2+\Delta}\tag{A.4}"
preview = Image.new("RGB", (1000, 540), "white")
draw = ImageDraw.Draw(preview)
for row, font in enumerate(styles):
    for col, mode in enumerate(("line", "block")):
        args = ("--font-style", font, "--formula-style", mode)
        png = render(sample, "png", *args)
        (root / f"{mode}-{font}.png").write_bytes(png)
        draw.text((20+500*col, 10+130*row), f"{mode} / {font}", fill="#365573")
        preview.paste(white(decode(png, "png")), (20+500*col, 32+130*row))
preview.save(root / "styles.png")
