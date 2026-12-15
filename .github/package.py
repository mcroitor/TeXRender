"""Package a Release build and test it as a standalone CMake consumer."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(*args):
    subprocess.run(args, check=True)


def verify(prefix, work):
    # Use only the demo sources and the extracted package for the consumer.
    source = work / "demo"
    source.mkdir()
    for name in ("CMakeLists.txt", "main.cc"):
        shutil.copyfile(Path("cli") / name, source / name)
    if sys.platform == "linux":
        # Link the same API consumer as a plugin to catch non-PIC archives.
        with (source / "CMakeLists.txt").open("a", encoding="utf-8") as cmake:
            cmake.write("\nadd_library(plugin MODULE main.cc)\n"
                        "target_link_libraries(plugin PRIVATE TeXRender::TeXRender)\n")
    build = work / "consumer"
    run("cmake", "-S", source, "-B", build, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_CXX_COMPILER=g++",
        f"-DCMAKE_PREFIX_PATH={prefix}", "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF")
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    if f"TeXRender_DIR:PATH={prefix.as_posix()}/" not in cache:
        raise RuntimeError("CMake did not select the extracted TeXRender package")
    run("cmake", "--build", build)
    exe = "texrender.exe" if os.name == "nt" else "texrender"
    for fmt, signature in (("svg", b"<svg"), ("png", b"\x89PNG"), ("jpeg", b"\xff\xd8")):
        args = ["--format", fmt, r"\sqrt{\alpha}+\sum_i^n a_i"]
        installed = subprocess.check_output([prefix / "bin" / exe, *args], cwd=work)
        consumer = subprocess.check_output([build / exe, *args], cwd=work)
        if not installed.startswith(signature) or consumer != installed:
            raise RuntimeError(f"Unexpected {fmt} output from the relocated package")


def package(build, output):
    platform, kind = ("windows-ucrt64", "zip") if os.name == "nt" else ("linux", "gztar")
    name = f"TeXRender-{platform}-x86_64"
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp).resolve()
        stage = work / "stage"
        run("cmake", "--install", build, "--prefix", stage / name)
        archive = shutil.make_archive(str(work / name), kind, stage, name)
        shutil.rmtree(stage)
        target = work / "relocated"
        shutil.unpack_archive(archive, target)
        verify(target / name, work)
        output.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(archive, output / Path(archive).name)


if __name__ == "__main__":
    package(Path(sys.argv[1]), Path(sys.argv[2]))
