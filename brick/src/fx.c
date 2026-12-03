/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk v1.1 — weather / ambience effects as GPU sprites (60 fps, anti-aliased by linear filtering).
 * Same particles and timings as the approved demo's FX canvas. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char t; float x, y, l, v, a, r, s, ph, sp; } P;
static P ps[600]; static int pn;
static char kind[12]; static float wind, inten, sx, sy, tt, flash, next_l = 4; static int clouds;
static struct { bool on; float x, y, t; } ss;
static float rnd(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static PTex *tdot, *tstreak, *tblob, *trays, *tleaf, *twave, *twind, *tbolt, *tdrop, *tring; static Canvas *cbolt;
int fx_wcode; float fx_temp;   /* weather code and temperature of the shown forecast, set before fx_set() */
static float wave_period; extern int SW, SH;
bool fx_active(void) { return kind[0] != 0; }

static PTex *bake(Canvas *c) { PTex *t = tex_new(c->w, c->h); tex_upload(t, c, 0, 0); cv_free(c); return t; }   /* canvas stays alive for re-uploads */
void fx_init(void) {
	Canvas *c;
	c = cv_new(32, 32); g_clear(c, 0); for (int j = 0; j < 32; j++) for (int i = 0; i < 32; i++) { float d = hypotf(i + .5f - 16, j + .5f - 16) / 13; float a = d < .75f ? 1 : d < 1 ? (1 - d) / .25f : 0; c->p[j * 32 + i] = a > 0 ? argb((int)(a * 255), (int)(a * 255), (int)(a * 255), (int)(a * 255)) : 0; } tdot = bake(c);
	c = cv_new(8, 96); g_clear(c, 0); for (int j = 0; j < 96; j++) { float a = (j + .5f) / 96; for (int i = 0; i < 8; i++) { float cov = fmaxf(0, fminf(1, 1.5f - fabsf(i + .5f - 4))); int v = (int)(a * cov * 255); c->p[j * 8 + i] = argb(v, v, v, v); } } tstreak = bake(c);
	c = cv_new(128, 128); g_clear(c, 0); for (int j = 0; j < 128; j++) for (int i = 0; i < 128; i++) { float d = hypotf(i + .5f - 64, j + .5f - 64) / 64; int v = d < 1 ? (int)((1 - d) * 255) : 0; c->p[j * 128 + i] = argb(v, v, v, v); } tblob = bake(c);
	int R = 384; c = cv_new(R * 2, R * 2); g_clear(c, 0);
	for (int j = 0; j < R * 2; j++) for (int i = 0; i < R * 2; i++) {
		float dx = i + .5f - R, dy = j + .5f - R, d = hypotf(dx, dy); if (d < 2 || d > R) continue;
		float ang = atan2f(dy, dx), sec = fmodf(ang + 8 * (float)M_PI, (float)M_PI / 6), half = atan2f(.05f, 1), off = fabsf(sec - (float)M_PI / 12);
		if (off >= half) continue; float a = fminf(1, (half - off) / half * 3) * (1 - d / R * .3f); int v = (int)(a * 255); c->p[j * R * 2 + i] = argb(v, v, v, v);
	}
	trays = bake(c);
	c = cv_new(32, 16); g_clear(c, 0); for (int j = 0; j < 16; j++) for (int i = 0; i < 32; i++) { float dx = (i + .5f - 16) / 15, dy = (j + .5f - 8) / 7, d = dx * dx + dy * dy; float a = d < .8f ? .75f : d < 1 ? .75f * (1 - d) / .2f : 0; c->p[j * 32 + i] = a > 0 ? argb((int)(a * 255), (int)(196 * a), (int)(146 * a), (int)(72 * a)) : 0; } tleaf = bake(c);
	wave_period = SW * 2 * (float)M_PI / 18; int ww = (int)(SW + wave_period) + 2; c = cv_new(ww, 24); g_clear(c, 0);
	{ float px = 0, py = 12; for (int i = 1; i < ww; i++) { float y = 12 + sinf(i / (float)SW * 18) * SW * .006f; g_line(c, px, py, i, y, SW / 260.f, 0xffffffff); px = i; py = y; } } twave = bake(c);
	/* raindrop on glass: dark rim, light lens, bright highlight */
	c = cv_new(40, 48); g_clear(c, 0);
	for (int j = 0; j < 48; j++) for (int i = 0; i < 40; i++) {
		float dx = (i + .5f - 20) / 16, dy = (j + .5f - 27) / 18; if (dy < 0) dx /= 1 + dy * .55f; float d = dx * dx + dy * dy; if (d > 1) continue;
		float edge = fminf(1, (1 - d) * 6), lum = d > .72f ? 40 : 200 + 40 * (1 - d); int a = (int)(edge * (d > .72f ? 150 : 70));
		if (i > 11 && i < 17 && j > 18 && j < 25) { a = (int)(edge * 230); lum = 255; }
		c->p[j * 40 + i] = argb(a, (int)(lum * a / 255), (int)(lum * a / 255), (int)(lum * a / 255));
	}
	tdrop = bake(c);
	c = cv_new(96, 32); g_clear(c, 0); { for (int j = 0; j < 32; j++) for (int i = 0; i < 96; i++) { float dx = (i + .5f - 48) / 46, dy = (j + .5f - 16) / 14, d = sqrtf(dx * dx + dy * dy); float a = fmaxf(0, 1 - fabsf(d - .85f) / .12f); int v = (int)(a * 255); c->p[j * 96 + i] = argb(v, v, v, v); } } tring = bake(c);
	c = cv_new(256, 32); g_clear(c, 0); { float lx = 4, ly = 26; for (int k = 1; k <= 24; k++) { float q = k / 24.f, x = 4 + 248 * q, y = 26 - 4 * q * (1 - q) * 18; g_line(c, lx, ly, x, y, 1.6f, 0xffffffff); lx = x; ly = y; } } twind = bake(c);
}

void fx_set(const char *k, float w, float in, int cl, float sxx, float syy) {
	pn = 0; tt = 0; flash = 0; ss.on = false;
	if (!k) { kind[0] = 0; return; }
	snprintf(kind, sizeof kind, "%s", k); wind = w; inten = in > 0 ? in : 1; clouds = cl; sx = sxx; sy = syy;
	bool rain = !strcmp(k, "rain") || !strcmp(k, "storm");
#define ADD(...) do { if (pn < 600) ps[pn++] = (P){__VA_ARGS__}; } while (0)
	if (rain) { int n = (int)lroundf((!strcmp(k, "storm") ? 230 : 120) * inten * ((fx_wcode >= 51 && fx_wcode <= 57) ? .45f : 1)); for (int i = 0; i < n; i++) ADD('r', rnd(-.2f, 1.1f), rnd(-.1f, 1), rnd(.03f, .065f), rnd(1, 1.5f), rnd(.18f, .42f)); }
	bool drizzle = fx_wcode >= 51 && fx_wcode <= 57;
	if (rain) { for (int i = 0; i < (drizzle ? 8 : 16); i++) ADD('d', rnd(0, 1), rnd(-.2f, 1), 0, rnd(.004f, .02f), rnd(.5f, 1), rnd(.6f, 1.4f), 0, rnd(0, 6)); for (int i = 0; i < (drizzle ? 6 : 18); i++) ADD('p', rnd(0, 1), rnd(.8f, 1), 0, 0, 0, 0, rnd(0, 1)); }
	if (!strcmp(k, "cloud") || fx_wcode == 3 || !strcmp(k, "storm")) for (int i = 0; i < 3; i++) ADD('S', rnd(-.5f, 1), rnd(.45f, .95f), 0, rnd(.01f, .02f), 0, rnd(.35f, .55f));
	if (!strcmp(k, "night") && fx_temp >= 22) for (int i = 0; i < 16; i++) ADD('F', rnd(0, 1), rnd(.55f, .95f), 0, rnd(.01f, .03f), 0, rnd(1, 2.2f), 0, rnd(0, 6), rnd(.6f, 1.6f));
	if (!strcmp(k, "fog") || !strcmp(k, "cold")) for (int i = 0; i < 9; i++) ADD('f', rnd(-.3f, 1.1f), rnd(.25f, 1), 0, rnd(.006f, .018f), 0, rnd(.25f, .5f));
	if (!strcmp(k, "cold")) for (int i = 0; i < 70; i++) ADD('s', rnd(0, 1), rnd(0, 1), 0, rnd(.03f, .08f), 0, rnd(.6f, 2), 0, rnd(0, 6));
	if (!strcmp(k, "cloud") || clouds) for (int i = 0; i < (clouds ? 4 : 7); i++) ADD('c', rnd(-.2f, 1.1f), rnd(.03f, .45f), 0, rnd(.006f, .014f), 0, 0, rnd(.12f, .26f));
	if (!strcmp(k, "sun") || !strcmp(k, "hot")) for (int i = 0; i < 36; i++) ADD('m', rnd(0, 1), rnd(0, 1), 0, rnd(.01f, .03f), 0, rnd(.6f, 2), 0, rnd(0, 6));
	if (!strcmp(k, "hot")) for (int i = 0; i < 12; i++) ADD('h', 0, rnd(.45f, 1), 0, rnd(.02f, .05f), 0, 0, 0, rnd(0, 6));
	if (!strcmp(k, "night")) for (int i = 0; i < 70; i++) ADD('t', rnd(0, 1), rnd(0, .55f), 0, 0, 0, rnd(.5f, 1.7f), 0, rnd(0, 6), rnd(1, 3));
	if (w >= 28) { for (int i = 0; i < 22; i++) ADD('w', rnd(-1, 1), rnd(0, 1), rnd(.08f, .2f), rnd(.5f, .9f)); for (int i = 0; i < 5; i++) ADD('l', rnd(-1, 1), rnd(.2f, .9f), 0, rnd(.25f, .45f), 0, rnd(0, 6), 0, rnd(0, 6)); }
#undef ADD
	next_l = !strcmp(k, "storm") ? rnd(1, 3) : 4;
}

static void dot(float x, float y, float r, float a, uint32_t col) { float s = r * 2 * 32 / 26.f; plat_draw(tdot, x - s / 2, y - s / 2, s, s, a, 0, col); }
static void blob(float x, float y, float r, float a, uint32_t col) { plat_draw(tblob, x - r, y - r, r * 2, r * 2, a, 0, col); }
static void streak(float x0, float y0, float x1, float y1, float w, float a, uint32_t col) {   /* tail (x0,y0) → head (x1,y1) */
	float dx = x1 - x0, dy = y1 - y0, L = hypotf(dx, dy), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, ang = -atan2f(dx, dy) * 180 / (float)M_PI, dw = w * 4;
	plat_draw(tstreak, cx - dw / 2, cy - L / 2, dw, L, a, ang, col);
}
void fx_draw(float dt) {
	if (!kind[0]) return;
	float W = SW, H = SH, sl = fminf(.7f, fmaxf(0, wind / 70)); tt += dt;
	bool sun = !strcmp(kind, "sun"), hot = !strcmp(kind, "hot");
	if (sun || hot) {
		float X = sx * W, Y = sy * H, R = W * 1.2f;
		plat_draw(trays, X - R, Y - R, R * 2, R * 2, hot ? .06f : .05f, tt * .04f * 180 / (float)M_PI, hot ? 0xffffd68c : 0xfffffae1);
		blob(X, Y, W * .35f, hot ? .35f : .22f, hot ? 0xffffd278 : 0xfffffadc);
		/* lens flare along the line from the sun through the centre */
		static const float F[5][3] = {{.35f, .05f, .10f}, {.62f, .025f, .08f}, {.85f, .07f, .06f}, {1.25f, .035f, .09f}, {1.55f, .1f, .05f}};
		static const uint32_t FC[5] = {0xffffe6a0, 0xffa0d8ff, 0xffffc0e0, 0xffb0ffc8, 0xffffd090};
		float cx = W / 2, cy = H / 2, pulse = .85f + .15f * sinf(tt * .7f);
		for (int i = 0; i < 5; i++) { float px = X + (cx - X) * F[i][0] * 2, py = Y + (cy - Y) * F[i][0] * 2; blob(px, py, W * F[i][1], F[i][2] * pulse, FC[i]); }
	}
	if (!strcmp(kind, "night")) blob(W * .8f, H * .17f, W * .14f, .18f, 0xffdfe8ff);
	for (int i = 0; i < pn; i++) {
		P *p = &ps[i];
		switch (p->t) {
			case 'f': p->x += p->v * dt; if (p->x - p->r > 1.1f) p->x = -p->r - .1f; blob(p->x * W, p->y * H, p->r * W, .2f, 0xffebf2f4); break;
			case 'c': p->x += p->v * dt; if (p->x - p->s > 1.1f) p->x = -p->s * 2; for (int j = 0; j < 4; j++) blob((p->x + j * p->s * .45f) * W, (p->y + (j % 2 ? -.03f : .01f)) * H, p->s * W * (j % 2 ? .42f : .34f), .16f, 0xfff0f4f6); break;
			case 'r': p->y += p->v * dt * 1.15f; p->x += sl * p->v * dt * 1.15f; if (p->y > 1.05f) { p->y = rnd(-.15f, -.02f); p->x = rnd(-.3f, 1.05f); }
				streak((p->x - sl * p->l) * W, (p->y - p->l) * H, p->x * W, p->y * H, fmaxf(1, W / 700), p->a, 0xffd2e1ee); break;
			case 's': p->y += p->v * dt; p->x += sinf(tt + p->ph) * .0007f; if (p->y > 1.02f) { p->y = -.02f; p->x = rnd(0, 1); } dot(p->x * W, p->y * H, p->r * W / 600, .75f, 0xffffffff); break;
			case 'm': p->y -= p->v * dt; p->x += sinf(tt * .6f + p->ph) * .0005f; if (p->y < -.02f) p->y = 1.02f; dot(p->x * W, p->y * H, p->r * W / 700, .25f + .25f * sinf(tt * 2 + p->ph), 0xfffff0c8); break;
			case 'h': { p->y -= p->v * dt; if (p->y < .35f) p->y = 1.05f; float sh = fmodf((tt * 2 + p->ph) / 18 * W, wave_period); plat_draw(twave, -wave_period + sh, p->y * H - 12, tex_w(twave), 24, .07f, 0, 0xffffe2aa); break; }
			case 't': dot(p->x * W, p->y * H, p->r * W / 800, .25f + .5f * (.5f + .5f * sinf(tt * p->sp + p->ph)), 0xffffffff); break;
			case 'w': p->x += p->v * dt; if (p->x > 1.2f) { p->x = rnd(-.6f, -.2f); p->y = rnd(0, 1); } plat_draw(twind, p->x * W, p->y * H - p->l * W * 32 / 256 * .8f, p->l * W, p->l * W * 32 / 256, .13f, 0, 0xffebf0f0); break;
			case 'd': {   /* drops on the glass: hang, then run down and leave */
				p->y += p->v * dt * (sinf(tt * p->ph + i) > .6f ? 6 : .4f); if (p->y > 1.1f) { p->y = rnd(-.1f, .3f); p->x = rnd(0, 1); }
				float sz = W * .018f * p->r; plat_draw(tdrop, p->x * W - sz / 2, p->y * H - sz * .6f, sz, sz * 1.2f, .55f * p->a, 0, 0xffffffff); break; }
			case 'p': {   /* splashes on the ground */
				p->s += dt * 2.2f; if (p->s > 1) { p->s = 0; p->x = rnd(0, 1); p->y = rnd(.8f, 1); }
				float r = W * .03f * (.3f + p->s) * (.6f + p->y * .6f); plat_draw(tring, p->x * W - r, p->y * H - r / 3, r * 2, r * 2 / 3, .35f * (1 - p->s), 0, 0xffd2e1ee); break; }
			case 'S': p->x += p->v * dt; if (p->x - p->r > 1.2f) p->x = -p->r - .3f; blob(p->x * W, p->y * H, p->r * W, .10f, 0xff0a1016); break;
			case 'F': p->x += sinf(tt * .5f + p->ph) * .0008f; p->y += cosf(tt * .4f + p->ph) * .0006f; dot(p->x * W, p->y * H, p->r * W / 600, fmaxf(0, sinf(tt * p->sp + p->ph)) * .8f, 0xffc8ff8c); break;
			case 'l': p->x += p->v * dt; p->y += sinf(tt * 2 + p->ph) * .002f; p->r += dt * 4; if (p->x > 1.1f) { p->x = rnd(-.5f, -.1f); p->y = rnd(.2f, .9f); }
				plat_draw(tleaf, p->x * W - W / 140, p->y * H - W / 280, W / 70, W / 140, 1, p->r * 180 / (float)M_PI, 0xffffffff); break;
		}
	}
	if (!strcmp(kind, "rain") || !strcmp(kind, "storm")) for (int i = 0; i < 4; i++) blob(W * (.1f + i * .27f) + sinf(tt * .2f + i) * W * .03f, H * 1.02f, W * .3f, .12f, 0xffc8d4dc);
	if (!strcmp(kind, "night")) {
		next_l -= dt; if (next_l < 0) { ss.on = true; ss.x = rnd(.1f, .7f); ss.y = rnd(.05f, .3f); ss.t = 0; next_l = rnd(6, 12); }
		if (ss.on) { ss.t += dt; float x = (ss.x + ss.t * .5f) * W, y = (ss.y + ss.t * .2f) * H; streak(x - W * .12f, y - H * .05f, x, y, W / 500, fmaxf(0, .8f - ss.t), 0xffffffff); if (ss.t > .8f) ss.on = false; }
	}
	if (!strcmp(kind, "storm")) {
		next_l -= dt;
		if (next_l < 0) {
			flash = 1; next_l = rnd(3, 8);
			if (!cbolt) { cbolt = cv_new(SW, SH); tbolt = tex_new(SW, SH); }
			g_clear(cbolt, 0); float x = rnd(.2f, .8f), y = 0, px = x, py = y;
			while (y < .7f) { px = x; py = y; x += rnd(-.05f, .05f); y += rnd(.04f, .09f); g_line(cbolt, px * W, py * H, x * W, y * H, W / 300, 0xfff0f6ff); }
			tex_upload(tbolt, cbolt, 0, 0);
		}
		if (flash > 0) { plat_fill(0, 0, W, H, rgba(215, 228, 255, flash * .45f)); if (flash > .55f && tbolt) plat_draw(tbolt, 0, 0, W, H, .9f, 0, 0xffffffff); flash -= dt * 2.2f; }
	}
}

void fx_free(void){PTex **a[]={&tdot,&tstreak,&tblob,&trays,&tleaf,&twave,&twind,&tbolt,&tdrop,&tring};for(unsigned i=0;i<sizeof a/sizeof *a;i++){tex_free(*a[i]);*a[i]=NULL;}cv_free(cbolt);cbolt=NULL;}
