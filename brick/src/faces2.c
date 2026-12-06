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

/* ======================= Nixie ======================= */
static void nixie_tube(float x, float y, float w, float h, int digit, float scale) {
	Canvas *c = S.cv; float r = w * .32f;
	g_shadow(c, x, y, w, h, r, U(2.4f), U(1), rgba(0, 0, 0, .6f));
	g_rrect_v(c, x, y, w, h, r, rgba(70, 58, 48, .55f), rgba(22, 16, 12, .75f));
	/* anode mesh */
	float step = w / 9;
	for (float yy = y + r * .6f; yy < y + h - U(1); yy += step * .86f) g_line(c, x + w * .16f, yy, x + w * .84f, yy, 1, rgba(150, 120, 90, .08f));
	for (float xx = x + w * .16f; xx <= x + w * .84f + 1; xx += step) g_line(c, xx, y + r * .6f, xx, y + h - U(1), 1, rgba(150, 120, 90, .08f));
	/* the unlit cathode stack */
	TStyle s = sty(F_SERIF, 19 * scale, 300); s.lh = 1; s.flags = T_CENTER;
	float ty = y + h / 2 - s.px * .62f;
	char b[4];
	for (int d = 0; d < 10; d++) { snprintf(b, sizeof b, "%d", d); text_draw(c, s, x + w / 2, ty, 0, rgba(120, 100, 80, .10f), b); }
	snprintf(b, sizeof b, "%d", digit);
	TStyle gs = s; gs.flags = 0; float dw = text_w(gs, b);
	glow_text(gs, x + w / 2 - dw / 2, ty, b, U(1.6f) * scale, rgba(255, 110, 20, .85f));
	glow_text(gs, x + w / 2 - dw / 2, ty, b, U(.5f) * scale, rgba(255, 150, 60, .9f));
	text_draw(c, s, x + w / 2, ty, 0, 0xffffd9a8, b);
	/* glass rim and highlight */
	g_rrect_stroke(c, x, y, w, h, r, 1.2f, rgba(255, 235, 210, .22f));
	g_rrect(c, x + w * .14f, y + h * .05f, w * .16f, h * .55f, w * .08f, rgba(255, 255, 255, .07f));
	/* socket */
	float sh = U(2.6f) * scale, sx = x - w * .06f, sw = w * 1.12f;
	g_rrect_v(c, sx, y + h - sh * .4f, sw, sh, sh * .3f, 0xff3d3833, 0xff171411);
	g_fill(c, sx + sw * .1f, y + h - sh * .4f + sh * .25f, sw * .8f, 1, rgba(255, 255, 255, .12f));
}
static void nixie_dot(float cx, float cy, float r, bool on) {
	g_circle(S.cv, cx, cy, r * 1.6f, rgba(50, 40, 32, .6f));
	if (!on) { g_circle(S.cv, cx, cy, r, rgba(120, 80, 50, .35f)); return; }
	g_radial(S.cv, cx - r * 4, cy - r * 4, r * 8, r * 8, 0, cx, cy, r * 4, r * 4, rgba(255, 110, 20, .55f));
	g_circle(S.cv, cx, cy, r, 0xffffc070);
}
void face_nixie(struct tm *q) {
	float tw = U(14.6f), th = U(26), gap = U(1.6f), col = U(4.6f), stw = U(8.2f), sth = U(14.6f);
	float total = tw * 4 + gap * 2 + col + gap + stw * 2 + gap * .6f;
	float x = VX + VW / 2 - total / 2, y = VY + VH / 2 - th / 2 - U(3);
	int hh = q->tm_hour, mm = q->tm_min, ss = q->tm_sec;
	nixie_tube(x, y, tw, th, hh / 10, 1); x += tw + gap;
	nixie_tube(x, y, tw, th, hh % 10, 1); x += tw;
	nixie_dot(x + col / 2, y + th * .38f, U(.7f), ss % 2 == 0); nixie_dot(x + col / 2, y + th * .62f, U(.7f), ss % 2 == 0); x += col;
	nixie_tube(x, y, tw, th, mm / 10, 1); x += tw + gap;
	nixie_tube(x, y, tw, th, mm % 10, 1); x += tw + gap;
	float sy = y + th - sth;
	nixie_tube(x, sy, stw, sth, ss / 10, .56f); x += stw + gap * .6f;
	nixie_tube(x, sy, stw, sth, ss % 10, .56f);
	if (S.amb) return;
	char b[96]; snprintf(b, sizeof b, "%s  ·  %02d.%02d.%d", DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	TStyle ds = sty(F_TECH, 2.6f, 500); ds.track = .12f; txt_c(ds, VX + VW / 2, y + th + U(4.2f), 0xffd9a06a, b);
}

/* ======================= LCD (Casio / Game Boy) ======================= */
static const unsigned char SEG[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};   /* gfedcba */
static float lcd_slant;
static void seg_line(float x0, float y0, float x1, float y1, float t, float cy, uint32_t col) {
	g_line(S.cv, x0 + (cy - y0) * lcd_slant, y0, x1 + (cy - y1) * lcd_slant, y1, t, col);
}
static void seg_digit(float x, float y, float w, float h, float t, int d, uint32_t on, uint32_t off) {
	float g = t * .55f, cy = y + h / 2, l = x + t / 2, r = x + w - t / 2, top = y + t / 2, mid = y + h / 2, bot = y + h - t / 2;
	float P[7][4] = {{l + g, top, r - g, top}, {r, top + g, r, mid - g}, {r, mid + g, r, bot - g}, {l + g, bot, r - g, bot}, {l, mid + g, l, bot - g}, {l, top + g, l, mid - g}, {l + g, mid, r - g, mid}};
	unsigned m = d >= 0 && d <= 9 ? SEG[d] : 0;
	for (int i = 0; i < 7; i++) seg_line(P[i][0], P[i][1], P[i][2], P[i][3], t, cy, (m >> i) & 1 ? on : off);
}
static float seg_pair(float x, float y, float w, float h, float t, float gap, int v, uint32_t on, uint32_t off) {
	seg_digit(x, y, w, h, t, v / 10, on, off); seg_digit(x + w + gap, y, w, h, t, v % 10, on, off); return w * 2 + gap;
}
void face_lcd(struct tm *q) {
	Canvas *c = S.cv; char b[64];
	float bw = U(84), bh = U(50), bx = VX + VW / 2 - bw / 2, by = VY + VH / 2 - bh / 2 - U(1);
	g_shadow(c, bx, by, bw, bh, U(6), U(3), U(1.4f), rgba(0, 0, 0, .65f));
	g_rrect_v(c, bx, by, bw, bh, U(6), 0xff43474d, 0xff1b1e21);
	g_rrect_stroke(c, bx + 1, by + 1, bw - 2, bh - 2, U(6), 1, rgba(255, 255, 255, .10f));
	TStyle lb = sty(F_TECH, 1.7f, 600); lb.track = .28f;
	txt(lb, bx + U(5), by + U(2.2f), 0, 0xffc9ccd0, "NXT RETRO");
	TStyle lr = lb; lr.flags = T_RIGHT; text_draw(c, lr, bx + bw - U(5), by + U(2.2f), 0, 0xff9aa0a6, "ALARM · CHRONOGRAPH");
	float px = bx + U(4.6f), py = by + U(6.6f), pw = bw - U(9.2f), ph = bh - U(13.8f);
	g_rrect_v(c, px, py, pw, ph, U(2), 0xffc5ceac, 0xffa8b28e);
	g_rrect_stroke(c, px, py, pw, ph, U(2), U(.5f), rgba(0, 0, 0, .35f));
	g_fill(c, px + U(1), py + U(.6f), pw - U(2), U(.4f), rgba(255, 255, 255, .18f));
	uint32_t on = 0xf0202a1d, off = 0x12202a1d;
	TStyle sm = sty(F_PIXEL, 2.6f, 400); sm.lh = 1;
	snprintf(b, sizeof b, "%s", DOWS[q->tm_wday]); txt(sm, px + U(2.4f), py + U(1.8f), 0, on, b);
	snprintf(b, sizeof b, "%02d-%02d", q->tm_mday, q->tm_mon + 1); txt(sm, px + U(9.4f), py + U(1.8f), 0, on, b);
	TStyle sr = sm; sr.flags = T_RIGHT; text_draw(c, sr, px + pw - U(2.4f), py + U(1.8f), 0, on, "24H");
	if (S.ph[SRC_AND].on || S.ph[SRC_IOS].on) { int bat = S.ph[SRC_AND].on ? S.ph[SRC_AND].bat : S.ph[SRC_IOS].bat; if (bat >= 0) { snprintf(b, sizeof b, "%d%%", bat); text_draw(c, sr, px + pw - U(9.6f), py + U(1.8f), 0, on, b); } }
	lcd_slant = .07f;
	float dh = U(19), dw = U(10.4f), t = U(1.75f), gap = U(2.2f), y = py + U(6.4f);
	float sdw = U(5.4f), sdh = U(9.6f), st = U(1.05f);
	float total = dw * 4 + gap * 2 + U(4.2f) + U(1.6f) + sdw * 2 + U(1.2f);
	float x = px + pw / 2 - total / 2;
	x += seg_pair(x, y, dw, dh, t, gap, q->tm_hour, on, off);
	bool blink = q->tm_sec % 2 == 0; float cx = x + U(2.1f);
	g_rrect(c, cx - t / 2 + (y + dh / 2 - (y + dh * .3f)) * lcd_slant, y + dh * .3f - t / 2, t, t, t * .2f, blink ? on : off);
	g_rrect(c, cx - t / 2 + (y + dh / 2 - (y + dh * .7f)) * lcd_slant, y + dh * .7f - t / 2, t, t, t * .2f, blink ? on : off);
	x += U(4.2f);
	x += seg_pair(x, y, dw, dh, t, gap, q->tm_min, on, off) + U(1.6f);
	seg_pair(x, y + dh - sdh, sdw, sdh, st, U(1.2f), q->tm_sec, on, off);
	lcd_slant = 0;
	if (!S.amb) {
		Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
		Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
		if (d) snprintf(b, sizeof b, "%d/%d AL  %.0f°C", L.d, L.m, d->t); else snprintf(b, sizeof b, "%d/%d AL", L.d, L.m);
		txt(sm, px + U(2.4f), py + ph - U(4.2f), 0, on, b);
		text_draw(c, sr, px + pw - U(2.4f), py + ph - U(4.2f), 0, on, S.missed ? "MISS" : "DESK");
	}
	TStyle foot = lb; foot.flags = T_CENTER; foot.px *= .9f; text_draw(c, foot, bx + bw / 2, by + bh - U(4.6f), 0, 0xff8d9399, "WATER RESIST · LIGHT · MODE");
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
	const Theme *t = T(); bool lit[6][7]; word_lit(q, lit);
	float pw = VW * .86f, ph = VH * .9f, px = VX + VW / 2 - pw / 2, py = VY + VH / 2 - ph / 2;
	g_shadow(S.cv, px, py, pw, ph, U(3), U(3), U(1), rgba(0, 0, 0, .45f));
	g_rrect_v(S.cv, px, py, pw, ph, U(3), rgba(12, 14, 18, .86f), rgba(4, 5, 7, .9f));
	g_rrect_stroke(S.cv, px, py, pw, ph, U(3), 1, rgba(255, 255, 255, .08f));
	TStyle ws = ui(4.4f, 700); ws.lh = 1.05f; ws.track = .06f;
	{	/* one size for every row: the widest row fits with a fixed word gap */
		float widest = 0;
		for (int r = 0; r < 6; r++) { float tot = 0; int n = 0; while (n < 7 && WROW[r][n]) { tot += text_w(ws, WROW[r][n]); n++; } widest = fmaxf(widest, tot + U(2.4f) * (n - 1)); }
		if (widest > pw - U(8)) ws.px *= (pw - U(8)) / widest;
	}
	float rh = ws.px * 1.05f, rg = U(2.2f), y = py + ph / 2 - (rh * 6 + rg * 5) / 2 - U(1.6f);
	uint32_t hot = mixc(0xffffffff, t->ac, .35f);
	for (int r = 0; r < 6; r++) {
		float tot = 0; int n = 0; while (n < 7 && WROW[r][n]) { tot += text_w(ws, WROW[r][n]); n++; }
		float sp = n > 1 ? fmaxf(U(2.4f), fminf(U(4), (pw - U(8) - tot) / (n - 1))) : 0, x = px + pw / 2 - (tot + sp * (n - 1)) / 2;
		for (int i = 0; i < n; i++) {
			if (lit[r][i]) { glow_text(ws, x, y, WROW[r][i], U(1.1f), with_a(t->ac, .75f)); txt(ws, x, y, 0, hot, WROW[r][i]); }
			else txt(ws, x, y, 0, rgba(255, 255, 255, .12f), WROW[r][i]);
			x += text_w(ws, WROW[r][i]) + sp;
		}
		y += rh + rg;
	}
	int extra = q->tm_min % 5; float dx = px + pw / 2 - U(4.5f);
	for (int i = 0; i < 4; i++) g_circle(S.cv, dx + i * U(3), py + ph - U(4.2f), U(.6f), i < extra ? hot : rgba(255, 255, 255, .12f));
	if (S.amb) return;
	char b[64]; snprintf(b, sizeof b, "%02d:%02d · %s %d/%d", q->tm_hour, q->tm_min, DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1);
	TStyle ss = ui(1.8f, 500); txt_c(ss, px + pw / 2, py + ph - U(2.6f) + U(.2f), rgba(255, 255, 255, .45f), b);
}

/* ======================= Info board ======================= */
/* Tiles follow what is connected: Android only, iPhone only, both, or none. */
typedef struct { const char *ic; uint32_t icc; char label[48], value[96], sub[200]; } Tile;
static void tile(float x, float y, float w, float h, const Tile *d) {
	const Theme *t = T(); card(x, y, w, h);
	float p = U(1.6f); icon(d->ic, x + p, y + p, U(2.6f), d->icc);
	txt(ui(1.75f, 500), x + p + U(3.6f), y + p + U(.25f), w - p * 2 - U(3.6f), t->mut, d->label);
	TStyle vs = ui(3.6f, 700); vs.lh = 1.1f; if (text_w(vs, d->value) > w - p * 2) { vs = ui(2.5f, 700); vs.lh = 1.1f; }
	txt(vs, x + p, y + p + U(3.6f), w - p * 2, t->ink, d->value);
	if (d->sub[0]) txt(ui(1.65f, 400), x + p, y + h - p - U(1.65f) * 1.35f, w - p * 2, t->mut, d->sub);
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
	Tile *d = tnew(v, n, brick_charging() ? "bolt" : "game", T()->ac, "Pin Brick");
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
			card(cx, y, cw2, chh2); float p = U(1.6f), yy = y + p;
			icon("bell", cx + p, yy, U(2.4f), t->ac); txt(ui(1.8f, 600), cx + p + U(3.4f), yy + U(.2f), cw2 - p * 2 - U(3.4f), t->mut, "Thông báo mới"); yy += U(2.4f) + U(1.4f);
			float row = U(2.1f) * 1.35f + U(1.7f) * 1.35f + U(1.4f); int shown = 0;
			for (int k = 0; k < S.nN && yy + row <= y + chh2 - p + U(.4f); k++) {
				const Notif *n = &S.notifs[k]; Canvas *ic = asset_notif_icon(n->app, n->icon_key); float is = U(3.6f);
				if (ic) g_image(S.cv, ic, cx + p, yy + U(.2f), is, is, U(.9f), 1); else g_rrect(S.cv, cx + p, yy + U(.2f), is, is, U(.9f), with_a(t->ac, .35f));
				float tx = cx + p + is + U(1.2f), tw2 = cx + cw2 - p - tx; char hb[8];
				snprintf(s, sizeof s, "%s", n->from[0] ? n->from : n->app);
				TStyle ns = ui(2.1f, n->read ? 500 : 700); txt(ns, tx, yy, tw2 - U(6), t->ink, s);
				TStyle tr = ui(1.6f, 400); tr.flags = T_RIGHT; text_draw(S.cv, tr, cx + cw2 - p, yy + U(.3f), 0, t->mut, hm(n->t, hb));
				if (ST.priv) snprintf(s, sizeof s, "%s", n->app); else snprintf(s, sizeof s, "%s · %s", n->app, n->text);
				txt(ui(1.7f, 400), tx, yy + U(2.1f) * 1.35f, tw2, t->mut, s);
				yy += row; shown++;
			}
			if (!shown) txt(ui(1.9f, 400), cx + p, yy, cw2 - p * 2, t->mut, "Chưa có thông báo");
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
typedef struct { const char *name, *country; int off_min; int dst; } WCity;   /* dst: 0 none, 1 EU, 2 US, 3 AU */
static const WCity WC[] = {{"Tokyo", "Nhật Bản", 540, 0}, {"London", "Anh", 0, 1}, {"New York", "Mỹ", -300, 2}, {"Sydney", "Úc", 600, 3}, {"Paris", "Pháp", 60, 1}, {"Seoul", "Hàn Quốc", 540, 0}, {"Los Angeles", "Mỹ", -480, 2}, {"Singapore", "Singapore", 480, 0}};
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
	return c->off_min + (dst ? 60 : 0);
}
void face_world(struct tm *q) {
	const Theme *t = T(); char b[96], o[48]; time_t now = time(NULL);
	struct tm lt; localtime_r(&now, &lt); int local_off = (int)(lt.tm_gmtoff / 60);
	int n = 4; float gap = U(1.4f), cw = (VW - gap * (n - 1)) / n, ch = U(26), y = VY + VH / 2 - ch / 2 - U(3);
	for (int k = 0; k < n; k++) {
		float x = VX + k * (cw + gap); int off; const char *name, *country; struct tm ct;
		if (k == 0) { off = local_off; name = "Tại đây"; country = CITIES[ST.city].n; ct = *q; }
		else { const WCity *c = &WC[ST.wc[k - 1] % WC_N]; off = city_offset(c, now); name = c->name; country = c->country; time_t ts = now + off * 60; gmtime_r(&ts, &ct); }
		bool day = ct.tm_hour >= 6 && ct.tm_hour < 18;
		card(x, y, cw, ch);
		g_rrect_v(S.cv, x, y, cw, U(1), U(.5f), day ? 0xfff6c94b : 0xff5b6cff, day ? 0xfff6c94b : 0xff5b6cff);
		float p = U(1.8f), yy = y + p + U(.6f);
		icon(day ? "sun" : "moon", x + cw - p - U(3), yy, U(3), day ? 0xfff6c94b : 0xffaab4ff);
		txt(ui(2.6f, 700), x + p, yy, cw - p * 2 - U(3.6f), t->ink, name); yy += U(2.6f) * 1.35f;
		txt(ui(1.7f, 400), x + p, yy, cw - p * 2, t->mut, country); yy += U(1.7f) * 1.35f + U(2.6f);
		TStyle ts = num(8.6f); ts.lh = .95f; snprintf(b, sizeof b, "%02d:%02d", ct.tm_hour, ct.tm_min);
		{ float tw = text_w(ts, b); if (tw > cw - p * 2) ts.px *= (cw - p * 2) / tw; }
		bignum(ts, x + p, yy, t->ink, b); yy += ts.px * .95f + U(1.6f);
		int dd = (ct.tm_year - q->tm_year) * 400 + ct.tm_yday - q->tm_yday; if (dd > 1) dd = -1; if (dd < -1) dd = 1;
		int diff = off - local_off;
		if (k == 0) snprintf(o, sizeof o, "GMT%+d", off / 60);
		else if (!diff) snprintf(o, sizeof o, "Cùng giờ");
		else if (diff % 60) snprintf(o, sizeof o, "%+d giờ %d phút", diff / 60, abs(diff % 60));
		else snprintf(o, sizeof o, "%+d giờ", diff / 60);
		snprintf(b, sizeof b, "%s · %s", dd == 0 ? "Hôm nay" : dd > 0 ? "Ngày mai" : "Hôm qua", o);
		txt(ui(1.75f, 500), x + p, yy, cw - p * 2, dd == 0 ? t->mut : t->warn, b);
	}
	if (S.amb) return;
	txt_c(ui(1.75f, 400), VX + VW / 2, y + ch + U(2.4f), rgba(255, 255, 255, .6f), "Y: đổi thành phố ở ô đang chọn · ↑↓ chọn ô");
	float sx = VX + (ST.wc_sel + 1) * (cw + gap); g_rrect_stroke(S.cv, sx - U(.4f), y - U(.4f), cw + U(.8f), ch + U(.8f), U(t->r + .8f), U(.35f), t->ac);
}
const char *face_world_city(int slot) { return WC[ST.wc[slot] % WC_N].name; }
void face_world_key(Key k) {
	if (k == K_UP || k == K_DOWN) { ST.wc_sel = (ST.wc_sel + (k == K_DOWN ? 1 : 2)) % 3; dirty(); return; }
	if (k == K_Y) {
		int s = ST.wc_sel % 3, next = ST.wc[s];
		for (int tries = 0; tries < WC_N; tries++) { next = (next + 1) % WC_N; if (next != ST.wc[(s + 1) % 3] && next != ST.wc[(s + 2) % 3]) break; }
		ST.wc[s] = next; settings_save(); toast("Ô %d: %s", s + 1, WC[next].name); dirty();
	}
}
