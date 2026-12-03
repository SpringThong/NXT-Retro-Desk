/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — software renderer. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "gfx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static __thread int CX0, CY0, CX1 = 1 << 30, CY1 = 1 << 30, CUT;   /* per thread: the UI worker and the main thread draw at the same time */
void g_clip(int x, int y, int w, int h) { CX0 = x; CY0 = y; CX1 = x + w; CY1 = y + h; }
void g_noclip(void) { CX0 = CY0 = 0; CX1 = CY1 = 1 << 30; }
void g_cut_corner(int on) { CUT = on; }

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

uint32_t mixc(uint32_t a, uint32_t b, float t) {
	t = clampf(t, 0, 1);
	int aa = A_(a), ar = R_(a), ag = G_(a), ab = B_(a), ba = A_(b), br = R_(b), bg = G_(b), bb = B_(b);
	return argb((int)(aa + (ba - aa) * t + .5f), (int)(ar + (br - ar) * t + .5f), (int)(ag + (bg - ag) * t + .5f), (int)(ab + (bb - ab) * t + .5f));
}

Canvas *cv_new(int w, int h) {
	Canvas *c = calloc(1, sizeof(Canvas));
	if (!c) return NULL;
	c->w = w; c->h = h; c->p = calloc((size_t)w * h, 4);
	if (!c->p) { free(c); return NULL; }
	return c;
}
void cv_free(Canvas *c) { if (c) { free(c->p); free(c); } }
Canvas *cv_dup(const Canvas *s) { if(!s)return NULL; Canvas *c = cv_new(s->w, s->h); if (c) memcpy(c->p, s->p, (size_t)s->w * s->h * 4); return c; }
void g_copy(Canvas *d, const Canvas *s) { if (d->w == s->w && d->h == s->h) memcpy(d->p, s->p, (size_t)s->w * s->h * 4); }

/* d over by colour s with alpha a (0..256) — destination stays opaque */
static inline uint32_t over(uint32_t d, uint32_t s, int a) {
	if (a <= 0) return d;
	if (a >= 256) return s | 0xff000000u;
	int ia = 256 - a;
	uint32_t rb = ((((d & 0xff00ff) * ia) + ((s & 0xff00ff) * a)) >> 8) & 0xff00ff;
	uint32_t g = ((((d & 0x00ff00) * ia) + ((s & 0x00ff00) * a)) >> 8) & 0x00ff00;
	uint32_t al = (((d >> 24) * ia) + 255u * a) >> 8;   /* premultiplied source-over: keeps transparent layers correct */
	return (al << 24) | rb | g;
}
static inline void put(Canvas *c, int x, int y, uint32_t col, float cov) {
	if (x < CX0 || y < CY0 || x >= CX1 || y >= CY1 || x < 0 || y < 0 || x >= c->w || y >= c->h) return;
	int a = (int)(A_(col) * cov * 256.f / 255.f + .5f);
	uint32_t *p = &c->p[y * c->w + x];
	*p = over(*p, col, a);
}

void g_clear(Canvas *c, uint32_t col) { for (int i = 0; i < c->w * c->h; i++) c->p[i] = col; }   /* 0 = fully transparent layer */

static void bounds(Canvas *c, float x, float y, float w, float h, int *x0, int *y0, int *x1, int *y1) {
	*x0 = clampi((int)floorf(x), 0, c->w); *y0 = clampi((int)floorf(y), 0, c->h);
	*x1 = clampi((int)ceilf(x + w), 0, c->w); *y1 = clampi((int)ceilf(y + h), 0, c->h);
	if (*x0 < CX0) *x0 = CX0; if (*y0 < CY0) *y0 = CY0;
	if (*x1 > CX1) *x1 = CX1; if (*y1 > CY1) *y1 = CY1;
}

void g_fill(Canvas *c, float x, float y, float w, float h, uint32_t col) {
	int x0, y0, x1, y1; bounds(c, x, y, w, h, &x0, &y0, &x1, &y1);
	int a = A_(col) * 256 / 255;
	for (int j = y0; j < y1; j++) { uint32_t *r = &c->p[j * c->w]; for (int i = x0; i < x1; i++) r[i] = over(r[i], col, a); }
}
void g_vgrad(Canvas *c, float x, float y, float w, float h, uint32_t top, uint32_t bot) {
	int x0, y0, x1, y1; bounds(c, x, y, w, h, &x0, &y0, &x1, &y1);
	for (int j = y0; j < y1; j++) {
		uint32_t col = mixc(top, bot, h > 1 ? (j - y) / h : 0); int a = A_(col) * 256 / 255;
		if (!a) continue;
		uint32_t *r = &c->p[j * c->w];
		for (int i = x0; i < x1; i++) r[i] = over(r[i], col, a);
	}
}

/* ---------- rounded rectangle rasteriser with paint modes ---------- */
enum { P_SOLID, P_VGRAD, P_HGRAD, P_GLASS, P_RADIAL, P_RIM, P_STROKE, P_SHADOW };
typedef struct {
	int mode; uint32_t c0, c1; const Canvas *src; float sat, bright;
	float cx, cy, rx, ry, lw, blur;
} Paint;

static float sdf(float px, float py, float x, float y, float w, float h, float r) {
	if (CUT) {
		float u = px - x, v = py - y, c = r;
		float dr = fmaxf(fabsf(px - (x + w * .5f)) - w * .5f, fabsf(py - (y + h * .5f)) - h * .5f);
		float dtr = ((u - v) - (w - c)) * .70710678f, dbl = ((v - u) - (h - c)) * .70710678f;
		return fmaxf(dr, fmaxf(dtr, dbl));
	}
	float hw = w * .5f, hh = h * .5f;
	if (r > hw) r = hw; if (r > hh) r = hh;
	float qx = fabsf(px - (x + hw)) - (hw - r), qy = fabsf(py - (y + hh)) - (hh - r);
	float ox = fmaxf(qx, 0), oy = fmaxf(qy, 0);
	return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - r;
}

static inline uint32_t adjust(uint32_t s, float sat, float bright) {
	if (sat == 1 && bright == 1) return s;
	float r = R_(s), g = G_(s), b = B_(s), l = .2126f * r + .7152f * g + .0722f * b;
	r = (l + (r - l) * sat) * bright; g = (l + (g - l) * sat) * bright; b = (l + (b - l) * sat) * bright;
	return argb(255, clampi((int)r, 0, 255), clampi((int)g, 0, 255), clampi((int)b, 0, 255));
}

static void shade(Canvas *c, Paint *P, int i, int j, float x, float y, float w, float h, float cov) {
	if (cov <= 0) return;
	uint32_t col;
	switch (P->mode) {
	case P_SOLID: case P_STROKE: case P_SHADOW: col = P->c0; break;
	case P_VGRAD: col = mixc(P->c0, P->c1, (j + .5f - y) / h); break;
	case P_HGRAD: col = mixc(P->c0, P->c1, (i + .5f - x) / w); break;
	case P_GLASS: {
		uint32_t *d = &c->p[j * c->w + i];
		uint32_t s = adjust(P->src ? P->src->p[j * P->src->w + i] : *d, P->sat, P->bright);
		float t = clampf(((i - x) / w) * .5f + ((j - y) / h) * .866f, 0, 1.366f) / 1.366f;
		uint32_t tint = mixc(P->c0, P->c1, t);
		s = over(s | 0xff000000u, tint, A_(tint) * 256 / 255);
		*d = over(*d, s, (int)(cov * 256));
		return;
	}
	case P_RADIAL: {
		float dx = (i + .5f - P->cx) / P->rx, dy = (j + .5f - P->cy) / P->ry, k = 1 - sqrtf(dx * dx + dy * dy);
		if (k <= 0) return;
		col = with_a(P->c0, k);
		break;
	}
	case P_RIM: {
		float t = clampf(((i + .5f - x) / w + (j + .5f - y) / h) * .5f, 0, 1);
		uint32_t z = P->c1 & 0xffffff;
		if (t < .32f) col = mixc(P->c0, P->c1, t / .32f);
		else if (t < .52f) col = mixc(P->c1, z, (t - .32f) / .2f);
		else if (t < .78f) col = mixc(z, P->c1, (t - .52f) / .26f);
		else col = mixc(P->c1, P->c0, (t - .78f) / .22f);
		break;
	}
	default: col = P->c0;
	}
	put(c, i, j, col, cov);
}

static void raster(Canvas *c, float x, float y, float w, float h, float r, Paint *P) {
	if (w <= 0 || h <= 0) return;
	float pad = P->mode == P_SHADOW ? P->blur + 1 : 1;
	int x0, y0, x1, y1; bounds(c, x - pad, y - pad + (P->mode == P_SHADOW ? P->ry : 0), w + 2 * pad, h + 2 * pad, &x0, &y0, &x1, &y1);
	float sy = P->mode == P_SHADOW ? P->ry : 0;
	for (int j = y0; j < y1; j++) {
		float py = j + .5f;
		int straight = !CUT && P->mode != P_SHADOW && P->mode != P_STROKE && P->mode != P_RIM && py > y + r + 1 && py < y + h - r - 1;
        int inside_l=(int)ceilf(x+r+P->lw+2),inside_r=(int)floorf(x+w-r-P->lw-2);
        int edge_only=!CUT&&(P->mode==P_STROKE||P->mode==P_RIM)&&py>y+P->lw+2&&py<y+h-P->lw-2;
		for (int i = x0; i < x1; i++) {
            if(edge_only&&i>=inside_l&&i<inside_r){i=inside_r-1;continue;}
			float px = i + .5f, cov;
			if (straight && px > x + 1 && px < x + w - 1) cov = 1;
			else {
				float d = sdf(px, py - sy, x, y, w, h, r);
				if (P->mode == P_SHADOW) { float t = clampf((d + P->blur) / (2 * P->blur), 0, 1); cov = 1 - t * t * (3 - 2 * t); }
				else if (P->mode == P_STROKE || P->mode == P_RIM) cov = clampf(.5f - (fabsf(d + P->lw * .5f) - P->lw * .5f), 0, 1);
				else cov = clampf(.5f - d, 0, 1);
			}
			shade(c, P, i, j, x, y, w, h, cov);
		}
	}
}

void g_rrect(Canvas *c, float x, float y, float w, float h, float r, uint32_t col) { if (!A_(col)) return; Paint P = {P_SOLID, col}; raster(c, x, y, w, h, r, &P); }
void g_rrect_v(Canvas *c, float x, float y, float w, float h, float r, uint32_t t, uint32_t b) { Paint P = {P_VGRAD, t, b}; raster(c, x, y, w, h, r, &P); }
void g_rrect_h(Canvas *c, float x, float y, float w, float h, float r, uint32_t l, uint32_t rr) { Paint P = {P_HGRAD, l, rr}; raster(c, x, y, w, h, r, &P); }
void g_rrect_stroke(Canvas *c, float x, float y, float w, float h, float r, float lw, uint32_t col) { if (!A_(col)) return; Paint P = {P_STROKE, col}; P.lw = lw; raster(c, x, y, w, h, r, &P); }
void g_rrect_rim(Canvas *c, float x, float y, float w, float h, float r, float lw, uint32_t c1, uint32_t c2) { Paint P = {P_RIM, c1, c2}; P.lw = lw; raster(c, x, y, w, h, r, &P); }
void g_glass(Canvas *c, const Canvas *bl, float x, float y, float w, float h, float r, uint32_t ta, uint32_t tb, float sat, float bright) {
	Paint P = {P_GLASS, ta, tb, bl, sat, bright}; raster(c, x, y, w, h, r, &P);
}
void g_radial(Canvas *c, float x, float y, float w, float h, float r, float cx, float cy, float rx, float ry, uint32_t col) {
	Paint P = {P_RADIAL, col}; P.cx = cx; P.cy = cy; P.rx = rx; P.ry = ry; raster(c, x, y, w, h, r, &P);
}
void g_shadow(Canvas *c, float x, float y, float w, float h, float r, float blur, float dy, uint32_t col) {
	if (!A_(col) || blur <= 0) return; Paint P = {P_SHADOW, col}; P.blur = blur; P.ry = dy; raster(c, x, y, w, h, r, &P);
}

/* ---------- circles, lines, charts ---------- */
void g_circle(Canvas *c, float cx, float cy, float rad, uint32_t col) {
	int x0, y0, x1, y1; bounds(c, cx - rad - 1, cy - rad - 1, rad * 2 + 2, rad * 2 + 2, &x0, &y0, &x1, &y1);
	for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
		float dx = i + .5f - cx, dy = j + .5f - cy, d = sqrtf(dx * dx + dy * dy) - rad;
		if (d < .5f) put(c, i, j, col, clampf(.5f - d, 0, 1));
	}
}
void g_ring(Canvas *c, float cx, float cy, float rad, float lw, uint32_t col) {
	int x0, y0, x1, y1; float o = rad + lw; bounds(c, cx - o - 1, cy - o - 1, o * 2 + 2, o * 2 + 2, &x0, &y0, &x1, &y1);
	for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
		float dx = i + .5f - cx, dy = j + .5f - cy, d = fabsf(sqrtf(dx * dx + dy * dy) - rad) - lw * .5f;
		if (d < .5f) put(c, i, j, col, clampf(.5f - d, 0, 1));
	}
}
void g_line(Canvas *c, float ax, float ay, float bx, float by, float lw, uint32_t col) {
	float hw = lw * .5f;
	int x0, y0, x1, y1; bounds(c, fminf(ax, bx) - hw - 1, fminf(ay, by) - hw - 1, fabsf(bx - ax) + lw + 2, fabsf(by - ay) + lw + 2, &x0, &y0, &x1, &y1);
	float vx = bx - ax, vy = by - ay, L = vx * vx + vy * vy;
	for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
		float px = i + .5f - ax, py = j + .5f - ay, t = L > 0 ? clampf((px * vx + py * vy) / L, 0, 1) : 0;
		float dx = px - vx * t, dy = py - vy * t, d = sqrtf(dx * dx + dy * dy) - hw;
		if (d < .5f) put(c, i, j, col, clampf(.5f - d, 0, 1));
	}
}
void g_chart(Canvas *c, float x, float y, float w, float h, const float *v, int n, int N, float lo, float hi, uint32_t col, float lw, float tgt, int grid) {
	if (grid) for (int k = 1; k <= 3; k++) g_fill(c, x, y + h * k / 4.f, w, 1, 0x12ffffff);
	if (n < 2 || hi <= lo) return;
	float pad = h * .05f;
#define YV(val) (y + h - pad - clampf(((val) - lo) / (hi - lo), 0, 1) * (h - 2 * pad))
#define XV(k) (x + ((N - n + (k)) / (float)(N - 1)) * w)
	if (tgt > 0) { float ty = YV(tgt); for (float dx = 0; dx < w; dx += 8) g_fill(c, x + dx, ty, 4, 1.2f, 0x4dffffff); }
	int i0 = (int)XV(0), i1 = (int)(x + w);
	for (int i = i0; i < i1; i++) {   /* area fill */
		float f = (i + .5f - x) / w * (N - 1) - (N - n); if (f < 0) continue;
		int k = (int)f; if (k >= n - 1) k = n - 2;
		float t = f - k, val = v[k] + (v[k + 1] - v[k]) * t, top = YV(val);
		for (int j = (int)top; j < (int)(y + h); j++) {
			float a = .38f * (1 - (j - top) / (y + h - top + 1));
			put(c, i, j, with_a(col, a), 1);
		}
	}
	for (int k = 0; k < n - 1; k++) g_line(c, XV(k), YV(v[k]), XV(k + 1), YV(v[k + 1]), lw, col);
#undef YV
#undef XV
}

/* ---------- images ---------- */
void g_blit_mask(Canvas *c, const uint8_t *m, int mw, int mh, int x, int y, uint32_t col) {
	int ca = A_(col);
	for (int j = 0; j < mh; j++) {
		int yy = y + j; if (yy < 0 || yy >= c->h || yy < CY0 || yy >= CY1) continue;
		for (int i = 0; i < mw; i++) {
			int xx = x + i, a = m[j * mw + i]; if (!a || xx < 0 || xx >= c->w || xx < CX0 || xx >= CX1) continue;
			uint32_t *p = &c->p[yy * c->w + xx]; *p = over(*p, col, (a * ca * 257) >> 16 ? (a * ca * 257 + 32768) >> 16 : 0);
		}
	}
}
static inline uint32_t bilinear(const Canvas *s, float fx, float fy) {
	if (fx < 0) fx = 0; if (fy < 0) fy = 0;
	int x0 = (int)fx, y0 = (int)fy; if (x0 >= s->w - 1) x0 = s->w - 2; if (y0 >= s->h - 1) y0 = s->h - 2; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
	int tx = (int)((fx - x0) * 256), ty = (int)((fy - y0) * 256); if (tx > 256) tx = 256; if (ty > 256) ty = 256;
	const uint32_t *r0 = &s->p[y0 * s->w + x0], *r1 = r0 + s->w;
	uint32_t a = over(r0[0], r0[1], tx), b = over(r1[0], r1[1], tx);
	return over(a, b, ty);
}
void g_image(Canvas *c, const Canvas *img, float x, float y, float w, float h, float r, float alpha) {
	if (!img || img->w < 2 || img->h < 2) return;
	float sc = fmaxf(w / img->w, h / img->h), ox = x + (w - img->w * sc) * .5f, oy = y + (h - img->h * sc) * .5f;
	int x0, y0, x1, y1; bounds(c, x, y, w, h, &x0, &y0, &x1, &y1);
	for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
		float d = sdf(i + .5f, j + .5f, x, y, w, h, r), cov = clampf(.5f - d, 0, 1) * alpha;
		if (cov <= 0) continue;
		uint32_t s = bilinear(img, (i + .5f - ox) / sc - .5f, (j + .5f - oy) / sc - .5f);
		uint32_t *p = &c->p[j * c->w + i]; *p = over(*p, s, (int)(cov * 256));
	}
}
void g_image_cover(Canvas *c, const Canvas *img, float zoom, float ox, float oy) {
	if (!img) return;
	float sc = fmaxf((float)c->w / img->w, (float)c->h / img->h) * zoom;
	float bx = (c->w - img->w * sc) * .5f + ox * c->w, by = (c->h - img->h * sc) * .5f + oy * c->h;
	if (sc == 1 && bx == 0 && by == 0 && img->w == c->w && img->h == c->h) { g_copy(c, img); return; }
	for (int j = 0; j < c->h; j++) {
		uint32_t *row = &c->p[j * c->w]; float fy = (j + .5f - by) / sc - .5f;
		for (int i = 0; i < c->w; i++) row[i] = bilinear(img, (i + .5f - bx) / sc - .5f, fy) | 0xff000000u;
	}
}

/* ---------- filters ---------- */
static void box_h(const uint32_t *s, uint32_t *d, int w, int h, int r) {
	for (int j = 0; j < h; j++) {
		const uint32_t *row = s + j * w; uint32_t *out = d + j * w; int sr = 0, sg = 0, sb = 0, n = 2 * r + 1;
		for (int k = -r; k <= r; k++) { uint32_t p = row[clampi(k, 0, w - 1)]; sr += R_(p); sg += G_(p); sb += B_(p); }
		for (int i = 0; i < w; i++) {
			out[i] = argb(255, sr / n, sg / n, sb / n);
			uint32_t a = row[clampi(i - r, 0, w - 1)], b = row[clampi(i + r + 1, 0, w - 1)];
			sr += R_(b) - R_(a); sg += G_(b) - G_(a); sb += B_(b) - B_(a);
		}
	}
}
static void transpose(const uint32_t *s, uint32_t *d, int w, int h) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) d[i * h + j] = s[j * w + i]; }
void g_blur(Canvas *c, int r) {
	if (r < 1) return;
	uint32_t *t = malloc((size_t)c->w * c->h * 4), *u = malloc((size_t)c->w * c->h * 4);
	if (!t || !u) { free(t); free(u); return; }
	for (int pass = 0; pass < 3; pass++) {
		box_h(c->p, t, c->w, c->h, r); transpose(t, u, c->w, c->h);
		box_h(u, t, c->h, c->w, r); transpose(t, c->p, c->h, c->w);
	}
	free(t); free(u);
}
Canvas *g_blurred(const Canvas *s, int radius, int down) {
	if (down < 1) down = 1;
	int sw = s->w / down, sh = s->h / down;
	Canvas *small = cv_new(sw, sh), *out = cv_new(s->w, s->h);
	if (!small || !out) { cv_free(small); cv_free(out); return NULL; }
	for (int j = 0; j < sh; j++) for (int i = 0; i < sw; i++) {
		int r = 0, g = 0, b = 0;
		for (int y = 0; y < down; y++) for (int x = 0; x < down; x++) { uint32_t p = s->p[(j * down + y) * s->w + i * down + x]; r += R_(p); g += G_(p); b += B_(p); }
		int n = down * down; small->p[j * sw + i] = argb(255, r / n, g / n, b / n);
	}
	g_blur(small, radius / down > 0 ? radius / down : 1);
	for (int j = 0; j < out->h; j++) for (int i = 0; i < out->w; i++) out->p[j * out->w + i] = bilinear(small, (i + .5f) / down - .5f, (j + .5f) / down - .5f);
	cv_free(small);
	return out;
}
void g_filter(Canvas *c, Filter f) {
	float m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, t[9], k[9];
#define MUL(A) do { for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) { t[a*3+b] = 0; for (int q = 0; q < 3; q++) t[a*3+b] += (A)[a*3+q] * m[q*3+b]; } memcpy(m, t, sizeof m); } while (0)
	if (f.gray > 0) { float g = f.gray; float G[9] = {.2126f + .7874f * (1 - g), .7152f - .7152f * (1 - g), .0722f - .0722f * (1 - g), .2126f - .2126f * (1 - g), .7152f + .2848f * (1 - g), .0722f - .0722f * (1 - g), .2126f - .2126f * (1 - g), .7152f - .7152f * (1 - g), .0722f + .9278f * (1 - g)}; MUL(G); }
	if (f.sepia > 0) { float s = f.sepia; float S[9] = {.393f + .607f * (1 - s), .769f - .769f * (1 - s), .189f - .189f * (1 - s), .349f - .349f * (1 - s), .686f + .314f * (1 - s), .168f - .168f * (1 - s), .272f - .272f * (1 - s), .534f - .534f * (1 - s), .131f + .869f * (1 - s)}; MUL(S); }
	if (f.sat > 0 && f.sat != 1) { float s = f.sat; float S[9] = {.2126f + .7874f * s, .7152f - .7152f * s, .0722f - .0722f * s, .2126f - .2126f * s, .7152f + .2848f * s, .0722f - .0722f * s, .2126f - .2126f * s, .7152f - .7152f * s, .0722f + .9278f * s}; MUL(S); }
	if (f.hue != 0) {
		float a = f.hue * 3.14159265f / 180, C = cosf(a), Sn = sinf(a);
		float H[9] = {.213f + C * .787f - Sn * .213f, .715f - C * .715f - Sn * .715f, .072f - C * .072f + Sn * .928f,
			.213f - C * .213f + Sn * .143f, .715f + C * .285f + Sn * .140f, .072f - C * .072f - Sn * .283f,
			.213f - C * .213f - Sn * .787f, .715f - C * .715f + Sn * .715f, .072f + C * .928f + Sn * .072f};
		MUL(H);
	}
	float br = f.bright > 0 ? f.bright : 1;
	for (int i = 0; i < 9; i++) k[i] = m[i] * br;
#undef MUL
	for (int i = 0; i < c->w * c->h; i++) {
		uint32_t p = c->p[i]; float r = R_(p), g = G_(p), b = B_(p);
		c->p[i] = argb(255, clampi((int)(k[0] * r + k[1] * g + k[2] * b), 0, 255), clampi((int)(k[3] * r + k[4] * g + k[5] * b), 0, 255), clampi((int)(k[6] * r + k[7] * g + k[8] * b), 0, 255));
	}
}

/* Cached transparent widgets are already premultiplied; blend without applying alpha twice. */
void g_blit_pm(Canvas *d,const Canvas *s,int x,int y) {
    int x0=0,y0=0,x1=s->w,y1=s->h;
    if(x<CX0)x0=CX0-x;if(y<CY0)y0=CY0-y;if(x<0&&-x>x0)x0=-x;if(y<0&&-y>y0)y0=-y;
    if(x+x1>d->w)x1=d->w-x;if(y+y1>d->h)y1=d->h-y;if(x+x1>CX1)x1=CX1-x;if(y+y1>CY1)y1=CY1-y;
    for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){
        uint32_t v=s->p[j*s->w+i];unsigned a=A_(v);if(!a)continue;uint32_t *to=&d->p[(y+j)*d->w+x+i];
        if(a==255){*to=v;continue;}unsigned ia=255-a;
        unsigned rr=R_(v)+(R_(*to)*ia+127)/255,gg=G_(v)+(G_(*to)*ia+127)/255,bb=B_(v)+(B_(*to)*ia+127)/255,aa=a+(A_(*to)*ia+127)/255;
        *to=argb(aa,rr>255?255:rr,gg>255?255:gg,bb>255?255:bb);
    }
}
