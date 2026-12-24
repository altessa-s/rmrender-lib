/* Copyright 2026 ALTESSA SOLUTIONS INC.
 * Use of this source code is governed by an MIT-style license that can be
 * found in the LICENSE file. */

#include <rmrender/rmlines.h>

#include "test.h"
#ifdef RMRENDER_TEST_APPLE
#include <rmrender/apple.h>
#endif

/* Content bounds of a page on a 100x200 canvas for the given ink edge and
 * margin. */
static rmr_rect bounds(rm_page* p, rmr_ink_edge edge, double margin) {
  rmr_rect b;
  OK(rmr_lines_content_bounds(p, 100, 200, edge, margin, nullptr, &b, nullptr));
  return b;
}

/* Fails the test unless b matches the rectangle (x, y, w, h) within 1e-8. */
static void equal(rmr_rect b, double x, double y, double w, double h) {
  CHECK(fabs(b.x - x) < 1e-8 && fabs(b.y - y) < 1e-8 &&
        fabs(b.width - w) < 1e-8 && fabs(b.height - h) < 1e-8);
}

/* Pins rmr_lines_content_bounds for an empty page and for strokes at each ink
 * edge and margin. */
int main(void) {
  rm_page page = {0};
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 200);

  rm_stroke_point points[] = {{.y = 240, .width = 40}, {.y = 240, .width = 40}};
  rm_stroke stroke = {
      .tool = RM_TOOL_FINELINER_2, .points = points, .point_count = 1};
  page.strokes = &stroke;
  page.stroke_count = 1;
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -50, 0, 100, 200);
  stroke.point_count = 2;
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -50, 0, 100, 200);

  for (int i = 0; i < 2; i++) {
    rm_stroke_point bad = i ? (rm_stroke_point){.width = -1}
                            : (rm_stroke_point){.x = INFINITY, .y = INFINITY};
    rm_stroke_point pair[] = {bad, bad};
    stroke.points = pair;
    rmr_rect box;
    CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_UNCUT, 0, nullptr,
                                   &box, nullptr) == RMR_ERR_INVALID_ARGUMENT);
    rmr_plan* plan = nullptr;
    CHECK(rmr_lines_plan(&stroke, 1, (rmr_rect){0, 0, 100, 200}, nullptr, &plan,
                         nullptr) == RMR_ERR_INVALID_ARGUMENT);
  }

  stroke.points = points;
  points[1].x = -.01f;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 200);
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -50, 0, 100, 292);

  points[1].y = 100;
  points[0].y = 247;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 200);

  points[0].y = 248;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 300);

  points[0].x = 80;
  points[0].y = 100;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -100, 0, 200, 200);

  points[0].x = 2000;
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -100, 0, 200, 200);

  points[0].x = 50;
  points[0].y = 200;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 200);
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -50, 0, 105, 205);

  points[0].x = 80;
  points[0].y = 240;
  equal(bounds(&page, RMR_EDGE_CENTRELINE, 20), -50, 0, 150, 260);

  points[0].x = 0;
  points[0].y = -10;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, -15, 100, 215);

  stroke.tool = RM_TOOL_ERASER;
  points[0].x = 10000;
  points[0].y = 10000;
  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -50, 0, 100, 200);

  stroke.tool = RM_TOOL_ERASER_AREA;
  equal(bounds(&page, RMR_EDGE_UNCUT, 0), -50, 0, 100, 200);

  stroke.tool = (rm_pen_tool)22;
  points[0].x = 120;
  points[0].y = 20;
  equal(bounds(&page, RMR_EDGE_CENTRELINE, 0), -50, 0, 100, 200);

  page.stroke_count = 0;
  rm_page_image image = {
      .vertices = {
          {-80, 0, 0, 0}, {80, 0, 1, 0}, {80, 300, 1, 1}, {-80, 300, 0, 1}}};
  page.images = &image;
  page.image_count = 1;

  equal(bounds(&page, RMR_EDGE_RIBBON, 0), -100, 0, 200, 347);
  equal(bounds(&page, RMR_EDGE_CENTRELINE, 10), -90, 0, 180, 310);

  rmr_limits l = rmr_limits_default();
  l.maximum_points = 3;
  rmr_rect out = {1, 2, 3, 4};
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, &l, &out,
                                 nullptr) == RMR_ERR_LIMIT);
  equal(out, 1, 2, 3, 4);

  image.has_anchor = true;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, nullptr,
                                 &out, nullptr) == RMR_ERR_UNSUPPORTED);

  image.has_anchor = false;
  page.has_text = true;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, nullptr,
                                 &out, nullptr) == RMR_ERR_UNSUPPORTED);

  page.has_text = false;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 1, nullptr,
                                 &out, nullptr) == RMR_ERR_INVALID_ARGUMENT);

  l = rmr_limits_default();
  l.maximum_coordinate = 320;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, &l, &out,
                                 nullptr) == RMR_ERR_LIMIT);

  page.image_count = 0;
  page.stroke_count = 1;
  stroke.tool = RM_TOOL_FINELINER_2;
  points[0].x = 0;
  points[0].y = 300;
  rmr_plan* p = nullptr;
  OK(rmr_lines_page_plan(&page, 100, 200, RMR_EDGE_UNCUT, 0, nullptr, nullptr,
                         nullptr, nullptr, &p, nullptr));
  equal(rmr_plan_viewport(p), -50, 0, 100, 352);
  rmr_plan_free(p);

  stroke.has_anchor = true;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, nullptr,
                                 &out, nullptr) == RMR_ERR_UNSUPPORTED);

  stroke.has_anchor = false;
  points[0].x = NAN;
  CHECK(rmr_lines_content_bounds(&page, 100, 200, RMR_EDGE_RIBBON, 0, nullptr,
                                 &out, nullptr) == RMR_ERR_INVALID_ARGUMENT);

#ifdef RMRENDER_TEST_APPLE
  rm_stroke_point lower[] = {{.x = -10, .y = 240, .width = 40},
                             {.x = 10, .y = 240, .width = 40}};
  stroke.points = lower;
  stroke.point_count = 2;
  OK(rmr_lines_page_plan(&page, 100, 200, RMR_EDGE_UNCUT, 0, nullptr, nullptr,
                         nullptr, nullptr, &p, nullptr));
  rmr_bitmap bitmap = {0};
  OK(rmr_apple_bitmap(p, 1, (rmr_color){0}, nullptr, nullptr, nullptr, &bitmap,
                      nullptr));
  CHECK(bitmap.width == 100 && bitmap.height == 292);
  CHECK(bitmap.pixels[240 * bitmap.stride + 50 * 4 + 3] == 255);
  CHECK(bitmap.pixels[280 * bitmap.stride + 50 * 4 + 3] == 0);
  rmr_bitmap_free(&bitmap);

  rmr_plan_free(p);
  OK(rmr_lines_page_plan(&page, 100, 200, RMR_EDGE_RIBBON, 0, nullptr, nullptr,
                         nullptr, nullptr, &p, nullptr));
  OK(rmr_apple_bitmap(p, 1, (rmr_color){0}, nullptr, nullptr, nullptr, &bitmap,
                      nullptr));
  CHECK(bitmap.width == 100 && bitmap.height == 200);

  for (size_t y = 0; y < bitmap.height; y++)

    for (size_t x = 0; x < bitmap.width; x++)
      CHECK(bitmap.pixels[y * bitmap.stride + x * 4 + 3] == 0);

  rmr_bitmap_free(&bitmap);
  rmr_plan_free(p);
#endif

  /* Ink far below the first screen of a long Paper Pro page, as Loam tests
     with content at least 6480 units tall: the whole page grows down to it
     and the ink is drawn at its place at the bottom. */
  rm_stroke_point deep[] = {{.x = -100, .y = 7000, .width = 40},
                            {.x = 100, .y = 7000, .width = 40}};
  stroke.points = deep;
  stroke.point_count = 2;
  OK(rmr_lines_page_plan(&page, 1620, 2160, RMR_EDGE_UNCUT, 0, nullptr, nullptr,
                         nullptr, nullptr, &p, nullptr));
  rmr_rect deep_view = rmr_plan_viewport(p);
  CHECK(deep_view.y == 0 && deep_view.height > 7000 &&
        deep_view.height < 7100 && deep_view.width == 1620);
#ifdef RMRENDER_TEST_APPLE
  OK(rmr_apple_bitmap(p, 0.25, (rmr_color){0}, nullptr, nullptr, nullptr,
                      &bitmap, nullptr));
  CHECK(bitmap.width == 405 && bitmap.height > 1750);
  CHECK(bitmap.pixels[1750 * bitmap.stride + 202 * 4 + 3] == 255);

  for (size_t y = 0; y < 1700; y++)

    for (size_t x = 0; x < bitmap.width; x++)
      CHECK(bitmap.pixels[y * bitmap.stride + x * 4 + 3] == 0);

  rmr_bitmap_free(&bitmap);
#endif
  rmr_plan_free(p);

  puts("page growth modes, thresholds, limits and plan integration passed");
}
