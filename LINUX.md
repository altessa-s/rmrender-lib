# Linux backend

Linux output is opt-in. `RMRender::linux` renders plans to premultiplied RGBA8
and multipage PDF; `RMRender::linux_text` adds paragraphs, anchors and notebook
pages; `RMRender::linux_document` exports RMDoc documents with text, handwriting,
PNG/JPEG attachments, templates and original PDF pages. `RMRender::linux_marks` adds highlight extraction and
OCR sheet preparation. Windows remains deferred.
The independent Swift package, noise table and texture/template assets are unchanged.

## Build

Use CMake 3.21+, Clang 19+ or GCC 15+, Cairo 1.16+, Pango 1.50+, Fontconfig,
GdkPixbuf, zlib and PDFium. Only PDFium's public C API is used; its implementation
is C++. RMRender sources remain C23. On Debian 13:

```sh
apt-get install clang cmake ninja-build pkg-config python3 ca-certificates libcairo2-dev libpango1.0-dev libgdk-pixbuf-2.0-dev libfontconfig1-dev libharfbuzz-dev zlib1g-dev
python3 scripts/fetch-pdfium.py --platform linux-x64 --output /path/to/pdfium
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang \
    -DRMRENDER_BUILD_LINUX=ON -DRMRENDER_BUILD_RMLINES=ON \
    -DRMRENDER_BUILD_RMDOC=ON -DRMRENDER_WERROR=ON \
    -DPDFium_ROOT=/path/to/pdfium -DCMAKE_PREFIX_PATH=/path/to/installed/siblings
cmake --build build --target all check
cmake --install build --prefix /path/to/sdk
```

Install RMLines and RMDoc first, or add their targets before this project.
The optional downloader supports `linux-x64` and `linux-arm64`, pins PDFium
chromium/8125 and verifies SHA-256. It requires Python 3.12+ and is never run by
CMake. Consumer-provided PDFium SDKs are supported through `PDFium_ROOT`.
Dependencies are not bundled or installed by RMRender; distribute the appropriate
runtime libraries and their license notices, including PDFium's LICENSE/licenses.

```cmake
find_package(RMRender 1 REQUIRED)
target_link_libraries(app PRIVATE RMRender::linux_document)
```

The installed package finds PDFium via `PDFium_ROOT` and graphics dependencies
via pkg-config. pkg-config names are `rmrender-linux`, `rmrender-linux-text` and
`rmrender-linux-document`; static linking also needs PDFium's library directory
on the linker's search path. The core alone acquires no graphics dependencies.

## API and resources

Use `rmrender/linux.h`, `linux_text.h`, `linux_pdf.h`, `linux_document.h` and
`rmr_linux_` entry points, analogous to Apple APIs. For example:

```c
rmr_linux_fonts *fonts = nullptr;
rmr_status status = rmr_linux_fonts_create_directory(font_directory, nullptr,
                                                     &fonts, error);
if (status == RMR_OK)
    status = rmr_linux_document_pdf(document, resources, fonts, RMR_PAPER_A4,
                                     0, nullptr, nullptr, nullptr, out, report, error);
rmr_linux_fonts_free(fonts);
```

The existing open font resources are loaded through a directory or byte callback.
Private Fontconfig/Pango maps use anonymous memfd resources: no temporary font
files or process-wide font registration. `/proc/self/fd` must be available.
Pango still loads Fontconfig's default configuration, which rendering never
uses. Where Fontconfig finds no `fonts.conf` of its own, as in minimal
containers without `/etc/fonts`, the first font map points `FONTCONFIG_FILE`
at an empty configuration in `$XDG_CACHE_HOME/rmrender` (`~/.cache/rmrender`,
created with mode 0700) unless `FONTCONFIG_FILE`, `FONTCONFIG_PATH` or
`FONTCONFIG_SYSROOT` is set, so Fontconfig prints no "Cannot load default
config file" error; child processes inherit the variable. Without a writable
cache directory the environment is left alone.
Layouts retain fonts; their owning PDF plans outlive both. Serialize use of a
shared font provider/layout; independent providers can be used concurrently.
Template labels use system sans-serif fallback with matching Pango metrics.
Template stores and image resolvers remain explicit; archive export resolves
its attachments unless the caller overrides the image resolver.

Pango emits vector PDF with extractable text. PDFium imports original pages as
Form XObjects. Cairo may rasterize some eraser/blend compositions; ordinary text
and source pages are not flattened to images. PDF masks apply constant alpha to
an isolated group, avoiding double alpha in PDFium's image-mask rendering.
Bitmap PDF rendering converts PDFium's straight BGRA to premultiplied RGBA.

## RMMarks and OCR sheets

Install `rmmarks-lib` and enable `RMRENDER_BUILD_RMMARKS=ON` alongside RMLines
and Linux. Link `RMRender::linux_marks` (pkg-config: `rmrender-linux-marks`) and
include `rmrender/linux_marks.h`. This component prepares OCR inputs and maps
results; it does not include an OCR recognition engine.

`rmr_linux_page_marks` extracts highlighter bands and typed highlight text into
an owned `rmr_page_marks`. Pass the visible page frame in document coordinates;
boxes are normalized and clamped to that frame. Anchored strokes use the same
Pango layout/provider as page drawing. Fonts are needed when typed text is present.
The view retains IDs, text, resolved RGB colors and geometry after input disposal.
Cairo measures moving highlighter paths with their widest width and native cap/
join rules. Its path bounds may differ slightly from CoreGraphics; shared
normalization, ownership, limits and highlight handling are identical.

Render handwriting through `rmr_linux_page_ink_plan` and `rmr_linux_bitmap`, then
pass normalized blocks to `rmr_linux_mark_sheet`. It crops/clips blocks, applies
pixel margins, composites premultiplied RGBA onto white, stacks crops and inserts
black separator rules. Empty/tiny crops are skipped. `rmr_mark_sheet.strips` maps
accepted blocks to sheet coordinates for `rmm_text_brought`; when blocks are
skipped, pair the returned strips with the corresponding accepted band numbers.
The leading rule-height area stays white, matching the Apple sheet contract.
Release results with `rmr_page_marks_free` and `rmr_mark_sheet_free`.

The platform entry points share their portable implementation. Errors leave
outputs unchanged. The common Apple/Linux `full_page`/`linux_marks` fixture checks
anchored Arabic text, highlight bounds, owned strings, crop padding, transparent
pixels, separators, strip mapping through RMMarks, empty inputs and limit/error
paths, plus bitmap/PDF page export. These checks do not assert universal native
font or curved-stroke pixel equality.

## Compatibility boundaries

- Text uses the same per-face/per-size width table and per-character spacing
  corrections as Apple, with fractional glyph positioning and contextual script
  fonts. Soft-wrapped lines retain trailing-space geometry for anchors.
  Calibration is applied to shaped glyph clusters, preserving natural kerning
  and optional ligatures within equal-spacing spans. Variable font weights are
  explicit. Synthetic slant also transforms `kern`/`dist` spacing adjustments;
  base-font coverage controls neutral glyphs such as spaces in fallback-script
  runs. Combining marks and format controls remain in their shaping context.
  Wrapping uses calibrated logical advances, and caret offsets include
  CoreText-style tracking corrections. Complex-script, mixed-direction,
  ligature-boundary and synthetic italic positions can still differ from CoreText. This is calibrated Linux layout, not exact
  Apple/Swift parity. See the reproducible comparison below.
- Fresh PDF export supports page reorder, hiding and insertion, quarter-turn
  rotation, shifted MediaBox and intentional CropBox. It copies URI and local
  links (direct destinations and GoTo actions, including named destinations),
  and the outline hierarchy with UTF-16 titles and expanded/collapsed state.
  Local targets become XYZ destinations in output coordinates. Removed/hidden
  targets drop links; outline entries remain as grouping nodes. For duplicated
  source pages, self-links use the current copy and other targets use the first
  visible copy. Outline URI/remote actions, forms, signatures and arbitrary
  annotations are not copied.
- Preserving export delegates to the portable append-only writer. All source pages
  must remain visible and ordered. Original bytes remain an exact prefix, keeping
  original links, outlines, annotations, forms and signature objects reachable.
  No signature validation or re-signing is performed. Original CropBox remains;
  MediaBox grows only for overflowing marks.
- Source inspection uses the bounded portable reader and cross-checks PDFium's
  count/geometry. Both Linux routes inherit its refusals: encryption, catalog
  Perms and non-unit UserUnit. There is no silent fallback to redraw.
- Low-level PDF commands retain vectors with arbitrary nonzero-winding clips:
  lines, cubic curves, multiple subpaths and holes. The portable bounded writer
  adds the clipping operators before PDFium imports the wrapper as a Form;
  no bitmap fallback is used.
- Corrupt present images return `RMR_ERR_BACKEND`; missing attachments follow the
  existing adapter policy.

## Ownership, limits and threading

Outputs commit only on success. Bitmap dimensions, decoded images, PDF bytes,
portable parsing and retained plans use the existing limits. Native library
allocations remain outside portable heap accounting. Cancellation is cooperative
between pages/draw commands, not inside native decoding, shaping or serialization.

PDFium is process-global and not thread safe. RMRender initializes it once and
serializes its own calls using a recursive mutex. It keeps the engine alive for
the process lifetime. Applications must not call `FPDF_DestroyLibrary` while using
RMRender and must coordinate independent PDFium use themselves. No PDFium handles
cross the public API. Fontconfig maintains its normal process-wide system cache;
applications must not finalize it while renderers/layouts remain alive.

## Tests

Linux tests cover masks/alpha in bitmap and PDF, erasers/groups, PNG/JPEG and corrupt
images, limits/cancellation, multilingual layout/carets, extractable text after
font/layout disposal, full RMDoc text/image export, URI/direct/named local links,
reordered/removed targets, nested Unicode outlines, curve/hole vector clipping,
all four rotations with shifted MediaBox/CropBox, and incremental byte preservation. Tests use our own
fixtures. CI includes static/shared Linux jobs with ASan/UBSan. Standalone tests
release Fontconfig's global cache at exit so LeakSanitizer stays enabled.

Local validation: Linux arm64, Clang 19, Cairo 1.18.4, Pango 1.56.3 and PDFium
8125 passed 36 tests in static and shared/ASan/UBSan builds on both arm64 and
x64 with RMMarks and Poppler enabled (one fewer without RMMarks, two fewer
without Poppler). The x64 runs used Docker amd64 emulation on Apple Silicon;
native x64 CI remains configured independently. An independent
CMake consumer linked and ran against the installed shared SDK. The Linux marks
component also passed independent installed CMake and static pkg-config consumers. AppleClang
passed 34 tests with ASan/UBSan. Linux CI also installs the SDK and runs an
independent consumer of the installed document and marks targets.

### Text comparison

Build `text_metrics_probe` on Apple and Linux, then run it with the packaged
`resources/fonts` directory. It emits 432 width measurements (sizes 32/36/46/64,
nine Latin and multilingual strings, three faces, regular/bold/italic combinations), followed
by line ranges, baselines and UTF-16 carets for a wrapped paragraph. Neither
Swift nor device fonts are needed. The Apple C backend is the reference here;
this does not constitute a new comparison against Swift itself.

```sh
cmake --build build --target text_metrics_probe
./build/text_metrics_probe resources/fonts
```

Measured at size 32 with the bundled fonts, AppleClang 21/CoreText and Linux
Pango 1.56.3: `Hello world` in sans/medium differs by less than 0.01 in total
width. The paragraph fixture has identical line ranges and baselines; line ends
are within 0.01 and carets within 0.02 document units. These are regression-tested
against independent Apple measurements, alongside PDF glyph origins and a narrow
column that fits only after calibration. Combining sequences are kept intact at
emergency breaks. The serif `AVATAR office ffi` measurements, including synthetic
bold italic, are within 0.05 at size 32. The maximum error in the original 108-case
size-32 probe dropped from 3.42 to 0.081 units after correcting synthetic kerning
and neutral-glyph font selection. Preserving fractional HVAR advances reduces the maximum across all 432 cases
from 0.192 to 0.0104 document units (size-36 serif `AVATAR office ffi`). Independent CoreText widths are stored in
`tests/text_metrics_reference.h`; Linux checks them in forward and reverse order
with a fixed tolerance of 0.015 document units. A PDF glyph-origin test independently
checks the synthetic bold-italic A/V pair.

The reference header is generated from the Apple `text_metrics_probe`, using the
same sample/size order in `tests/text_metrics_cases.h`. Never regenerate expected
values from Linux output. The Linux backend reads bounded HVAR variation data
and preserves fractional advances until conversion to Pango units; it leaves
font resources unchanged. HVAR truncation and corrupted-field tests run under
ASan/UBSan. Small numeric differences remain.

`text_glyph_probe` independently emits CoreText glyph origins on Apple and checks
1,456 glyph origins in 112 cases on Linux: Arabic with and without vowel marks,
Devanagari including stacked signs, pointed Hebrew and Thai; four sizes and
regular/bold/italic combinations. The reference coordinates include
`CTRunGetTextMatrix`; a CoreText PDF export was also inspected to verify this
coordinate space. The observed maximum origin error is 0.0095 document units.
The original Arabic cases retain a 0.01 tolerance; the expanded cases use 0.015.
This checks visual glyph origins, not equivalence of cluster indices or carets.

Synthetic-italic marks use the attachment vector from their base glyph, including
the advance preceding an LTR mark and the font's horizontal/vertical scale ratio.
Mark features remain enabled during the reference shaping pass: disabling them
can change Hebrew glyph decomposition. Fractional HVAR corrections preserve LTR
mark attachments when the base advance changes. This resolves the previously
observed Devanagari displacement of 11.91 units and pointed-Hebrew displacement
of 10.61 units in the inspected size-64 bold-italic cases.

Each case creates a fresh font map: HVAR base metrics explicitly reset named
instance coordinates, so the first selected weight cannot change later results.
Linux needs HarfBuzz 3.3 or newer to account for its effective synthetic slant.
Generate reference initializer entries on Apple with
`text_glyph_probe resources/fonts`; Linux accepts an optional `--dump` to emit
its checked diagnostic values. Expected values in `tests/text_glyph_reference.h`
must come from Apple. These fixtures cover the listed cases, not every script
or combination of marks.

`text_layout_probe` compares 44 paragraph/column combinations against independent
CoreText output (ligatures, combining text, Arabic, Devanagari, Hebrew, mixed bidi,
explicit newlines, repeated spaces and CJK). It checks exact UTF-16 line ranges,
line geometry and both line-boundary carets with a 0.02-unit tolerance. Wrapped
lines retain compatible paragraph-shaped glyph clusters and the paragraph base
direction. A soft wrap cannot split a shaped ligature. RTL trailing whitespace
uses CoreText's coordinate convention; a PDF glyph-origin regression checks that
the visible Hebrew text remains aligned with the public line geometry.

`text_caret_probe` checks 1,749 caret offsets in 96 text/column/style combinations
against independent CoreText output, with a 0.02-unit tolerance. It covers regular
and bold italic ligatures, combining Latin, Arabic and Hebrew vowel marks,
Devanagari, mixed bidi in both paragraph directions, numeric prefixes and explicit
newlines. Reference indices are composed-character boundaries as reported by
CoreFoundation, plus line endpoints. The probe also compares each line's start
caret. Run `text_caret_probe resources/fonts` on Apple to reproduce the reference;
Linux accepts `--dump` for diagnostic output.

Caret gaps include natural pair positioning and explicit spacing; terminal carets
exclude the pair adjustment retained across a soft wrap. Style overlays preserve
an earlier nonzero kern when the new face has no adjustment, matching the existing
Apple implementation. This is observable for bold digits after regular text
attributes have been applied.

These checks do not establish universal text parity. Cursor offsets *inside*
composed characters (including combining/Indic clusters) are not covered; CoreText
can return zero for those queries. Both C providers reject a UTF-16 index inside
a surrogate pair, an index outside the selected line, and null context/output.
Errors leave a supplied output unchanged. This validation is performed before
calling the native text API.

`unicode_layout` exercises 44 cluster/column combinations on both platforms:
combining Latin, Indic and Hebrew marks, emoji, skin tones, flags, ZWJ families,
variation selectors and keycaps. It verifies intact grapheme boundaries at wraps,
including a one-unit column, finite caret coordinates at every scalar boundary,
and rejection of invalid indices. It does not assert identical emoji widths or
pixels. Linux uses an isolated Fontconfig configuration with 13 required text fonts and
an optional `NotoEmoji-Variable` resource. The repository includes this monochrome
Noto Emoji font and its OFL license. Existing resolvers may return `UNSUPPORTED`
or an empty view for the optional resource; an absent file is also accepted by
the directory loader. Malformed fonts, I/O errors and resource limits still fail
creation. Installing system fonts does not alter this isolated font set.

The `emoji` family is mapped explicitly to Noto Emoji. Keycap sequences select
one font even without VS16 and do not inherit text-digit spacing. Variation
selectors remain in the visible emoji's PDF text cluster, preventing empty
`ActualText` spans from losing the selector during extraction. Emoji use vector
outlines in PDF; this is not Apple Emoji pixel/metric parity or color support.

Emoji clusters with known outlines are emitted as vector Type3 glyphs with explicit
`ToUnicode` mappings. Each cluster gets a distinct alias, preserving different
Unicode sequences that share native outlines. A cluster may combine multiple
positioned outlines, including a ZWJ sequence without a font ligature. Empty ZWJ
and variation-selector glyphs stay attached to the cluster's Unicode text.
Unknown glyphs and clusters without outlines retain Pango's normal renderer.

The first cluster's horizontal advance is normalized to half an em, with a
compensating font matrix and inverse outline transform. This prevents Poppler's
Type3 size heuristic from treating wide emoji as oversized text and splitting
mixed Latin/emoji lines. Native outlines, actual advances and shaped positions
are preserved; Type3 and embedded TrueType fonts can differ in antialiasing.
No hidden text or rasterized emoji are added. Scratch buffers and retained font
aliases are bounded by `maximum_plan_bytes`. On a rendering or output-size error,
finalization discards remaining PDF bytes while letting Cairo release resources;
no partial plan is published.

`linux_emoji` checks 396 sequence/size/style/context combinations (11 emoji
sequences, three sizes, four styles, standalone/LTR/RTL contexts), plus a
multi-outline ZWJ cluster. Eighteen PDF cases check exact PDFium UTF-16 extraction,
rasterization and origins, including repeated variants, mixed Latin/emoji and
multiple lines. Resource limits and optional-resource failures are also checked.
Supplying a second argument writes a PNG contact sheet, per-case PDFs and expected
UTF-8 text files for independent inspection.

When Python 3 and Poppler `pdftotext` are available at CMake configuration time,
`linux_emoji_poppler` checks all 18 PDFs in both default reading-order and `-raw`
modes. CI installs `poppler-utils` to enable this regression. Both modes preserve
the mixed lines and their Unicode exactly in these fixtures. This does not claim
universal reading-order equivalence for arbitrary PDFs or bidirectional text.

The stock upstream PDFium `ActualText` limitation still applies to imported PDFs and
to unsupported clusters handled by the native renderer. Apple continues to use
its existing platform font behavior.

A redundant normal-face overlay no longer splits Arabic shaping: explicit base
weight/style attributes allow Pango to merge equivalent adjacent spans. Medium
paragraphs keep their medium weight when a face overlay requests non-bold text.
RTL leading carets account for retained pair positioning at soft wraps. The
seven-line Arabic numbered-list fixture checks independent CoreText line starts
and ends within 0.02 units, including the previously observed 1.28-unit mismatch.

`linux` now inspects the preserving result through PDFium for retained AcroForm
values, note text, attachment, outline and signature contents, in addition to the
exact original-byte prefix. Its signature fixture is synthetic and checks object
preservation, not cryptographic validation. `linux_pdf_text_poppler` checks a
source non-BMP `ActualText` sequence through both fresh and preserving exports;
the raw marked-content bytes and default/raw Poppler extraction stay intact.
PDFium's extraction limitation is not loss of Unicode from the exported file.

The backend is also available on macOS via `RMRENDER_BUILD_CAIRO`; see
[shared backend setup, fresh PDF rewriting and current parity results](CAIRO.md).
The optional `pdfium_actualtext` capability test makes the upstream extraction
limitation visible as a skip; `RMRENDER_REQUIRE_PDFIUM_ACTUALTEXT=ON` makes it
mandatory. See [the pinned patch](patches/pdfium/README.md) for its validation status.

## Recomposition and pinned builds

`rmr_linux_pdf_recompose` and `rmr_linux_document_pdf_recomposed` now support
fresh reordered, removed and duplicated source pages with annotations and
AcroForm retained. See [the contracts and parity workflow](CAIRO.md) for native
coordinates, shared field values, signature invalidation and explicit refusals.
Use [the patched PDFium recipe](patches/pdfium/README.md) for supplementary
ActualText extraction; stock-SDK compatibility tests remain separate.
