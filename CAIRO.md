# Shared Cairo backend

The Cairo/Pango/FreeType/PDFium backend can now be selected on both macOS and
Linux with `-DRMRENDER_BUILD_CAIRO=ON`. CoreGraphics/CoreText remains available
independently with `RMRENDER_BUILD_APPLE`. The Swift package is unchanged.

CMake targets `RMRender::cairo`, `cairo_text`, `cairo_document` and `cairo_marks`
are aliases of the existing `linux` targets, including in an installed SDK.
Public headers and C symbols retain their `linux` names for source/ABI
compatibility. `RMRENDER_BUILD_LINUX` remains an equivalent legacy option.

On macOS install Cairo, Pango, Fontconfig, HarfBuzz and GdkPixbuf with pkg-config
metadata. Use `scripts/fetch-pdfium.py --platform mac-arm64 --output /path/to/pdfium`
(or `mac-x64`). The fetcher verifies the archive checksum, sets the dylib install
name to `@rpath/libpdfium.dylib`, and signs that local copy ad hoc. CMake does not
download or modify a consumer-supplied SDK. External dylibs must have a usable
install name; package the PDFium dependency with the consuming application.

Configure with `-DPDFium_ROOT=/path/to/pdfium`. To test the Cairo text probes on
macOS, use a separate build with `-DRMRENDER_BUILD_APPLE=OFF`, plus the desired
RMLines/RMDoc/RMMarks adapters. Both backends can also be linked into one build.

Font selection always uses the bundled fonts and the FreeType Pango font map,
even on macOS. Linux keeps fonts in anonymous memfd files. macOS uses private
mode-0600 temporary files, retained until Fontconfig shuts down and then removed.
Font creation failures clean up partially loaded resources as well. Where
Fontconfig finds no default `fonts.conf`, `FONTCONFIG_FILE` is pointed at an
empty configuration (see [LINUX.md](LINUX.md) and the Windows notes in the
README) so that Pango's load of that unused default prints no error.

## Pinned stack and pixel checks

`scripts/build-render-stack.py --work /tmp/render-build --prefix /path/to/render-sdk`
builds checksum-pinned GLib, FreeType, FriBidi, Pixman, Fontconfig, HarfBuzz,
Cairo, libdatrie, libthai, Pango and GdkPixbuf. See `scripts/render-stack.json`.
It requires Meson 1.11+, Ninja, make, gperf and native development headers for
zlib, libpng, Brotli, Expat, libffi, PCRE2 and JPEG. On macOS expose gettext's
include directory in both CFLAGS/CXXFLAGS and its library directory in LDFLAGS.
Use `PKG_CONFIG_PATH=<prefix>/lib/pkgconfig` when configuring RMRender. On Linux
also set `LD_LIBRARY_PATH=<prefix>/lib:<pdfium>/lib` when running it. GdkPixbuf
must use the same GLib; mixing Homebrew and private GLib copies is unsupported.

The software stack disables optional native Cairo backends and Pixman SIMD,
and compiles with `-ffp-contract=off`. PDFium bitmap rendering explicitly uses
`FPDF_NO_NATIVETEXT`: otherwise macOS uses a different text rasterizer even for
identical PDFs with embedded fonts. Removing that native path eliminated the
previous 1708-pixel discrepancy in the 640 × 500 emoji/mixed-text contact sheet.
The pinned ARM64 macOS/Linux comparison is now exactly equal: **0 / 320000**
different RGBA pixels. This is a measured fixture result, not a guarantee for
all PDFs, system font substitutions, image codecs or native CoreGraphics.

Run `test_linux_emoji resources/fonts contact.png` in each build, then
`python3 scripts/compare-raster.py mac.png linux.png --difference diff.png`.
The Pillow comparator checks decoded RGBA values, fails on any difference,
and displays alpha differences too, with a fixed ×4 gain. The `Pinned renderer`
workflow builds the stack and patched PDFium on both platforms, runs strict
sanitizer tests, uploads manifests/images, and applies this exact-pixel gate.
The regular CI additionally retains coverage with distribution/stock SDKs.

## Fresh PDF with interactive objects

`rmr_pdf_rewrite` writes the current object graph as a new single-revision PDF.
For rendered documents, first call the platform `document_pdf_preserving` or
`pdf_incremental`, then pass its result to `rmr_pdf_rewrite`. The result retains
annotations, forms, attachments, metadata, navigation, unknown keys and signature
dictionary bytes. It supports classic, stream and hybrid xrefs and packed objects.

`rmr_pdf_select_pages` additionally accepts a page-index sequence: it can reorder,
omit or repeat pages while retaining native MediaBox/CropBox/Rotate/resources.
Every copy owns its annotations, including popup/reply relationships and ink
appearances. Widget copies share their original field values; removed widgets
are pruned from AcroForm. Direct self-links target the current copy, other destinations
the first selected copy, and removed-page destinations become inactive.

The Apple/Cairo `pdf_recompose` and `document_pdf_recomposed` entry points combine
selection, overlays and fresh rewriting. Notebook-only documents use ordinary
fresh export. When a source PDF exists, all output pages must contain a visible
source page; insertion/hiding and XFA are explicitly refused. The existing
`pdf_overlay` supports insertion/hiding but retains its documented limitations
for arbitrary interactive objects. Recomposition keeps native coordinates and
does not promise arbitrary annotation-coordinate conversion or independent
values for duplicated form widgets.

A rewrite invalidates existing cryptographic signatures. Use append-only output
when retaining the original signed revision is required. Rewriting is not secure
redaction: unused live objects are retained too. Certification/usage-rights PDFs
remain explicitly unsupported.

## PDFium ActualText

See [the pinned PDFium patch and capability test](patches/pdfium/README.md).
The original Unicode bytes survive fresh, incremental and rewritten exports;
Poppler checks all three routes. Stock PDFium's extraction bug is independent
of that preservation guarantee.
