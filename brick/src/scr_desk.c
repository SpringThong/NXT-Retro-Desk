/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — Desk: Đồng hồ (7 faces), Thời tiết, Nghe nhạc, Hình nền.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

const char *FACES[] = {"Hình nền", "Kim cổ điển", "Lật số", "Vòng sáng", "Lịch âm", "LED retro", "Lịch hẹn", "Nixie", "LCD", "Đồng hồ chữ", "Bảng thông tin", "Giờ thế giới"};
const int FACE_N = 12;
#define VX U(3.6f)
#define VY U(13.6f)
#define VW (W_ - U(7.2f))
#define VH (H_ - U(13.6f) - U(3.4f))
static float LBH(void) { return U(1.85f) * 1.35f; }
static bool lgx(void) { return T()->glass && ST.glass; }
static struct tm now_tm(void) { time_t t = time(NULL); struct tm q; localtime_r(&t, &q); return q; }
static void tag(float x, float y, const char *s, int cls, float *adv) {
	const Theme *t = T(); TStyle st = ui(1.7f, 500); float w = text_w(st, s) + U(2), h = U(1.7f) * 1.35f + U(.5f);
	uint32_t c = cls == 1 ? t->warn : cls == 2 ? t->bad : t->ink;
	g_rrect_stroke(S.cv, x, y, w, h, U(.7f), 1, cls ? c : t->bd); txt(st, x + U(1), y + U(.25f), 0, c, s); if (adv) *adv = w;
}

/* ======================= CLOCK ======================= */
void clock_bg(void) {
	switch (ST.face) {
		case 0: { char k[760]; wall_bg_key(k, sizeof k); set_bg(k, 2); break; }
		/* "objects" get their own backdrop; information faces use the wallpaper */
		case 1: set_bg("tex:walnut", 3); break;
		case 2: set_bg("tex:slate", 3); break;
		case 5: { char k[40]; snprintf(k, sizeof k, "tex:glow:%06x", T()->ac & 0xffffff); set_bg(k, 3); break; }
		case 7: set_bg("tex:amber", 3); break;
		case 8: set_bg("tex:steel", 3); break;
		case 9: set_bg("tex:ink", 3); break;
		case 11: set_bg("tex:night", 3); break;
		default: { char k[760]; wall_bg_key(k, sizeof k); set_bg(k, 0); }
	}
}
static void face_name(void) {
	if (S.amb) return;
	char b[48]; snprintf(b, sizeof b, "%s · %d/%d", FACES[ST.face], ST.face + 1, FACE_N);
	TStyle s = ui(1.75f, 400); float w = text_w(s, b) + U(2.4f), h = U(1.75f) * 1.35f + U(.8f);
	float x = VX + VW - w, y = VY + VH - h; glass_box(x, y, w, h, h / 2); txt(s, x + U(1.2f), y + U(.4f), 0, T()->mut, b);
}
static void date_str(char *b, size_t n, struct tm *q) { snprintf(b, n, "%s, %d tháng %d", DOW[q->tm_wday], q->tm_mday, q->tm_mon + 1); }

static void f0(struct tm *q) {
	const Theme *t = T(); char b[200], c[64], e[160];
	bool paper = !strcmp(t->id, "paper"), fancy = !strcmp(t->id, "neon") || !strcmp(t->id, "retro") || !strcmp(t->id, "carbon") || !strcmp(t->id, "sunset");
	uint32_t col = paper ? t->ink : 0xffffffff;
	Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
	const char *chips[4]; char c0[32], cn[240]; int nc = 0;
	snprintf(c0, sizeof c0, "%d/%d âm lịch", L.d, L.m); chips[nc++] = c0;
	if (d) { snprintf(c, sizeof c, "%.0f° %s · %s", d->t, wx_cond(d->code), CITIES[ST.city].n); chips[nc++] = c; }
	note_next_line(cn, sizeof cn); if (cn[0]) chips[nc++] = cn;   /* 2.1: the next Brick note, "15:00 · Họp nhóm" */
	next_event(e, sizeof e); if (!cal_has_sync() && cn[0]) e[0] = 0; if (e[0]) chips[nc++] = e;
	float x = VX + U(1), bottom = VY + VH - U(2);
	float sh = U(2.1f) * 1.35f + U(1.2f), sy = bottom - sh, cx = x; TStyle cs = ui(2.1f, 400);
	if (S.amb) sy = bottom + U(1.6f) - U(1);   /* ambient: only the time and the date stay */
	else for (int i = 0; i < nc; i++) { float room=VW-(cx-x);if(room<U(8))break;float w = fminf(room,text_w(cs, chips[i]) + U(3)); card_r(cx, sy, w, sh, sh / 2); txt(cs, cx + U(1.5f), sy + U(.6f), w-U(3), t->ink, chips[i]); cx += w + U(1.4f); }
	float dy = sy - U(1.6f) - U(3.6f) * 1.35f; date_str(b, sizeof b, q);
	TStyle ds = ui(3.6f, 500);
	if (!paper) { TStyle d2 = ds; text_draw(S.cv, d2, x + 1, dy + U(.3f), 0, rgba(0, 0, 0, .35f), b); }
	txt(ds, x, dy, 0, col, b);
	TStyle ts; float sz = fancy ? (!strcmp(t->id, "retro") ? 28 : 20) : 23;
	if (fancy) { ts = num(sz); ts.lh = .9f; } else { ts = sty(F_SERIF, sz, (!strcmp(t->id, "paper") || !strcmp(t->id, "dark")) ? 200 : 300); ts.lh = .9f; ts.track = -.02f; ts.flags = T_TAB; }
	snprintf(b, sizeof b, "%02d:%02d", q->tm_hour, q->tm_min);
	float ty = dy - U(1) - U(sz) * .9f;
	if (!paper && !fancy) text_draw(S.cv, ts, x + 1, ty + U(.6f), 0, rgba(0, 0, 0, .22f), b);
	bignum(ts, x, ty, col, b);
}
static float hands_cx, hands_cy, hands_k; static bool hands_on;
static Canvas *ch[4]; static PTex *th[4]; static float hk_built;
static void build_hands(float k) {
	/* hour, minute, second (+ counterweight), centre caps: each drawn pointing up with the pivot at the centre */
	static const float LEN[3] = {48, 74, 80}, BACK[3] = {10, 12, 18}, W0[3] = {6, 4.4f, 1.4f}, W1[3] = {3.4f, 2, 1.4f};
	static const uint32_t COL[3] = {0xff2a221a, 0xff2a221a, 0xffc4512d};
	for (int i = 0; i < 4; i++) { tex_free(th[i]); cv_free(ch[i]); }
	for (int i = 0; i < 3; i++) {
		int L = (int)((fmaxf(LEN[i], BACK[i]) + 6) * k), w = (int)(10 * k) + 4;
		ch[i] = cv_new(w, L * 2); g_clear(ch[i], 0); float cx = w / 2.f, cy = L;
		for (int sg = 0; sg < 8; sg++) { float f0 = sg / 8.f, f1 = (sg + 1) / 8.f, l0 = -BACK[i] + (LEN[i] + BACK[i]) * f0, l1 = -BACK[i] + (LEN[i] + BACK[i]) * f1; g_line(ch[i], cx, cy - l0 * k, cx, cy - l1 * k, (W0[i] + (W1[i] - W0[i]) * f0) * k, COL[i]); }
		if (i == 2) g_circle(ch[i], cx, cy + 12 * k, 3.2f * k, COL[2]);
		th[i] = tex_new(w, L * 2); tex_upload(th[i], ch[i], 0, 0);
	}
	int w = (int)(10 * k) + 2; ch[3] = cv_new(w, w); g_clear(ch[3], 0); g_circle(ch[3], w / 2.f, w / 2.f, 4 * k, 0xff2a221a); g_circle(ch[3], w / 2.f, w / 2.f, 1.6f * k, 0xffc4512d);
	th[3] = tex_new(w, w); tex_upload(th[3], ch[3], 0, 0); hk_built = k;
}
extern int SW,SH;
/* Worker stages layout under the app lock. GPU only reads the layout committed
 * with its matching UI texture; a partial software pass must never hide bars. */
typedef struct{float x,y,w,h;bool on;} MusicViz;
static MusicViz viz_pending,viz_committed;
#define viz_x viz_pending.x
#define viz_y viz_pending.y
#define viz_w viz_pending.w
#define viz_h viz_pending.h
#define viz_on viz_pending.on
void clock_plan_begin(void);void clock_plan_commit(bool);void clock_gpu_free(void);
void desk_gpu_stage_begin(void){viz_pending.on=false;clock_plan_begin();}
void desk_gpu_commit(bool music){viz_committed=music?viz_pending:(MusicViz){0};}
bool desk_gpu_viz_active(void){return viz_committed.on;}
 static PTex *tbar; static Canvas *cbar; static uint32_t bar_col;
void gpu_extras(void) {
	if (S.sec != SEC_DESK) return;
	int tab = S.tab[SEC_DESK];
	if (tab == 0 && ST.face == 1 && hands_on) {   /* sweeping analog hands, 60 fps */
		if (hk_built != hands_k) build_hands(hands_k);
		time_t t = time(NULL); struct tm q; localtime_r(&t, &q); struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
		float s = q.tm_sec + ts.tv_nsec / 1e9f, m = q.tm_min + s / 60, h = (q.tm_hour % 12) + m / 60, ang[3] = {h * 30, m * 6, s * 6};
		for (int i = 0; i < 3; i++) { float w = tex_w(th[i]), hh = tex_h(th[i]); plat_draw(th[i], hands_cx - w / 2, hands_cy - hh / 2, w, hh, 1, ang[i], 0xffffffff); }
		float w = tex_w(th[3]); plat_draw(th[3], hands_cx - w / 2, hands_cy - w / 2, w, w, 1, 0, 0xffffffff);
	}
	MusicViz live=viz_committed;
	if (tab == 2 && live.on) {   /* visualiser bars */
		const Theme *t = T(); int bw = (int)fmaxf(2, (live.w - U(.5f) * 27) / 28), bh = (int)live.h;
		if(!cbar||bar_col!=t->ac||cbar->w!=bw||cbar->h!=bh) { tex_free(tbar); cv_free(cbar); cbar = cv_new(bw, bh); g_clear(cbar, 0); g_rrect_v(cbar, 0, 0, bw, bh, U(.4f), t->ac, with_a(t->ac2, .4f)); tbar = tex_new(bw, bh); tex_upload(tbar, cbar, 0, 0); bar_col = t->ac; }
		float b[28]; music_bands(b, 28); float g = U(.5f), w = (live.w - g * 27) / 28;
		for (int i = 0; i < 28; i++) { float h=live.h*fmaxf(0,fminf(1,b[i]));if(h<.5f)continue;plat_draw(tbar, live.x + i * (w + g), live.y + live.h - h, w, h, 1, 0, 0xffffffff); }
	}
}
static void f1(struct tm *q) {
	char b[120], b2[32]; Canvas *c = S.cv;
	/* 2.1.1: centre dial + date as one group, so a 16:9 panel has no empty right side */
	Lunar L0 = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900); TStyle ds0 = sty(F_SERIF, 5, 500);
	snprintf(b, sizeof b, "%d tháng %d", q->tm_mday, q->tm_mon + 1); float dw = fmaxf(text_w(ds0, DOW[q->tm_wday]), text_w(ds0, b));
	snprintf(b, sizeof b, "%d tháng %s · %s", L0.d, LM[L0.m - 1], year_name(L0.y, b2)); dw = fmaxf(dw, text_w(ui(2.3f, 400), b));
	float size = U(52), grp = size + (S.amb ? 0 : U(5) + dw), cx = VX + fmaxf(U(3), (VW - grp) / 2) + size / 2, cy = VY + VH / 2, k = size / 200;
	g_circle(c, cx, cy, 99 * k, 0xff1d1712); g_circle(c, cx, cy, 96 * k, 0xff8f6f4a);
	for (int j = (int)(cy - 94 * k); j <= cy + 94 * k; j++) for (int i = (int)(cx - 94 * k); i <= cx + 94 * k; i++) {
		float dx = i + .5f - cx, dy = j + .5f - cy, d = hypotf(dx, dy); if (d > 94 * k + .5f) continue;
		float gx = (i + .5f - (cx - 94 * k + .4f * 188 * k)) / (94 * k * 2), gy = (j + .5f - (cy - 94 * k + .35f * 188 * k)) / (94 * k * 2), gd = fminf(1, hypotf(gx, gy) * 2);
		uint32_t col = mixc(0xfffbf4e4, 0xffe3d6bb, gd); float cov = fminf(1, 94 * k + .5f - d);
		{ uint32_t o = c->p[j * W_ + i]; c->p[j * W_ + i] = cov >= 1 ? col : mixc(o, col, cov); }
	}
	for (int i = 0; i < 60; i++) { float a = i * 6 * M_PI / 180, r1 = i % 5 ? 88 : 84; g_line(c, cx + sinf(a) * r1 * k, cy - cosf(a) * r1 * k, cx + sinf(a) * 92 * k, cy - cosf(a) * 92 * k, (i % 5 ? .6f : 1.6f) * k, 0xff3b3127); }
	TStyle nums = sty(F_SERIF, 15 * k / CQ, 400); nums.lh = 1; nums.flags = T_CENTER;
	for (int h = 1; h <= 12; h++) { float a = h * 30 * M_PI / 180; snprintf(b, sizeof b, "%d", h); float base = cy + (-cosf(a) * 72 + 5.5f) * k; text_draw(c, nums, cx + sinf(a) * 72 * k, top_for_base(nums, base), 0, 0xff2e261e, b); }
	TStyle br = sty(F_UI, 7 * k / CQ, 400); br.track = .21f; br.flags = T_CENTER; br.lh = 1; text_draw(c, br, cx, top_for_base(br, cy + 34 * k), 0, 0xff7d6a52, "NXT · DESK");
	hands_cx = cx; hands_cy = cy; hands_k = k; hands_on = true;   /* hands are GPU sprites, see gpu_extras() */
	if (S.amb) return;
	Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	float tx = cx + size / 2 + U(5); TStyle ds = sty(F_SERIF, 5, 500); ds.lh = 1.05f;
	float ty = cy - (U(5) * 1.05f * 2 + U(1.4f) + U(2.3f) * 1.35f) / 2;
	txt(ds, tx, ty, 0, 0xfff4ead6, DOW[q->tm_wday]); snprintf(b, sizeof b, "%d tháng %d", q->tm_mday, q->tm_mon + 1); txt(ds, tx, ty + U(5) * 1.05f, 0, 0xfff4ead6, b);
	snprintf(b, sizeof b, "%d tháng %s · %s", L.d, LM[L.m - 1], year_name(L.y, b2)); txt(ui(2.3f, 400), tx, ty + U(5) * 1.05f * 2 + U(1.4f), VX + VW - tx, 0xffcbbfa8, b);
}
/* 2.1: the cards, ticks and LED digits below are drawn by the GPU every frame (clockgpu.c);
   the software pass only draws what changes once a minute. */
void cg_flip(float x0, float y0, float x1, float y1, float cw, float ch, float x2, float y2, float sw, float sh);
void cg_ring(float cx, float cy, float rmid, float tw, float tl, float mw, float ml, uint32_t col);
void cg_led(TStyle big, TStyle small, const float *x, float y0, float cw, float ch, float y1, float sw, float sh, uint32_t col);
static void f2(struct tm *q) {
	char b[96], b2[32]; Canvas *c = S.cv;
	float cw = U(34.5f), ch = U(41), sw = U(14), sh = U(16.5f), gap = U(2.6f), sgap = U(2.4f);
	float tot = cw * 2 + gap + sgap + sw, bh = ch + U(3) + U(2.5f) * 1.35f;
	float x = VX + VW / 2 - tot / 2, y = VY + VH / 2 - bh / 2, r = cw * .075f, x2 = x + cw * 2 + gap + sgap, y2 = y + ch - sh;
	g_shadow(c, x, y, cw, ch, r, U(3.2f), U(1.8f), rgba(0, 0, 0, .6f));
	g_shadow(c, x + cw + gap, y, cw, ch, r, U(3.2f), U(1.8f), rgba(0, 0, 0, .6f));
	g_shadow(c, x2, y2, sw, sh, sw * .075f, U(2), U(1.1f), rgba(0, 0, 0, .55f));
	cg_flip(x, y, x + cw + gap, y, cw, ch, x2, y2, sw, sh);
	TStyle gs = ui(1.45f, 700); gs.track = .3f; txt_c(gs, x2 + sw / 2, y2 - U(2.8f), rgba(205, 218, 232, .55f), "GIÂY");
	if (S.amb) return;
	Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	date_str(b2, sizeof b2, q); snprintf(b, sizeof b, "%s  ·  %d/%d âm lịch", b2, L.d, L.m);
	TStyle ds = ui(2.5f, 400); ds.track = .02f; txt_c(ds, VX + VW / 2, y + ch + U(3), 0xffc3cfdc, b);
}
static void f3(struct tm *q) {
	const Theme *t = T(); char b[64]; Canvas *c = S.cv;
	float cx = VX + VW / 2, cy = VY + VH / 2, k = U(56) / 200;
	for (int i = 0; i < 60; i++) {   /* unlit ticks; the lit ones are GPU sprites */
		float a = i * 6 * M_PI / 180, l = i % 5 ? 4 : 5.5f, w = (i % 5 ? 2 : 3) * k;
		g_line(c, cx + sinf(a) * (90 - l) * k, cy - cosf(a) * (90 - l) * k, cx + sinf(a) * (90 + l) * k, cy - cosf(a) * (90 + l) * k, w, rgba(255, 255, 255, .13f));
	}
	cg_ring(cx, cy, 90 * k, 2 * k, 8 * k, 3 * k, 11 * k, t->ac);
	TStyle ts = num(14); ts.lh = 1; ts.track = -.03f; ts.flags |= T_CENTER;
	float th = U(14) + U(1) + U(2.4f) * 1.35f, ty = cy - th / 2;
	snprintf(b, sizeof b, "%02d:%02d", q->tm_hour, q->tm_min); bignum(ts, cx, ty, t->ink, b);
	date_str(b, sizeof b, q); txt_c(ui(2.4f, 400), cx, ty + U(14) + U(1), t->mut, b);
}
static void hup(float x, float y, float w, int n, bool lunar_tag, bool dates) {
	const Theme *t = T(); Holiday h[8]; n = holidays_upcoming(h, n); char b[64], d[32];
	for (int i = 0; i < n; i++) {
		float ry = y + i * (U(1.95f) * 1.35f + U(.5f));
		g_circle(S.cv, x + U(.55f), ry + U(1.95f) * .7f, U(.55f), h[i].off ? t->bad : t->ac);
		struct tm q; localtime_r(&h[i].when, &q);
		if (dates) { if (h[i].in < 7) snprintf(b, sizeof b, "%s · %d/%d", dshort(h[i].when, d), q.tm_mday, q.tm_mon + 1); else snprintf(b, sizeof b, "%d/%d", q.tm_mday, q.tm_mon + 1); }
		else snprintf(b, sizeof b, "%s", dshort(h[i].when, d));
		TStyle bs = ui(1.8f, 600); float bw = text_w(bs, b); bs.flags = T_RIGHT; txt(bs, x + w, ry + U(.15f), 0, t->mut, b);
		float nx = x + U(2.1f), avail = w - U(2.1f) - bw - U(1);
		float nw = txt(ui(1.95f, 400), nx, ry, avail - (h[i].off ? U(6) : 0) - (lunar_tag && h[i].lu ? U(9) : 0), t->ink, h[i].n); nx += nw;
		if (lunar_tag && h[i].lu) nx += U(.6f) + txt(ui(1.55f, 400), nx + U(.6f), ry + U(.35f), 0, t->mut, "(âm lịch)");
		if (h[i].off) { TStyle es = ui(1.5f, 700); float ew = text_w(es, "nghỉ") + U(1); g_rrect_stroke(S.cv, nx + U(.4f) + U(.4f), ry + U(.35f), ew, U(1.5f) * 1.35f + U(.2f), U(.6f), 1, t->bad); txt(es, nx + U(.8f) + U(.5f), ry + U(.45f), 0, t->bad, "nghỉ"); }
	}
}
static void f4(struct tm *q) {
	const Theme *t = T(); char b[160], b2[32], b3[32]; int y = q->tm_year + 1900, m = q->tm_mon + 1;
	Lunar L = lunar(q->tm_mday, m, y);
	float x = VX + U(1), top = VY + U(1), lw = (VW - U(2)) * .4f, rx = x + lw + U(3), rw = VW - U(2) - lw - U(3);
	float yy = top; txt(ui(1.85f, 400), x, yy, lw, t->mut, DOW[q->tm_wday]); yy += LBH();
	TStyle bs = sty(F_SERIF, 22, 300); bs.lh = .85f; bs.flags = T_TAB; snprintf(b, sizeof b, "%d", q->tm_mday); txt(bs, x, yy, 0, t->ink, b); yy += U(22) * .85f + U(1);
	snprintf(b, sizeof b, "Tháng %d, %d", m, y); txt(ui(3, 600), x, yy, lw, t->ink, b); yy += U(3) * 1.35f + U(2);
	float luh = U(1.6f) * 2 + LBH() + U(3.1f) * 1.35f + U(2.1f) * 1.35f;
	g_rrect(S.cv, x, yy, lw, luh, U(t->r), with_a(t->ac, .12f)); g_rrect_stroke(S.cv, x, yy, lw, luh, U(t->r), 1, with_a(t->ac, .35f));
	txt(ui(1.85f, 400), x + U(1.6f), yy + U(1.6f), lw, t->mut, "Âm lịch");
	snprintf(b, sizeof b, "%d tháng %s%s", L.d, LM[L.m - 1], L.leap ? " (nhuận)" : ""); txt(ui(3.1f, 600), x + U(1.6f), yy + U(1.6f) + LBH(), lw - U(3.2f), t->ac, b);
	snprintf(b, sizeof b, "Năm %s · ngày %s", year_name(L.y, b2), day_name(q->tm_mday, m, y, b3)); txt(ui(2.1f, 400), x + U(1.6f), yy + U(1.6f) + LBH() + U(3.1f) * 1.35f, lw - U(3.2f), t->ink, b);
	yy += luh + U(1.2f); hup(x, yy, lw, 2, false, false); yy += 2 * (U(1.95f) * 1.35f + U(.5f)) + U(.3f);
	char e[160]; next_event(e, sizeof e); snprintf(b, sizeof b, "%02d:%02d · %s", q->tm_hour, q->tm_min, e); txt(ui(1.85f, 400), x, yy, lw, t->mut, b);
	{ char nb[240]; note_next_line(nb, sizeof nb); if (nb[0]) { yy += LBH(); snprintf(b, sizeof b, "Việc kế tiếp: %s", nb); txt(ui(1.85f, 600), x, yy, lw, t->ink, b); } }
	/* month grid */
	struct tm f = *q; f.tm_mday = 1; f.tm_hour = 12; mktime(&f); int off = (f.tm_wday + 6) % 7;
	struct tm l = *q; l.tm_mon += 1; l.tm_mday = 0; l.tm_hour = 12; mktime(&l); int days = l.tm_mday;
	float g = U(.5f), cw = (rw - g * 6) / 7, ch = U(.75f) + U(1.95f) * 1.1f + U(1.4f) * 1.1f; float gy = top;
	static const char *HD[7] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
	for (int i = 0; i < 7; i++) txt_c(ui(1.6f, 400), rx + i * (cw + g) + cw / 2, gy, t->mut, HD[i]);
	gy += U(1.6f) * 1.35f + U(.3f) + g;
	for (int d = 1; d <= days; d++) {
		int cell = off + d - 1; float cx = rx + (cell % 7) * (cw + g), cy = gy + (cell / 7) * (ch + g);
		Lunar ld = lunar(d, m, y); Holiday hs[4]; int hn = holidays_on(d, m, y, hs, 4); bool hof = false; for (int k = 0; k < hn; k++) hof |= hs[k].off;
		bool td = d == q->tm_mday, mo = ld.d == 1 || ld.d == 15;
		if (td) g_rrect(S.cv, cx, cy, cw, ch, U(1), t->ac);
		else if (hn && !hof) g_rrect(S.cv, cx + U(.3f), cy + ch - U(.35f), cw - U(.6f), U(.35f), U(.15f), with_a(t->ac, .7f));
		TStyle ds = ui(1.95f, td || hof ? 700 : 400); ds.lh = 1.1f; ds.flags = T_CENTER;
		snprintf(b, sizeof b, "%d", d); text_draw(S.cv, ds, cx + cw / 2, cy + U(.45f), 0, td ? t->acink : hof ? t->bad : t->ink, b);
		if (ld.d == 1) snprintf(b, sizeof b, "%d/%d", ld.d, ld.m); else snprintf(b, sizeof b, "%d", ld.d);
		TStyle ss = ui(1.4f, 400); ss.lh = 1.1f; ss.flags = T_CENTER; text_draw(S.cv, ss, cx + cw / 2, cy + U(.45f) + U(1.95f) * 1.1f, 0, td ? t->acink : mo ? t->warn : t->mut, b);
	}
	int rows = (off + days + 6) / 7; float ly = gy + rows * (ch + g) - g + U(1.2f), lx = rx; TStyle ls = ui(1.85f, 400);
	g_circle(S.cv, lx + U(.55f), ly + LBH() / 2, U(.55f), t->bad); lx += U(1.7f); lx += txt(ls, lx, ly, 0, t->mut, "nghỉ lễ") + U(1.6f);
	g_circle(S.cv, lx + U(.55f), ly + LBH() / 2, U(.55f), t->ac); lx += U(1.7f); lx += txt(ls, lx, ly, 0, t->mut, "ngày lễ") + U(1.6f);
	txt(ls, lx, ly, 0, t->warn, "mùng 1 · rằm");
}
static void f5(struct tm *q) {
	const Theme *t = T(); Canvas *c = S.cv; char b[64];
	for (float yy = VY - U(13.6f); yy < H_; yy += U(1.4f)) for (float xx = U(.7f); xx < W_; xx += U(1.4f)) g_fill(c, xx, yy, 1.4f, 1.4f, rgba(255, 255, 255, .05f));
	TStyle ts = sty(F_PIXEL, 25, 400); ts.lh = 1; TStyle sm = ts; sm.px *= .4f;
	float dw = text_w(ts, "8"), cwid = text_w(ts, ":"), sdw = text_w(sm, "8"), pad = ts.px * .16f, spad = sm.px * .2f;
	float tot = dw * 4 + cwid + U(1.6f) + sdw * 2, x = VX + VW / 2 - tot / 2, ch = ts.px * 1.3f, sh = sm.px * 1.4f;
	float y = VY + VH / 2 - (ch + U(4)) / 2, sy = y + ch / 2 + ts.px * .36f - sm.px * .36f - sh / 2 - sm.px * .02f;
	/* unlit LEDs behind the digits */
	TStyle gh = ts; gh.flags = T_TAB; float gy = top_for_base(ts, y + ch / 2 + ts.px * .36f);
	txt(gh, x, gy, 0, with_a(t->ac, .07f), "88:88");
	TStyle gs2 = sm; float sgy = top_for_base(sm, sy + sh / 2 + sm.px * .36f); txt(gs2, x + dw * 4 + cwid + U(1.6f), sgy, 0, with_a(t->ac, .07f), "88");
	float xs[7] = {x - pad, x + dw - pad, x + dw * 2 - pad + (cwid - dw) / 2, x + dw * 2 + cwid - pad, x + dw * 3 + cwid - pad, x + dw * 4 + cwid + U(1.6f) - spad, x + dw * 4 + cwid + U(1.6f) + sdw - spad};
	xs[2] = x + dw * 2 + cwid / 2 - (dw + pad * 2) / 2;   /* the colon cell is a digit cell wide; ':' is centred in it */
	cg_led(ts, sm, xs, y, dw + pad * 2, ch, sy, sdw + spad * 2, sh, t->ac);
	snprintf(b, sizeof b, "%s %02d.%02d.%d", DOWS[q->tm_wday], q->tm_mday, q->tm_mon + 1, q->tm_year + 1900);
	TStyle ds = sty(F_PIXEL, 4, 400); ds.track = .1f; ds.lh = 1; txt_c(ds, VX + VW / 2, y + ch + U(2.5f), with_a(t->ac, .55f), b);
}
static void f6(struct tm *q) {
	const Theme *t = T(); char b[200], b2[32], d[32], hb[8];
	float x = VX + U(.6f), top = VY + U(.6f), w = VW - U(1.2f), lw = w * .38f, rx = x + lw + U(2.6f), rw = w - lw - U(2.6f);
	Lunar L = lunar(q->tm_mday, q->tm_mon + 1, q->tm_year + 1900); bool ph = S.ph[0].on;
	float y = top; TStyle ts = num(13); ts.lh = .95f; ts.track = -.03f;
	snprintf(b, sizeof b, "%02d:%02d", q->tm_hour, q->tm_min); { float tw = text_w(ts, b); if (tw > lw) { float base = text_base(ts, y); ts.px *= lw / tw; y = top_for_base(ts, base); } }
	bignum(ts, x, y, t->ink, b); y = top + U(13) * .95f + U(.8f);
	date_str(b, sizeof b, q); txt(ui(2.6f, 600), x, y, lw, t->ink, b); y += U(2.6f) * 1.35f + U(.8f);
	snprintf(b, sizeof b, "%d/%d âm lịch · năm %s", L.d, L.m, year_name(L.y, b2)); txt(ui(1.85f, 400), x, y, lw, t->mut, b); y += LBH() + U(.8f) + U(1);
	cal_sync_line(b, sizeof b); TStyle ss = ui(1.85f, 400);
	float lines = text_w(ss, b) > lw - U(5.6f) ? 2 : 1, sh = U(1) * 2 + LBH() * lines;
	card(x, y, lw, sh); icon(ph ? "check" : "phone", x + U(1.4f), y + U(1), U(2.3f), ph ? t->ac : t->warn);
	text_wrap(S.cv, ss, x + U(1.4f) + U(2.3f) + U(1), y + U(1), lw - U(5.6f), 2, t->ink, b); y += sh + U(.8f);
	text_wrap(S.cv, ui(1.7f, 400), x, y, lw, 3, t->mut, "Google Calendar qua Android. Bấm X xem lịch hẹn; cấp quyền Lịch trong app NXT Desk trên điện thoại.");
	/* right column */
	y = top; TStyle h2 = ui(1.75f, 700);
#define SH2(s) do { y += U(.5f); txt(h2, rx, y, rw, t->mut, s); y += U(1.75f) * 1.35f + U(.7f); } while (0)
	SH2("Lịch hẹn");
	CalEvent ev[32]; int ne = agenda_with_notes(ev, 32); float eh = U(.7f) * 2 + U(2.4f) * 1.1f + U(1.55f) * 1.35f;
	if (!ne) { card(rx, y, rw, eh); txt(ui(2.05f, 600), rx + U(1.2f), y + U(.7f), rw - U(2.4f), t->ink, "Chưa có lịch hẹn"); txt(ui(1.6f, 400), rx + U(1.2f), y + U(.7f) + U(2.05f) * 1.35f, rw - U(2.4f), t->mut, cal_has_sync() ? "Không có sự kiện trong 30 ngày tới" : "Mở app NXT Desk trên Android để đồng bộ Google Calendar"); y += eh + U(.7f); }
	for (int i = 0; i < ne && i < 3; i++) {
		card(rx, y, rw, eh); float ex = rx + U(1.2f);
		TStyle tb = ui(2.4f, 600); tb.lh = 1.1f; txt(tb, ex, y + U(.7f), 0, t->ink, ev[i].all_day?"Cả ngày":hm(ev[i].t, hb)); txt(ui(1.55f, 400), ex, y + U(.7f) + U(2.4f) * 1.1f, U(8.6f), t->mut, dshort(ev[i].t, d));
		ex += U(8.6f) + U(1.2f); uint32_t cc = ev[i].src == 0 ? 0xff4f8cff : ev[i].src == 1 ? 0xffff9f0a : ev[i].src == 3 ? 0xffffb340 : t->ac;
		g_rrect(S.cv, ex, y + U(.7f), U(.5f), eh - U(1.4f), U(.25f), cc); ex += U(.5f) + U(1.2f);
		txt(ui(2.05f, 600), ex, y + U(.7f), rx + rw - U(1.2f) - ex, t->ink, ev[i].n);
		snprintf(b, sizeof b, "%s%s%s", ev[i].w, ev[i].w[0] ? " · " : "", ev[i].cal); txt(ui(1.6f, 400), ex, y + U(.7f) + U(2.05f) * 1.35f, rx + rw - U(1.2f) - ex, t->mut, b);
		y += eh + U(.7f);
	}
	SH2("Ngày lễ sắp tới");
	hup(rx, y + U(.5f), rw, 3, true, true);
#undef SH2
}
void scr_clock(void) {
	struct tm q = now_tm(); hands_on = false;
	switch (ST.face) { case 0: f0(&q); break; case 1: f1(&q); break; case 2: f2(&q); break; case 3: f3(&q); break; case 4: f4(&q); break; case 5: f5(&q); break; case 6: f6(&q); break; case 7: face_nixie(&q); break; case 8: face_lcd(&q); break; case 9: face_words(&q); break; case 10: face_info(&q); break; default: face_world(&q); }
	face_name();
}
void key_clock(Key k) {
    if(k==K_X){sheet_open(SH_AGENDA);return;}
    if(ST.face==11&&(k==K_UP||k==K_DOWN||k==K_Y)){face_world_key(k);return;}
	if (k == K_LEFT || k == K_RIGHT || k == K_A) {
		ST.face = (ST.face + (k == K_LEFT ? FACE_N - 1 : 1)) % FACE_N; settings_save(); face_cache_free();
		bg_for_screen(); go(SEC_DESK, 0); toast("Đồng hồ: %s", FACES[ST.face]);
	}
}

/* ======================= WEATHER ======================= */
static const char *COMP[] = {"B", "ĐB", "Đ", "ĐN", "N", "TN", "T", "TB"};
static void aqi(float v, const char **l, uint32_t *c) { if (v <= 50) { *l = "Tốt"; *c = 0xff7fe0a0; } else if (v <= 100) { *l = "Trung bình"; *c = 0xfff6d04b; } else if (v <= 150) { *l = "Kém"; *c = 0xfff6a04b; } else if (v <= 200) { *l = "Xấu"; *c = 0xffff6b6b; } else { *l = "Rất xấu"; *c = 0xffd98cff; } }
void scr_weather(void) {
	const Theme *t = T(); char b[160], hb[8]; Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
	float x = VX, y = VY, w = VW, h = VH;
	if (!d) { txt_c(ui(2.5f,600),x+w/2,y+h/2-U(5),t->ink,ST.city==0?"Đang chờ vị trí điện thoại":"Đang tải thời tiết…");
        if(ST.city==0){txt_c(ui(1.85f,400),x+w/2,y+h/2,t->mut,"Mở NXT Desk trên Android, cấp quyền vị trí chính xác");txt_c(ui(1.85f,400),x+w/2,y+h/2+U(4),t->mut,"X · Lấy GPS mới     ←→ · Chọn thành phố thủ công");}return;}
	/* .top */
	float ch = U(1.95f) * 1.35f + U(1.1f), cx = x;
    (void)cx;
    txt(ui(2.4f,600),x,y,w,t->ink,CITIES[ST.city].n);
    y += U(3.5f); h -= U(3.5f);
    if (ST.city==0) { char detail[96]; snprintf(b,sizeof b,"%s · cập nhật %s",loc_detail(detail,sizeof detail),hm(d->at,hb)); }
    else snprintf(b,sizeof b,"Open-Meteo · %s · ←→ chọn nơi",hm(d->at,hb));
    txt(ui(1.7f,400),x,y,w-U(17),t->mut,b);
    TStyle rs=ui(1.7f,400);rs.flags=T_RIGHT;txt(rs,x+w,y,U(16),t->mut,"X · GPS mới");
	/* bottom-up: hourly row, g5 cards, main */
	float hrh = U(.8f) * 2 + U(1.7f) * 1.35f * 2 + U(3) + U(.6f) + U(2.2f) * 1.35f, hy = y + h - hrh;
	float g5h = U(1.3f) * 2 + LBH() + U(4.4f) * 1.05f, gy = hy - U(1.3f) - g5h;
	float my = y + ch + U(1.3f), mh = gy - U(1.3f) - my, rw = w * .36f - U(1), lw = w - rw - U(2);
	/* forecast list */
	int nd = 5; float dlh = U(1) * 2 + nd * (U(1.85f) * 1.35f + U(.8f)), dly = my + mh - dlh, lo = 99, hi = -99;
	for (int i = 0; i < nd; i++) { lo = fminf(lo, d->days[i].lo); hi = fmaxf(hi, d->days[i].hi); } float sp = fmaxf(1, hi - lo);
	card(x + lw + U(2), dly, rw, dlh);
	for (int i = 0; i < nd; i++) {
		float rx = x + lw + U(2) + U(1.6f), ry = dly + U(1) + i * (U(1.85f) * 1.35f + U(.8f)) + U(.4f), iw = rw - U(3.2f);
		txt(ui(1.85f, 400), rx, ry, U(5.6f), t->ink, d->days[i].d); icon(wx_icon(d->days[i].c, 1), rx + U(5.6f) + U(1), ry + U(.2f), U(2.3f), t->ink);
		snprintf(b, sizeof b, "%.0f–%.0f°", d->days[i].lo, d->days[i].hi); TStyle r = ui(1.85f, 400); float bw = text_w(r, b); r.flags = T_RIGHT; txt(r, rx + iw, ry, 0, t->ink, b);
		float bx = rx + U(5.6f) + U(3.4f) + U(2), bwid = rx + iw - bw - U(1) - bx, by = ry + LBH() / 2 - U(.35f);
		g_rrect(S.cv, bx, by, bwid, U(.7f), U(.35f), rgba(255, 255, 255, .1f));
		float l0 = (d->days[i].lo - lo) / sp, l1 = fmaxf(.06f, (d->days[i].hi - d->days[i].lo) / sp);
		g_rrect_h(S.cv, bx + bwid * l0, by, bwid * l1, U(.7f), U(.35f), t->ac2, t->warn);
	}
	/* big temperature */
	TStyle tl = num(17); tl.lh = .85f; tl.track = -.05f; float cy2 = my + mh - LBH() - U(.6f) - U(3.1f) * 1.35f - U(1), ty = cy2 - U(17) * .85f;
	snprintf(b, sizeof b, "%.0f", d->t); bignum(tl, x, ty, t->ink, b);
	{ TStyle su = num(17 * .3f); su.lh = 1; bignum(su, x + text_w(tl, b) + U(.4f), ty + U(1.4f), t->ink, "°C"); }
	float ccx = x; icon(wx_icon(d->code, d->day), ccx, cy2 + U(1) + U(.2f), U(3.9f), t->ink); ccx += U(3.9f) + U(1.4f);
	ccx += txt(ui(3.1f, 600), ccx, cy2 + U(1), 0, t->ink, wx_cond(d->code)) + U(1.4f);
	struct { const char *s; int c; } tags[4]; int nt = 0;
	if (d->w >= 30) tags[nt++] = (typeof(tags[0])){"Gió mạnh", 1}; if (d->t >= 35 || d->feel >= 38) tags[nt++] = (typeof(tags[0])){"Oi nóng", 1}; if (d->t <= 15) tags[nt++] = (typeof(tags[0])){"Trời lạnh", 0}; if (d->aq > 150) tags[nt++] = (typeof(tags[0])){"Không khí xấu", 2};
	for (int i = 0; i < nt; i++) { float aw; tag(ccx, cy2 + U(1) + U(.5f), tags[i].s, tags[i].c, &aw); ccx += aw + U(1.4f); }
	snprintf(b, sizeof b, "Cao %.0f° · Thấp %.0f°", d->hi, d->lo); txt(ui(1.85f, 400), x, cy2 + U(1) + U(3.1f) * 1.35f + U(.6f), lw, t->mut, b);
	/* g5 */
	float cw = (w - U(1.2f) * 4) / 5; const char *al; uint32_t ac; aqi(d->aq, &al, &ac);
	for (int i = 0; i < 5; i++) {
		float sx = x + i * (cw + U(1.2f)); card(sx, gy, cw, g5h); TStyle ns = num(4.4f); ns.lh = 1.05f; float ny = gy + U(1.3f) + LBH();
		switch (i) {
			case 0: txt(ui(1.85f, 400), sx + U(1.7f), gy + U(1.3f), cw, t->mut, "Cảm giác"); snprintf(b, sizeof b, "%.0f", d->feel); numu(ns, sx + U(1.7f), ny, t->ink, b, "°C"); break;
			case 1: txt(ui(1.85f, 400), sx + U(1.7f), gy + U(1.3f), cw, t->mut, "Độ ẩm"); snprintf(b, sizeof b, "%.0f", d->h); numu(ns, sx + U(1.7f), ny, t->ink, b, "%"); break;
			case 2: { snprintf(b, sizeof b, "Gió %s", COMP[(int)lroundf(d->wd / 45) % 8]); txt(ui(1.85f, 400), sx + U(1.7f), gy + U(1.3f), cw, t->mut, b); snprintf(b, sizeof b, "%.0f", d->w); float nw = numu(ns, sx + U(1.7f), ny, t->ink, b, "km/h");
				float ax = sx + U(1.7f) + nw + U(.6f) + U(1.3f), ay = ny + U(4.4f) * .55f, a = (d->wd + 180) * M_PI / 180, L = U(1.2f);
				float tx = ax + sinf(a) * L, tyy = ay - cosf(a) * L; g_line(S.cv, ax - sinf(a) * L, ay + cosf(a) * L, tx, tyy, U(.25f), t->ink);
				g_line(S.cv, tx, tyy, tx - sinf(a + .6f) * L * .7f, tyy + cosf(a + .6f) * L * .7f, U(.25f), t->ink); g_line(S.cv, tx, tyy, tx - sinf(a - .6f) * L * .7f, tyy + cosf(a - .6f) * L * .7f, U(.25f), t->ink); break; }
			case 3: txt(ui(1.85f, 400), sx + U(1.7f), gy + U(1.3f), cw, t->mut, "Gió giật"); snprintf(b, sizeof b, "%.0f", d->g); numu(ns, sx + U(1.7f), ny, t->ink, b, "km/h"); break;
			default: snprintf(b, sizeof b, "AQI · %s", al); txt(ui(1.85f, 400), sx + U(1.7f), gy + U(1.3f), cw, t->mut, b); snprintf(b, sizeof b, "%.0f", d->aq); bignum(ns, sx + U(1.7f), ny, ac, b);
		}
	}
	/* hourly */
	float hw = (w - U(.8f) * 7) / 8;
	for (int i = 0; i < 8; i++) {
		float hx = x + i * (hw + U(.8f)), cxh = hx + hw / 2; card(hx, hy, hw, hrh); float yy = hy + U(.8f);
		txt_c(ui(1.7f, 400), cxh, yy, t->ink, d->hours[i].t); yy += U(1.7f) * 1.35f + U(.3f);
		icon(wx_icon(d->hours[i].c, d->hours[i].day), cxh - U(1.5f), yy, U(3), t->ink); yy += U(3) + U(.3f);
		snprintf(b, sizeof b, "%.0f°", d->hours[i].v); txt_c(ui(2.2f, 600), cxh, yy, t->ink, b); yy += U(2.2f) * 1.35f;
		snprintf(b, sizeof b, "%d%%", d->hours[i].p); txt_c(ui(1.7f, 400), cxh, yy, t->ac2, b);
	}
}
void key_weather(Key k) {
	if (k == K_X) { location_refresh(); return; }
	if (k == K_LEFT || k == K_RIGHT) { ST.city = (ST.city + (k == K_RIGHT ? 1 : CITY_N - 1)) % CITY_N; S.wx_pv = 0; settings_save(); weather_request(ST.city); go(SEC_DESK, 1); }
	if (k == K_A) { toast("Đang làm mới…"); weather_request(ST.city); }
}

/* ======================= MUSIC ======================= */
static const char *MSRC[] = {"Brick", "PC", "Android", "iPhone"};
static void msrc_names(void) { if (!strcmp(dev_model(), "smartpros")) MSRC[0] = "Smart Pro S"; }   /* 2.1.1: name the handheld it runs on */
int music_src;
static Canvas *music_static;static char music_static_key[1400];
static float music_rx,music_rw,music_time_y,music_volume_y;
static void music_dynamic(void){
 const Theme *t=T();MusicSnap *m=&S.mu;char b[200],p0[16],p1[16];
 float rx=music_rx,rw=music_rw,y=music_time_y;
	int pos = m->pos + (m->state == 1 ? (int)(now_ms() - m->at) : 0); if (m->dur > 0 && pos > m->dur) pos = m->dur;
	snprintf(p0, sizeof p0, "%02d:%02d", pos / 60000, pos / 1000 % 60); snprintf(p1, sizeof p1, "%02d:%02d", m->dur / 60000, m->dur / 1000 % 60);
	TStyle ps = ui(1.85f, 400); float w0 = txt(ps, rx, y, 0, t->ink, p0), w1 = text_w(ps, p1); ps.flags = T_RIGHT; txt(ps, rx + rw, y, 0, t->ink, p1);
	bar(rx + w0 + U(1.4f), y + LBH() / 2 - U(.4f), rw - w0 - w1 - U(2.8f), U(.8f), m->dur > 0 ? pos * 100.f / m->dur : 0, 0);
 y=music_volume_y;
	snprintf(b, sizeof b, "%d%%", m->vol); TStyle vs = ui(1.85f, 400); float vw = text_w(vs, b); vs.flags = T_RIGHT; txt(vs, rx + rw, y + U(4.5f) - LBH() / 2, 0, t->mut, b);
	icon("vol", rx + rw - vw - U(.8f) - U(2.3f), y + U(4.5f) - U(1.15f), U(2.3f), t->mut);
 }
void music_ui_cache_free(void){cv_free(music_static);music_static=NULL;music_static_key[0]=0;}
void scr_music(void) {
	viz_on = false;
	const Theme *t = T(); char b[200]; MusicSnap *m = &S.mu;
 extern int bg_visual_id;char key[1400];
 snprintf(key,sizeof key,"%d|%s|%d|%d|%d|%d|%d|%d|%d|%d|%p|%s|%s|%s|%s",bg_visual_id,t->id,ST.glass,music_src,S.amb,m->ok,m->state,S.pc.link,(S.ph[0].on|(S.ph[1].on<<1)|(iphone_music_ready()<<2)|(bt_ancs_link()<<3)|(music_brick_link()<<5)),music_can_seek(),(void*)m->cover,m->cover_path,m->title,m->artist,m->album);
 if(music_static&&!strcmp(key,music_static_key)){g_copy(S.cv,music_static);viz_on=true;music_dynamic();return;}
 Canvas *target=S.cv;if(!music_static)music_static=cv_new(W_,H_);
 if(music_static){S.cv=music_static;g_clear(S.cv,0);}
	float x = (int)(VX + U(1)), w = VW - U(2), cs = (int)U(36), cy = (int)(VY + VH / 2 - cs / 2), r = U(t->r + .6f);
	g_shadow(S.cv, x, cy, cs, cs, r, U(5), U(2.4f), rgba(0, 0, 0, .55f)); g_shadow(S.cv, x, cy, cs, cs, r, U(5), 0, with_a(t->ac, .22f));
	/* cover is pre-scaled with an area filter to exactly this size, so it is drawn 1:1 (sharp) */
	extern Canvas *music_cover_at(int size);
	Canvas *cov = music_cover_at((int)cs);
	if (cov) g_image(S.cv, cov, (int)x, (int)cy, cov->w, cov->h, r, 1); else g_rrect_v(S.cv, x, cy, cs, cs, r, t->ac, t->ac2);
	float rx = x + cs + U(3.4f), rw = x + w - rx;
	float th = U(1.95f) * 1.35f + U(1.1f) + U(2.2f) + U(4.4f) * 1.1f * 2 + U(.6f) + U(2.4f) * 1.35f + U(2.2f) + U(1.85f) * 1.35f + U(2) + U(9) + U(2.4f) + U(6.6f) + U(1.2f) + LBH();
	msrc_names();
	float tot = 0; for (int i = 0; i < 4; i++) tot += text_w(ui(1.95f, i == music_src ? 600 : 400), MSRC[i]) + U(3.4f) + U(1);
	bool two = tot - U(1) > rw; if (two) th += U(1.95f) * 1.35f + U(1.1f) + U(1);
	float y = VY + VH / 2 - th / 2, cx = rx;
	if (!S.amb) for (int i = 0; i < 4; i++) { float cw = text_w(ui(1.95f, i == music_src ? 600 : 400), MSRC[i]) + U(3.4f); if (cx + cw > rx + rw + 1) { cx = rx; y += U(1.95f) * 1.35f + U(1.1f) + U(1); } cx += chip(cx, y, MSRC[i], i == music_src, 1.95f) + U(1); }
	y += U(1.95f) * 1.35f + U(1.1f) + U(2.2f);
	bool ok = m->ok && m->title[0];
	TStyle tt = ui(4.4f, 700); tt.lh = 1.1f; tt.track = -.01f;
	const char *empty = music_src == 0 ? "Chưa phát nhạc" : music_src == 1 ? (S.pc.link == 2 ? "PC không phát nhạc" : "PC chưa kết nối")
		: music_src == 2 ? (S.ph[SRC_AND].on ? "Android không phát nhạc" : "Android chưa kết nối")
		: bt_ancs_link() == 2 ? "iPhone nối qua Bluetooth thường" : iphone_music_ready() ? "Mở nhạc trên iPhone" : S.ph[SRC_IOS].on ? "Chờ dịch vụ nhạc iPhone" : "iPhone chưa kết nối";
	float used = text_wrap(S.cv, tt, rx, y, rw, 2, t->ink, ok ? m->title : empty);
	y += fmaxf(used, U(4.4f) * 1.1f) + U(.6f);
	if (ok) snprintf(b, sizeof b, "%s%s%s", m->artist, m->album[0] ? " · " : "", m->album); else snprintf(b, sizeof b, "%s", music_src == 0 ? (strcmp(desk_rom(), "nxredux") ? "Mở NXT Retro Music để phát nhạc trên thẻ" : "Mở NXT Retro Music hoặc Music của NX Redux để phát") : music_src == 3 && bt_ancs_link() == 2 ? "Vào Cài đặt › Kết nối › iPhone để ghép lại qua BLE" : "Mở trình phát nhạc trên thiết bị");
	txt(ui(2.4f, 400), rx, y, rw, t->mut, b); y += U(2.4f) * 1.35f + U(2.2f);
	music_rx=rx;music_rw=rw;music_time_y=y;
	y += LBH() + U(2);
	float mx = rx; icon("prev", mx, y + U(4.5f) - U(2.3f), U(4.6f), t->ink); mx += U(4.6f) + U(3.4f);
	if (lgx()) { g_shadow(S.cv, mx, y, U(9), U(9), U(4.5f), U(2), U(.8f), with_a(t->ac, .4f)); g_rrect_v(S.cv, mx, y, U(9), U(9), U(4.5f), mixc(t->ac, 0xffffffff, .18f), t->ac); }
	else { g_shadow(S.cv, mx, y, U(9), U(9), U(4.5f), U(3), 0, with_a(t->ac, .45f)); g_circle(S.cv, mx + U(4.5f), y + U(4.5f), U(4.5f), t->ac); }
	icon(m->state == 1 ? "pause" : "play", mx + U(4.5f) - U(2.2f), y + U(4.5f) - U(2.2f), U(4.4f), t->acink); mx += U(9) + U(3.4f);
	icon("next", mx, y + U(4.5f) - U(2.3f), U(4.6f), t->ink);
	music_volume_y=y;
	y += U(9) + U(2.4f);
	/* visualiser */
	float vh = U(6.6f); viz_x = rx; viz_y = y; viz_w = rw; viz_h = vh; viz_on = true;   /* bars are drawn by the GPU each frame */
	y += vh + U(1.2f);
	if (!S.amb) {
	const char *NOTE[] = {dv("Phát bằng NXT Retro Music, giữ EQ và đường âm thanh của Brick"), dv("Brick là remote: điều khiển trình phát trên PC"), "Điều khiển nhạc đang phát trên Android", "Nhạc trên iPhone qua Bluetooth · phổ minh họa"};
	snprintf(b, sizeof b, "%s", music_src == 0 && music_brick_link() == 2 ? "NXT Retro Music · chỉ xem bài, Music chưa nhận lệnh" : NOTE[music_src]);
	txt(ui(1.85f, 400), rx, y, rw, t->mut, b);}
 if(music_static){S.cv=target;g_copy(target,music_static);snprintf(music_static_key,sizeof music_static_key,"%s",key);}
 music_dynamic();
}
/* Left/right: a tap changes track, holding seeks (the D-pad repeats every
 * ~110 ms after ~380 ms). The track change waits until we know it was a tap. */
static struct { Key k; uint32_t t0, last_seek; bool pending, seeking; } mk;
void music_key_tick(void) {
	if (!mk.pending || (int32_t)(now_ms() - mk.t0) < 450) return;
	mk.pending = false;
	if (!mk.seeking) music_cmd(mk.k == K_RIGHT ? 8 : 9, 0);
}
void key_music(Key k) {
	if (k == K_A) { music_cmd(7, 0); }
	if (k == K_LEFT || k == K_RIGHT) {
		uint32_t n = now_ms();
		if (mk.pending && mk.k == k) {
			mk.t0 = n;
			if (!mk.seeking || (int32_t)(n - mk.last_seek) >= 350) {
				if (music_can_seek()) music_seek(k == K_RIGHT ? 10 : -10);
				else if (!mk.seeking) music_seek(k == K_RIGHT ? 10 : -10); /* explains why it cannot seek */
				mk.seeking = true; mk.last_seek = n;
			}
			return;
		}
		if (mk.pending && !mk.seeking) music_cmd(mk.k == K_RIGHT ? 8 : 9, 0);
		mk.k = k; mk.t0 = n; mk.pending = true; mk.seeking = false;
		return;
	}
	if (k == K_UP || k == K_DOWN) { int v = S.mu.vol + (k == K_UP ? 5 : -5); if (v < 0) v = 0; if (v > 100) v = 100; music_cmd(25, k==K_UP?5:-5); if (music_src != 3) S.mu.vol = v; }
	if (k == K_X) { msrc_names(); music_select((music_src + 1) % 4); go(SEC_DESK, 2); toast("Nguồn phát: %s", MSRC[music_src]); }
	dirty();
}

/* ======================= WALLPAPERS ======================= */
static const char *WSRC[] = {"Có sẵn", "Ảnh của tôi", "Wallhaven"}, *AUTOW[] = {"Tắt", "Mỗi giờ", "Mỗi ngày", "Theo thời tiết", "Sáng / chiều / đêm"}, *BLURS[] = {"Giống hình nền", "Theo thời tiết", "Màu từ hình nền"};
static int wlist(int src, int *idx) { int n = 0; for (int i = 0; i < S.wN; i++) if (S.walls[i].kind == src && (src!=2||S.walls[i].topic==ST.wh_topic)) idx[n++] = i; return n; }
static float chips_row(float x, float y, const char **a, int n, int on, float fs) {
	float cx = x; for (int i = 0; i < n; i++) cx += chip(cx, y, a[i], i == on, fs) + U(1); return cx;
}
static void wrow(float x, float y, float w, float h, bool f, const char *label) {
	if (f) g_shadow(S.cv, x, y, w, h, U(T()->r), U(2.4f), 0, with_a(T()->ac, .4f));
	card(x, y, w, h); if (f) focus(x, y, w, h, U(T()->r));
	txt(ui(1.85f, 400), x + U(1.6f), y + (h - LBH()) / 2, U(15), T()->mut, label);
}
static float wthumb_f;
void scr_wall(void) {
 if(S.sh.type==SH_WALL)txt(ui(2.6f,700),U(3.6f),U(7),U(90),T()->ink,"Cài đặt · Hình nền và nền mờ");
	if (S.amb&&S.sh.type!=SH_WALL) return;
	const Theme *t = T(); char b[200];
	int idx[WALL_MAX]; int n = wlist(ST.wsrc, idx); if (S.wall_r < 0) S.wall_r = 1;
	int sel = -1; for (int i = 0; i < n; i++) if (idx[i] == S.wall_i) sel = i;
	if (sel < 0 && n) { sel = 0; S.wall_i = idx[0]; }
	float x = VX, w = VW, bottom = VY + VH;
	float rh = U(.9f) * 2 + U(1.8f) * 1.35f + U(.8f);
	float y4 = bottom - rh, y3 = y4 - U(1) - rh;
	float th = U(12.4f) * .75f, ty = y3 - U(1) - U(.6f) * 2 - th, y1 = ty - U(.6f) - U(1) - rh;
	/* row 3: blur, row 2: auto */
	wrow(x, y4, w, rh, S.wall_r == 3, "Nền mờ phía sau"); chips_row(x + U(1.6f) + U(15) + U(1.4f), y4 + U(.9f), BLURS, 3, ST.blur, 1.8f);
	wrow(x, y3, w, rh, S.wall_r == 2, "Tự đổi hình nền"); chips_row(x + U(1.6f) + U(15) + U(1.4f), y3 + U(.9f), AUTOW, 5, ST.auto_wall, 1.8f);
	if (ST.auto_wall >= 3) { char ev[48]; snprintf(ev, sizeof ev, "A: %s", wall_every_name()); TStyle es = ui(1.85f, 400); es.flags = T_RIGHT; txt(es, x + w - U(1.6f), y3 + (rh - LBH()) / 2, 0, t->mut, ev); }
	/* thumbnails */
	wthumb_f = S.wall_r == 1 ? 1 : 0;
	if (!n) text_wrap(S.cv, ui(1.85f, 400), x + U(1.6f), ty + U(1.6f), w - U(3.2f), 2, t->mut, ST.wsrc == 1 ? "Chưa có ảnh. Chép ảnh .jpg/.png vào thư mục Desk/Wallpapers trên thẻ nhớ rồi bấm Y để quét lại." : wallhaven_busy() ? "Đang tải danh sách ảnh từ Wallhaven…" : "Chưa có ảnh. Bấm X chọn chủ đề hoặc Y để tải ảnh từ Wallhaven (cần Wi-Fi).");
	int st = sel - 2; if (st > n - 5) st = n - 5; if (st < 0) st = 0;
	const Wall *cur = wall_current();
	for (int j = st; j < n && j < st + 5; j++) {
		Wall *wl = &S.walls[idx[j]]; bool isel = j == sel, using = cur == wl && !ST.auto_wall;
		float tw = U(12.4f), sc = isel ? 1 + .05f * wthumb_f : 1, ww = tw * sc, hh = th * sc, tx = x + U(.6f) + (j - st) * (tw + U(1.2f)) - (ww - tw) / 2, tyy = ty + U(.6f) - (hh - th) / 2;
		float r = U(t->r * .7f + .4f);
		g_shadow(S.cv, tx, tyy, ww, hh, r, U(2), U(1), rgba(0, 0, 0, .4f));
		if (isel && S.wall_r == 1) g_shadow(S.cv, tx, tyy, ww, hh, r, U(2.4f), 0, with_a(t->ac, .45f));
		Canvas *im = wall_image(wl, 1); if (im) g_image(S.cv, im, tx, tyy, ww, hh, r, 1); else g_rrect_v(S.cv, tx, tyy, ww, hh, r, wl->c0, wl->c1);
		if (isel) g_rrect_stroke(S.cv, tx, tyy, ww, hh, r, U(.3f), t->ac);
		if (using) { TStyle us = ui(1.4f, 700); float uw = text_w(us, "Đang dùng") + U(1.6f), uh = U(1.4f) * 1.35f + U(.4f); g_rrect(S.cv, tx + U(.6f), tyy + hh - U(.6f) - uh, uw, uh, uh / 2, t->ac); txt(us, tx + U(1.4f), tyy + hh - U(.6f) - uh + U(.2f), 0, t->acink, "Đang dùng"); }
	}
	/* row 0: source */
	wrow(x, y1, w, rh, S.wall_r == 0, "Nguồn");
	float cx = chips_row(x + U(1.6f) + U(15) + U(1.4f), y1 + U(.9f), WSRC, 3, ST.wsrc, 1.8f);
	if (ST.wsrc == 2) { float lw = txt(ui(1.85f, 400), cx + U(.4f), y1 + (rh - LBH()) / 2, 0, t->mut, "Chủ đề: "); float bw = txt(ui(1.85f, 700), cx + U(.4f) + lw, y1 + (rh - LBH()) / 2, 0, t->ink, WH_TOPICS[ST.wh_topic]); txt(ui(1.85f, 400), cx + U(.4f) + lw + bw, y1 + (rh - LBH()) / 2, 0, t->mut, " · X chọn"); }
	const char *yl = ST.wsrc == 1 ? "Y: quét lại thẻ nhớ" : ST.wsrc == 2 ? (wallhaven_busy() ? "Đang tải…" : !wallhaven_count() ? "Y: tải ảnh" : wallhaven_has_more() ? "Y: tải thêm ảnh" : "Đã tải hết") : "";
	TStyle ys = ui(1.85f, 400); ys.flags = T_RIGHT; txt(ys, x + w - U(1.6f), y1 + (rh - LBH()) / 2, 0, t->mut, yl);
	/* caption card */
	float cy = y1 - U(1); Wall *pw = sel >= 0 ? &S.walls[idx[sel]] : NULL;
	char l1[200]; if (pw) snprintf(l1, sizeof l1, "%s · %d/%d%s%s", pw->src, sel + 1, n, pw->kind == 2 && !pw->full ? " · đang tải ảnh gốc" : "", cur == pw && !ST.auto_wall ? " · đang dùng" : ""); else l1[0] = 0;
	const char *nm = pw ? pw->name : "Ảnh của tôi";
	char l3[240] = ""; if (ST.auto_wall >= 3) auto_photo_line(l3, sizeof l3); else if (ST.auto_wall) { const Wall *cw = wall_current(); snprintf(l3, sizeof l3, "Đang tự đổi: %s → %s", AUTOW[ST.auto_wall], cw ? cw->name : ""); }
	TStyle ns = ui(2.9f, 700); float cwid = fmaxf(fmaxf(text_w(ui(1.85f, 400), l1), text_w(ns, nm)), l3[0] ? text_w(ui(1.85f, 400), l3) : 0) + U(4); if (cwid > w) cwid = w;
	float chh = U(1.4f) * 2 + (l1[0] ? LBH() : 0) + U(2.9f) * 1.35f + (l3[0] ? LBH() : 0); cy -= chh;
	card(x, cy, cwid, chh); float yy = cy + U(1.4f);
	if (l1[0]) { txt(ui(1.85f, 400), x + U(2), yy, cwid - U(4), t->mut, l1); yy += LBH(); }
	txt(ns, x + U(2), yy, cwid - U(4), t->ink, nm); yy += U(2.9f) * 1.35f;
	if (l3[0]) txt(ui(1.85f, 400), x + U(2), yy, cwid - U(4), t->ac, l3);
	(void)b;
}
void key_wall(Key k) {
	int idx[WALL_MAX]; int n = wlist(ST.wsrc, idx), sel = 0; for (int i = 0; i < n; i++) if (idx[i] == S.wall_i) sel = i;
	if (k == K_UP || k == K_DOWN) { S.wall_r = (S.wall_r + (k == K_DOWN ? 1 : 3)) % 4; dirty(); return; }
	if (k == K_LEFT || k == K_RIGHT) {
		int d = k == K_RIGHT ? 1 : -1;
		if (S.wall_r == 0) { ST.wsrc = (ST.wsrc + d + 3) % 3; n = wlist(ST.wsrc, idx); S.wall_i = n ? idx[0] : -1; }
		if (S.wall_r == 1 && n) { sel = (sel + d + n) % n; S.wall_i = idx[sel]; if (ST.wsrc == 2) { if (sel >= n - 4 && wallhaven_has_more() && !wallhaven_busy()) wallhaven_more(); } }
		if (S.wall_r == 2) { ST.auto_wall = (ST.auto_wall+d+5)%5; toast("Tự đổi hình nền: %s", AUTOW[ST.auto_wall]); }
		if (S.wall_r == 3) { ST.blur = (ST.blur + d + 3) % 3; toast("Nền mờ phía sau: %s", BLURS[ST.blur]); }
		settings_save(); bg_for_screen(); dirty(); return;
	}
	if (k == K_A) {
		if (S.wall_r <= 1 && n && S.wall_i >= 0) { wallhaven_full(&S.walls[S.wall_i]); snprintf(ST.wall_id, sizeof ST.wall_id, "%s", S.walls[S.wall_i].id); if (ST.auto_wall) { ST.auto_wall = 0; toast("Đã đặt làm hình nền · đã tắt tự đổi"); } else toast("Đã đặt làm hình nền"); settings_save(); S.bg_key[0] = 0; bg_for_screen(); }
		else if (S.wall_r <= 1) toast("Chưa có ảnh để đặt");
		else if (S.wall_r == 2 && ST.auto_wall >= 3) { ST.wall_every = (ST.wall_every + 1) % 4; settings_save(); S.bg_key[0] = 0; bg_for_screen(); toast(ST.wall_every == 3 ? (ST.auto_wall == 3 ? "Đổi ảnh khi thời tiết đổi" : "Đổi ảnh khi sang buổi mới") : "Đổi ảnh mỗi %s", wall_every_name()); }
	}
	if (k == K_Y) { if (ST.wsrc == 1) { walls_scan(); n = wlist(1, idx); toast(n ? "Đã tìm thấy %d ảnh trong Desk/Wallpapers" : "Chưa có ảnh trong Desk/Wallpapers trên thẻ nhớ", n); } else if (ST.wsrc == 2) wallhaven_more(); else toast("Bộ có sẵn không cần tải · chọn Wallhaven để tải thêm"); }
	if (k == K_X) { if (ST.wsrc == 2) sheet_open(SH_TOPICS); else { ST.auto_wall=ST.auto_wall==3?0:3;settings_save();bg_for_screen();toast(ST.auto_wall==3?"Nền tự lấy ảnh theo thời tiết":"Đã dùng hình nền đã chọn"); } }
	dirty();
}

/* Gallery has its own selected image and timer. It never writes wall_id/auto_wall. */
static int gallery_i=-1;static uint32_t gallery_at, gallery_fetch;
static const int gallery_seconds[]={5,10,30,60,120};
static void gallery_pick(void){int choices[WALL_MAX],n=0;for(int i=0;i<S.wN;i++)if(S.walls[i].kind==2&&S.walls[i].topic==ST.gallery_topic)choices[n++]=i;if(n){int next=choices[rand()%n];if(n>1&&next==gallery_i){for(int j=0;j<n;j++)if(choices[j]!=gallery_i){next=choices[j];break;}}gallery_i=next;wallhaven_full(&S.walls[next]);}else gallery_i=-1;gallery_at=now_ms();}
void gallery_bg(void){
 if(gallery_i<0||gallery_i>=S.wN||S.walls[gallery_i].kind!=2||S.walls[gallery_i].topic!=ST.gallery_topic)gallery_pick();
 if(gallery_i>=0&&gallery_i<S.wN){char key[220];snprintf(key,sizeof key,"wall:%s",S.walls[gallery_i].id);set_bg(key,2);}
 else {const Wall *w=wall_current();char key[220];snprintf(key,sizeof key,"wall:%s",w?w->id:"b:karst");set_bg(key,2);
 if((!gallery_fetch||now_ms()-gallery_fetch>30000)&&!wallhaven_busy()){gallery_fetch=now_ms();wallhaven_more();}}
}
void scr_gallery(void){
 const Theme *t=T();float x=U(3.6f),y=H_-U(25),w=W_-U(7.2f);card(x,y,w,U(15));
 txt(ui(3,700),x+U(2),y+U(1.5f),w-U(4),t->ink,"Thư viện ảnh online");
 char line[240];snprintf(line,sizeof line,"Ngẫu nhiên · %s · đổi mỗi %d giây",WH_TOPICS[ST.gallery_topic],gallery_seconds[ST.gallery_interval]);
 txt(ui(2,400),x+U(2),y+U(6),w-U(4),t->mut,line);
 txt(ui(1.8f,400),x+U(2),y+U(10),w-U(4),t->mut,wallhaven_busy()?"Đang tải ảnh…":"A: toàn màn hình · Hình nền chính được giữ riêng");
}
void key_gallery(Key k){
 if(k==K_UP||k==K_DOWN){ST.gallery_interval=(ST.gallery_interval+(k==K_UP?1:4))%5;settings_save();gallery_at=now_ms();}
 if(k==K_LEFT||k==K_RIGHT){gallery_pick();gallery_bg();}
 if(k==K_A){S.show=true;gallery_at=now_ms();gallery_bg();}
 if(k==K_Y)wallhaven_more();if(k==K_X)sheet_open(SH_TOPICS);dirty();
}
void wall_show_tick(void){if(session_hidden()||now_ms()-gallery_at<(uint32_t)gallery_seconds[ST.gallery_interval]*1000)return;
 /* Keep an image on screen until its original has arrived. */
 if(gallery_i>=0&&gallery_i<S.wN&&!S.walls[gallery_i].full){wallhaven_full(&S.walls[gallery_i]);return;}
 gallery_pick();gallery_bg();if(wallhaven_count()<12&&!wallhaven_busy()&&(!gallery_fetch||now_ms()-gallery_fetch>30000)){gallery_fetch=now_ms();wallhaven_more();}
}

void desk_gpu_free(void){clock_gpu_free();face_cache_free();music_ui_cache_free();for(int i=0;i<4;i++){tex_free(th[i]);th[i]=NULL;cv_free(ch[i]);ch[i]=NULL;}hk_built=0;tex_free(tbar);tbar=NULL;cv_free(cbar);cbar=NULL;bar_col=0;}
