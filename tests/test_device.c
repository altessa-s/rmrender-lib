/* Copyright 2026 ALTESSA SOLUTIONS INC.
 * Use of this source code is governed by an MIT-style license that can be
 * found in the LICENSE file. */

#include <rmlines/parser.h>
#include <rmrender/rmlines.h>

#include "pdf_fixture.h"
#include "test.h"
#ifdef RMR_TEST_LINUX
#include <fpdfview.h>
#include <rmrender/linux_pdf.h>
#define native(name) rmr_linux_##name
#else
#include <CoreGraphics/CoreGraphics.h>
#include <rmrender/apple_pdf.h>
#define native(name) rmr_apple_##name
#endif

/* Reads a whole file into memory. Fails the test when it cannot. */
static rmr_buffer read_file(const char* name) {
  FILE* f = fopen(name, "rb");
  CHECK(f && !fseek(f, 0, SEEK_END));
  long n = ftell(f);
  CHECK(n > 0);
  rewind(f);
  rmr_buffer data = {.size = (size_t)n};
  data.bytes = malloc(data.size);
  CHECK(data.bytes && fread(data.bytes, 1, data.size, f) == data.size);
  CHECK(!fclose(f));
  return data;
}

/* Parses a tablet capture into a page. */
static rm_page* capture(const char* name) {
  rmr_buffer bytes = read_file(name);
  rm_page* p = nullptr;
  CHECK(rm_parse_page(bytes.bytes, bytes.size, &p, nullptr) == RM_OK);
  rmr_buffer_free(&bytes);
  return p;
}

/* Renders page i of pdf into w x h RGBA pixels with the native renderer. */
static void raster(rmr_buffer pdf, int i, int w, int h, uint8_t* pixels) {
#ifdef RMR_TEST_LINUX
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc);
  FPDF_PAGE page = FPDF_LoadPage(doc, i);
  FPDF_BITMAP bitmap =
      FPDFBitmap_CreateEx(w, h, FPDFBitmap_BGRA, pixels, w * 4);
  CHECK(page && bitmap);
  FPDF_RenderPageBitmap(bitmap, page, 0, 0, w, h, 0, 0);
  FPDFBitmap_Destroy(bitmap);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);
#else
  CGDataProviderRef provider =
      CGDataProviderCreateWithData(nullptr, pdf.bytes, pdf.size, nullptr);
  CGPDFDocumentRef doc = CGPDFDocumentCreateWithProvider(provider);
  CHECK(doc);
  CGPDFPageRef page = CGPDFDocumentGetPage(doc, (size_t)i + 1);
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  CGContextRef cg =
      CGBitmapContextCreate(pixels, (size_t)w, (size_t)h, 8, (size_t)w * 4,
                            space, kCGImageAlphaPremultipliedLast);
  CHECK(page && cg);
  CGContextScaleCTM(cg, 2, 2);
  CGContextConcatCTM(
      cg, CGPDFPageGetDrawingTransform(
              page, kCGPDFCropBox, CGRectMake(0, 0, w / 2, h / 2), 0, false));
  CGContextDrawPDFPage(cg, page);
  CGContextRelease(cg);
  CGColorSpaceRelease(space);
  CGPDFDocumentRelease(doc);
  CGDataProviderRelease(provider);
#endif
}

/* Checks that the five crosses on page i of pdf land at their expected
 * positions after rendering, for the given device. */
static bool crosses(rmr_buffer pdf, int i, const char* device) {
  // make_pdf_geometry.py crosses(), relative to the visible lower left.
  int w = i % 2 ? 455 : 595, h = i % 2 ? 760 : 842;
  rmr_point centers[] = {{w * .5, h * .5},
                         {60, h - 120},
                         {w - 60, h - 120},
                         {60, 60},
                         {w - 60, 60}};
  int width = 2 * (i >= 2 ? h : w), height = 2 * (i >= 2 ? w : h);
  uint8_t* pixels = calloc((size_t)width * (size_t)height, 4);
  CHECK(pixels);
  raster(pdf, i, width, height, pixels);
  double mass[5] = {0}, sx[5] = {0}, sy[5] = {0};

  for (int y = 0; y < height; y++)

    for (int x = 0; x < width; x++) {
      const uint8_t* p = pixels + 4 * (y * width + x);
      double weight = p[1] - fmax(p[0], p[2]);

      if (weight <= 0) continue;

      double u = (x + .5) / 2, v = (y + .5) / 2;
      // Undo the display rotation (P3 inherited 270, P4 clockwise 90).
      double a = i == 2   ? w - v
                 : i == 3 ? v
                          : u,
             b = i == 2   ? h - u
                 : i == 3 ? u
                          : h - v;

      for (int k = 0; k < 5; k++) {
        double dx = a - centers[k].x, dy = b - centers[k].y;

        if (fabs(dx) > 40 || fabs(dy) > 40) continue;

        mass[k] += weight;
        sx[k] += weight * dx;
        sy[k] += weight * dy;
      }
    }

  free(pixels);
  bool ok = true;

  for (int k = 0; k < 5; k++) {
    double error = mass[k] > 0 ? hypot(sx[k], sy[k]) / mass[k] : INFINITY;

    if (error > 4) {
      fprintf(stderr, "%s P%d X%d centroid error %.2f pt\n", device, i + 1, k,
              error);
      ok = false;
    }
  }

  return ok;
}

/* Overlays the captured strokes of a device onto the four geometry pages
 * and checks that the ink lands on the source crosses. */
static bool geometry(native(pdf_source) * source, const char* device) {
  rmr_pdf_page pages[4] = {0};
  rmr_plan* plans[4] = {0};

  for (int i = 0; i < 4; i++) {
    char name[32];
    snprintf(name, sizeof name, "%s-%d.rm", device, i + 1);
    rm_page* page = capture(name);
    // Green separates the captured ink from the grayscale source PDF.
    rm_stroke strokes[16];
    CHECK(page->stroke_count <= 16);

    for (size_t j = 0; j < page->stroke_count; j++) {
      strokes[j] = page->strokes[j];
      strokes[j].has_argb = true;
      strokes[j].argb = 0xff00ff00;
    }

    rmr_point size;
    OK(native(pdf_source_size)(source, (size_t)i, &size, nullptr));
    double scale = RMR_POINTS_PER_UNIT;
    rmr_rect r = {-size.x / (2 * scale), 0, size.x / scale, size.y / scale};
    OK(rmr_lines_plan(strokes, page->stroke_count, r, nullptr, &plans[i],
                      nullptr));
    pages[i] = (rmr_pdf_page){
        .marks = plans[i],
        .source_page = (size_t)i,
        .has_source = true,
        .source_visible = true,
        .source_rect = r,
        .sheet = {.width = size.x,
                  .height = size.y,
                  .transform = {scale, 0, 0, -scale, size.x / 2, size.y}}};
    rm_page_free(page);
  }

  rmr_buffer pdf = {0};
  OK(native(pdf_incremental)(source, pages, 4, nullptr, nullptr, nullptr, &pdf,
                             nullptr, nullptr));
  bool ok = true;

  for (int i = 0; i < 4; i++) {
    if (!crosses(pdf, i, device)) ok = false;

    rmr_plan_free(plans[i]);
  }

  rmr_buffer_free(&pdf);
  return ok;
}

/* True when drawing the stroke alone produces any non-transparent pixel. */
static bool leaves_ink(const rm_stroke* s) {
  rmr_rect viewport = {s->points[0].x - 48, s->points[0].y - 48, 96, 96};
  rmr_plan* plan = nullptr;
  OK(rmr_lines_plan(s, 1, viewport, nullptr, &plan, nullptr));
  rmr_bitmap bitmap = {0};
  OK(native(bitmap)(plan, 4, (rmr_color){0}, nullptr, nullptr, nullptr, &bitmap,
                    nullptr));
  bool ink = false;

  for (size_t y = 0; y < bitmap.height; y++)

    for (size_t x = 0; x < bitmap.width; x++)

      if (bitmap.pixels[y * bitmap.stride + x * 4 + 3]) ink = true;

  rmr_bitmap_free(&bitmap);
  rmr_plan_free(plan);
  return ink;
}

/* Pins which Move highlighter taps the tablet keeps, using hh-move-1.rm. */
static bool hh(void) {
  rm_page* page = capture("hh-move-1.rm");
  CHECK(page->stroke_count == 6);
  const bool visible[] = {true, false, false, false, true, true};
  bool ok = true;

  for (size_t i = 0; i < 6; i++) {
    const rm_stroke* s = &page->strokes[i];

    if (leaves_ink(s) != visible[i]) {
      fprintf(stderr, "Hh stroke %zu expected %s\n", i + 1,
              visible[i] ? "ink" : "blank");
      ok = false;
    }
  }

  rm_page_free(page);
  return ok;
}

/* Pins the highlighter visibility threshold: under 2 px draws nothing,
 * 2 px draws ink. */
static bool boundary(void) {
  bool ok = true;
  const rm_pen_tool tools[] = {RM_TOOL_HIGHLIGHTER_1, RM_TOOL_HIGHLIGHTER_2};

  for (int i = 0; i < 2; i++) {
    rm_stroke_point points[] = {{.width = 120}, {.x = 1.9f, .width = 120}};
    rm_stroke stroke = {.tool = tools[i],
                        .points = points,
                        .point_count = 1,
                        .color = RM_COLOR_YELLOW};

    if (leaves_ink(&stroke)) {
      fprintf(stderr, "HIGHLIGHTER_%d single point drew ink\n", i + 1);
      ok = false;
    }

    stroke.point_count = 2;

    if (leaves_ink(&stroke)) {
      fprintf(stderr, "HIGHLIGHTER_%d 1.9 px drew ink\n", i + 1);
      ok = false;
    }

    points[1].x = 2;
    CHECK(leaves_ink(&stroke));
  }

  return ok;
}

/* Pins which single-point pen columns survive in pen-point-move-v2.rm. */
static bool pen_grid(void) {
  rm_page* page = capture("pen-point-move-v2.rm");
  const int w = 820, h = 1458;
  rmr_rect viewport = {-w / 2, 0, w, h};
  rmr_plan* plan = nullptr;
  OK(rmr_lines_plan(page->strokes, page->stroke_count, viewport, nullptr, &plan,
                    nullptr));
  rm_page_free(page);
  rmr_bitmap bitmap = {0};
  OK(native(bitmap)(plan, 1, (rmr_color){0}, nullptr, nullptr, nullptr, &bitmap,
                    nullptr));
  rmr_plan_free(plan);
  CHECK(bitmap.width == w && bitmap.height == h);

  // pen_point_page.c Move frames, inset 10 px to exclude the guides.
  double top = .52 * h, step = (.92 * h - top) / 7;
  double dx = .26 * w / 2 - 10, dy = .9 * step / 2 - 10;
  bool ok = true;

  for (int row = 0; row < 8; row++) {
    for (int col = 0; col < 3; col++) {
      double cx = w / 2 + (col - 1) * .30 * w, cy = top + row * step;
      bool ink = false;

      for (size_t y = (size_t)ceil(cy - dy); y < (size_t)(cy + dy); y++)

        for (size_t x = (size_t)ceil(cx - dx); x < (size_t)(cx + dx); x++)

          if (bitmap.pixels[y * bitmap.stride + x * 4 + 3]) ink = true;

      if (ink != (col == 2)) {
        fprintf(stderr, "pen %c%d expected %s\n", 'A' + col, row + 1,
                col == 2 ? "ink" : "blank");
        ok = false;
      }
    }
  }

  rmr_bitmap_free(&bitmap);
  return ok;
}

/* Pins that a pen stroke of identical points draws nothing and a 0.01 px
 * offset draws ink. */
static bool pen_tap(void) {
  rm_stroke_point points[] = {{.width = 30}, {.width = 30}};
  rm_stroke stroke = {.tool = RM_TOOL_FINELINER_2,
                      .points = points,
                      .point_count = 2,
                      .color = RM_COLOR_BLACK};
  bool blank = !leaves_ink(&stroke);

  if (!blank) fprintf(stderr, "identical pen points drew ink\n");

  points[1].y = .01f;
  CHECK(leaves_ink(&stroke));
  return blank;
}

/* Overlays onto a one-page PDF with the given crop box and checks that the
 * result is not blank. */
static bool crop_test(const char* crop, bool fallback) {
  fixture f = {0};
  add(&f, "%%PDF-1.7\n");
  obj(&f, 1, 0, "<< /Type /Catalog /Pages 2 0 R >>");
  obj(&f, 2, 0,
      "<< /Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 200 300] >>");
  char body[256];
  snprintf(body, sizeof body,
           "<< /Type /Page /Parent 2 0 R /Resources <<>> /CropBox [%s] "
           "/Contents 4 0 R >>",
           crop);
  obj(&f, 3, 0, body);
  stream(&f, 4, "0 1 0 rg 60 130 20 20 re f");
  size_t start = f.n;
  add(&f, "xref\n0 5\n0000000000 65535 f \n");

  for (size_t i = 1; i < 5; i++) add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "trailer\n<< /Size 5 /Root 1 0 R >>\nstartxref\n%zu\n%%%%EOF\n",
      start);

  native(pdf_source)* src = nullptr;
  rmr_point size = {0};
  rmr_status status =
      native(pdf_source_create)((uint8_t*)f.bytes, f.n, nullptr, &src, nullptr);

  if (status == RMR_OK)
    status = native(pdf_source_size)(src, 0, &size, nullptr);

  native(pdf_source_free)(src);

  if (status != RMR_OK || size.x != (fallback ? 200 : 100) ||
      size.y != (fallback ? 300 : 220)) {
    fprintf(stderr, "CropBox [%s] status %d size %g x %g\n", crop, status,
            size.x, size.y);
    return false;
  }

  rmr_element clip[] = {{.kind = RMR_MOVE, .end = {10, 10}},
                        {.kind = RMR_LINE, .end = {110, 10}},
                        {.kind = RMR_LINE, .end = {110, 110}},
                        {.kind = RMR_LINE, .end = {10, 110}},
                        {.kind = RMR_CLOSE}};
  rmr_draw draw = {.mode = RMR_PDF,
                   .path = {clip, 5},
                   .color = {0, 0, 0, 1},
                   .image = {(uint8_t*)f.bytes, f.n, {100, 0, 0, 100, 10, 10}}};
  rmr_plan* plan = nullptr;
  OK(rmr_plan_create(&draw, 1, (rmr_rect){0, 0, 120, 120}, nullptr, &plan,
                     nullptr));
  const rmr_plan* plans[] = {plan};
  rmr_buffer output = {0};
  OK(native(pdf)(plans, 1, 1, nullptr, nullptr, nullptr, &output, nullptr));
  uint8_t pixels[240 * 240 * 4] = {0};
  raster(output, 0, 240, 240, pixels);
  rmr_buffer_free(&output);
  // Green square centred at (70,140) in PDF space.
  int x = fallback ? 90 : 120, y = fallback ? 127 : 120;
  rmr_bitmap bitmap = {0};
  OK(native(bitmap)(plan, 2, (rmr_color){0}, nullptr, nullptr, nullptr, &bitmap,
                    nullptr));
  const uint8_t* pixel = bitmap.pixels + (size_t)y * bitmap.stride + 4 * x;
  bool green = pixel[1] >= 200 && pixel[0] <= 50;

  if (!green)
    fprintf(stderr, "CropBox [%s] bitmap missing green at %d,%d\n", crop, x, y);

  rmr_bitmap_free(&bitmap);
  rmr_plan_free(plan);

  if (pixels[4 * (240 * y + x) + 1] < 200 || pixels[4 * (240 * y + x)] > 50) {
    fprintf(stderr, "CropBox [%s] missing green at %d,%d\n", crop, x, y);
    return false;
  }

  return green;
}

/* Overlays the Paper Pro, Move and Pure captures on the geometry pages and
 * checks the crosses, then runs the highlighter tap, pen tap, pen grid and crop
 * box cases. */
int main(void) {
  rmr_buffer pdf = read_file("pdf-geometry.pdf");
  native(pdf_source)* source = nullptr;
  OK(native(pdf_source_create)(pdf.bytes, pdf.size, nullptr, &source, nullptr));
  bool ok = geometry(source, "pro");

  if (!geometry(source, "move")) ok = false;
  if (!geometry(source, "pure")) ok = false;

  native(pdf_source_free)(source);
  rmr_buffer_free(&pdf);

  if (!hh()) ok = false;
  if (!boundary()) ok = false;
  if (!pen_grid()) ok = false;
  if (!pen_tap()) ok = false;
  if (!crop_test("20 30 120 250", false)) ok = false;
  if (!crop_test("500 500 600 600", true)) ok = false;
  if (!crop_test("20 30 20 30", true)) ok = false;

  rm_stroke_point tap[2] = {0};
  rmr_stroke_style style;
  OK(rmr_lines_style(
      &(rm_stroke){
          .tool = RM_TOOL_HIGHLIGHTER_2, .points = tap, .point_count = 2},
      &style, nullptr));
  CHECK(style.cap == RMR_CAP_BUTT);
  CHECK(ok);
}
