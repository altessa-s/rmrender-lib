# Windows software backend

The shared Cairo/Pango/FreeType/Fontconfig/PDFium backend supports native
Windows x64 with Clang and the UCRT (MSYS2 CLANG64). It uses the same C23 core,
calibration, textures, PDF composition and SVG export as Linux/macOS.
`RMRender::cairo`, `cairo_text`, `cairo_document` and `cairo_marks` are the
preferred CMake target names. Existing `linux_*.h` headers and `rmr_linux_*`
symbols remain compatible on every supported OS; no native Direct2D backend
or replacement API is introduced.

## Build

Use an MSYS2 CLANG64 shell and the `mingw-w64-clang-x86_64-*` packages for
clang, cmake, ninja, pkgconf, python, cairo, pango, fontconfig, harfbuzz,
gdk-pixbuf2 and zlib. Poppler/libxml2 enable extra export checks. Build and
install rmlines-lib, rmdoc-lib and rmmarks-lib with the same compiler/runtime.
Do not mix MINGW64/MSVCRT, UCRT64/GCC and CLANG64 package prefixes.

Fetch the checksum-verified Windows SDK explicitly:

```sh
python scripts/fetch-pdfium.py --platform win-x64 --output .deps/pdfium
export PATH="$PWD/.deps/pdfium/bin:$PWD/build:$PATH"
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
  -DRMRENDER_BUILD_APPLE=OFF -DRMRENDER_BUILD_CAIRO=ON \
  -DRMRENDER_BUILD_RMLINES=ON -DRMRENDER_BUILD_RMDOC=ON \
  -DRMRENDER_BUILD_RMMARKS=ON -DRMRENDER_WERROR=ON \
  -DRMRENDER_REQUIRE_PDFIUM_ACTUALTEXT=ON \
  -DPDFium_ROOT="$PWD/.deps/pdfium" -DCMAKE_PREFIX_PATH=/path/to/c-deps
cmake --build build --target check -j4
cmake --install build --prefix /path/to/rmrender-sdk
```

`BUILD_SHARED_LIBS=OFF` builds static RMRender libraries; external graphics and
PDFium DLLs are still required. `FindPDFium.cmake` requires both `pdfium.dll`
and its import library (including the upstream `pdfium.dll.lib` layout).
Keep the MSYS2 `clang64/bin`, PDFium `bin`, and installed RMRender `bin` on PATH
while testing. Applications must deploy the transitive runtime DLLs and their
license notices, or supply equivalent search paths. Installing RMRender alone
does not bundle third-party DLLs. The application-facing API contains functions
and opaque handles, with no exported data requiring compiler-specific imports.

## Platform behavior

- Resource paths are UTF-8. The file adapter converts them to UTF-16 and uses
  Windows wide-character I/O; the template-store test includes a Cyrillic folder.
- Bundled fonts use private GLib temporary files. Fontconfig receives normalized
  forward-slash paths; files remain until the final font-map reference is released.
  The process-global system font configuration is not replaced.
- PDFium initialization and recursive serialization use GLib on all platforms.
- Expression/JSON number parsing uses a private C locale, including under a
  comma-decimal Windows locale; it never changes the caller's global locale.
- PDF bitmap rendering uses `FPDF_NO_NATIVETEXT`, as on Linux/macOS.
- Windows PDFium's `CharInfo` stores 16-bit `wchar_t` units. The ActualText
  capability test combines valid UTF-16 surrogate pairs and rejects malformed
  pairs or missing scalars. The 32-bit-wchar_t patch for Linux/macOS is not blindly
  applied to the stock Windows SDK.

## Validation and scope

`.github/workflows/windows.yml` builds static and shared variants on Windows,
runs the C tests with strict ActualText checking, and compiles/runs an installed
SDK consumer. It records compiler/package versions and a raster contact sheet.
MSYS2 dependency versions are recorded, not locked to the Linux/macOS source
manifest; exact Windows pixel parity is not promised by this initial port.
External SVG visual checks skip when neither rsvg-convert nor resvg is installed.

The initial supported configuration is Windows x64/Clang/UCRT. ARM64, MSVC and
clang-cl, a Windows source-build recipe for patched PDFium, and Direct2D/GPU
rendering are outside this configuration. The Linux/macOS `build-render-stack.py`
recipe is not a Windows dependency installer. Existing PDF recomposition limits
and signature semantics remain unchanged; see the
[Cairo backend documentation](README.md#cairo-backend).

Local port validation (2026-11-04) uses LLVM-MinGW Clang 23.1.4/UCRT,
PDFium 8125 and MSYS2 Cairo 1.18.6, Pango 1.58.2, Fontconfig 2.18.3,
HarfBuzz 15.0.0. Windows executables run under Wine 10 on Linux x64;
this is not a native Windows CI result. Static and DLL installed-SDK consumers
both build and run. All 39 runnable suites pass in static and DLL configurations
(including strict ActualText and independent Poppler extraction). The Windows
SVG raster comparison is skipped without an
external SVG rasterizer; XML/export tests still run.

The macOS Cairo ASan/UBSan regression run passes 39 of 40 suites. The remaining
`linux_svg_visual` comparison also fails on unmodified `develop` with the same
pinned dependencies (mean channel difference 2.583, strong pixels 1.1431%);
this port does not loosen its thresholds.
