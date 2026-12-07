/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — clock digits on the GPU.
 * The software pass draws a clock face once a minute (tubes, panels, dates);
 * the digits that change every second are sprites drawn by the compositor at
 * frame rate: flip cards that really flip, nixie digits that cross-fade, LCD
 * and LED digits, the lit ticks of the ring. No full-screen redraw or texture
 * upload every second, so the clock stays smooth while it ticks.
 *
 * Threads: glyph canvases are built by the UI worker (FreeType is not thread
 * safe, the worker owns the fonts) and handed over through an atomic slot; the
 * main thread uploads them to textures and frees the set it replaces. The
 * layout ("plan") is committed together with the UI texture it belongs to.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------- glyph sets ---------- */
#define GS_MAX 48
typedef struct { char key[200]; int n; Canvas *c[GS_MAX]; PTex *t[GS_MAX]; int w[GS_MAX], h[GS_MAX]; } GSet;
enum { GS_A, GS_B, GS_N };
static _Atomic(GSet *) pending[GS_N];
static GSet *live[GS_N];
static char built[GS_N][200]; static atomic_int epoch; static int epoch_seen;

static void gs_free(GSet *s) { if (!s) return; for (int i = 0; i < s->n; i++) { tex_free(s->t[i]); cv_free(s->c[i]); } free(s); }
/* worker: a new empty set when `key` is not what this slot holds */
static GSet *gs_begin(int slot, const char *key) {
	int e = atomic_load(&epoch); if (e != epoch_seen) { epoch_seen = e; memset(built, 0, sizeof built); }
	if (!strcmp(built[slot], key)) return NULL;
	GSet *s = calloc(1, sizeof *s); if (s) snprintf(s->key, sizeof s->key, "%s", key);
	return s;
}
static void gs_add(GSet *s, Canvas *c) { if (s->n < GS_MAX) { s->c[s->n] = c; s->w[s->n] = c ? c->w : 0; s->h[s->n] = c ? c->h : 0; s->n++; } else cv_free(c); }
static void gs_publish(int slot, GSet *s) {
	snprintf(built[slot], sizeof built[slot], "%s", s->key);
	GSet *old = atomic_exchange(&pending[slot], s); gs_free(old);   /* never uploaded: canvases only */
}
/* main thread: the newest set, uploaded */
static GSet *gs_get(int slot) {
	GSet *p = atomic_exchange(&pending[slot], NULL);
	if (p) {
		for (int i = 0; i < p->n; i++) if (p->c[i]) { p->t[i] = tex_new(p->w[i], p->h[i]); tex_upload(p->t[i], p->c[i], 0, 0); cv_free(p->c[i]); p->c[i] = NULL; }
		gs_free(live[slot]); live[slot] = p;
	}
	return live[slot];
}
void clock_gpu_free(void) {
	for (int i = 0; i < GS_N; i++) { gs_free(live[i]); live[i] = NULL; gs_free(atomic_exchange(&pending[i], NULL)); }
	atomic_fetch_add(&epoch, 1);
}

/* ---------- layout, committed with the UI texture ---------- */
typedef struct { int face; float x[8], y[8], w, h, w2, h2, a, b, c, r; uint32_t col; } CPlan;
static CPlan plan_w = {.face = -1}, plan = {.face = -1};
void clock_plan_begin(void) { plan_w.face = -1; }
void clock_plan_commit(bool on) { plan = plan_w; if (!on) plan.face = -1; }

/* ---------- glyph helpers (worker) ---------- */
static Canvas *blank(float w, float h) { Canvas *c = cv_new((int)ceilf(w), (int)ceilf(h)); if (c) g_clear(c, 0); return c; }
/* top of the line box that puts the digits' optical centre at `mid` */
static float digit_top(TStyle s, float mid) { return top_for_base(s, mid + s.px * .36f); }
/* soft light around text: rendered white, blurred, then tinted into dst */
static void glow(Canvas *dst, TStyle s, float x, float y, const char *str, int blur, uint32_t col) {
	Canvas *g = cv_new(dst->w, dst->h); if (!g) return; g_clear(g, 0);
	text_draw(g, s, x, y, 0, 0xffffffff, str); if (blur > 0) g_blur(g, blur);
	uint8_t *m = malloc((size_t)g->w * g->h);
	if (m) { for (int i = 0; i < g->w * g->h; i++) m[i] = (uint8_t)R_(g->p[i]); g_blit_mask(dst, m, g->w, g->h, 0, 0, col); free(m); }
	cv_free(g);
}
static void center_text(Canvas *c, TStyle s, float cx, float y, uint32_t col, const char *str) { s.flags = (s.flags & ~T_RIGHT) | T_CENTER; text_draw(c, s, cx, y, 0, col, str); }

/* ======================= Flip cards ======================= */
/* set: [0] top half background, [1] bottom half, [2..11] digit tops, [12..21] digit bottoms */
static void flip_build(int slot, float cw, float ch, float sw) {
	char key[200]; snprintf(key, sizeof key, "flip|%.1f|%.1f|%.1f", cw, ch, sw);
	GSet *s = gs_begin(slot, key); if (!s) return;
	g_noclip();
	float half = ch / 2, r = cw * .075f;
	Canvas *top = blank(cw, half), *bot = blank(cw, half);
	if (top) {
		Canvas *full = blank(cw, ch);
		g_rrect_v(full, 0, 0, cw, ch, r, 0xff2b3542, 0xff1f2730);
		g_fill(full, r, 1, cw - 2 * r, 1, rgba(255, 255, 255, .10f));
		for (int j = 0; j < (int)half; j++) memcpy(top->p + j * top->w, full->p + j * full->w, 4 * (size_t)top->w);
		g_fill(top, 0, half - 3, cw, 3, rgba(0, 0, 0, .28f));
		cv_free(full);
	}
	if (bot) {
		Canvas *full = blank(cw, ch);
		g_rrect_v(full, 0, 0, cw, ch, r, 0xff222a34, 0xff181e26);
		for (int j = 0; j < (int)half; j++) memcpy(bot->p + j * bot->w, full->p + ((int)ch - (int)half + j) * full->w, 4 * (size_t)bot->w);
		g_fill(bot, 0, 0, cw, 2, rgba(255, 255, 255, .05f));
		cv_free(full);
	}
	gs_add(s, top); gs_add(s, bot);
	TStyle ts = sty(F_UI, ch * .74f / CQ, 600); ts.lh = 1; ts.track = -.02f;
	Canvas *dig[10];
	for (int d = 0; d < 10; d++) {
		char b[2] = {(char)('0' + d), 0}; dig[d] = blank(sw, ch);
		if (dig[d]) { float y = digit_top(ts, ch / 2); center_text(dig[d], ts, sw / 2, y, 0xffeef2f7, b); }
	}
	for (int part = 0; part < 2; part++)
		for (int d = 0; d < 10; d++) {
			Canvas *h = blank(sw, half);
			if (h && dig[d]) for (int j = 0; j < h->h; j++) memcpy(h->p + j * h->w, dig[d]->p + (j + (part ? (int)ch - h->h : 0)) * dig[d]->w, 4 * (size_t)h->w);
			if (h && part) for (int i = 0; i < h->w * h->h; i++) { uint32_t v = h->p[i]; if (v) h->p[i] = argb(A_(v), R_(v) * 228 / 255, (v >> 8 & 255) * 232 / 255, (v & 255) * 238 / 255); }
			gs_add(s, h);
		}
	for (int d = 0; d < 10; d++) cv_free(dig[d]);
	gs_publish(slot, s);
}
/* hh card at (x0,y0), mm at (x1,y1): cw×ch; seconds at (x2,y2): sw×sh */
void cg_flip(float x0, float y0, float x1, float y1, float cw, float ch, float x2, float y2, float sw, float sh) {
	flip_build(GS_A, cw, ch, cw * .44f); flip_build(GS_B, sw, sh, sw * .44f);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = 2;
	p->x[0] = x0; p->y[0] = y0; p->x[1] = x1; p->y[1] = y1; p->x[2] = x2; p->y[2] = y2;
	p->w = cw; p->h = ch; p->w2 = sw; p->h2 = sh;
}

/* ======================= Nixie ======================= */
/* digits share one geometry with the unlit cathodes the software pass draws */
void nixie_geom(float tw, float th, TStyle *s, float *ty) {
	*s = sty(F_UI, th * .66f / CQ, 300); s->lh = 1; s->flags = T_CENTER;
	*ty = digit_top(*s, th * .52f);
}
/* set: [0..9] lit digits (tube sized), [10] mesh + glass in front, [11] neon dot */
static void nixie_build(float tw, float th, float dot) {
	char key[200]; snprintf(key, sizeof key, "nixie|%.1f|%.1f|%.1f", tw, th, dot);
	GSet *s = gs_begin(GS_A, key); if (!s) return;
	g_noclip();
	TStyle ds; float ty; nixie_geom(tw, th, &ds, &ty);
	for (int d = 0; d < 10; d++) {
		Canvas *c = blank(tw, th); char b[2] = {(char)('0' + d), 0};
		if (c) {
			TStyle g = ds; g.flags = 0; float dw = text_w(g, b), gx = tw / 2 - dw / 2;
			glow(c, g, gx, ty, b, (int)(tw * .16f), rgba(255, 96, 16, .60f));
			glow(c, g, gx, ty, b, (int)(tw * .05f) + 1, rgba(255, 140, 50, .95f));
			text_draw(c, g, gx, ty, 0, 0xffffe2b8, b);
		}
		gs_add(s, c);
	}
	Canvas *m = blank(tw, th);
	if (m) {   /* anode mesh and the glass highlight sit in front of the digit */
		float r = tw * .46f, step = tw / 8.5f;
		for (float yy = r * .7f; yy < th - tw * .2f; yy += step * .9f) g_line(m, tw * .14f, yy, tw * .86f, yy, 1, rgba(190, 160, 130, .10f));
		for (float xx = tw * .14f; xx <= tw * .86f + 1; xx += step) g_line(m, xx, r * .7f, xx, th - tw * .2f, 1, rgba(190, 160, 130, .10f));
		g_rrect_v(m, tw * .12f, th * .06f, tw * .13f, th * .62f, tw * .065f, rgba(255, 255, 255, .16f), rgba(255, 255, 255, 0));
	}
	gs_add(s, m);
	Canvas *dc = blank(dot * 8, dot * 8);
	if (dc) { g_radial(dc, 0, 0, dot * 8, dot * 8, 0, dot * 4, dot * 4, dot * 4, dot * 4, rgba(255, 100, 20, .55f)); g_circle(dc, dot * 4, dot * 4, dot, 0xffffcf8a); }
	gs_add(s, dc);
	gs_publish(GS_A, s);
}
void cg_nixie(const float *tx, float ty, float tw, float th, float sep0, float sep1, float dy0, float dy1, float dot) {
	nixie_build(tw, th, dot);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = 7;
	for (int i = 0; i < 6; i++) p->x[i] = tx[i];
	p->y[0] = ty; p->w = tw; p->h = th; p->x[6] = sep0; p->x[7] = sep1; p->y[1] = dy0; p->y[2] = dy1; p->r = dot;
}

/* ======================= Seven segments (LCD) ======================= */
static const unsigned char SEGS[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
/* one segment: a thick slanted bar with rounded ends */
static void seg_bar(Canvas *c, float x0, float y0, float x1, float y1, float t, float slant, float cy, uint32_t col) {
	float ax = x0 + (cy - y0) * slant, bx = x1 + (cy - y1) * slant, len = hypotf(bx - ax, y1 - y0); if (len < 1) return;
	float ux = (bx - ax) / len, uy = (y1 - y0) / len, in = t * .32f;
	g_line(c, ax + ux * in, y0 + uy * in, bx - ux * in, y1 - uy * in, t, col);
}
void seg_glyph(Canvas *c, float x, float y, float w, float h, float t, float slant, int d, uint32_t col) {
	float g = t * .62f, l = x + t / 2, r = x + w - t / 2, top = y + t / 2, mid = y + h / 2, bot = y + h - t / 2, cy = y + h / 2;
	float P[7][4] = {{l + g, top, r - g, top}, {r, top + g, r, mid - g}, {r, mid + g, r, bot - g}, {l + g, bot, r - g, bot}, {l, mid + g, l, bot - g}, {l, top + g, l, mid - g}, {l + g, mid, r - g, mid}};
	unsigned m = d >= 0 && d <= 9 ? SEGS[d] : d == 8 + 100 ? 0x7f : 0;
	for (int i = 0; i < 7; i++) if ((m >> i) & 1) seg_bar(c, P[i][0], P[i][1], P[i][2], P[i][3], t, slant, cy, col);
}
/* set: [0..9] big, [10..19] small, [20] colon dot */
static void lcd_build(float w, float h, float t, float w2, float h2, float t2, float slant, uint32_t ink) {
	char key[200]; snprintf(key, sizeof key, "lcd|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%08x", w, h, t, w2, h2, t2, ink);
	GSet *s = gs_begin(GS_A, key); if (!s) return;
	g_noclip();
	float pad = h * slant + t;
	for (int size = 0; size < 2; size++) {
		float cw = size ? w2 : w, chh = size ? h2 : h, ct = size ? t2 : t, pd = chh * slant + ct;
		for (int d = 0; d < 10; d++) {
			Canvas *c = blank(cw + pd * 2, chh + ct * 2);
			if (c) { seg_glyph(c, pd + ct * .35f, ct + ct * .35f, cw, chh, ct, slant, d, with_a(ink, .16f)); seg_glyph(c, pd, ct, cw, chh, ct, slant, d, ink); }   /* faint shadow on the reflector */
			gs_add(s, c);
		}
	}
	(void)pad;
	Canvas *dc = blank(t * 1.6f, t * 1.6f); if (dc) { g_rrect(dc, t * .15f, t * .15f, t * 1.1f, t * 1.1f, t * .2f, ink); } gs_add(s, dc);
	gs_publish(GS_A, s);
}
/* big cells at x[0..3], y0 (w×h, stroke t); small cells at x[4..5], y1; colon centre cx, dots at cy0/cy1 */
void cg_lcd(const float *x, float y0, float w, float h, float t, float y1, float w2, float h2, float t2, float slant, float cx, float cy0, float cy1, uint32_t ink) {
	lcd_build(w, h, t, w2, h2, t2, slant, ink);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = 8;
	for (int i = 0; i < 6; i++) p->x[i] = x[i];
	p->y[0] = y0; p->y[1] = y1; p->w = w; p->h = h; p->w2 = w2; p->h2 = h2; p->a = t; p->b = t2; p->c = slant; p->x[6] = cx; p->y[2] = cy0; p->y[3] = cy1; p->col = ink;
}

/* ======================= LED retro ======================= */
/* set: [0..9] big digits with glow, [10] colon, [11..20] small digits */
static void led_build(TStyle big, TStyle small, float cw, float ch, float sw, float sh, uint32_t col) {
	char key[200]; snprintf(key, sizeof key, "led|%.1f|%.1f|%.1f|%.1f|%08x", big.px, small.px, cw, sw, col);
	GSet *s = gs_begin(GS_A, key); if (!s) return;
	g_noclip();
	for (int size = 0; size < 2; size++) {
		TStyle st = size ? small : big; float w = size ? sw : cw, h = size ? sh : ch;
		for (int d = 0; d < (size ? 10 : 11); d++) {
			char b[2] = {d == 10 ? ':' : (char)('0' + d), 0};
			Canvas *c = blank(w, h);
			if (c) { float y = digit_top(st, h / 2); TStyle g = st; g.flags = T_CENTER;
				glow(c, g, w / 2, y, b, (int)(st.px * .10f) + 1, with_a(col, .75f)); text_draw(c, g, w / 2, y, 0, mixc(col, 0xffffffff, .18f), b); }
			gs_add(s, c);
		}
	}
	gs_publish(GS_A, s);
}
void cg_led(TStyle big, TStyle small, const float *x, float y0, float cw, float ch, float y1, float sw, float sh, uint32_t col) {
	led_build(big, small, cw, ch, sw, sh, col);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = 5;
	for (int i = 0; i < 7; i++) p->x[i] = x[i];   /* hh hh : mm mm ss ss */
	p->y[0] = y0; p->y[1] = y1; p->w = cw; p->h = ch; p->w2 = sw; p->h2 = sh;
}

/* ======================= Ring ======================= */
/* set: [0] minor tick, [1] major tick, [2] head glow */
static void ring_build(float tw, float tl, float mw, float ml, uint32_t col) {
	char key[200]; snprintf(key, sizeof key, "ring|%.1f|%.1f|%.1f|%.1f|%08x", tw, tl, mw, ml, col);
	GSet *s = gs_begin(GS_A, key); if (!s) return;
	g_noclip();
	Canvas *a = blank(tw + 4, tl + 4); if (a) g_rrect(a, 2, 2, tw, tl, tw / 2, col); gs_add(s, a);
	Canvas *b = blank(mw + 4, ml + 4); if (b) g_rrect(b, 2, 2, mw, ml, mw / 2, col); gs_add(s, b);
	float gs = ml * 3; Canvas *g = blank(gs, gs); if (g) g_radial(g, 0, 0, gs, gs, 0, gs / 2, gs / 2, gs / 2, gs / 2, with_a(col, .55f)); gs_add(s, g);
	gs_publish(GS_A, s);
}
void cg_ring(float cx, float cy, float rmid, float tw, float tl, float mw, float ml, uint32_t col) {
	ring_build(tw, tl, mw, ml, col);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = 3;
	p->x[0] = cx; p->y[0] = cy; p->r = rmid; p->w = tw; p->h = tl; p->w2 = mw; p->h2 = ml; p->col = col;
}

/* ======================= Seconds as plain digits (world clock) ======================= */
static void secs_build(TStyle st, float cw, float ch, uint32_t col) {
	char key[200]; snprintf(key, sizeof key, "secs|%d|%.1f|%.1f|%.1f|%08x", st.f, st.px, cw, ch, col);
	GSet *s = gs_begin(GS_A, key); if (!s) return;
	g_noclip();
	for (int d = 0; d < 10; d++) { char b[2] = {(char)('0' + d), 0}; Canvas *c = blank(cw, ch); if (c) center_text(c, st, cw / 2, digit_top(st, ch / 2), col, b); gs_add(s, c); }
	gs_publish(GS_A, s);
}
void cg_secs(TStyle st, float x0, float x1, float y, float cw, float ch, uint32_t col, int face) {
	secs_build(st, cw, ch, col);
	CPlan *p = &plan_w; memset(p, 0, sizeof *p); p->face = face;
	p->x[0] = x0; p->x[1] = x1; p->y[0] = y; p->w = cw; p->h = ch;
}

/* ======================= drawing (main thread, every frame) ======================= */
static int last_face = -1; static uint32_t anim_until; static int64_t due_rt;
static int vals[8], olds[8]; static uint32_t t0s[8];
static int64_t rt_ms(void) { struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000; }
static uint32_t shade(uint32_t mod, float k) { k = k < 0 ? 0 : k > 1 ? 1 : k; return argb(255, (int)(R_(mod) * k), (int)((mod >> 8 & 255) * k), (int)((mod & 255) * k)); }
static void track(int i, int v, uint32_t n, bool fresh) {
	if (vals[i] != v || fresh) { olds[i] = fresh ? v : vals[i]; t0s[i] = fresh ? 0 : n; vals[i] = v; }
}
static void tex(PTex *t, float x, float y, float w, float h, float a, uint32_t mod) { if (t && a > .003f && w > .5f && h > .5f) plat_draw(t, x, y, w, h, a > 1 ? 1 : a, 0, mod); }

/* one half of a flip card (both digits), squashed towards the hinge by sy */
static void flip_half(GSet *s, bool top, int v, float x, float hinge, float cw, float ch, float sy, float a, uint32_t mod) {
	float half = ch / 2, hh = half * sy, y = top ? hinge - hh : hinge;
	tex(s->t[top ? 0 : 1], x, y, cw, hh, a, mod);
	float sw = s->w[2], gap = cw * .02f, x0 = x + cw / 2 - gap / 2 - sw, x1 = x + cw / 2 + gap / 2;
	int base = top ? 2 : 12;
	tex(s->t[base + v / 10 % 10], x0, y, sw, hh, a, mod);
	tex(s->t[base + v % 10], x1, y, sw, hh, a, mod);
}
static bool flip_card(GSet *s, int idx, float x, float y, float cw, float ch, uint32_t n, float dur, float a, uint32_t mod) {
	if (!s || s->n < 22) return false;
	float hinge = y + ch / 2, p = t0s[idx] ? (n - t0s[idx]) / dur : 1; int nv = vals[idx], ov = olds[idx];
	if (p >= 1) { flip_half(s, true, nv, x, hinge, cw, ch, 1, a, mod); flip_half(s, false, nv, x, hinge, cw, ch, 1, a, mod); }
	else {
		flip_half(s, true, nv, x, hinge, cw, ch, 1, a, shade(mod, .62f + .38f * fminf(1, p * 2)));
		flip_half(s, false, ov, x, hinge, cw, ch, 1, a, shade(mod, p < .5f ? 1 : 1 - .3f * (p - .5f) * 2));
		if (p < .5f) { float e = p * 2; e = e * e; float sy = cosf(e * (float)M_PI / 2); flip_half(s, true, ov, x, hinge, cw, ch, sy, a, shade(mod, .5f + .5f * sy)); }
		else { float e = (p - .5f) * 2; e = 1 - (1 - e) * (1 - e); float sy = sinf(e * (float)M_PI / 2); flip_half(s, false, nv, x, hinge, cw, ch, sy, a, shade(mod, .55f + .45f * sy)); }
	}
	plat_fill(x, hinge - fmaxf(1, ch * .006f), cw, fmaxf(2, ch * .012f), rgba(6, 9, 13, a));   /* the hinge gap */
	return p < 1;
}

void clock_gpu_draw(float dx, float a, uint32_t mod) {
	CPlan *p = &plan; if (p->face < 0) { last_face = -1; return; }
	int64_t rt = rt_ms(); time_t t = (time_t)(rt / 1000); struct tm q; localtime_r(&t, &q); int ms = (int)(rt % 1000);
	uint32_t n = now_ms(); bool fresh = p->face != last_face; last_face = p->face; bool anim = false;
	due_rt = (rt / 1000 + 1) * 1000;
	switch (p->face) {
	case 2: {   /* flip */
		GSet *A = gs_get(GS_A), *B = gs_get(GS_B);
		track(0, q.tm_hour, n, fresh); track(1, q.tm_min, n, fresh); track(2, q.tm_sec, n, fresh);
		anim |= flip_card(A, 0, p->x[0] + dx, p->y[0], p->w, p->h, n, 560, a, mod);
		anim |= flip_card(A, 1, p->x[1] + dx, p->y[1], p->w, p->h, n, 560, a, mod);
		anim |= flip_card(B, 2, p->x[2] + dx, p->y[2], p->w2, p->h2, n, 360, a, mod);
		break; }
	case 7: {   /* nixie: digits cross-fade like cooling cathodes */
		GSet *A = gs_get(GS_A); if (!A || A->n < 12) break;
		int d[6] = {q.tm_hour / 10, q.tm_hour % 10, q.tm_min / 10, q.tm_min % 10, q.tm_sec / 10, q.tm_sec % 10};
		for (int i = 0; i < 6; i++) {
			track(i, d[i], n, fresh);
			float k = t0s[i] ? (n - t0s[i]) / 170.f : 1; if (k < 1) anim = true;
			float x = p->x[i] + dx, y = p->y[0];
			if (k < 1) tex(A->t[olds[i]], x, y, p->w, p->h, a * (1 - k) * (1 - k), mod);
			tex(A->t[vals[i]], x, y, p->w, p->h, a * fminf(1, k * 1.4f), mod);
			tex(A->t[10], x, y, p->w, p->h, a, mod);
		}
		float on = ms < 500 ? fminf(1, ms / 70.f + .15f) : fmaxf(0, 1 - (ms - 500) / 110.f), ds = p->r * 8;
		for (int sI = 0; sI < 2; sI++) for (int j = 0; j < 2; j++) tex(A->t[11], (sI ? p->x[7] : p->x[6]) + dx - ds / 2, (j ? p->y[2] : p->y[1]) - ds / 2, ds, ds, a * on, mod);
		due_rt = ms < 500 ? rt - ms + 500 : due_rt; if (ms < 80 || (ms > 500 && ms < 620)) anim = true;
		break; }
	case 8: {   /* LCD: segments switch at once, the colon blinks */
		GSet *A = gs_get(GS_A); if (!A || A->n < 21) break;
		int d[6] = {q.tm_hour / 10, q.tm_hour % 10, q.tm_min / 10, q.tm_min % 10, q.tm_sec / 10, q.tm_sec % 10};
		float pd = p->h * p->c + p->a, pd2 = p->h2 * p->c + p->b;
		for (int i = 0; i < 4; i++) tex(A->t[d[i]], p->x[i] + dx - pd, p->y[0] - p->a, A->w[d[i]], A->h[d[i]], a, mod);
		for (int i = 4; i < 6; i++) tex(A->t[10 + d[i]], p->x[i] + dx - pd2, p->y[1] - p->b, A->w[10 + d[i]], A->h[10 + d[i]], a, mod);
		if (ms < 500) { float ds = A->w[20]; for (int j = 0; j < 2; j++) { float cy = j ? p->y[3] : p->y[2]; tex(A->t[20], p->x[6] + dx + (p->y[0] + p->h / 2 - cy) * p->c - ds / 2, cy - ds / 2, ds, ds, a, mod); } }
		due_rt = ms < 500 ? rt - ms + 500 : due_rt;
		break; }
	case 5: {   /* LED */
		GSet *A = gs_get(GS_A); if (!A || A->n < 21) break;
		int d[6] = {q.tm_hour / 10, q.tm_hour % 10, q.tm_min / 10, q.tm_min % 10, q.tm_sec / 10, q.tm_sec % 10};
		for (int i = 0; i < 4; i++) tex(A->t[d[i]], p->x[i < 2 ? i : i + 1] + dx, p->y[0], p->w, p->h, a, mod);
		float on = ms < 500 ? 1 : .22f; tex(A->t[10], p->x[2] + dx, p->y[0], p->w, p->h, a * on, mod);
		for (int i = 4; i < 6; i++) tex(A->t[11 + d[i]], p->x[i + 1] + dx, p->y[1], p->w2, p->h2, a * .9f, mod);
		due_rt = ms < 500 ? rt - ms + 500 : due_rt;
		break; }
	case 3: {   /* ring: lit ticks up to this second */
		GSet *A = gs_get(GS_A); if (!A || A->n < 3) break;
		int sec = q.tm_sec; float fade = ms / 220.f;
		for (int i = 0; i <= 59; i++) {
			float al;
			if (i < sec) al = 1; else if (i == sec) al = fminf(1, fade); else if (sec == 0 && ms < 450) al = 1 - ms / 450.f; else continue;
			bool major = i % 5 == 0; float w = major ? p->w2 : p->w, h = major ? p->h2 : p->h, ang = i * 6.f, rad = ang * (float)M_PI / 180;
			float cx = p->x[0] + dx + sinf(rad) * p->r, cy = p->y[0] - cosf(rad) * p->r;
			PTex *tt = A->t[major ? 1 : 0]; float tw = A->w[major ? 1 : 0], th = A->h[major ? 1 : 0];
			plat_draw(tt, cx - tw / 2, cy - th / 2, tw, th, a * al, ang, mod); (void)w; (void)h;
		}
		float rad = sec * 6 * (float)M_PI / 180, gs = A->w[2], hx = p->x[0] + dx + sinf(rad) * p->r, hy = p->y[0] - cosf(rad) * p->r;
		tex(A->t[2], hx - gs / 2, hy - gs / 2, gs, gs, a * (.6f + .4f * fminf(1, fade)), mod);
		if (ms < 450) anim = true;
		break; }
	case 11: {   /* world clock: local seconds */
		GSet *A = gs_get(GS_A); if (!A || A->n < 10) break;
		tex(A->t[q.tm_sec / 10], p->x[0] + dx, p->y[0], p->w, p->h, a, mod);
		tex(A->t[q.tm_sec % 10], p->x[1] + dx, p->y[0], p->w, p->h, a, mod);
		break; }
	}
	if (anim) anim_until = n + 40;
}
/* the main loop asks: is a frame needed for the clock? */
bool clock_gpu_busy(void) {
	if (plan.face < 0 || S.sec != SEC_DESK || S.tab[SEC_DESK] != 0 || S.sh.type || S.show || S.booting) return false;
	return (int32_t)(anim_until - now_ms()) > 0 || rt_ms() >= due_rt;
}
bool clock_gpu_animating(void) { return plan.face >= 0 && (int32_t)(anim_until - now_ms()) > 0; }
