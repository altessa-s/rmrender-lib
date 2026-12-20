/* Copyright 2026 ALTESSA SOLUTIONS INC.
 * Use of this source code is governed by an MIT-style license that can be
 * found in the LICENSE file. */

#ifndef RMR_TEXT_METRICS_CASES_H
#define RMR_TEXT_METRICS_CASES_H
/* The texts whose metrics the probe records. */
static const char* const metric_texts[] = {
    "Hello world",  "AVATAR office ffi", "Привет мир", "مرحبا بالعالم",
    "שלום עולם",    "日本語 한국어",     "नमस्ते दुनिया", "ไทย",
    "A combining é"};
/* The font sizes whose metrics the probe records. */
static const double metric_sizes[] = {32, 36, 46, 64};

#endif
