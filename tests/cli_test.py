import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

cli, api = sys.argv[1:]


class Cli(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.file = self.root / "формула.other"

    def invoke(self, *args, stdout=subprocess.PIPE):
        return subprocess.run([cli, *args], cwd=self.root, stdout=stdout,
                              stderr=subprocess.PIPE, timeout=15)

    def test_bytes(self):
        formula = "E=mc^2"
        subprocess.run([api, formula], cwd=self.root, check=True)
        for fmt in ("png", "jpeg", "svg"):
            expected = (self.root / fmt).read_bytes()
            args = ("--format", fmt, formula)
            pipe = self.invoke(*args)
            self.assertEqual((pipe.returncode, pipe.stderr, pipe.stdout), (0, b"", expected))
            with self.file.open("wb") as stream:
                self.assertEqual(self.invoke(*args, stdout=stream).returncode, 0)
            self.assertEqual(self.file.read_bytes(), expected)
            self.file.unlink()
            output = self.invoke(*args, "--output", self.file)
            self.assertEqual((output.returncode, output.stdout), (0, b""))
            self.assertEqual(self.file.read_bytes(), expected)

    def test_styles(self):
        expr = r"\sum_i^n\sqrt[i+1]{x_i}\tag{A.1}"
        subprocess.run([api, expr, "styled"], cwd=self.root, check=True)
        font = ("--font-style", "bold-italic")
        mode = ("--formula-style", "block")
        for fmt in ("png", "jpeg", "svg"):
            expected = (self.root / fmt).read_bytes()
            args = ("--format", fmt, expr)
            self.assertEqual(self.invoke(*font, *mode, *args).stdout, expected)
            p = self.invoke(*mode, *font, *args, "--output", self.file)
            self.assertEqual((p.returncode, p.stdout, p.stderr), (0, b"", b""))
            self.assertEqual(self.file.read_bytes(), expected)
        for key, value in (font, mode):
            for args in ([expr, key], [expr, key, "unknown"],
                         [key, value, key, value, expr]):
                self.check_error(args, 2)
        for bad in (r"x\tag{1}\tag{2}", r"\sqrt[]{x}", r"\tagx"):
            self.check_error([bad], 3)
        self.assertIn(b"byte 8", self.invoke(r"x\tag{1}\tag{2}").stderr)

    def test_delimiters(self):
        complexity = r"""O\left(L^2\sum_{r\ge 0}(r+1)(7/9)^r\right)
+O\left(n^2(7/9)^{\lfloor n/(4L)\rfloor}\right)=O(M)."""
        for expr in (r"\lceil\sqrt m\rceil", complexity):
            subprocess.run([api, expr], cwd=self.root, check=True)
            for fmt in ("svg", "png", "jpeg"):
                p = self.invoke("--format", fmt, expr)
                self.assertEqual((p.returncode, p.stderr), (0, b""))
                self.assertEqual(p.stdout, (self.root / fmt).read_bytes())
        for expr in (r"\left(x", r"\right)", r"\left(x\right", r"\sqrt"):
            self.check_error([expr], 3)

    def test_probability(self):
        compact = r"""\mathbb E X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad

\Pr(X>0)\ge\frac{\mu^2}{\mathbb E X^2}\ge\frac29."""
        full = r"""\mathbb{E} X^2\le \mu+N^2/M^2\le\mu+4\mu^2,\qquad
\operatorname{Pr}(X>0)\ge\frac{\mu^2}{\mathbb{E} X^2}\ge\frac{2}{9}."""
        for expr in (r"\Pr", r"\mathbb E", r"\frac29"):
            with self.subTest(expr=expr):
                self.assertEqual(self.invoke(expr).returncode, 0)
        for font in ("normal", "bold", "italic", "bold-italic"):
            for mode in ("line", "block"):
                for fmt in ("svg", "png", "jpeg"):
                    args = ("--size", "32", "--font-style", font,
                            "--formula-style", mode, "--format", fmt)
                    with self.subTest(args=args):
                        a, b = self.invoke(*args, compact), self.invoke(*args, full)
                        for p in (a, b):
                            self.assertEqual((p.returncode, p.stderr), (0, b""))
                            self.assertTrue(p.stdout)
                        self.assertEqual(a.stdout, b.stdout)

    def test_short_errors(self):
        for expr, pos in [(r"\frac2", 6), (r"\pmod", 5), (r"x+\PrX", 2)]:
            p = self.invoke(expr)
            self.assertEqual((p.returncode, p.stdout), (3, b""))
            self.assertIn(f"byte {pos}".encode(), p.stderr)

    def test_examples(self):
        for args, magic in [
            (["png", "--size", "48", "--padding", "8", "--color", "#183153",
              "--background", "transparent", r"\sum_{i=1}^{n}a_i"], b"\x89PNG"),
            (["jpeg", "--background", "#FFFFFF", r"\int_0^1 x^2 dx"], b"\xff\xd8")
        ]:
            p = self.invoke("--output", self.file, "--format", *args)
            self.assertEqual((p.returncode, p.stdout), (0, b""))
            self.assertTrue(self.file.read_bytes().startswith(magic))
        self.assertEqual(self.invoke("--format", "png", "--", "-1").returncode, 0)

    def test_default_svg(self):
        p = self.invoke("x")
        self.assertEqual((p.returncode, p.stderr), (0, b""))
        self.assertTrue(p.stdout.startswith(b"<svg"))
        self.assertEqual(p.stdout, self.invoke("--format", "svg", "x").stdout)
        self.assertTrue(self.invoke("--", "--help").stdout.startswith(b"<svg"))

    def test_help(self):
        help_text = self.invoke("--help").stdout
        for key in (b"Usage:", b"--format", b"--size", b"--padding", b"--color",
                    b"--background", b"--output", b"--help", b"--font-style",
                    b"--formula-style"):
            self.assertIn(key, help_text)
        for args in ([], ["--help"], ["--output", self.file, "--help"]):
            p = self.invoke(*args)
            self.assertEqual((p.returncode, p.stderr, p.stdout), (0, b"", help_text))
            self.assertFalse(self.file.exists())

    def test_errors(self):
        for args in [[], ["--format", "jpg", "x"], ["--format", "svg", "x", "y"],
                     ["--format", "svg", "--size", "9x", "x"],
                     ["--format", "svg", "--size", "7", "x"],
                     ["--format", "svg", "--padding", "-1", "x"],
                     ["--format", "svg", "--padding", "1025", "x"],
                     ["--format", "svg", "--format", "svg", "x"],
                     ["--format", "jpeg", "--color", "white", "x"],
                     ["--format", "svg", "--unknown", "1", "x"]]:
            self.check_error(args, 2)
        self.check_error(["--format", "png", "x^"], 3)
        p = self.invoke("--output", self.root, "--format", "svg", "x")
        self.assertEqual(p.returncode, 4)
        self.assertTrue(p.stderr and not p.stdout)

    def check_error(self, args, code):
        self.file.unlink(missing_ok=True)
        for exists in (False, True):
            with self.subTest(args=args, exists=exists):
                if exists:
                    self.file.write_bytes(b"keep")
                p = self.invoke("--output", self.file, *args)
                self.assertEqual(p.returncode, code)
                self.assertTrue(p.stderr and not p.stdout)
                self.assertEqual(self.file.exists(), exists)
                if exists:
                    self.assertEqual(self.file.read_bytes(), b"keep")


unittest.main(argv=sys.argv[:1])
