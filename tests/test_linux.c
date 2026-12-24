/* Copyright 2026 ALTESSA SOLUTIONS INC.
 * Use of this source code is governed by an MIT-style license that can be
 * found in the LICENSE file. */

#include <fpdf_annot.h>
#include <fpdf_attachment.h>
#include <fpdf_doc.h>
#include <fpdf_edit.h>
#include <fpdf_formfill.h>
#include <fpdf_signature.h>
#include <fpdf_text.h>
#include <fpdfview.h>
#include <rmrender/linux_pdf.h>

#include "image_fixture.h"
#include "image_jpeg_fixture.h"
#include "pdf_fixture.h"
#include "test.h"
#include "test_paths.h"

/* Cancel callback that reports cancellation on its first poll. */
static bool cancelled(void* ctx) {
  (void)ctx;
  return true;
}

/* Renders a masked red fill and the other basic draws with the Cairo backend
 * and checks the bitmap and PDF output. */
static void graphics(void) {
  rmr_element shape[] = {{.kind = RMR_MOVE, .end = {0, 0}},
                         {.kind = RMR_LINE, .end = {3, 0}},
                         {.kind = RMR_LINE, .end = {3, 8}},
                         {.kind = RMR_LINE, .end = {0, 8}},
                         {.kind = RMR_CLOSE}};
  uint8_t bits[] = {0x0f, 0x0f, 255, 255, 255, 255, 255, 255};
  rmr_draw d = {.path = {shape, 5},
                .color = {1, 0, 0, .5},
                .mask = {bits, 8, 8, 1, {0, 0, 8, 8}}};
  rmr_plan* plan = nullptr;
  OK(rmr_plan_create(&d, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &plan, nullptr));

  rmr_bitmap bitmap = {0};
  OK(rmr_linux_bitmap(plan, 4, (rmr_color){0}, nullptr, nullptr, nullptr,
                      &bitmap, nullptr));
  CHECK(bitmap.pixels[4 * bitmap.stride + 4 * 4 + 3] >= 127 &&
        bitmap.pixels[4 * bitmap.stride + 4 * 4 + 3] <= 128);
  CHECK(bitmap.pixels[4 * bitmap.stride + 14 * 4 + 3] == 0);
  CHECK(bitmap.pixels[24 * bitmap.stride + 4 * 4 + 3] == 0);

  rmr_bitmap_free(&bitmap);
  const rmr_plan* plans[] = {plan};
  rmr_buffer pdf = {0};
  OK(rmr_linux_pdf(plans, 1, 1, nullptr, nullptr, nullptr, &pdf, nullptr));
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc);
  CHECK(FPDF_GetPageCount(doc) == 1);
  FPDF_PAGE page = FPDF_LoadPage(doc, 0);
  FPDF_BITMAP bm = FPDFBitmap_Create(32, 32, 1);
  CHECK(bm);
  FPDFBitmap_FillRect(bm, 0, 0, 32, 32, 0);
  FPDF_RenderPageBitmap(bm, page, 0, 0, 32, 32, 0, 0);
  uint8_t* px = FPDFBitmap_GetBuffer(bm);
  CHECK(px[4 * 128 + 4 * 4 + 3] >= 126 && px[4 * 128 + 4 * 4 + 3] <= 129);
  CHECK(px[4 * 128 + 14 * 4 + 3] == 0);
  FPDFBitmap_Destroy(bm);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);

  rmr_element narrow[] = {{.kind = RMR_MOVE, .end = {0, 0}},
                          {.kind = RMR_LINE, .end = {1, 0}},
                          {.kind = RMR_LINE, .end = {1, 8}},
                          {.kind = RMR_LINE, .end = {0, 8}},
                          {.kind = RMR_CLOSE}};
  rmr_draw imported = {.mode = RMR_PDF,
                       .path = {narrow, 5},
                       .color = {0, 0, 0, 1},
                       .image = {pdf.bytes, pdf.size, {8, 0, 0, 8, 0, 0}}};
  rmr_plan* nested = nullptr;
  OK(rmr_plan_create(&imported, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &nested,
                     nullptr));

  OK(rmr_linux_bitmap(nested, 4, (rmr_color){0}, nullptr, nullptr, nullptr,
                      &bitmap, nullptr));
  CHECK(bitmap.pixels[4 * bitmap.stride + 2 * 4] >= 126 &&
        bitmap.pixels[4 * bitmap.stride + 2 * 4] <= 129);
  CHECK(bitmap.pixels[4 * bitmap.stride + 2 * 4 + 3] >= 126 &&
        bitmap.pixels[4 * bitmap.stride + 2 * 4 + 3] <= 129);
  CHECK(bitmap.pixels[4 * bitmap.stride + 8 * 4 + 3] == 0);
  rmr_bitmap_free(&bitmap);

  const rmr_plan* nested_pages[] = {nested};
  rmr_buffer nested_pdf = {0};
  OK(rmr_linux_pdf(nested_pages, 1, 1, nullptr, nullptr, nullptr, &nested_pdf,
                   nullptr));
  doc = FPDF_LoadMemDocument64(nested_pdf.bytes, nested_pdf.size, nullptr);
  CHECK(doc);
  page = FPDF_LoadPage(doc, 0);
  CHECK(page);
  bm = FPDFBitmap_Create(32, 32, 1);
  CHECK(bm);
  FPDFBitmap_FillRect(bm, 0, 0, 32, 32, 0);
  FPDF_RenderPageBitmap(bm, page, 0, 0, 32, 32, 0, 0);
  px = FPDFBitmap_GetBuffer(bm);
  CHECK(px[4 * 128 + 2 * 4 + 3] >= 126 && px[4 * 128 + 2 * 4 + 3] <= 129);
  CHECK(px[4 * 128 + 8 * 4 + 3] == 0);
  FPDFBitmap_Destroy(bm);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);

  rmr_buffer_free(&nested_pdf);
  rmr_plan_free(nested);
  rmr_buffer_free(&pdf);

  rmr_limits limits = rmr_limits_default();
  limits.maximum_bitmap_side = 2;
  CHECK(rmr_linux_bitmap(plan, 1, (rmr_color){0}, &limits, nullptr, nullptr,
                         &bitmap, nullptr) == RMR_ERR_LIMIT);

  CHECK(rmr_linux_pdf(plans, 1, 1, nullptr, cancelled, nullptr, &pdf,
                      nullptr) == RMR_ERR_CANCELLED);
  CHECK(!pdf.bytes);

  limits = rmr_limits_default();
  limits.maximum_pdf_bytes = 20;
  CHECK(rmr_linux_pdf(plans, 1, 1, &limits, nullptr, nullptr, &pdf, nullptr) ==
        RMR_ERR_LIMIT);
  CHECK(!pdf.bytes);
  rmr_plan_free(plan);

  rmr_plan* base = rectangle((rmr_color){0, 0, 0, 1}, RMR_BLEND_NORMAL);
  rmr_element hole[] = {{.kind = RMR_MOVE, .end = {-12, 0}},
                        {.kind = RMR_LINE, .end = {-8, 0}},
                        {.kind = RMR_LINE, .end = {-8, 64}},
                        {.kind = RMR_LINE, .end = {-12, 64}},
                        {.kind = RMR_CLOSE}};
  rmr_path_view eraser = {hole, 5};
  rmr_draw draws[] = {*rmr_plan_draw(base, 0), *rmr_plan_draw(base, 0)};

  for (size_t i = 0; i < 2; i++) {
    draws[i].erasers = &eraser;
    draws[i].eraser_count = 1;
    draws[i].group = 1;
    draws[i].group_alpha = .5;
  }

  OK(rmr_plan_create(draws, 2, rmr_plan_viewport(base), nullptr, &plan,
                     nullptr));
  rmr_plan_free(base);

  OK(rmr_linux_bitmap(plan, 1, (rmr_color){0}, nullptr, nullptr, nullptr,
                      &bitmap, nullptr));
  CHECK(bitmap.pixels[10 * bitmap.stride + 22 * 4 + 3] == 0);
  CHECK(bitmap.pixels[10 * bitmap.stride + 15 * 4 + 3] >= 127 &&
        bitmap.pixels[10 * bitmap.stride + 15 * 4 + 3] <= 128);
  rmr_bitmap_free(&bitmap);
  rmr_plan_free(plan);
}

/* Counts the forms nested in object and the images anywhere within it. */
static void count_objects(FPDF_PAGEOBJECT object, int* forms, int* images) {
  for (int i = 0; i < FPDFFormObj_CountObjects(object); i++) {
    FPDF_PAGEOBJECT inner = FPDFFormObj_GetObject(object, (unsigned)i);
    int type = FPDFPageObj_GetType(inner);

    *images += type == FPDF_PAGEOBJ_IMAGE;
    if (type == FPDF_PAGEOBJ_FORM) {
      ++*forms;
      count_objects(inner, forms, images);
    }
  }
}

/* The forms nested in the marks form of pdf's only page and the images in
 * them, and the alpha its pixel (4, 4) renders with at 4 pixels per unit. */
static void grain_shape(rmr_buffer pdf, int* forms, int* images,
                        uint8_t* alpha) {
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc);
  FPDF_PAGE page = FPDF_LoadPage(doc, 0);
  CHECK(page && FPDFPage_CountObjects(page) == 1);
  FPDF_PAGEOBJECT marks = FPDFPage_GetObject(page, 0);
  CHECK(FPDFPageObj_GetType(marks) == FPDF_PAGEOBJ_FORM);
  *forms = *images = 0;
  count_objects(marks, forms, images);
  FPDF_BITMAP bm = FPDFBitmap_Create(32, 32, 1);
  CHECK(bm);
  FPDFBitmap_FillRect(bm, 0, 0, 32, 32, 0);
  FPDF_RenderPageBitmap(bm, page, 0, 0, 32, 32, 0, 0);
  const uint8_t* px = FPDFBitmap_GetBuffer(bm);
  *alpha = px[4 * 128 + 4 * 4 + 3];
  CHECK(px[4 * 128 + 4 * 4 + 2] == 255 && px[4 * 128 + 14 * 4 + 3] == 0);
  FPDFBitmap_Destroy(bm);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);
}

/* Whether a and b hold the same PDF once their dates and document IDs are
 * blanked; they are blanked in place, at their width, so both stay readable. */
static bool same_pdf(rmr_buffer a, rmr_buffer b) {
  rmr_buffer both[] = {a, b};

  for (size_t k = 0; k < 2; k++)

    for (size_t i = 0; i + 3 < both[k].size; i++)

      if (!memcmp(both[k].bytes + i, "(D:", 3) ||
          !memcmp(both[k].bytes + i, "/ID", 3))

        for (i += 3; i < both[k].size && both[k].bytes[i] != ')' &&
                     both[k].bytes[i] != ']';

             i++)
          both[k].bytes[i] = '0';

  return a.size == b.size && !memcmp(a.bytes, b.bytes, a.size);
}

/* Grained ink by rmr_pdf_options: MASK, the default, draws opaque ink's
 * stencil straight among the page's marks under one clip, as the Apple
 * backend does; GROUP wraps each stroke in a transparency group of its own,
 * as 1.4 did. Translucent ink is grouped either way. The entry points without
 * options draw the defaults, and invalid options are refused before output. */
static void grain_options(void) {
  rmr_element shape[] = {{.kind = RMR_MOVE, .end = {0, 0}},
                         {.kind = RMR_LINE, .end = {3, 0}},
                         {.kind = RMR_LINE, .end = {3, 8}},
                         {.kind = RMR_LINE, .end = {0, 8}},
                         {.kind = RMR_CLOSE}};
  uint8_t bits[] = {0x0f, 0x0f, 255, 255, 255, 255, 255, 255};
  rmr_draw d = {.path = {shape, 5},
                .color = {1, 0, 0, 1},
                .mask = {bits, 8, 8, 1, {0, 0, 8, 8}}};
  rmr_plan *plan = nullptr, *faint = nullptr;
  OK(rmr_plan_create(&d, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &plan, nullptr));
  d.color.alpha = .5;
  OK(rmr_plan_create(&d, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &faint, nullptr));
  const rmr_plan* plans[] = {plan};
  const rmr_plan* faint_plans[] = {faint};

  rmr_pdf_options options = rmr_pdf_options_default();
  CHECK(options.abi_version == RMR_PDF_OPTIONS_ABI &&
        options.struct_size == sizeof options &&
        options.grain == RMR_PDF_GRAIN_MASK);
  rmr_buffer plain = {0}, unset = {0}, mask = {0}, group = {0};
  OK(rmr_linux_pdf(plans, 1, 1, nullptr, nullptr, nullptr, &plain, nullptr));
  OK(rmr_linux_pdf_with_options(plans, 1, 1, nullptr, nullptr, nullptr, nullptr,
                                &unset, nullptr));
  OK(rmr_linux_pdf_with_options(plans, 1, 1, nullptr, &options, nullptr,
                                nullptr, &mask, nullptr));
  options.grain = RMR_PDF_GRAIN_GROUP;
  OK(rmr_linux_pdf_with_options(plans, 1, 1, nullptr, &options, nullptr,
                                nullptr, &group, nullptr));
  CHECK(same_pdf(plain, unset) && same_pdf(plain, mask));
  CHECK(group.size > mask.size);

  int forms = 0, images = 0;
  uint8_t alpha = 0;
  grain_shape(mask, &forms, &images, &alpha);
  CHECK(forms == 0 && images == 1 && alpha == 255);
  grain_shape(group, &forms, &images, &alpha);
  CHECK(forms == 1 && images == 1 && alpha == 255);

  rmr_buffer faint_mask = {0}, faint_group = {0};
  OK(rmr_linux_pdf(faint_plans, 1, 1, nullptr, nullptr, nullptr, &faint_mask,
                   nullptr));
  OK(rmr_linux_pdf_with_options(faint_plans, 1, 1, nullptr, &options, nullptr,
                                nullptr, &faint_group, nullptr));
  CHECK(same_pdf(faint_mask, faint_group));
  grain_shape(faint_mask, &forms, &images, &alpha);
  CHECK(forms == 1 && images == 1 && alpha >= 126 && alpha <= 129);
  rmr_buffer_free(&faint_mask);
  rmr_buffer_free(&faint_group);

  /* A newer caller's longer struct is read up to the fields known here. */
  struct {
    rmr_pdf_options known;
    double later;
  } longer = {options, 1};
  longer.known.struct_size = sizeof longer;
  rmr_buffer read = {0};
  OK(rmr_linux_pdf_sheets_with_options(
      plans,
      &(rmr_sheet){.width = 8, .height = 8, .transform = {1, 0, 0, -1, 0, 8}},
      1, nullptr, &longer.known, nullptr, nullptr, &read, nullptr));
  grain_shape(read, &forms, &images, &alpha);
  CHECK(forms == 1);
  rmr_buffer_free(&read);

  /* The sheets export without options draws the default grain, as null
   * options do. */
  OK(rmr_linux_pdf_sheets(
      plans,
      &(rmr_sheet){.width = 8, .height = 8, .transform = {1, 0, 0, -1, 0, 8}},
      1, nullptr, nullptr, nullptr, &read, nullptr));
  int plain_forms = 0, plain_images = 0;
  uint8_t plain_alpha = 0;
  grain_shape(read, &plain_forms, &plain_images, &plain_alpha);
  rmr_buffer_free(&read);
  OK(rmr_linux_pdf_sheets_with_options(
      plans,
      &(rmr_sheet){.width = 8, .height = 8, .transform = {1, 0, 0, -1, 0, 8}},
      1, nullptr, nullptr, nullptr, nullptr, &read, nullptr));
  grain_shape(read, &forms, &images, &alpha);
  CHECK(read.size > 0 && plain_forms == forms && plain_images == images &&
        plain_alpha == alpha);
  rmr_buffer_free(&read);

  rmr_pdf_options wrong[] = {options, options, options};
  wrong[0].abi_version = RMR_PDF_OPTIONS_ABI + 1;
  wrong[1].struct_size = offsetof(rmr_pdf_options, grain);
  wrong[2].grain = RMR_PDF_GRAIN_GROUP + 1;

  for (size_t i = 0; i < 3; i++) {
    rmr_error error = {0};
    CHECK(rmr_linux_pdf_with_options(plans, 1, 1, nullptr, &wrong[i], nullptr,
                                     nullptr, &read,
                                     &error) == RMR_ERR_INVALID_ARGUMENT &&
          !read.bytes && !strcmp(error.message, "invalid PDF options"));
  }

  /* Pages after the first are composed apart and imported, in order. */
  rmr_plan* blank = nullptr;
  OK(rmr_plan_create(nullptr, 0, (rmr_rect){0, 0, 8, 8}, nullptr, &blank,
                     nullptr));
  const rmr_plan* pages[] = {blank, plan, blank, plan};
  rmr_buffer pdf = {0};
  OK(rmr_linux_pdf(pages, 4, 1, nullptr, nullptr, nullptr, &pdf, nullptr));
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 4);

  for (int i = 0; i < 4; i++) {
    FPDF_PAGE page = FPDF_LoadPage(doc, i);
    CHECK(page);
    FPDF_BITMAP bm = FPDFBitmap_Create(32, 32, 1);
    CHECK(bm);
    FPDFBitmap_FillRect(bm, 0, 0, 32, 32, 0);
    FPDF_RenderPageBitmap(bm, page, 0, 0, 32, 32, 0, 0);
    const uint8_t* px = FPDFBitmap_GetBuffer(bm);
    CHECK(px[4 * 128 + 4 * 4 + 3] == (i % 2 ? 255 : 0));
    FPDFBitmap_Destroy(bm);
    FPDF_ClosePage(page);
  }

  FPDF_CloseDocument(doc);
  rmr_buffer_free(&pdf);
  rmr_buffer_free(&plain);
  rmr_buffer_free(&unset);
  rmr_buffer_free(&mask);
  rmr_buffer_free(&group);
  rmr_plan_free(blank);
  rmr_plan_free(faint);
  rmr_plan_free(plan);
}

/* Checks that an import kept two pages, the attachment and the signature with
 * its contents bytes. */
static void preserved_objects(FPDF_DOCUMENT doc) {
  CHECK(FPDF_GetPageCount(doc) == 2);
  CHECK(FPDFDoc_GetAttachmentCount(doc) == 1);
  CHECK(FPDF_GetSignatureCount(doc) == 1);

  FPDF_SIGNATURE signature = FPDF_GetSignatureObject(doc, 0);
  const unsigned char expected[] = {0xab, 0xcd, 0xef, 0, 0x11, 0x22};
  unsigned char contents[16] = {0};
  CHECK(FPDFSignatureObj_GetContents(signature, contents, sizeof contents) ==
        sizeof expected);
  CHECK(!memcmp(contents, expected, sizeof expected));

  FPDF_PAGE page = FPDF_LoadPage(doc, 0);
  CHECK(page && FPDFPage_GetAnnotCount(page) == 2);
  FPDF_ANNOTATION widget = FPDFPage_GetAnnot(page, 0),
                  note = FPDFPage_GetAnnot(page, 1);
  CHECK(widget && note);
  CHECK(FPDFAnnot_GetSubtype(widget) == FPDF_ANNOT_WIDGET);
  CHECK(FPDFAnnot_GetSubtype(note) == FPDF_ANNOT_TEXT);
  unsigned short value[16] = {0};
  CHECK(FPDFAnnot_GetStringValue(widget, "V", value, sizeof value) == 12);
  CHECK(value[0] == 'A' && value[4] == 'e' && value[5] == 0);
  CHECK(FPDFAnnot_GetStringValue(note, "Contents", value, sizeof value) == 14);
  CHECK(value[0] == 'A' && value[2] == 'n' && value[5] == 'e' && value[6] == 0);
  FPDFPage_CloseAnnot(widget);
  FPDFPage_CloseAnnot(note);
  FPDF_ClosePage(page);

  page = FPDF_LoadPage(doc, 1);
  CHECK(page && FPDFPage_GetRotation(page) == 1);
  FPDF_ClosePage(page);

  CHECK(FPDFBookmark_GetFirstChild(doc, nullptr));
}

/* Reports whether the object or a child carries an ActualText mark whose value
 * is the UTF-16 thumbs-up emoji, recursing at most 16 levels. */
static bool has_actual_text(FPDF_PAGEOBJECT object, unsigned depth) {
  CHECK(depth < 16);
  const unsigned char expected[] = {0xfe, 0xff, 0xd8, 0x3d, 0xdc,
                                    0x4d, 0xd8, 0x3c, 0xdf, 0xfd};

  for (int i = 0; i < FPDFPageObj_CountMarks(object); i++) {
    FPDF_PAGEOBJECTMARK mark = FPDFPageObj_GetMark(object, (unsigned long)i);
    unsigned char bytes[32];
    unsigned long length = 0;

    if (FPDFPageObjMark_GetParamBlobValue(mark, "ActualText", bytes,
                                          sizeof bytes, &length) &&
        length == sizeof expected && !memcmp(bytes, expected, sizeof expected))
      return true;
  }

  if (FPDFPageObj_GetType(object) == FPDF_PAGEOBJ_FORM)

    for (int i = 0; i < FPDFFormObj_CountObjects(object); i++)

      if (has_actual_text(FPDFFormObj_GetObject(object, (unsigned long)i),
                          depth + 1))
        return true;

  return false;
}

/* Imports a source page whose text has ActualText for an astral character and
 * checks that the mark survives into the output PDF, rendering a preview when
 * asked. */
static void imported_actual_text(const char* preview) {
  fixture f = {0};
  add(&f, "%%PDF-1.7\n");
  obj(&f, 1, 0, "<< /Type /Catalog /Pages 2 0 R >>");
  obj(&f, 2, 0, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
  obj(&f, 3, 0,
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] /Resources << "
      "/Font << /F 5 0 R >> "
      ">> /Contents 4 0 R >>");
  stream(&f, 4,
         "/Span << /ActualText <FEFFD83DDC4DD83CDFFD> >> BDC BT /F 16 Tf 10 50 "
         "Td (A) Tj ET EMC\n");
  obj(&f, 5, 0, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>");

  size_t start = f.n;
  add(&f, "xref\n0 6\n0000000000 65535 f \n");

  for (size_t i = 1; i < 6; i++) add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n%zu\n%%%%EOF\n",
      start);

  rmr_linux_pdf_source* src = nullptr;
  OK(rmr_linux_pdf_source_create((uint8_t*)f.bytes, f.n, nullptr, &src,
                                 nullptr));

  rmr_plan* plan = rectangle((rmr_color){1, 0, 0, 1}, RMR_BLEND_NORMAL);
  rmr_pdf_page page = {.marks = plan,
                       .sheet = {100, 100, {1, 0, 0, -1, 0, 100}},
                       .source_rect = {0, 0, 100, 100},
                       .has_source = true,
                       .source_visible = true};

  for (unsigned route = 0; route < 3; route++) {
    rmr_buffer pdf = {0};

    if (route)
      OK(rmr_linux_pdf_incremental(src, &page, 1, nullptr, nullptr, nullptr,
                                   &pdf, nullptr, nullptr));
    else
      OK(rmr_linux_pdf_overlay(src, &page, 1, nullptr, nullptr, nullptr, &pdf,
                               nullptr, nullptr));

    if (route == 2) {
      rmr_buffer rewritten = {0};
      OK(rmr_pdf_rewrite(pdf.bytes, pdf.size, nullptr, nullptr, nullptr,
                         &rewritten, nullptr));
      rmr_buffer_free(&pdf);
      pdf = rewritten;
    }

    FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
    CHECK(doc);
    FPDF_PAGE native = FPDF_LoadPage(doc, 0);
    CHECK(native);
    bool found = false;

    for (int i = 0; i < FPDFPage_CountObjects(native); i++)
      found |= has_actual_text(FPDFPage_GetObject(native, i), 0);

    CHECK(found);
    FPDF_ClosePage(native);
    FPDF_CloseDocument(doc);

    if (preview) {
      char path[512];
      int n = snprintf(path, sizeof path, "%s-%u.pdf", preview, route);
      CHECK(n > 0 && (size_t)n < sizeof path);
      FILE* file = test_fopen(path, "wb");
      CHECK(file && fwrite(pdf.bytes, 1, pdf.size, file) == pdf.size);
      CHECK(fclose(file) == 0);
      n = snprintf(path, sizeof path, "%s-%u.txt", preview, route);
      CHECK(n > 0 && (size_t)n < sizeof path);
      file = test_fopen(path, "wb");
      const char* text = "👍🏽";
      CHECK(file && fwrite(text, 1, strlen(text), file) == strlen(text));
      CHECK(fclose(file) == 0);
    }

    rmr_buffer_free(&pdf);
  }

  rmr_plan_free(plan);
  rmr_linux_pdf_source_free(src);
}

/* Builds a source PDF whose page has a widget annotation spread over two
 * objects, as an incremental update would leave it. */
static fixture split_widget_source(void) {
  fixture f = source(false);
  char* last = strstr(f.bytes, "startxref");
  CHECK(last);
  size_t previous = (size_t)strtoull(last + 9, nullptr, 10);

  obj(&f, 6, 0,
      "<< /Type /Page /Parent 2 0 R /Rotate 90 /Contents 4 0 R /Annots [17 0 "
      "R] >>");
  obj(&f, 7, 0,
      "<< /Fields [18 0 R 10 0 R] /CO [18 0 R] /NeedAppearances true >>");
  obj(&f, 8, 0,
      "<< /Type /Annot /Subtype /Widget /Parent 18 0 R /Rect [10 150 100 180] "
      "/P 3 7 R >>");
  obj(&f, 17, 0,
      "<< /Type /Annot /Subtype /Widget /Parent 18 0 R /Rect [10 150 100 180] "
      "/P 6 0 R >>");
  obj(&f, 18, 0, "<< /FT /Tx /T (Name) /V (Alice) /Kids [8 0 R 17 0 R] >>");

  size_t x = f.n;
  add(&f, "xref\n6 3\n");

  for (unsigned i = 6; i <= 8; i++) add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "17 2\n%010zu 00000 n \n%010zu 00000 n \n", f.offsets[17],
      f.offsets[18]);
  add(&f, "trailer\n<< /Size 19 /Prev %zu >>\nstartxref\n%zu\n%%%%EOF\n",
      previous, x);
  return f;
}

/* Selects pages 1, 0, 0 from a source PDF with rmr_pdf_select_pages and checks
 * the pages and objects of the result, using the split widget source when split
 * is true. */
static void selected_objects_case(bool split) {
  fixture f = split ? split_widget_source() : source(false);
  const size_t indices[] = {1, 0, 0};
  rmr_buffer output = {0};
  OK(rmr_pdf_select_pages((uint8_t*)f.bytes, f.n, indices, 3, nullptr, nullptr,
                          nullptr, &output, nullptr));

  FPDF_DOCUMENT doc =
      FPDF_LoadMemDocument64(output.bytes, output.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 3);
  CHECK(FPDFDoc_GetAttachmentCount(doc) == 1 &&
        FPDF_GetSignatureCount(doc) == 1);

  FPDF_FORMFILLINFO info = {.version = 1};
  FPDF_FORMHANDLE form = FPDFDOC_InitFormFillEnvironment(doc, &info);
  CHECK(form);

  for (int i = 0; i < 3; i++) {
    FPDF_PAGE page = FPDF_LoadPage(doc, i);
    CHECK(page);
    CHECK(FPDFPage_GetRotation(page) == (i == 0 ? 1 : 0));
    CHECK(FPDFPage_GetAnnotCount(page) == (i == 0 ? (split ? 1 : 0) : 2));

    if (i) {
      FPDF_ANNOTATION a = FPDFPage_GetAnnot(page, 0);
      unsigned short value[32] = {0};
      CHECK(FPDFAnnot_GetFormFieldValue(form, a, value, sizeof value) == 12);
      CHECK(value[0] == 'A' && value[4] == 'e');
      CHECK(FPDFAnnot_GetFormFieldName(form, a, value, sizeof value) == 10);
      CHECK(value[0] == 'N' && value[3] == 'e');
      FPDFPage_CloseAnnot(a);
      a = FPDFPage_GetAnnot(page, 1);
      CHECK(FPDFAnnot_GetStringValue(a, "Contents", value, sizeof value) == 14);
      CHECK(value[0] == 'A' && value[5] == 'e');
      FPDFPage_CloseAnnot(a);
    }

    FPDF_ClosePage(page);
  }

  FPDFDOC_ExitFormFillEnvironment(form);
  FPDF_CloseDocument(doc);

  const size_t again_index = 2;
  rmr_buffer again = {0};
  OK(rmr_pdf_select_pages(output.bytes, output.size, &again_index, 1, nullptr,
                          nullptr, nullptr, &again, nullptr));

  doc = FPDF_LoadMemDocument64(again.bytes, again.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 1);
  form = FPDFDOC_InitFormFillEnvironment(doc, &info);
  CHECK(form);
  FPDF_PAGE selected = FPDF_LoadPage(doc, 0);
  CHECK(selected && FPDFPage_GetAnnotCount(selected) == 2);
  FPDF_ANNOTATION widget = FPDFPage_GetAnnot(selected, 0);
  unsigned short retained_value[32] = {0};
  CHECK(FPDFAnnot_GetFormFieldValue(form, widget, retained_value,
                                    sizeof retained_value) == 12);
  CHECK(retained_value[0] == 'A' && retained_value[4] == 'e');
  FPDFPage_CloseAnnot(widget);
  FPDF_ClosePage(selected);
  FPDFDOC_ExitFormFillEnvironment(form);
  FPDF_CloseDocument(doc);

  rmr_buffer_free(&again);
  rmr_buffer_free(&output);

  OK(rmr_pdf_select_pages((uint8_t*)f.bytes, f.n, indices, 1, nullptr, nullptr,
                          nullptr, &output, nullptr));

  doc = FPDF_LoadMemDocument64(output.bytes, output.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 1);
  CHECK(FPDF_GetSignatureCount(doc) == 1);
  FPDF_PAGE only = FPDF_LoadPage(doc, 0);
  CHECK(only && FPDFPage_GetAnnotCount(only) == (split ? 1 : 0));
  FPDF_ClosePage(only);

  FPDF_CloseDocument(doc);
  rmr_buffer_free(&output);
}

/* Selects pages from a source PDF with several annotations and checks which
 * annotations the result keeps. */
static void selected_annotations(void) {
  fixture f = source(false);
  size_t previous =
      (size_t)strtoull(strstr(f.bytes, "startxref") + 9, nullptr, 10);

  obj(&f, 3, 7,
      "<< /Type /Page /Parent 2 0 R /Contents 16 0 R /Annots [8 0 R 9 0 R 17 0 "
      "R 18 0 R 20 0 R] "
      ">>");
  obj(&f, 9, 0,
      "<< /Type /Annot /Subtype /Text /Contents (A note) /Rect [10 20 30 40] "
      "/P 3 7 R /Popup 17 "
      "0 R >>");
  obj(&f, 17, 0,
      "<< /Type /Annot /Subtype /Popup /Rect [30 40 100 100] /Parent 9 0 R /P "
      "3 7 R >>");
  obj(&f, 18, 0,
      "<< /Type /Annot /Subtype /Ink /Rect [0 0 20 20] /InkList [[10 10 20 "
      "20]] /AP << /N 19 0 R "
      ">> /P 3 7 R >>");
  const char* draw = "0 0 m 20 20 l S\n";
  f.offsets[19] = f.n;
  add(&f,
      "19 0 obj\n<< /Type /XObject /Subtype /Form /BBox [0 0 20 20] /Resources "
      "<< >> /Length %zu "
      ">>\nstream\n%s\nendstream\nendobj\n",
      strlen(draw), draw);
  obj(&f, 20, 0,
      "<< /Type /Annot /Subtype /Link /Rect [0 0 20 20] /Dest [3 7 R /XYZ 10 "
      "20 null] /P 3 7 R "
      ">>");

  size_t x = f.n;
  add(&f, "xref\n3 1\n%010zu 00007 n \n9 1\n%010zu 00000 n \n17 4\n",
      f.offsets[3], f.offsets[9]);

  for (unsigned i = 17; i <= 20; i++)
    add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "trailer\n<< /Size 21 /Prev %zu >>\nstartxref\n%zu\n%%%%EOF\n",
      previous, x);

  size_t indices[] = {0, 0};
  rmr_buffer output = {0};
  OK(rmr_pdf_select_pages((uint8_t*)f.bytes, f.n, indices, 2, nullptr, nullptr,
                          nullptr, &output, nullptr));

  FPDF_DOCUMENT doc =
      FPDF_LoadMemDocument64(output.bytes, output.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 2);

  for (int i = 0; i < 2; i++) {
    FPDF_PAGE page = FPDF_LoadPage(doc, i);
    CHECK(page && FPDFPage_GetAnnotCount(page) == 5);

    FPDF_ANNOTATION note = FPDFPage_GetAnnot(page, 1);
    FPDF_ANNOTATION popup = FPDFAnnot_GetLinkedAnnot(note, "Popup");
    CHECK(popup && FPDFAnnot_GetSubtype(popup) == FPDF_ANNOT_POPUP);

    FPDF_ANNOTATION parent = FPDFAnnot_GetLinkedAnnot(popup, "Parent");
    unsigned short text[32] = {0};
    CHECK(parent && FPDFAnnot_GetStringValue(parent, "Contents", text,
                                             sizeof text) == 14);
    CHECK(text[0] == 'A');

    if (!i) {
      const unsigned short changed[] = {'X', 0};
      CHECK(FPDFAnnot_SetStringValue(parent, "Contents", changed));
      CHECK(FPDFAnnot_GetStringValue(note, "Contents", text, sizeof text) == 4);
      CHECK(text[0] == 'X');
    }

    FPDFPage_CloseAnnot(parent);
    FPDFPage_CloseAnnot(popup);
    FPDFPage_CloseAnnot(note);

    FPDF_ANNOTATION ink = FPDFPage_GetAnnot(page, 3);
    CHECK(FPDFAnnot_GetInkListCount(ink) == 1);
    FS_POINTF points[2];
    CHECK(FPDFAnnot_GetInkListPath(ink, 0, points, 2) == 2);
    CHECK(points[0].x == 10 && points[1].y == 20);
    CHECK(FPDFAnnot_GetAP(ink, FPDF_ANNOT_APPEARANCEMODE_NORMAL, nullptr, 0) >
          2);
    FPDFPage_CloseAnnot(ink);

    int position = 0;
    FPDF_LINK link;
    CHECK(FPDFLink_Enumerate(page, &position, &link));
    FPDF_DEST dest = FPDFLink_GetDest(doc, link);
    CHECK(dest && FPDFDest_GetDestPageIndex(doc, dest) == i);
    FPDF_ClosePage(page);
  }

  FPDF_CloseDocument(doc);
  rmr_buffer_free(&output);
}

/* Opens a two-page source PDF and pins its page count and the overlay of a plan
 * on it. */
static void pdf_source(void) {
  fixture f = source(false);
  rmr_linux_pdf_source* src = nullptr;
  rmr_error error = {0};
  OK(rmr_linux_pdf_source_create((uint8_t*)f.bytes, f.n, nullptr, &src,
                                 &error));
  CHECK(rmr_linux_pdf_source_count(src) == 2);

  rmr_plan* plan = rectangle((rmr_color){1, 0, 0, 1}, RMR_BLEND_NORMAL);
  rmr_pdf_page pages[2];

  for (size_t i = 0; i < 2; i++)
    pages[i] = (rmr_pdf_page){.marks = plan,
                              .sheet = {.width = 200,
                                        .height = 200,
                                        .transform = {1, 0, 0, -1, 100, 200}},
                              .source_rect = {-100, 0, 200, 200},
                              .source_page = i,
                              .has_source = true,
                              .source_visible = true};

  rmr_buffer pdf = {0};
  OK(rmr_linux_pdf_overlay(src, pages, 2, nullptr, nullptr, nullptr, &pdf,
                           nullptr, &error));
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 2);
  FPDF_CloseDocument(doc);
  rmr_buffer_free(&pdf);

  /* Null options select the defaults the overlay without options uses. */
  OK(rmr_linux_pdf_overlay_with_options(src, pages, 2, nullptr, nullptr,
                                        nullptr, nullptr, &pdf, nullptr,
                                        &error));
  doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 2);
  FPDF_CloseDocument(doc);
  rmr_buffer_free(&pdf);

  OK(rmr_linux_pdf_incremental(src, pages, 2, nullptr, nullptr, nullptr, &pdf,
                               nullptr, &error));
  CHECK(pdf.size > f.n && !memcmp(pdf.bytes, f.bytes, f.n));
  FPDF_DOCUMENT updated = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(updated);
  preserved_objects(updated);
  FPDF_CloseDocument(updated);

  rmr_buffer fresh = {0};
  OK(rmr_pdf_rewrite(pdf.bytes, pdf.size, nullptr, nullptr, nullptr, &fresh,
                     &error));
  CHECK(fresh.size < pdf.size);
  FPDF_DOCUMENT rewritten =
      FPDF_LoadMemDocument64(fresh.bytes, fresh.size, nullptr);
  CHECK(rewritten);
  preserved_objects(rewritten);
  FPDF_CloseDocument(rewritten);
  rmr_buffer_free(&fresh);
  rmr_buffer_free(&pdf);

  rmr_pdf_page repeated[] = {pages[1], pages[0], pages[0]};
  OK(rmr_linux_pdf_recompose(src, repeated, 3, nullptr, nullptr, nullptr, &pdf,
                             &error));
  doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc && FPDF_GetPageCount(doc) == 3 && FPDF_GetSignatureCount(doc) == 1);
  FPDF_PAGE duplicate = FPDF_LoadPage(doc, 2);
  CHECK(duplicate && FPDFPage_GetAnnotCount(duplicate) == 2);
  FPDF_ClosePage(duplicate);
  FPDF_CloseDocument(doc);
  rmr_buffer_free(&pdf);

  pages[0].source_page = 1;
  CHECK(rmr_linux_pdf_incremental(src, pages, 2, nullptr, nullptr, nullptr,
                                  &pdf, nullptr,
                                  &error) == RMR_ERR_UNSUPPORTED);
  CHECK(!pdf.bytes);

  rmr_plan_free(plan);
  rmr_linux_pdf_source_free(src);
}

/* A source of count blank pages. */
static rmr_buffer blank_source(size_t count) {
  size_t capacity = 4096 + count * 160, n = 0;
  char* bytes = malloc(capacity);
  size_t* offsets = calloc(count + 3, sizeof *offsets);
  CHECK(bytes && offsets);
  n += (size_t)snprintf(bytes + n, capacity - n, "%%PDF-1.7\n");
  offsets[1] = n;
  n += (size_t)snprintf(bytes + n, capacity - n,
                        "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
  offsets[2] = n;
  n += (size_t)snprintf(bytes + n, capacity - n,
                        "2 0 obj\n<< /Type /Pages /Count %zu /Kids [", count);

  for (size_t i = 0; i < count; i++)
    n += (size_t)snprintf(bytes + n, capacity - n, "%zu 0 R ", i + 3);

  n += (size_t)snprintf(bytes + n, capacity - n, "] >>\nendobj\n");

  for (size_t i = 0; i < count; i++) {
    offsets[i + 3] = n;
    n += (size_t)snprintf(bytes + n, capacity - n,
                          "%zu 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox "
                          "[0 0 200 200] >>\nendobj\n",
                          i + 3);
  }

  size_t x = n;
  n += (size_t)snprintf(bytes + n, capacity - n,
                        "xref\n0 %zu\n0000000000 65535 f \n", count + 3);

  for (size_t i = 1; i < count + 3; i++)
    n += (size_t)snprintf(bytes + n, capacity - n, "%010zu 00000 n \n",
                          offsets[i]);

  n += (size_t)snprintf(bytes + n, capacity - n,
                        "trailer\n<< /Size %zu /Root 1 0 R >>\nstartxref\n%zu\n"
                        "%%%%EOF\n",
                        count + 3, x);
  CHECK(n < capacity);
  free(offsets);
  return (rmr_buffer){(uint8_t*)bytes, n};
}

/* Ink of distinct grain masks, a page's worth of overlay, no mask the same as
 * another page's (identical masks are written once for all pages). */
static rmr_plan* grain_marks(size_t page) {
  enum { MASKS = 300 };
  static uint8_t bits[MASKS][32];
  static rmr_element paths[MASKS][5];
  static rmr_draw draws[MASKS];

  for (size_t i = 0; i < MASKS; i++) {
    for (size_t k = 0; k < 32; k++) bits[i][k] = (uint8_t)(i * 31 + k * 7);

    bits[i][0] = (uint8_t)i;
    bits[i][1] = (uint8_t)(i >> 8);
    bits[i][2] = (uint8_t)page;
    double x = -90 + (double)(i % 30) * 6, y = 10 + (double)(i / 30) * 18;
    rmr_element* e = paths[i];
    e[0] = (rmr_element){.kind = RMR_MOVE, .end = {x, y}};
    e[1] = (rmr_element){.kind = RMR_LINE, .end = {x + 5, y}};
    e[2] = (rmr_element){.kind = RMR_LINE, .end = {x + 5, y + 16}};
    e[3] = (rmr_element){.kind = RMR_LINE, .end = {x, y + 16}};
    e[4] = (rmr_element){.kind = RMR_CLOSE};
    draws[i] = (rmr_draw){.path = {e, 5},
                          .mode = RMR_FILL,
                          .color = {0.2, 0.2, 0.6, 1},
                          .mask = {bits[i], 16, 16, 2, {x, y, 5, 16}}};
  }

  rmr_plan* p = nullptr;
  OK(rmr_plan_create(draws, MASKS, (rmr_rect){-100, 0, 200, 200}, nullptr, &p,
                     nullptr));
  return p;
}

/* Overlays go into the update, or the recomposed file, as they are drawn: a
 * document whose overlays together outgrow the plan budget, each well inside
 * it, is written in both modes. */
static void streamed_overlays(void) {
  enum { PAGES = 100 };
  rmr_buffer pdf = blank_source(PAGES);
  rmr_linux_pdf_source* src = nullptr;
  rmr_error error = {0};
  OK(rmr_linux_pdf_source_create(pdf.bytes, pdf.size, nullptr, &src, &error));
  rmr_plan* marks[PAGES];
  rmr_pdf_page pages[PAGES];

  for (size_t i = 0; i < PAGES; i++) marks[i] = grain_marks(i);

  for (size_t i = 0; i < PAGES; i++)
    pages[i] = (rmr_pdf_page){.marks = marks[i],
                              .sheet = {.width = 200,
                                        .height = 200,
                                        .transform = {1, 0, 0, -1, 100, 200}},
                              .source_rect = {-100, 0, 200, 200},
                              .source_page = i,
                              .has_source = true,
                              .source_visible = true};

  rmr_limits limits = rmr_limits_default();
  limits.maximum_plan_bytes = 4 << 20;

  for (int fresh = 0; fresh < 2; fresh++) {
    rmr_buffer out = {0};
    rmr_status s =
        fresh ? rmr_linux_pdf_recompose(src, pages, PAGES, &limits, nullptr,
                                        nullptr, &out, &error)
              : rmr_linux_pdf_incremental(src, pages, PAGES, &limits, nullptr,
                                          nullptr, &out, nullptr, &error);

    if (s != RMR_OK) fprintf(stderr, "%s\n", error.message);

    OK(s);
    CHECK(out.size - pdf.size > limits.maximum_plan_bytes);
    FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(out.bytes, out.size, nullptr);
    CHECK(doc && FPDF_GetPageCount(doc) == PAGES);
    FPDF_CloseDocument(doc);
    rmr_buffer_free(&out);
  }

  for (size_t i = 0; i < PAGES; i++) rmr_plan_free(marks[i]);

  rmr_linux_pdf_source_free(src);
  rmr_buffer_free(&pdf);
}

/* Draws raster images of two formats clipped to a square and checks the result.
 */
static void images(void) {
  rmr_element clip[] = {{.kind = RMR_MOVE, .end = {0, 0}},
                        {.kind = RMR_LINE, .end = {8, 0}},
                        {.kind = RMR_LINE, .end = {8, 8}},
                        {.kind = RMR_LINE, .end = {0, 8}},
                        {.kind = RMR_CLOSE}};

  for (size_t format = 0; format < 2; format++) {
    rmr_draw d = {.mode = RMR_IMAGE,
                  .path = {clip, 5},
                  .color = {0, 0, 0, 1},
                  .image = {format ? image_jpeg : image_png,
                            format ? sizeof image_jpeg : sizeof image_png,
                            {8, 0, 0, 8, 0, 0}}};
    rmr_plan* p = nullptr;
    OK(rmr_plan_create(&d, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &p, nullptr));

    rmr_bitmap b = {0};
    OK(rmr_linux_bitmap(p, 1, (rmr_color){0}, nullptr, nullptr, nullptr, &b,
                        nullptr));
    CHECK(b.pixels[1 * b.stride + 1 * 4] > 220);
    CHECK(b.pixels[1 * b.stride + 6 * 4 + 1] > 220);
    CHECK(b.pixels[6 * b.stride + 1 * 4 + 2] > 220);

    if (!format) {
      CHECK(b.pixels[6 * b.stride + 6 * 4 + 3] == 128);
      CHECK(b.pixels[6 * b.stride + 6 * 4] == 128);
    }

    rmr_bitmap_free(&b);

    const rmr_plan* plans[] = {p};
    rmr_buffer pdf = {0};
    OK(rmr_linux_pdf(plans, 1, 1, nullptr, nullptr, nullptr, &pdf, nullptr));
    CHECK(pdf.size > 100);
    rmr_buffer_free(&pdf);

    rmr_limits l = rmr_limits_default();
    l.maximum_bitmap_bytes = 100;
    CHECK(rmr_linux_bitmap(p, .5, (rmr_color){0}, &l, nullptr, nullptr, &b,
                           nullptr) == RMR_ERR_LIMIT);
    CHECK(!b.pixels);

    rmr_plan_free(p);

    d.image.size = 10;
    OK(rmr_plan_create(&d, 1, (rmr_rect){0, 0, 8, 8}, nullptr, &p, nullptr));
    CHECK(rmr_linux_bitmap(p, 1, (rmr_color){0}, nullptr, nullptr, nullptr, &b,
                           nullptr) == RMR_ERR_BACKEND);
    CHECK(!b.pixels);
    rmr_plan_free(p);
  }
}

/* Builds a one-page source PDF with the given /Rotate value, with a crop box
 * when crop is true. */
static fixture rotated(int rotate, bool crop) {
  fixture f = {0};
  add(&f, "%%PDF-1.7\n");
  obj(&f, 1, 0, "<< /Type /Catalog /Pages 2 0 R >>");
  obj(&f, 2, 0,
      "<< /Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [10 20 210 320] >>");
  char body[512];
  snprintf(body, sizeof body,
           "<< /Type /Page /Parent 2 0 R /Rotate %d /Resources <<>> /Contents "
           "4 0 R /Annots [5 0 "
           "R] %s >>",
           rotate, crop ? "/CropBox [30 50 170 270]" : "");
  obj(&f, 3, 0, body);
  stream(&f, 4, "1 0 0 rg 10 20 200 150 re f 0 0 1 rg 10 170 200 150 re f\n");
  obj(&f, 5, 0,
      "<< /Type /Annot /Subtype /Link /Rect [40 60 80 90] /A << /S /URI /URI "
      "(https://example.com/) >> >>");

  size_t start = f.n;
  add(&f, "xref\n0 6\n0000000000 65535 f \n");

  for (size_t i = 1; i < 6; i++) add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n%zu\n%%%%EOF\n",
      start);
  return f;
}

/* Pins that overlaying a plan on pages rotated by 0, 90, 180 and 270 degrees,
 * with and without a crop box, lands where the page shows it. */
static void rotations(void) {
  for (int rotation = 0; rotation < 360; rotation += 90)

    for (int crop = 0; crop < 2; crop++) {
      fixture f = rotated(rotation, crop != 0);
      rmr_linux_pdf_source* source_pdf = nullptr;
      rmr_error error = {0};
      OK(rmr_linux_pdf_source_create((uint8_t*)f.bytes, f.n, nullptr,
                                     &source_pdf, &error));

      double w = rotation % 180 ? 300 : 200, h = rotation % 180 ? 200 : 300;
      rmr_plan* empty = nullptr;
      OK(rmr_plan_create(nullptr, 0, (rmr_rect){0, 0, w, h}, nullptr, &empty,
                         &error));
      rmr_pdf_page page = {
          .marks = empty,
          .sheet = {.width = w, .height = h, .transform = {1, 0, 0, -1, 0, h}},
          .source_rect = {0, 0, w, h},
          .has_source = true,
          .source_visible = true};

      // Keep the full media sheet. Locate its visible rectangle in
      // top-left coordinates after each clockwise quarter turn.
      if (crop) {
        const rmr_rect visible[] = {{20, 50, 140, 220},
                                    {30, 20, 220, 140},
                                    {40, 30, 140, 220},
                                    {50, 40, 220, 140}};
        page.source_rect = visible[rotation / 90];
      }

      rmr_point size;
      OK(rmr_linux_pdf_source_size(source_pdf, 0, &size, &error));
      CHECK(size.x == page.source_rect.width &&
            size.y == page.source_rect.height);

      rmr_buffer pdf = {0};
      rmr_pdf_report report = {0};
      OK(rmr_linux_pdf_overlay(source_pdf, &page, 1, nullptr, nullptr, nullptr,
                               &pdf, &report, &error));
      CHECK(report.links_preserved == 1 && report.links_dropped == 0);

      FPDF_DOCUMENT a = FPDF_LoadMemDocument64(f.bytes, f.n, nullptr),
                    b = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
      CHECK(a && b);
      FPDF_PAGE pa = FPDF_LoadPage(a, 0), pb = FPDF_LoadPage(b, 0);
      CHECK(pa && pb);
      CHECK(fabs(FPDF_GetPageWidthF(pa) - FPDF_GetPageWidthF(pb)) < .01);
      CHECK(fabs(FPDF_GetPageHeightF(pa) - FPDF_GetPageHeightF(pb)) < .01);
      /* The page is composed on its own and imported, links included. */
      int at = 0;
      FPDF_LINK link = nullptr;
      CHECK(FPDFLink_Enumerate(pb, &at, &link));
      FPDF_ACTION action = FPDFLink_GetAction(link);
      CHECK(action && FPDFAction_GetType(action) == PDFACTION_URI &&
            FPDFAction_GetURIPath(b, action, nullptr, 0) > 1);

      FPDF_BITMAP ba = FPDFBitmap_Create(60, 60, 1),
                  bb = FPDFBitmap_Create(60, 60, 1);
      CHECK(ba && bb);
      FPDFBitmap_FillRect(ba, 0, 0, 60, 60, 0xffffffff);
      FPDFBitmap_FillRect(bb, 0, 0, 60, 60, 0xffffffff);
      FPDF_RenderPageBitmap(ba, pa, 0, 0, 60, 60, 0, 0);
      FPDF_RenderPageBitmap(bb, pb, 0, 0, 60, 60, 0, 0);

      const uint8_t *aa = FPDFBitmap_GetBuffer(ba),
                    *ab = FPDFBitmap_GetBuffer(bb);
      size_t diff = 0;

      for (size_t k = 0; k < 60 * 60 * 4; k++)

        if (abs((int)aa[k] - (int)ab[k]) > 2) diff++;

      CHECK(diff < 100);

      FPDFBitmap_Destroy(ba);
      FPDFBitmap_Destroy(bb);
      FPDF_ClosePage(pa);
      FPDF_ClosePage(pb);
      FPDF_CloseDocument(a);
      FPDF_CloseDocument(b);
      rmr_buffer_free(&pdf);
      rmr_plan_free(empty);
      rmr_linux_pdf_source_free(source_pdf);
    }
}

/* Builds a two-page source PDF with an outline, a named destination and link
 * annotations. */
static fixture navigation_fixture(void) {
  fixture f = {0};
  add(&f, "%%PDF-1.7\n");
  obj(&f, 1, 0,
      "<< /Type /Catalog /Pages 2 0 R /Outlines 8 0 R /Names << /Dests << "
      "/Names [(second) [4 0 "
      "R /XYZ 30 80 null]] >> >> >>");
  obj(&f, 2, 0,
      "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 /MediaBox [0 0 100 100] "
      ">>");
  obj(&f, 3, 0,
      "<< /Type /Page /Parent 2 0 R /Contents 5 0 R /Resources <<>> /Annots [6 "
      "0 R 7 0 R] >>");
  obj(&f, 4, 0,
      "<< /Type /Page /Parent 2 0 R /Contents 5 0 R /Resources <<>> /Rotate 90 "
      ">>");
  stream(&f, 5, "0 0 1 rg 0 0 100 100 re f\n");

  obj(&f, 6, 0,
      "<< /Type /Annot /Subtype /Link /Rect [10 20 30 40] /Dest [4 0 R /XYZ 30 "
      "80 null] >>");
  obj(&f, 7, 0,
      "<< /Type /Annot /Subtype /Link /Rect [40 20 60 40] /A << /S /GoTo /D "
      "(second) >> >>");
  obj(&f, 8, 0, "<< /Type /Outlines /First 9 0 R /Last 9 0 R /Count 2 >>");
  obj(&f, 9, 0,
      "<< /Title <FEFF041F043B0430043D> /Parent 8 0 R /Dest [3 0 R /XYZ 0 100 "
      "null] /First 10 0 "
      "R /Last 10 0 R /Count -1 >>");
  obj(&f, 10, 0,
      "<< /Title (Child) /Parent 9 0 R /A << /S /GoTo /D (second) >> >>");

  size_t start = f.n;
  add(&f, "xref\n0 11\n0000000000 65535 f \n");

  for (size_t i = 1; i < 11; i++) add(&f, "%010zu 00000 n \n", f.offsets[i]);

  add(&f, "trailer\n<< /Size 11 /Root 1 0 R >>\nstartxref\n%zu\n%%%%EOF\n",
      start);
  return f;
}

/* Pins that links, named destinations and the outline of a source PDF survive
 * an overlay. */
static void navigation_test(void) {
  fixture f = navigation_fixture();
  rmr_linux_pdf_source* src = nullptr;
  OK(rmr_linux_pdf_source_create((uint8_t*)f.bytes, f.n, nullptr, &src,
                                 nullptr));

  rmr_plan* empty = nullptr;
  OK(rmr_plan_create(nullptr, 0, (rmr_rect){0, 0, 100, 100}, nullptr, &empty,
                     nullptr));

  rmr_pdf_page pages[2];

  for (size_t i = 0; i < 2; i++)
    pages[i] = (rmr_pdf_page){.marks = empty,
                              .sheet = {200, 200, {2, 0, 0, -2, 0, 200}},
                              .source_rect = {0, 0, 100, 100},
                              .source_page = 1 - i,
                              .has_source = true,
                              .source_visible = true};

  for (size_t count = 2; count > 0; count--) {
    rmr_buffer pdf = {0};
    rmr_pdf_report report = {0};
    const rmr_pdf_page* selected = count == 2 ? pages : pages + 1;
    OK(rmr_linux_pdf_overlay(src, selected, count, nullptr, nullptr, nullptr,
                             &pdf, &report, nullptr));
    CHECK(report.links_preserved == (count == 2 ? 2u : 0u));
    CHECK(report.links_dropped == (count == 2 ? 0u : 2u));

    FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
    CHECK(doc);
    FPDF_BOOKMARK root = FPDFBookmark_GetFirstChild(doc, nullptr);
    CHECK(root);
    unsigned short title[16] = {0};
    CHECK(FPDFBookmark_GetTitle(root, title, sizeof title) == 10);
    CHECK(title[0] == 0x41f && title[3] == 0x43d);
    CHECK(FPDFBookmark_GetCount(root) == -1);

    FPDF_BOOKMARK child = FPDFBookmark_GetFirstChild(doc, root);
    CHECK(child);
    FPDF_DEST dest = FPDFBookmark_GetDest(doc, child);

    if (count == 2) {
      CHECK(dest && FPDFDest_GetDestPageIndex(doc, dest) == 0);
      FPDF_PAGE page = FPDF_LoadPage(doc, 1);
      CHECK(page);
      int pos = 0;
      FPDF_LINK link;
      size_t n = 0;

      while (FPDFLink_Enumerate(page, &pos, &link)) {
        dest = FPDFLink_GetDest(doc, link);
        CHECK(dest && FPDFDest_GetDestPageIndex(doc, dest) == 0);
        FPDF_BOOL hx, hy, hz;
        float x, y, z;
        CHECK(FPDFDest_GetLocationInPage(dest, &hx, &hy, &hz, &x, &y, &z));
        CHECK(hx && hy && fabs(x - 160) < .01 && fabs(y - 140) < .01);
        n++;
      }

      CHECK(n == 2);
      FPDF_ClosePage(page);
    } else

      CHECK(!dest);

    FPDF_CloseDocument(doc);
    rmr_buffer_free(&pdf);
  }

  rmr_plan_free(empty);
  rmr_linux_pdf_source_free(src);
}

/* Pins how a plan with a curved clip contour with a hole is drawn on a source
 * page. */
static void contour_test(void) {
  fixture f = rotated(0, false);
  rmr_element clip[] = {{.kind = RMR_MOVE, .end = {10, 10}},
                        {.kind = RMR_CURVE,
                         .control1 = {90, 10},
                         .control2 = {90, 90},
                         .end = {10, 90}},
                        {.kind = RMR_CLOSE},
                        {.kind = RMR_MOVE, .end = {20, 40}},
                        {.kind = RMR_LINE, .end = {20, 60}},
                        {.kind = RMR_LINE, .end = {40, 60}},
                        {.kind = RMR_LINE, .end = {40, 40}},
                        {.kind = RMR_CLOSE}};
  rmr_draw draw = {.mode = RMR_PDF,
                   .path = {clip, 8},
                   .color = {0, 0, 0, 1},
                   .image = {(uint8_t*)f.bytes, f.n, {100, 0, 0, 100, 0, 0}}};
  rmr_plan* plan = nullptr;
  OK(rmr_plan_create(&draw, 1, (rmr_rect){0, 0, 100, 100}, nullptr, &plan,
                     nullptr));

  rmr_buffer pdf = {0};
  const rmr_plan* plans[] = {plan};
  OK(rmr_linux_pdf(plans, 1, 1, nullptr, nullptr, nullptr, &pdf, nullptr));
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc);
  FPDF_PAGE page = FPDF_LoadPage(doc, 0);
  CHECK(page);
  CHECK(FPDFPage_CountObjects(page) > 0);
  CHECK(FPDFPageObj_GetType(FPDFPage_GetObject(page, 0)) == FPDF_PAGEOBJ_FORM);

  FPDF_BITMAP bm = FPDFBitmap_Create(100, 100, 1);
  CHECK(bm);
  FPDFBitmap_FillRect(bm, 0, 0, 100, 100, 0);
  FPDF_RenderPageBitmap(bm, page, 0, 0, 100, 100, 0, 0);
  const uint8_t* px = FPDFBitmap_GetBuffer(bm);
  int stride = FPDFBitmap_GetStride(bm);
  CHECK(px[50 * stride + 50 * 4 + 3] == 255);
  CHECK(px[50 * stride + 30 * 4 + 3] ==
        0); /* Opposite winding creates a hole. */
  CHECK(px[50 * stride + 80 * 4 + 3] == 0);
  CHECK(px[15 * stride + 50 * 4 + 3] == 0);

  FPDFBitmap_Destroy(bm);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);
  rmr_buffer_free(&pdf);
  rmr_plan_free(plan);
}

/* A fill nothing erases and, unless only_kept, every mark an eraser takes
 * away whole — grain masks opaque and translucent, a fill, a line — and a
 * grain mask with no contour; and a grain mask an eraser takes half of. */
static rmr_plan* erased_marks(bool only_kept) {
  static rmr_element witness[] = {{.kind = RMR_MOVE, .end = {10, 180}},
                                  {.kind = RMR_LINE, .end = {190, 180}},
                                  {.kind = RMR_LINE, .end = {190, 190}},
                                  {.kind = RMR_LINE, .end = {10, 190}},
                                  {.kind = RMR_CLOSE}};
  static rmr_element band[] = {{.kind = RMR_MOVE, .end = {40.4, 40.4}},
                               {.kind = RMR_LINE, .end = {160.4, 40.4}},
                               {.kind = RMR_LINE, .end = {160.4, 60.4}},
                               {.kind = RMR_LINE, .end = {40.4, 60.4}},
                               {.kind = RMR_CLOSE}};
  static rmr_element half[] = {{.kind = RMR_MOVE, .end = {40.4, 120.4}},
                               {.kind = RMR_LINE, .end = {160.4, 120.4}},
                               {.kind = RMR_LINE, .end = {160.4, 140.4}},
                               {.kind = RMR_LINE, .end = {40.4, 140.4}},
                               {.kind = RMR_CLOSE}};
  static rmr_element whole[] = {{.kind = RMR_MOVE, .end = {20, 20}},
                                {.kind = RMR_LINE, .end = {180, 20}},
                                {.kind = RMR_LINE, .end = {180, 80}},
                                {.kind = RMR_LINE, .end = {20, 80}},
                                {.kind = RMR_CLOSE}};
  static rmr_element left[] = {{.kind = RMR_MOVE, .end = {20, 100}},
                               {.kind = RMR_LINE, .end = {100, 100}},
                               {.kind = RMR_LINE, .end = {100, 160}},
                               {.kind = RMR_LINE, .end = {20, 160}},
                               {.kind = RMR_CLOSE}};
  static rmr_path_view covering[] = {{whole, 5}}, leftward[] = {{left, 5}};
  static uint8_t bits[3][4 * 24];

  for (size_t k = 0; k < sizeof bits; k++)
    bits[k / sizeof *bits][k % sizeof *bits] = (uint8_t)(k * 37 + 11);

  rmr_draw draws[7] = {0};
  size_t count = 0;
  draws[count++] = (rmr_draw){
      .path = {witness, 5}, .mode = RMR_FILL, .color = {.1, .2, .6, 1}};

  if (!only_kept) {
    draws[count++] =
        (rmr_draw){.path = {band, 5},
                   .mode = RMR_FILL,
                   .color = {0, 0, 0, 1},
                   .erasers = covering,
                   .eraser_count = 1,
                   .mask = {bits[0], 30, 24, 4, {36, 36, 128, 28}}};
    draws[count++] =
        (rmr_draw){.path = {band, 5},
                   .mode = RMR_FILL,
                   .color = {0, 0, 0, .5},
                   .erasers = covering,
                   .eraser_count = 1,
                   .mask = {bits[1], 30, 24, 4, {36, 36, 128, 28}}};
    draws[count++] =
        (rmr_draw){.mode = RMR_FILL,
                   .color = {0, 0, 0, 1},
                   .mask = {bits[1], 30, 24, 4, {36, 86, 128, 28}}};
    draws[count++] = (rmr_draw){.path = {band, 5},
                                .mode = RMR_FILL,
                                .color = {.8, .1, .1, 1},
                                .erasers = covering,
                                .eraser_count = 1};
    draws[count++] = (rmr_draw){.path = {band, 4},
                                .mode = RMR_STROKE,
                                .color = {.1, .6, .1, .5},
                                .line_width = 6,
                                .cap = RMR_CAP_ROUND,
                                .join = RMR_JOIN_ROUND,
                                .erasers = covering,
                                .eraser_count = 1};
  }

  draws[count++] = (rmr_draw){.path = {half, 5},
                              .mode = RMR_FILL,
                              .color = {0, 0, 0, 1},
                              .erasers = leftward,
                              .eraser_count = 1,
                              .mask = {bits[2], 30, 24, 4, {36, 116, 128, 28}}};
  rmr_plan* plan = nullptr;
  OK(rmr_plan_create(draws, count, (rmr_rect){0, 0, 200, 200}, nullptr, &plan,
                     nullptr));
  return plan;
}

/* Page 1 of a PDF rendered by PDFium at size x size onto white. */
static uint8_t* erased_raster(rmr_buffer pdf, int size) {
  FPDF_DOCUMENT doc = FPDF_LoadMemDocument64(pdf.bytes, pdf.size, nullptr);
  CHECK(doc);
  FPDF_PAGE page = FPDF_LoadPage(doc, 0);
  CHECK(page);
  FPDF_BITMAP bm = FPDFBitmap_Create(size, size, 1);
  CHECK(bm);
  FPDFBitmap_FillRect(bm, 0, 0, size, size, 0xffffffff);
  FPDF_RenderPageBitmap(bm, page, 0, 0, size, size, 0, 0);
  CHECK(FPDFBitmap_GetStride(bm) == size * 4);
  uint8_t* pixels = malloc((size_t)size * (size_t)size * 4);
  CHECK(pixels);
  memcpy(pixels, FPDFBitmap_GetBuffer(bm), (size_t)size * (size_t)size * 4);
  FPDFBitmap_Destroy(bm);
  FPDF_ClosePage(page);
  FPDF_CloseDocument(doc);
  return pixels;
}

/* What an eraser takes away whole, and a grain mask with no contour, paint
 * nothing: Cairo's bitmap and PDF of the page are those of the page without
 * them — no faint outline where the edge of a mask's clip falls inside a
 * pixel, as at 2.37 pixels a unit and in PDFium's raster of the PDF. The
 * outlines stand off whole points: a PDF rasterizes an erased mask finer than
 * a point, and an edge within one of its pixels of a whole point keeps a
 * fringe of a few percent (rmr_cairo.c). */
static void erased_away(void) {
  rmr_plan* plans[2] = {erased_marks(false), erased_marks(true)};
  rmr_bitmap bitmaps[2] = {0};
  uint8_t* pages[2] = {0};

  for (size_t i = 0; i < 2; i++) {
    OK(rmr_linux_bitmap(plans[i], 2.37, (rmr_color){1, 1, 1, 1}, nullptr,
                        nullptr, nullptr, &bitmaps[i], nullptr));
    const rmr_plan* page[] = {plans[i]};
    rmr_buffer pdf = {0};
    OK(rmr_linux_pdf(page, 1, 1, nullptr, nullptr, nullptr, &pdf, nullptr));
    pages[i] = erased_raster(pdf, 400);
    rmr_buffer_free(&pdf);
  }

  CHECK(bitmaps[0].stride == bitmaps[1].stride &&
        bitmaps[0].height == bitmaps[1].height);
  CHECK(!memcmp(bitmaps[0].pixels, bitmaps[1].pixels,
                bitmaps[0].stride * bitmaps[0].height));
  CHECK(!memcmp(pages[0], pages[1], (size_t)400 * 400 * 4));

  for (size_t i = 0; i < 2; i++) {
    rmr_bitmap_free(&bitmaps[i]);
    free(pages[i]);
    rmr_plan_free(plans[i]);
  }
}

/* Runs the graphics, image, PDF source, overlay, rotation, navigation and
 * contour cases, with the PDF fixtures named by --pdf-fixtures when given. */
int main(int argc, char** argv) {
  argv = test_arguments(argc, argv);
  CHECK(argc == 1 || (argc == 3 && !strcmp(argv[1], "--pdf-fixtures")));

  graphics();
  erased_away();
  grain_options();
  images();
  pdf_source();
  streamed_overlays();
  selected_objects_case(false);
  selected_objects_case(true);
  selected_annotations();
  imported_actual_text(argc == 3 ? argv[2] : nullptr);
  rotations();
  navigation_test();
  contour_test();
  return 0;
}
