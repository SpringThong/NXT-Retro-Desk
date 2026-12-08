/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — extra clock faces: Nixie, LCD, word clock, info board, world clock.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VX U(3.6f)
#define VY U(13.6f)
#define VW (W_ - U(7.2f))
#define VH (H_ - U(13.6f) - U(3.4f))

/* Soft glow of `str` drawn with style s at (x,y): render white, blur, tint. */
static void glow_text(TStyle s, float x, float y, const char *str, float blur, uint32_t col) {
	float w = text_w(s, str) + blur * 6, h = s.px * s.lh + blur * 6;
	int iw = (int)w, ih = (int)h; if (iw < 4 || ih < 4) return;
	Canvas *g = cv_new(iw, ih); if (!g) return;
	g_clear(g, 0); text_draw(g, s, blur * 3, blur * 3, 0, 0xffffffff, str); g_blur(g, (int)fmaxf(1, blur));
	uint8_t *m = malloc((size_t)iw * ih);
	if (m) { for (int i = 0; i < iw * ih; i++) m[i] = (uint8_t)R_(g->p[i]); g_blit_mask(S.cv, m, iw, ih, (int)(x - blur * 3), (int)(y - blur * 3), col); free(m); }
	cv_free(g);
}

/* light text on the dark panels these faces use, whatever the theme */
#define INK 0xfff2f5f8
#define MUT 0x9ef2f5f8
static void dpanel(float x, float y, float w, float h, float r) {
	g_rrect(S.cv, x, y, w, h, r, rgba(8, 11, 16, .62f));
	g_rrect_stroke(S.cv, x, y, w, h, r, 1, rgba(255, 255, 255, .09f));
}

/* The heavy static parts of a face (case, tubes, panels) are drawn once into a
   cache and copied on the once-a-minute passes. */
static Canvas *fcache, *fsaved; static char fkey[96];
static bool cache_begin(const char *key) {
	if (fcache && !strcmp(key, fkey) && fcache->w == W_ && fcache->h == H_) { g_blit_pm(S.cv, fcache, 0, 0); return false; }
	if (!fcache || fcache->w != W_ || fcache->h != H_) { cv_free(fcache); fcache = cv_new(W_, H_); if (!fcache) return true; }
	g_clear(fcache, 0); snprintf(fkey, sizeof fkey, "%s", key); fsaved = S.cv; S.cv = fcache; return true;
}
static void cache_end(void) { if (fsaved) { S.cv = fsaved; fsaved = NULL; g_blit_pm(S.cv, fcache, 0, 0); } }
void face_cache_free(void) { cv_free(fcache); fcache = NULL; fkey[0] = 0; }

/* ======================= Nixie ======================= */
void cg_nixie(const float *tx, float ty, float tw, float th, float sep0, float sep1, float dy0, float dy1, float dot);
void nixie_geom(float tw, float th, TStyle *s, float *ty);
static void tube(float x, float y, float w, float h) {
	Canvas *c = S.cv; float r = w * .46f; char b[2] = {0};
	g_shadow(c, x, y, w, h, r, U(2.4f), U(1.2f), rgba(0, 0, 0, .55f));
	g_rrect_v(c, x, y, w, h, r, rgba(70, 48, 30, .50f), rgba(22, 14, 8, .80f));
	g_rrect_v(c, x + w * .07f, y + w * .07f, w * .86f, h - w * .14f, r * .9f, rgba(8, 5, 3, .30f), rgba(8, 5, 3, .50f));
	TStyle s; float ty; nixie_geom(w, h, &s, &ty);
	for (int d = 0; d < 10; d++) { b[0] = (char)('0' + d); text_draw(c, s, x + w / 2, y + ty, 0, rgba(160, 128, 100, .075f), b); }
	g_rrect_v(c, x + w * .27f, y + w * .09f, w * .46f, w * .11f, w * .055f, rgba(210, 210, 215, .30f), rgba(120, 120, 125, .10f));   /* getter */
	g_rrect_stroke(c, x, y, w, h, r, 1.3f, rgba(255, 226, 190, .22f));
	g_rrect_stroke(c, x + 2, y + 2, w - 4, h - 4, r, 1, rgba(0, 0, 0, .28f));
	g_circle(c, x + w / 2, y - w * .025f, w * .05f, rgba(255, 235, 210, .22f));   /* glass tip */
	float sh = h * .1f, sx = x - w * .05f, sw = w * 1.1f, sy = y + h - sh * .55f;
	g_rrect_v(c, sx, sy, sw, sh, sh * .25f, 0xff4b4139, 0xff1b1714);
	g_fill(c, sx + sw * .08f, sy + sh * .22f, sw * .84f, 1, rgba(255, 255, 255, .14f));
}
void face_nixie(struct tm *q) {
	Canvas *c = S.cv;
	float tw = U(12.4f), th = U(24), g = U(1.1f), sep = U(3.8f), total = tw * 6 + g * 3 + sep * 2;
	float block = th + U(5.2f) + (S.amb ? 0 : U(5.6f)), x = VX + VW / 2 - total / 2, y = VY + VH / 2 - block / 2 + U(1);
	float tx[6]; tx[0] = x; tx[1] = tx[0] + tw + g; tx[2] = tx[1] + tw + sep; tx[3] = tx[2] + tw + g; tx[4] = tx[3] + tw + sep; tx[5] = tx[4] + tw + g;
	float s0 = tx[1] + tw + sep / 2, s1 = tx[3] + tw + sep / 2, dy0 = y + th * .40f, dy1 = y + th * .62f, dot = U(.55f);
	/* walnut plinth under the tubes */
	float px = x - U(2.6f), pw = total + U(5.2f), py = y + th - U(.6f), ph = U(5.2f);
	char ck[96]; snprintf(ck, sizeof ck, "nixie|%.1f|%.1f", x, y);
	if (cache_begin(ck)) { c = S.cv;
	g_shadow(c, px, py, pw, ph, U(1), U(3), U(1.4f), rgba(0, 0, 0, .6f));
	g_rrect_v(c, px, py, pw, ph, U(1), 0xff5b3a22, 0xff2a190d);
	for (int i = 0; i < 9; i++) { float yy = py + U(.8f) + i * ph / 10; g_line(c, px + U(1), yy, px + pw - U(1), yy + (i % 3 - 1) * U(.25f), 1, rgba(20, 10, 4, .18f)); }
	g_fill(c, px + U(1), py + 1, pw - U(2), 1, rgba(255, 220, 180, .25f));
	for (int i = 0; i < 6; i++) tube(tx[i], y, tw, th);
	for (int sI = 0; sI < 2; sI++) for (int j = 0; j < 2; j++) g_circle(c, sI ? s1 : s0, j ? dy1 : dy0, dot * 1.25f, rgba(70, 48, 32, .7f));
	TStyle br = sty(F_TECH, 1.5f, 600); br.track = .35f; txt_c(br, VX + VW / 2, py + ph / 2 - U(1.5f) * .68f, rgba(230, 190, 140, .55f), "NXT · RETRO · NIXIE");
	cache_end(); c = S.cv; }
	cg_nixie(tx, y, tw, th, s0, s1, dy0, dy1, dot);
	if (S.amb) return;
	char b[96]; snprintf(b, sizeof b, "%s  ·  %02d.%02d.%d", DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	TStyle ds = sty(F_TECH, 2.4f, 500); ds.track = .14f; txt_c(ds, VX + VW / 2, py + ph + U(2.2f), 0xffe0a76c, b);
}

/* ======================= LCD (Casio) ======================= */
void cg_lcd(const float *x, float y0, float w, float h, float t, float y1, float w2, float h2, float t2, float slant, float cx, float cy0, float cy1, uint32_t ink);
void seg_glyph(Canvas *c, float x, float y, float w, float h, float t, float slant, int d, uint32_t col);
void face_lcd(struct tm *q) {
	Canvas *c; char b[64];
	/* geometry */
	float bw = U(86), bh = U(52), bx = VX + VW / 2 - bw / 2, by = VY + VH / 2 - bh / 2;
	float fx = bx + U(2.2f), fy = by + U(2.2f), fw = bw - U(4.4f), fh = bh - U(4.4f);
	float px = fx + U(3.4f), py = fy + U(5.8f), pw = fw - U(6.8f), ph = fh - U(11.4f);
	float slant = .075f, dw = U(10.6f), dh = U(20), t = U(1.95f), gap = U(2.2f), colw = U(4.6f);
	float sdw = U(5.6f), sdh = U(10.4f), st = U(1.2f), sgap = U(1.3f);
	float total = dw * 4 + gap * 2 + colw + U(1.8f) + sdw * 2 + sgap, x = px + pw / 2 - total / 2, y = py + U(5.6f);
	float xs[6]; xs[0] = x; xs[1] = x + dw + gap; float ccx = xs[1] + dw + colw / 2; xs[2] = xs[1] + dw + colw; xs[3] = xs[2] + dw + gap;
	xs[4] = xs[3] + dw + U(1.8f); xs[5] = xs[4] + sdw + sgap;
	float sy = y + dh - sdh, cy0 = y + dh * .3f, cy1 = y + dh * .7f;
	uint32_t ink = 0xf2222b1e, ghost = 0x10222b1e;
	TStyle lb = sty(F_TECH, 1.65f, 700); lb.track = .26f; TStyle li = lb; li.wght = 500;
	/* the watch itself: cached */
	char ck[96]; snprintf(ck, sizeof ck, "lcd|%.1f|%.1f", bx, by);
	if (cache_begin(ck)) {
		c = S.cv;
		for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) g_rrect_v(c, i ? bx + bw - U(.4f) : bx - U(1.6f), by + bh * (j ? .62f : .24f), U(2), U(5), U(.6f), 0xff70757c, 0xff2c3034);
		g_shadow(c, bx, by, bw, bh, U(7), U(3.4f), U(1.6f), rgba(0, 0, 0, .7f));
		g_rrect_v(c, bx, by, bw, bh, U(7), 0xff5d636b, 0xff1f2226);
		g_rrect_stroke(c, bx + 1, by + 1, bw - 2, bh - 2, U(7), 1.4f, rgba(255, 255, 255, .16f));
		g_rrect_v(c, fx, fy, fw, fh, U(5.2f), 0xff17191c, 0xff0c0d0f);
		txt(lb, fx + U(4.4f), fy + U(2.1f), 0, 0xffe8eaec, "NXT");
		txt(li, fx + U(4.4f) + text_w(lb, "NXT") + U(1.2f), fy + U(2.1f), 0, 0xff8f969d, "RETRO DESK");
		TStyle lr = li; lr.flags = T_RIGHT; text_draw(c, lr, fx + fw - U(4.4f), fy + U(2.1f), 0, 0xffd9b25a, "ALARM CHRONOGRAPH");
		g_rrect_v(c, px - U(.6f), py - U(.6f), pw + U(1.2f), ph + U(1.2f), U(2.4f), 0xff2a2d31, 0xff3a3e43);
		g_rrect_v(c, px, py, pw, ph, U(1.8f), 0xffcbd5b4, 0xffa8b391);
		g_fill(c, px + U(1.2f), py + U(.5f), pw - U(2.4f), U(.35f), rgba(255, 255, 255, .22f));
		g_fill(c, px, py, pw, U(1.4f), rgba(0, 0, 0, .06f));
		for (int i = 0; i < 4; i++) seg_glyph(c, xs[i], y, dw, dh, t, slant, 8, ghost);
		for (int i = 4; i < 6; i++) seg_glyph(c, xs[i], sy, sdw, sdh, st, slant, 8, ghost);
		for (int j = 0; j < 2; j++) { float cy = j ? cy1 : cy0; g_rrect(c, ccx + (y + dh / 2 - cy) * slant - t * .55f, cy - t * .55f, t * 1.1f, t * 1.1f, t * .2f, ghost); }
		TStyle foot = li; foot.flags = T_CENTER; foot.px *= .92f; text_draw(c, foot, fx + fw / 2, fy + fh - U(3.6f), 0, 0xff7d848b, "LIGHT  ·  WATER RESIST  ·  MODE");
		cache_end();
	}
	c = S.cv;
	/* what changes once a minute */
	TStyle sm = sty(F_PIXEL, 2.7f, 400); sm.lh = 1; TStyle sr = sm; sr.flags = T_RIGHT;
	snprintf(b, sizeof b, "%s", DOWS[q->tm_wday]); txt(sm, px + U(2.6f), py + U(1.7f), 0, ink, b);
	snprintf(b, sizeof b, "%d-%d", q->tm_mon + 1, q->tm_mday); txt(sm, px + U(9.6f), py + U(1.7f), 0, ink, b);
	text_draw(c, sr, px + pw - U(2.6f), py + U(1.7f), 0, ink, "24H");
	{ int bat = S.ph[SRC_AND].on ? S.ph[SRC_AND].bat : S.ph[SRC_IOS].on ? S.ph[SRC_IOS].bat : brick_battery(); if (bat >= 0) { snprintf(b, sizeof b, "%d%%", bat); text_draw(c, sr, px + pw - U(10.4f), py + U(1.7f), 0, ink, b); } }
	cg_lcd(xs, y, dw, dh, t, sy, sdw, sdh, st, slant, ccx, cy0, cy1, ink);
	if (!S.amb) {
		Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
		Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
		if (d) snprintf(b, sizeof b, "AL %d/%d  %.0f°C", L.d, L.m, d->t); else snprintf(b, sizeof b, "AL %d/%d", L.d, L.m);
		txt(sm, px + U(2.6f), py + ph - U(4), 0, ink, b);
		text_draw(c, sr, px + pw - U(2.6f), py + ph - U(4), 0, ink, S.missed ? "MISS" : "DESK");
	}
}

/* ======================= Word clock (Vietnamese) ======================= */
static const char *WROW[6][7] = {
	{"BÂY", "GIỜ", "LÀ", NULL},
	{"MỘT", "HAI", "BA", "BỐN", "NĂM", "SÁU", NULL},
	{"BẢY", "TÁM", "CHÍN", "MƯỜI", "MỘT", "HAI", NULL},
	{"GIỜ", "ĐÚNG", "HAI", "BA", "BỐN", "NĂM", NULL},
	{"MƯỜI", "MƯƠI", "LĂM", "NĂM", "RƯỠI", "PHÚT", NULL},
	{"SÁNG", "TRƯA", "CHIỀU", "TỐI", "ĐÊM", NULL},
};
static void word_lit(struct tm *q, bool lit[6][7]) {
	memset(lit, 0, sizeof(bool) * 42);
	int m5 = q->tm_min / 5 * 5, h = q->tm_hour % 12; if (!h) h = 12;
	lit[0][0] = lit[0][1] = lit[0][2] = true;
	if (h <= 6) lit[1][h - 1] = true;
	else if (h <= 9) lit[2][h - 7] = true;
	else { lit[2][3] = true; if (h == 11) lit[2][4] = true; if (h == 12) lit[2][5] = true; }
	lit[3][0] = true;
	switch (m5) {
	case 0: lit[3][1] = true; break;
	case 5: lit[4][3] = lit[4][5] = true; break;
	case 10: lit[4][0] = lit[4][5] = true; break;
	case 15: lit[4][0] = lit[4][2] = lit[4][5] = true; break;
	case 30: lit[4][4] = true; break;
	default: { int tens = m5 / 10; lit[3][tens == 2 ? 2 : tens == 3 ? 3 : tens == 4 ? 4 : 5] = true; lit[4][1] = true; if (m5 % 10) lit[4][2] = true; lit[4][5] = true; }
	}
	int H = q->tm_hour; lit[5][H >= 5 && H < 11 ? 0 : H >= 11 && H < 13 ? 1 : H >= 13 && H < 18 ? 2 : H >= 18 && H < 22 ? 3 : 4] = true;
}
void face_words(struct tm *q) {
	bool lit[6][7]; word_lit(q, lit);
	float pw = VW * .92f, ph = VH * .94f, px = VX + VW / 2 - pw / 2, py = VY + VH / 2 - ph / 2;
	g_rrect(S.cv, px, py, pw, ph, U(2.4f), rgba(255, 255, 255, .025f));
	g_rrect_stroke(S.cv, px, py, pw, ph, U(2.4f), 1, rgba(255, 255, 255, .07f));
	float iw = pw - U(11);
	TStyle ws = ui(4.8f, 700); ws.lh = 1; ws.track = .08f;
	float mingap = U(2.4f), widest = 0;
	for (int r = 0; r < 6; r++) { float tot = 0; int n = 0; while (n < 7 && WROW[r][n]) { tot += text_w(ws, WROW[r][n]); n++; } widest = fmaxf(widest, tot + mingap * (n - 1)); }
	if (widest > iw) ws.px *= iw / widest;
	float rh = ws.px, rg = (ph - U(10) - rh * 6) / 5, y = py + U(4.2f);
	if (rg > rh * .9f) { rg = rh * .9f; y = py + ph / 2 - (rh * 6 + rg * 5) / 2 - U(1); }
	uint32_t hot = 0xfffff1dc, glowc = rgba(255, 184, 110, .6f), cold = rgba(255, 255, 255, .085f);
	for (int r = 0; r < 6; r++) {
		float tot = 0; int n = 0; while (n < 7 && WROW[r][n]) { tot += text_w(ws, WROW[r][n]); n++; }
		/* the first line is centred, the others run edge to edge like a letter grid */
		float sp = n > 1 && r ? (iw - tot) / (n - 1) : U(3.4f), x = r ? px + U(5.5f) : px + pw / 2 - (tot + sp * (n - 1)) / 2;
		for (int i = 0; i < n; i++) {
			if (lit[r][i]) { glow_text(ws, x, y, WROW[r][i], U(1.2f), glowc); txt(ws, x, y, 0, hot, WROW[r][i]); }
			else txt(ws, x, y, 0, cold, WROW[r][i]);
			x += text_w(ws, WROW[r][i]) + sp;
		}
		y += rh + rg;
	}
	/* the minutes between the five-minute words, one dot in each corner */
	int extra = q->tm_min % 5; float in = U(2.4f);
	float cx[4] = {px + in, px + pw - in, px + pw - in, px + in}, cy[4] = {py + in, py + in, py + ph - in, py + ph - in};
	for (int i = 0; i < 4; i++) { if (i < extra) g_radial(S.cv, cx[i] - U(1.6f), cy[i] - U(1.6f), U(3.2f), U(3.2f), 0, cx[i], cy[i], U(1.6f), U(1.6f), glowc); g_circle(S.cv, cx[i], cy[i], U(.55f), i < extra ? hot : cold); }
	if (S.amb) return;
	char b[64]; snprintf(b, sizeof b, "%02d:%02d  ·  %s %d/%d", q->tm_hour, q->tm_min, DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1);
	TStyle ss = ui(1.75f, 500); ss.track = .04f; txt_c(ss, px + pw / 2, py + ph - U(3.6f), rgba(255, 255, 255, .42f), b);
}

/* ======================= Info board ======================= */
/* Tiles follow what is connected: Android only, iPhone only, both, or none. */
typedef struct { const char *ic; uint32_t icc; char label[48], value[96], sub[200]; } Tile;
static void tile(float x, float y, float w, float h, const Tile *d) {
	dpanel(x, y, w, h, U(T()->r));
	float p = U(1.7f); icon(d->ic, x + p, y + p, U(2.5f), d->icc);
	txt(ui(1.7f, 600), x + p + U(3.5f), y + p + U(.25f), w - p * 2 - U(3.5f), MUT, d->label);
	TStyle vs = ui(3.7f, 700); vs.lh = 1.1f; if (text_w(vs, d->value) > w - p * 2) { vs = ui(2.5f, 700); vs.lh = 1.1f; }
	float vy = y + p + U(3.4f) + fmaxf(0, (h - p * 2 - U(3.4f) - U(1.65f) * 1.35f - vs.px * 1.1f) / 2 - U(.6f));
	txt(vs, x + p, vy, w - p * 2, INK, d->value);
	if (d->sub[0]) txt(ui(1.65f, 400), x + p, y + h - p - U(1.65f) * 1.35f, w - p * 2, MUT, d->sub);
}
static Tile *tnew(Tile *v, int *n, const char *ic, uint32_t icc, const char *label) { Tile *d = &v[(*n)++]; memset(d, 0, sizeof *d); d->ic = ic; d->icc = icc; snprintf(d->label, sizeof d->label, "%s", label); return d; }
static void t_phone_bat(Tile *v, int *n, Src s) {
	const Phone *ph = &S.ph[s]; bool chg = phone_charging(s);
	Tile *d = tnew(v, n, chg ? "bolt" : "phone", s == SRC_AND ? 0xff3ddc84 : 0xfff5f5f7, s == SRC_AND ? "Pin Android" : "Pin iPhone");
	if (ph->bat >= 0) snprintf(d->value, sizeof d->value, "%d%%", ph->bat); else snprintf(d->value, sizeof d->value, "—");
	snprintf(d->sub, sizeof d->sub, "%s", chg ? "Đang sạc" : ph->bat >= 0 ? ph->name : "Đang chờ số pin");
}
static void t_alarm(Tile *v, int *n) {
	Tile *d = tnew(v, n, "bell", T()->ac, "Báo thức kế tiếp"); time_t al = phone_next_alarm(); char db[32];
	if (al > 0) { struct tm at; localtime_r(&al, &at); snprintf(d->value, sizeof d->value, "%02d:%02d", at.tm_hour, at.tm_min); snprintf(d->sub, sizeof d->sub, "%s · trên Android", dshort(al, db)); }
	else { snprintf(d->value, sizeof d->value, "—"); snprintf(d->sub, sizeof d->sub, "Không có báo thức"); }
}
static void t_missed(Tile *v, int *n) {
	const Theme *t = T(); char who[96] = "", w2[96]; time_t at = 0, a2; int c = 0, k;
	for (int s = SRC_AND; s <= SRC_IOS; s++) if ((k = missed_calls((Src)s, w2, sizeof w2, &a2)) > 0) { c += k; if (a2 >= at) { at = a2; snprintf(who, sizeof who, "%s", w2); } }
	if (S.missed > c) c = S.missed;   /* calls missed while Desk was ringing */
	Tile *d = tnew(v, n, "miss", c ? t->bad : t->mut, "Cuộc gọi nhỡ"); char hb[8];
	snprintf(d->value, sizeof d->value, "%d", c);
	if (c && who[0]) snprintf(d->sub, sizeof d->sub, "%s%s%s", who, at ? " · " : "", at ? hm(at, hb) : "");
	else snprintf(d->sub, sizeof d->sub, "%s", c ? "Mở Thông báo để xem" : "Không có cuộc gọi nhỡ");
}
static void t_agenda(Tile *v, int *n) {
	Tile *d = tnew(v, n, "clock", 0xff4f8cff, "Lịch kế tiếp"); CalEvent ev[4]; int ne = cal_events(ev, 4); char hb[8], db[32];
	if (ne) { snprintf(d->value, sizeof d->value, "%s", ev[0].all_day ? "Cả ngày" : hm(ev[0].t, hb)); snprintf(d->sub, sizeof d->sub, "%s · %s", dshort(ev[0].t, db), ev[0].n); }
	else { snprintf(d->value, sizeof d->value, "—"); snprintf(d->sub, sizeof d->sub, "Không có lịch hẹn"); }
}
static void t_note(Tile *v, int *n) {
	Tile *d = tnew(v, n, "check", 0xffffb340, "Việc kế tiếp"); char w[48], task[200], place[160];
	if (note_next_parts(w, sizeof w, task, sizeof task, place, sizeof place)) {
		/* "15:00" or "Mai 09:00": the time part is the big value */
		const char *sp = strrchr(w, ' '); snprintf(d->value, sizeof d->value, "%s", sp ? sp + 1 : w);
		if (sp) snprintf(d->sub, sizeof d->sub, "%.*s · %s", (int)(sp - w), w, task); else snprintf(d->sub, sizeof d->sub, "%s", task);
	} else { snprintf(d->value, sizeof d->value, "—"); snprintf(d->sub, sizeof d->sub, "Desk › Ghi chú để thêm việc"); }
}
static void t_weather(Tile *v, int *n) {
	Weather tmp; const Weather *w = wx_view(ST.city, &tmp);
	Tile *d = tnew(v, n, w ? wx_icon(w->code, w->day) : "weather", 0xfff6c94b, "Thời tiết");
	if (w) { snprintf(d->value, sizeof d->value, "%.0f°", w->t); snprintf(d->sub, sizeof d->sub, "%s · %s", wx_cond(w->code), CITIES[ST.city].n); }
	else { snprintf(d->value, sizeof d->value, "—"); snprintf(d->sub, sizeof d->sub, "Chưa có dữ liệu thời tiết"); }
}
static void t_music(Tile *v, int *n, Src s) {
	char title[160], artist[160]; int st = 0; bool ok = music_peek(s, title, sizeof title, artist, sizeof artist, &st);
	Tile *d = tnew(v, n, st == 1 ? "music" : "pause", T()->ac, s == SRC_AND ? "Nhạc trên Android" : "Nhạc trên iPhone");
	if (ok) { snprintf(d->value, sizeof d->value, "%s", title); snprintf(d->sub, sizeof d->sub, "%s%s", st == 1 ? "" : "Đang dừng · ", artist[0] ? artist : "Không rõ nghệ sĩ"); }
	else { snprintf(d->value, sizeof d->value, "—"); snprintf(d->sub, sizeof d->sub, "Chưa phát nhạc"); }
}
static void t_unread_ios(Tile *v, int *n) {
	int c = 0; for (int i = 0; i < S.nN; i++) c += S.notifs[i].src == SRC_IOS && !S.notifs[i].read;
	Tile *d = tnew(v, n, "msg", 0xfff5f5f7, "Tin chưa đọc"); snprintf(d->value, sizeof d->value, "%d", c);
	snprintf(d->sub, sizeof d->sub, "%s", c ? "Thông báo từ iPhone" : "Đã xem hết thông báo iPhone");
}
static void t_brick(Tile *v, int *n) {
	Tile *d = tnew(v, n, brick_charging() ? "bolt" : "game", T()->ac, dv("Pin Brick"));
	snprintf(d->value, sizeof d->value, "%d%%", brick_battery()); snprintf(d->sub, sizeof d->sub, "%s", brick_charging() ? "Đang sạc" : "Máy này");
}
static void t_connect(Tile *v, int *n) {
	Tile *d = tnew(v, n, "phone", T()->mut, "Điện thoại"); snprintf(d->value, sizeof d->value, "Chưa kết nối");
	snprintf(d->sub, sizeof d->sub, "MENU › Kết nối thiết bị");
}
void face_info(struct tm *q) {
	const Theme *t = T(); char b[200], s[160], b2[32];
	float lw = VW * .36f, x = VX + U(1), y = VY + U(2);
	TStyle ts = num(15); ts.lh = .95f; snprintf(b, sizeof b, "%02d:%02d", q->tm_hour, q->tm_min);
	{ float tw = text_w(ts, b); if (tw > lw) ts.px *= lw / tw; }
	bignum(ts, x, y, 0xffffffff, b); y += ts.px * .95f + U(1.4f);
	snprintf(b, sizeof b, "%s, %d tháng %d", DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1); txt(ui(2.8f, 600), x, y, lw, 0xffffffff, b); y += U(2.8f) * 1.35f + U(.6f);
	Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	snprintf(b, sizeof b, "%d/%d âm lịch · năm %s", L.d, L.m, year_name(L.y, b2)); txt(ui(1.9f, 400), x, y, lw, rgba(255, 255, 255, .7f), b);
	y += U(1.9f) * 1.35f + U(2.6f);
	/* latest notifications fill the lower left */
	if (!S.amb) {
		float cx = VX, cw2 = lw + U(1), bottom = VY + VH - U(7), chh2 = bottom - y;
		if (chh2 > U(12)) {
			dpanel(cx, y, cw2, chh2, U(t->r)); float p = U(1.6f), yy = y + p;
			icon("bell", cx + p, yy, U(2.4f), t->ac); txt(ui(1.8f, 600), cx + p + U(3.4f), yy + U(.2f), cw2 - p * 2 - U(3.4f), MUT, "Thông báo mới"); yy += U(2.4f) + U(1.4f);
			float row = U(2.1f) * 1.35f + U(1.7f) * 1.35f + U(1.4f); int shown = 0;
			for (int k = 0; k < S.nN && yy + row <= y + chh2 - p + U(.4f); k++) {
				const Notif *n = &S.notifs[k]; Canvas *ic = asset_notif_icon(n->app, n->icon_key); float is = U(3.6f);
				if (ic) g_image(S.cv, ic, cx + p, yy + U(.2f), is, is, U(.9f), 1); else g_rrect(S.cv, cx + p, yy + U(.2f), is, is, U(.9f), with_a(t->ac, .35f));
				float tx = cx + p + is + U(1.2f), tw2 = cx + cw2 - p - tx; char hb[8];
				snprintf(s, sizeof s, "%s", n->from[0] ? n->from : n->app);
				TStyle ns = ui(2.1f, n->read ? 500 : 700); txt(ns, tx, yy, tw2 - U(6), INK, s);
				TStyle tr = ui(1.6f, 400); tr.flags = T_RIGHT; text_draw(S.cv, tr, cx + cw2 - p, yy + U(.3f), 0, MUT, hm(n->t, hb));
				if (ST.priv) snprintf(s, sizeof s, "%s", n->app); else snprintf(s, sizeof s, "%s · %s", n->app, n->text);
				txt(ui(1.7f, 400), tx, yy + U(2.1f) * 1.35f, tw2, MUT, s);
				yy += row; shown++;
			}
			if (!shown) txt(ui(1.9f, 400), cx + p, yy, cw2 - p * 2, MUT, "Chưa có thông báo");
		}
	}
	/* right: tiles for whatever is connected */
	Tile v[6]; int n = 0; bool and = S.ph[SRC_AND].on, ios = S.ph[SRC_IOS].on;
	if (and && ios) { t_phone_bat(v, &n, SRC_AND); t_phone_bat(v, &n, SRC_IOS); t_alarm(v, &n); t_missed(v, &n); t_agenda(v, &n); t_note(v, &n); }
	else if (and) { t_phone_bat(v, &n, SRC_AND); t_alarm(v, &n); t_missed(v, &n); t_agenda(v, &n); t_note(v, &n); t_music(v, &n, SRC_AND); }
	else if (ios) { t_phone_bat(v, &n, SRC_IOS); t_missed(v, &n); t_unread_ios(v, &n); t_note(v, &n); t_music(v, &n, SRC_IOS); t_weather(v, &n); }
	else { t_connect(v, &n); t_note(v, &n); t_brick(v, &n); t_weather(v, &n); }
	float gx = VX + lw + U(4), gw = VX + VW - gx, cw = (gw - U(1.4f)) / 2, gy = VY + U(1); int rows = (n + 1) / 2;
	float chh = (VH - U(7) - U(1.4f) * (rows - 1)) / rows;
	for (int i = 0; i < n; i++) tile(gx + (i % 2) * (cw + U(1.4f)), gy + (i / 2) * (chh + U(1.4f)), cw, chh, &v[i]);
}

/* ======================= World clock ======================= */
typedef struct { const char *name, *country; int off_min; int dst; } WCity;   /* dst: 0 none, 1 EU, 2 US/Canada, 3 AU, 4 NZ */
/* the first eight keep their 2.1 Test 1 order: saved slots stay the same */
static const WCity WC[] = {{"Tokyo", "Nhật Bản", 540, 0}, {"London", "Anh", 0, 1}, {"New York", "Mỹ", -300, 2}, {"Sydney", "Úc", 600, 3}, {"Paris", "Pháp", 60, 1}, {"Seoul", "Hàn Quốc", 540, 0}, {"Los Angeles", "Mỹ", -480, 2}, {"Singapore", "Singapore", 480, 0},
	{"Bangkok", "Thái Lan", 420, 0}, {"Jakarta", "Indonesia", 420, 0}, {"Kuala Lumpur", "Malaysia", 480, 0}, {"Manila", "Philippines", 480, 0}, {"Bắc Kinh", "Trung Quốc", 480, 0}, {"Hồng Kông", "Trung Quốc", 480, 0}, {"Đài Bắc", "Đài Loan", 480, 0},
	{"New Delhi", "Ấn Độ", 330, 0}, {"Dubai", "UAE", 240, 0}, {"Moscow", "Nga", 180, 0}, {"Istanbul", "Thổ Nhĩ Kỳ", 180, 0}, {"Berlin", "Đức", 60, 1}, {"Madrid", "Tây Ban Nha", 60, 1}, {"Rome", "Ý", 60, 1}, {"Amsterdam", "Hà Lan", 60, 1},
	{"Johannesburg", "Nam Phi", 120, 0}, {"São Paulo", "Brazil", -180, 0}, {"Toronto", "Canada", -300, 2}, {"Chicago", "Mỹ", -360, 2}, {"Denver", "Mỹ", -420, 2}, {"Vancouver", "Canada", -480, 2}, {"Mexico City", "Mexico", -360, 0},
	{"Honolulu", "Mỹ (Hawaii)", -600, 0}, {"Melbourne", "Úc", 600, 3}, {"Auckland", "New Zealand", 720, 4}};
static const int WC_N = sizeof WC / sizeof *WC;
static int dow_of(int y, int m, int d) { static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4}; if (m < 3) y--; return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7; }
static int nth_sunday(int y, int m, int n) { int first = 1 + (7 - dow_of(y, m, 1)) % 7; return first + 7 * (n - 1); }
static int last_sunday(int y, int m, int days) { return days - dow_of(y, m, days); }
static time_t utc_of(int y, int m, int d, int h) { struct tm t = {0}; t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = h; return timegm(&t); }
static int city_offset(const WCity *c, time_t now) {
	struct tm u; gmtime_r(&now, &u); int y = u.tm_year + 1900; bool dst = false;
	if (c->dst == 1) dst = now >= utc_of(y, 3, last_sunday(y, 3, 31), 1) && now < utc_of(y, 10, last_sunday(y, 10, 31), 1);
	else if (c->dst == 2) { int std = c->off_min / 60; dst = now >= utc_of(y, 3, nth_sunday(y, 3, 2), 2 - std) && now < utc_of(y, 11, nth_sunday(y, 11, 1), 1 - std); }
	else if (c->dst == 3) dst = !(now >= utc_of(y, 4, nth_sunday(y, 4, 1), 2 - 11) && now < utc_of(y, 10, nth_sunday(y, 10, 1), 2 - 10));
	else if (c->dst == 4) dst = !(now >= utc_of(y, 4, nth_sunday(y, 4, 1), 3 - 13) && now < utc_of(y, 9, last_sunday(y, 9, 30), 2 - 12));
	return c->off_min + (dst ? 60 : 0);
}
void cg_secs(TStyle st, float x0, float x1, float y, float cw, float ch, uint32_t col, int face);
static void mini_dial(float cx, float cy, float r, int h, int m, bool day) {
	Canvas *c = S.cv; uint32_t ink = day ? 0xff26221c : 0xffe6ebff;
	g_shadow(c, cx - r, cy - r, r * 2, r * 2, r, U(1.2f), U(.5f), rgba(0, 0, 0, .45f));
	g_circle(c, cx, cy, r, day ? 0xfff3eee3 : 0xff1d2547);
	g_ring(c, cx, cy, r - .5f, 1.2f, day ? rgba(0, 0, 0, .18f) : rgba(255, 255, 255, .22f));
	for (int i = 0; i < 12; i++) { float a = i * 30 * (float)M_PI / 180, r1 = r * (i % 3 ? .84f : .76f); g_line(c, cx + sinf(a) * r1, cy - cosf(a) * r1, cx + sinf(a) * r * .9f, cy - cosf(a) * r * .9f, i % 3 ? 1 : 1.8f, with_a(ink, i % 3 ? .45f : .8f)); }
	float ha = ((h % 12) + m / 60.f) * 30 * (float)M_PI / 180, ma = m * 6 * (float)M_PI / 180;
	g_line(c, cx, cy, cx + sinf(ha) * r * .5f, cy - cosf(ha) * r * .5f, fmaxf(2.4f, r * .1f), ink);
	g_line(c, cx, cy, cx + sinf(ma) * r * .76f, cy - cosf(ma) * r * .76f, fmaxf(1.6f, r * .065f), ink);
	g_circle(c, cx, cy, fmaxf(2, r * .08f), 0xffff9f43);
}
/* 24 hours of sky: night, dawn, day, dusk; a dot marks the city's hour */
static uint32_t sky_at(float h) {
	static const float H[] = {0, 4.5f, 6, 7.5f, 16.5f, 18, 19.5f, 24};
	static const uint32_t C[] = {0xff141a3c, 0xff141a3c, 0xffff9a62, 0xff79c3ff, 0xff79c3ff, 0xffff7a55, 0xff141a3c, 0xff141a3c};
	for (int i = 0; i < 7; i++) if (h <= H[i + 1]) return mixc(C[i], C[i + 1], (h - H[i]) / (H[i + 1] - H[i]));
	return C[7];
}
static void day_bar(float x, float y, float w, float h, int hour, int min) {
	for (int i = 0; i < (int)w; i++) g_fill(S.cv, x + i, y, 1, h, sky_at(24.f * i / w));
	g_rrect_stroke(S.cv, x - .5f, y - .5f, w + 1, h + 1, h / 2, 1.2f, rgba(8, 11, 16, .9f));
	float mx = x + w * (hour + min / 60.f) / 24; g_circle(S.cv, mx, y + h / 2, h * 1.05f, 0xff0a0d14); g_circle(S.cv, mx, y + h / 2, h * .72f, 0xffffffff);
}
void face_world(struct tm *q) {
	const Theme *t = T(); char b[128], o[48]; time_t now = time(NULL);
	struct tm lt; localtime_r(&now, &lt); int local_off = (int)(lt.tm_gmtoff / 60);
	/* left: here */
	float lx = VX + U(1.5f), lw = U(33), block = U(1.6f) * 1.35f + U(.6f) + U(2.8f) * 1.35f + U(.6f) + U(13) + U(1.6f) + U(2.2f) * 1.35f + U(.4f) + U(1.8f) * 1.35f + U(2.4f) + U(1.2f);
	float y = VY + VH / 2 - block / 2;
	TStyle cap = ui(1.55f, 700); cap.track = .24f; txt(cap, lx, y, lw, t->ac, "TẠI ĐÂY"); y += U(1.55f) * 1.35f + U(.6f);
	txt(ui(2.8f, 700), lx, y, lw, INK, CITIES[ST.city].n); y += U(2.8f) * 1.35f + U(.6f);
	TStyle ts = num(13); ts.lh = 1; snprintf(b, sizeof b, "%02d:%02d", q->tm_hour, q->tm_min);
	TStyle ss = num(5.2f); float cw = text_w(ss, "0") * 1.08f, room = lw - cw * 2 - U(1.6f);
	{ float w0 = text_w(ts, b); if (w0 > room) { ts.px *= room / w0; ss.px *= room / w0; cw = text_w(ss, "0") * 1.08f; } }
	bignum(ts, lx, y, INK, b);
	float tw = text_w(ts, b), ch = ss.px * 1.3f, base = text_base(ts, y), sy = base - (ch / 2 + ss.px * .36f);
	cg_secs(ss, lx + tw + U(1.2f), lx + tw + U(1.2f) + cw, sy, cw, ch, with_a(t->ac, 1), 11);
	y += ts.px + U(1.6f);
	snprintf(b, sizeof b, "%s, %d tháng %d", DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1); txt(ui(2.2f, 500), lx, y, lw, INK, b); y += U(2.2f) * 1.35f + U(.4f);
	snprintf(b, sizeof b, "Múi giờ GMT%+d%s", local_off / 60, local_off % 60 ? ":30" : ""); txt(ui(1.8f, 400), lx, y, lw, MUT, b); y += U(1.8f) * 1.35f + U(2.4f);
	day_bar(lx, y, lw - U(2), U(1.2f), q->tm_hour, q->tm_min);
	/* right: three cities */
	float rx = VX + U(37), rw = VX + VW - rx, gap = U(1.3f), rh = (VH - U(1) - gap * 2) / 3, ry = VY + U(.5f);
	for (int k = 0; k < 3; k++, ry += rh + gap) {
		const WCity *c = &WC[ST.wc[k] % WC_N]; int off = city_offset(c, now); time_t ts2 = now + off * 60; struct tm ct; gmtime_r(&ts2, &ct);
		bool day = ct.tm_hour >= 6 && ct.tm_hour < 18, sel = ST.wc_sel == k;
		dpanel(rx, ry, rw, rh, U(t->r));
		if (sel && !S.amb) g_rrect_stroke(S.cv, rx - U(.3f), ry - U(.3f), rw + U(.6f), rh + U(.6f), U(t->r + .3f), U(.3f), t->ac);
		float r = fminf(rh * .3f, U(5.4f)), dcx = rx + U(2.2f) + r, dcy = ry + rh * .44f;
		mini_dial(dcx, dcy, r, ct.tm_hour, ct.tm_min, day);
		float tx = dcx + r + U(2.4f), tr = rx + rw - U(2.2f);
		TStyle cs = num(5.8f); cs.lh = 1; cs.flags |= T_RIGHT; snprintf(b, sizeof b, "%02d:%02d", ct.tm_hour, ct.tm_min);
		float tww = text_w(cs, b); bignum(cs, tr, ry + U(1.8f), INK, b);
		txt(ui(2.6f, 700), tx, ry + U(2.2f), tr - tww - U(2) - tx, INK, c->name);
		int dd = (ct.tm_year - q->tm_year) * 400 + ct.tm_yday - q->tm_yday; if (dd > 1) dd = -1; if (dd < -1) dd = 1;
		int diff = off - local_off;
		if (!diff) snprintf(o, sizeof o, "cùng giờ"); else if (diff % 60) snprintf(o, sizeof o, "%+d giờ %d phút", diff / 60, abs(diff % 60)); else snprintf(o, sizeof o, "%+d giờ", diff / 60);
		snprintf(b, sizeof b, "%s · %s, %s", c->country, dd == 0 ? "hôm nay" : dd > 0 ? "ngày mai" : "hôm qua", o);
		float tagw = 0;
		if (sel && !S.amb) { TStyle gs = ui(1.5f, 700); const char *tg = "Y · ĐỔI"; tagw = text_w(gs, tg) + U(2); float gy = ry + U(1.8f) + U(5.8f) + U(.8f);
			g_rrect(S.cv, tr - tagw, gy, tagw, U(1.5f) * 1.35f + U(.5f), U(.9f), with_a(t->ac, .25f)); txt(gs, tr - tagw + U(1), gy + U(.25f), 0, t->ac, tg); tagw += U(1); }
		txt(ui(1.75f, 400), tx, ry + U(1.8f) + U(5.8f) + U(.9f), tr - tx - tagw, dd == 0 ? MUT : 0xffffc06a, b);
		day_bar(tx, ry + rh - U(3.4f), tr - tx, U(1.1f), ct.tm_hour, ct.tm_min);
	}
}
const char *face_world_city(int slot) { return WC[ST.wc[slot] % WC_N].name; }
/* Y on the world clock: a list of cities, east to west, with their time now */
static int ord[64], ordn;
static void city_order(void) {
	time_t now = time(NULL); ordn = 0; for (int i = 0; i < WC_N && i < 64; i++) ord[ordn++] = i;
	for (int i = 1; i < ordn; i++) { int v = ord[i], ov = city_offset(&WC[v], now), j = i - 1; while (j >= 0 && city_offset(&WC[ord[j]], now) < ov) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = v; }
}
void face_world_key(Key k) {
	if (k == K_UP || k == K_DOWN) { ST.wc_sel = (ST.wc_sel + (k == K_DOWN ? 1 : 2)) % 3; dirty(); return; }
	if (k == K_Y) {
		city_order(); sheet_open(SH_CITY); S.sh.i = 0;
		for (int i = 0; i < ordn; i++) if (ord[i] == ST.wc[ST.wc_sel % 3] % WC_N) S.sh.i = i;
	}
}
float world_city_body(float x, float y, float w, bool draw) {
	const Theme *t = T(); float y0 = y; char b[96], o[48]; time_t now = time(NULL); int slot = ST.wc_sel % 3;
	struct tm lt; localtime_r(&now, &lt); int local_off = (int)(lt.tm_gmtoff / 60);
	if (!ordn) city_order();
	snprintf(b, sizeof b, "Thành phố cho ô %d", slot + 1); if (draw) txt(ui(3, 600), x, y, w, t->ink, b); y += U(3) * 1.35f + U(1);
	int vis = 7, first = S.sh.i - 3; if (first > ordn - vis) first = ordn - vis; if (first < 0) first = 0;
	float rh = U(2.1f) * 1.35f + U(1.4f);
	for (int r = first; r < ordn && r < first + vis; r++) {
		const WCity *c = &WC[ord[r]]; bool on = r == S.sh.i; int other = -1;
		for (int k = 0; k < 3; k++) if (k != slot && ST.wc[k] % WC_N == ord[r]) other = k;
		if (draw) {
			g_rrect(S.cv, x, y, w, rh, U(1.2f), on ? with_a(t->ac, .22f) : t->chip); if (on) focus(x, y, w, rh, U(1.2f));
			float nx = x + U(1.6f); nx += txt(ui(2.1f, 700), nx, y + U(.7f), w * .42f, t->ink, c->name) + U(1);
			snprintf(o, sizeof o, "%s%s", c->country, other >= 0 ? (other == 0 ? " · đang ở ô 1" : other == 1 ? " · đang ở ô 2" : " · đang ở ô 3") : "");
			txt(ui(1.7f, 400), nx, y + U(1.05f), w * .62f - (nx - x), other >= 0 ? t->warn : t->mut, o);
			int off = city_offset(c, now), diff = off - local_off; time_t ts = now + off * 60; struct tm ct; gmtime_r(&ts, &ct);
			if (!diff) snprintf(o, sizeof o, "cùng giờ"); else if (diff % 60) snprintf(o, sizeof o, "%+d:%02d", diff / 60, abs(diff % 60)); else snprintf(o, sizeof o, "%+d giờ", diff / 60);
			snprintf(b, sizeof b, "%02d:%02d  ·  %s", ct.tm_hour, ct.tm_min, o); TStyle rs = ui(2.0f, 500); rs.flags = T_RIGHT; txt(rs, x + w - U(1.6f), y + U(.8f), 0, t->ink, b);
		}
		y += rh + U(.5f);
	}
	if (draw) { snprintf(b, sizeof b, "↑↓ chọn · L1/R1 trang · A đặt vào ô %d · B quay lại · %d/%d", slot + 1, S.sh.i + 1, ordn); txt(ui(1.7f, 400), x, y + U(.4f), w, t->mut, b); }
	y += U(3);
	return y - y0;
}
void world_city_key(Key k) {
	if (!ordn) city_order();
	if (k == K_UP || k == K_DOWN) { S.sh.i = (S.sh.i + (k == K_DOWN ? 1 : ordn - 1)) % ordn; dirty(); return; }
	if (k == K_L1 || k == K_R1) { S.sh.i += k == K_R1 ? 7 : -7; if (S.sh.i < 0) S.sh.i = 0; if (S.sh.i >= ordn) S.sh.i = ordn - 1; dirty(); return; }
	if (k == K_B) { sheet_close(); return; }
	if (k != K_A) return;
	int slot = ST.wc_sel % 3, pick = ord[S.sh.i];
	for (int j = 0; j < 3; j++) if (j != slot && ST.wc[j] % WC_N == pick) ST.wc[j] = ST.wc[slot];   /* already shown elsewhere: swap */
	ST.wc[slot] = pick; settings_save(); sheet_close(); toast("Ô %d: %s", slot + 1, WC[pick].name); dirty();
}
