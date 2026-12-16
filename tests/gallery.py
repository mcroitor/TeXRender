"""External acceptance checks. Run with Python + Pillow and rsvg-convert."""
import io
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

if not __debug__:
    raise SystemExit("Python assertions must be enabled")
exe, directory = sys.argv[1:]
root = Path(directory)
root.mkdir(parents=True, exist_ok=True)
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
