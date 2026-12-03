/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — software renderer (ARGB8888). Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#ifndef NXT_GFX_H
#define NXT_GFX_H
#include <stdint.h>

typedef struct { int w, h; uint32_t *p; } Canvas;   /* stride == w */

#define A_(c) ((c) >> 24 & 255)
#define R_(c) ((c) >> 16 & 255)
#define G_(c) ((c) >> 8 & 255)
#define B_(c) ((c) & 255)
static inline uint32_t argb(int a, int r, int g, int b) { return (uint32_t)a << 24 | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
static inline uint32_t rgba(int r, int g, int b, float a) { int A = (int)(a * 255.f + .5f); if (A < 0) A = 0; if (A > 255) A = 255; return argb(A, r, g, b); }
static inline uint32_t hexa(uint32_t rgb, float a) { return rgba(R_(rgb), G_(rgb), B_(rgb), a); }
static inline uint32_t with_a(uint32_t c, float a) { return hexa(c & 0xffffff, a * A_(c) / 255.f); }
uint32_t mixc(uint32_t a, uint32_t b, float t);   /* linear mix incl. alpha */

Canvas *cv_new(int w, int h);
void cv_free(Canvas *c);
Canvas *cv_dup(const Canvas *c);

void g_clip(int x, int y, int w, int h);
void g_noclip(void);
void g_blit_pm(Canvas *dst,const Canvas *src,int x,int y);
void g_clear(Canvas *c, uint32_t col);
void g_fill(Canvas *c, float x, float y, float w, float h, uint32_t col);            /* alpha rect */
void g_vgrad(Canvas *c, float x, float y, float w, float h, uint32_t top, uint32_t bot);

/* Rounded rectangles (anti-aliased). Paint modes share one rasteriser. */
void g_rrect(Canvas *c, float x, float y, float w, float h, float r, uint32_t col);
void g_rrect_v(Canvas *c, float x, float y, float w, float h, float r, uint32_t top, uint32_t bot);
void g_rrect_h(Canvas *c, float x, float y, float w, float h, float r, uint32_t left, uint32_t right);
void g_rrect_stroke(Canvas *c, float x, float y, float w, float h, float r, float lw, uint32_t col);
void g_rrect_rim(Canvas *c, float x, float y, float w, float h, float r, float lw, uint32_t c1, uint32_t c2);
void g_glass(Canvas *c, const Canvas *blur, float x, float y, float w, float h, float r, uint32_t tint_a, uint32_t tint_b, float sat, float bright);
void g_radial(Canvas *c, float x, float y, float w, float h, float r, float cx, float cy, float rx, float ry, uint32_t col);
void g_shadow(Canvas *c, float x, float y, float w, float h, float r, float blur, float dy, uint32_t col);
void g_cut_corner(int on);   /* carbon theme: chamfered corners instead of round */

void g_circle(Canvas *c, float cx, float cy, float rad, uint32_t col);
void g_ring(Canvas *c, float cx, float cy, float rad, float lw, uint32_t col);
void g_line(Canvas *c, float x0, float y0, float x1, float y1, float lw, uint32_t col);
void g_chart(Canvas *c, float x, float y, float w, float h, const float *v, int n, int N, float lo, float hi, uint32_t col, float lw, float tgt, int grid);

/* Images */
void g_blit_mask(Canvas *c, const uint8_t *m, int mw, int mh, int x, int y, uint32_t col);
void g_image(Canvas *c, const Canvas *img, float x, float y, float w, float h, float r, float alpha);   /* cover-fit, rounded */
void g_image_cover(Canvas *c, const Canvas *img, float zoom, float ox, float oy);                     /* full screen, Ken Burns */
void g_copy(Canvas *dst, const Canvas *src);

/* Whole-canvas filters used to build backgrounds once */
void g_blur(Canvas *c, int radius);                       /* 3-pass box blur */
Canvas *g_blurred(const Canvas *src, int radius, int down);/* downscale → blur → upscale */
typedef struct { float bright, sat, hue, sepia, gray; } Filter;
void g_filter(Canvas *c, Filter f);
#endif
