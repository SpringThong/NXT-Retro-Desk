/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — FreeType text. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#ifndef NXT_FONT_H
#define NXT_FONT_H
#include "gfx.h"

typedef enum { F_UI, F_SERIF, F_TECH, F_NUM, F_NUMI, F_PIXEL, F__N } FontId;
enum { T_TAB = 1, T_CENTER = 2, T_RIGHT = 4, T_ITALIC_SKEW = 8 };

typedef struct { FontId f; float px; int wght; float track; int flags; float lh; } TStyle;

int font_init(const char *dir);
float text_w(TStyle s, const char *str);
/* Draws one line; y is the top of a line box of height px*lh (CSS-like half-leading).
 * maxw > 0 truncates with an ellipsis. Returns the drawn width. */
float text_draw(Canvas *c, TStyle s, float x, float y, float maxw, uint32_t col, const char *str);
/* Wraps into at most `lines` lines; returns used height */
float text_wrap(Canvas *c, TStyle s, float x, float y, float w, int lines, uint32_t col, const char *str);
float font_ascent(TStyle s);
float text_base(TStyle s, float y);       /* baseline of a line box whose top is y */
float top_for_base(TStyle s, float base); /* inverse: line-box top for a baseline */
#endif
