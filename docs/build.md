# Build and install

Run the commands from the repository root. For prebuilt binaries, download
the [release package](#releases-and-continuous-integration) for your platform,
extract it, and run `texrender --help` from its `bin` directory using
`./texrender` on Linux or `.\texrender.exe` in PowerShell.

The commands below require CMake 3.22 or later, Ninja, and `g++`. Tests also
require Python 3.9 or later. To build without tests, add `-DBUILD_TESTING=OFF`
to the configure command and skip `ctest`. All build resources are included
in the source tree, so the build can run offline.

The default build is static. To build a shared library on Linux or Windows,
use a separate build directory and installation prefix:

```sh
cmake -S . -B build/shared -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DBUILD_SHARED_LIBS=ON
cmake --build build/shared
ctest --test-dir build/shared --output-on-failure --no-tests=error
cmake --install build/shared --prefix "$PWD/install-shared"
```

Both variants export the same `TeXRender::TeXRender` CMake target.
Use a fresh build directory when upgrading to 1.0.7, or pass
`-DTEXRENDER_VERSION=1.0.7` to replace a cached package version.
Rebuild consumers when upgrading from 1.0.4 or earlier because `Options`
changed in 1.0.5. The standalone CLI uses
`find_package(TeXRender 1.0.7 EXACT CONFIG REQUIRED)` by default.

With Pillow installed and `rsvg-convert` on `PATH`, run
`python tests/gallery.py build/Release/cli/texrender build/gallery` after
the static Release build. The comparison sheet `build/gallery/styles.png`
shows both formula modes for each font style.

## Linux x86-64

Tested on Ubuntu 26.04 with GCC 15.2 and CMake 4.2.3. Run in Bash:

```sh
for mode in Debug Release; do
  cmake -S . -B "build/$mode" -G Ninja -DCMAKE_BUILD_TYPE="$mode" -DCMAKE_CXX_COMPILER=g++
  cmake --build "build/$mode"
  ctest --test-dir "build/$mode" --output-on-failure --no-tests=error
done
cmake --install build/Release --prefix "$PWD/install-linux"
```

## Windows x86-64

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

## Runtime dependencies

- **Linux CLI:** the system loader, `libc`, `libm`, `libgcc_s.so.1`, and
  `libstdc++.so.6`.
- **Windows CLI:** system Kernel32 and UCRT, plus `libstdc++-6.dll`,
  `libgcc_s_seh-1.dll`, and `libwinpthread-1.dll` from UCRT64. Place these
  three DLLs next to the executable or on `PATH`.

For shared builds, the installed CLI locates the library relative to itself.
On Windows, put `bin/libTeXRender.dll` next to your application or add the
installation's `bin` directory to `PATH`. On Linux, make `libTeXRender.so`
available through the loader search path or your application's RPATH.
Use a package built for your platform, compiler, and C++ runtime.

## Verify the installation

You can move the entire installation directory. Set `CMAKE_PREFIX_PATH` to
its new location when configuring your application. To verify the installation,
build the CLI as a standalone consumer from the project root:

```sh
cmake -S cli -B demo -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/new/prefix
cmake --build demo
```

See the [C++ API guide](api.md) to integrate TeXRender into your application.

## Releases and continuous integration

Each pull request merged into `main` produces a [GitHub Release](https://github.com/mcroitor/TeXRender/releases)
after the merged commit passes all build jobs. The first tag is `1.0.0`.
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
Each platform tests static and shared builds in Debug and Release and runs the image and layout
checks in `tests/gallery.py`. Linux also runs AddressSanitizer and
UndefinedBehaviorSanitizer and links a loadable module against the extracted package.

Open a run and scroll to **Artifacts**. Downloads are available for 14 days:

| Artifact | Contents |
|---|---|
| `TeXRender-linux-x86_64.tar.gz` | Linux static Release |
| `TeXRender-linux-shared-x86_64.tar.gz` | Linux shared Release |
| `TeXRender-windows-ucrt64-x86_64.zip` | Windows UCRT64 static Release |
| `TeXRender-windows-ucrt64-shared-x86_64.zip` | Windows UCRT64 shared Release with DLL and import library |
| `TeXRender-gallery-Linux`, `TeXRender-gallery-Windows-UCRT64` | Six formulas in SVG, PNG, and JPEG, plus a preview sheet per platform |

Each package contains the selected library, CLI, public header, CMake package
files, and licenses. See [runtime dependencies](#runtime-dependencies) for the
required system libraries. Before upload, CI extracts the archive to a new
location, builds the CLI against the extracted package, and compares its
output with the installed CLI in all three formats.

To repeat the packaging check from the repository root after building Release,
run `python3 .github/package.py build/Release build/dist` (use `python` on
Windows). The verified archive is written to `build/dist`.
