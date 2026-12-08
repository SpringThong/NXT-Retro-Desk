/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — Home (3 cards), PC (Tổng quan / Chi tiết / Điều khiển) and Thông báo.
 * Layout values are the demo's CSS in cqw units. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define VX U(3.6f)
#define VW (W_ - U(7.2f))
static float VY(void) { return S.sec == SEC_HOME ? U(7.6f) : S.sec == SEC_PC && S.amb ? U(6) : U(13.6f); }
static float VH(void) { return H_ - VY() - U(3.4f); }
static bool lgx(void) { return T()->glass && ST.glass; }

/* card with optional focus ring + glow (CSS .f) */
static void cardf(float x,float y,float w,float h,float r,bool selected){card_focused(x,y,w,h,r,selected);}
static float LBH(void) { return U(1.85f) * 1.35f; }
static void pill(float rx, float y, const char *t, int cls) {   /* .hcard .pl anchored at right */
	const Theme *th = T(); TStyle s = ui(1.6f, 400); float w = text_w(s, t) + U(2), h = U(1.6f) * 1.35f + U(.6f);
	uint32_t bg = cls == 1 ? with_a(th->ac, .14f) : th->chip, fg = cls == 1 ? th->ac : cls == 2 ? th->warn : th->mut;
	g_rrect(S.cv, rx - w, y, w, h, h / 2, bg); txt(s, rx - w + U(1), y + U(.3f), 0, fg, t);
}

/* ======================= HOME ======================= */
static float hfocus[3];
void scr_home(void) {
	const Theme *t = T(); char b[200], b2[64], b3[32];
	float x = VX, y = VY(), w = VW, h = VH();
	time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt);
	/* .hh — big time + date, weather pill */
	float hy = y + U(1);
	TStyle ts = num(15); ts.lh = .85f; ts.track = -.03f;
	snprintf(b, sizeof b, "%02d:%02d", lt.tm_hour, lt.tm_min); bignum(ts, x + U(.6f), hy, t->ink, b);
	Lunar L = lunar(lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900);
	snprintf(b, sizeof b, "%s, %d tháng %d · %d/%d âm lịch", DOW[lt.tm_wday], lt.tm_mday, lt.tm_mon + 1, L.d, L.m);
	float dy = hy + U(15) * .85f + U(1.2f); txt(ui(2.6f, 500), x + U(.6f), dy, w * .6f, t->ink, b);
	float hh_bottom = dy + U(2.6f) * 1.35f;
	Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
	{   /* .hwx */
		TStyle n = num(5); n.lh = 1; float pw, ph = U(5) + U(2.2f) * 1.35f + U(2.4f);
		if (d) {
			snprintf(b, sizeof b, "%.0f°", d->t); snprintf(b2, sizeof b2, "%s · %s", CITIES[ST.city].n, wx_cond(d->code));
			float tw = fmaxf(text_w(n, b), text_w(ui(1.85f, 400), b2)); pw = fminf(w * .46f, U(2) + U(5) + U(1.4f) + tw + U(2));
			float px = x + w - U(.6f) - pw, py = hh_bottom - ph; card(px, py, pw, ph);
			icon(wx_icon(d->code, d->day), px + U(2), py + ph / 2 - U(2.5f), U(5), t->ac2);
			bignum(n, px + U(2) + U(5) + U(1.4f), py + U(1.2f), t->ink, b);
			txt(ui(1.85f, 400), px + U(8.4f), py + U(1.2f) + U(5), pw - U(10.4f), t->mut, b2);
		} else {
			const char *s = "Đang tải thời tiết…"; pw = text_w(ui(1.85f, 400), s) + U(4); ph = U(1.85f) * 1.35f + U(2.4f);
			float px = x + w - U(.6f) - pw, py = hh_bottom - ph; card(px, py, pw, ph); txt(ui(1.85f, 400), px + U(2), py + U(1.2f), 0, t->mut, s);
		}
	}
	/* .hc — three cards */
	float cy = hh_bottom + U(2.4f), ch = y + h - cy, gap = U(2), cw = (w - gap * 2) / 3;
	int unread = 0; for (int i = 0; i < S.nN; i++) unread += !S.notifs[i].read;
	for (int i = 0; i < 3; i++) {
		hfocus[i] = i == S.home_i ? 1 : 0;   /* the compositor crossfades the change */
		float f = hfocus[i], sc = 1 + .025f * f, ww = cw * sc, hh = ch * sc, cx = x + i * (cw + gap) - (ww - cw) / 2, yy = cy - U(.8f) * f - (hh - ch) / 2;
		cardf(cx, yy, ww, hh, U(t->r), i == S.home_i);
		float px = cx + U(2.2f), py = yy + U(2.2f), pw = ww - U(4.4f);
		static const char *IC[3] = {"pc", "bell", "clock"}, *TT[3] = {"PC", "Thông báo", "Desk"};
		g_rrect(S.cv, px, py, U(6.4f), U(6.4f), U(t->r + .4f), with_a(t->ac, .18f)); icon(IC[i], px + U(1.3f), py + U(1.3f), U(3.8f), t->ac);
		const char *pl = ""; int pc = 0; char big[32] = "—", un[48] = "", s1[200] = "", s2[200] = "";
		if (i == 0) {
			pl = S.pc.link == 2 ? "Đã kết nối" : S.pc.link == 1 ? "Kết nối lại…" : "Chưa kết nối"; pc = S.pc.link == 2 ? 1 : S.pc.link == 1 ? 2 : 0;
			if (S.pc.link) { if (S.pc.gaming) { snprintf(big, 32, "%.0f", S.pc.fps); snprintf(un, 48, "FPS"); } else { if(S.pc.cpu_temp>0)snprintf(big,32,"%.0f°",S.pc.cpu_temp);else snprintf(big,32,"—"); snprintf(un, 48, "CPU"); } }
			if (!S.pc.link) { snprintf(s1, 200, "Bật PC để xem thông số"); snprintf(s2, 200, "Điều khiển · Wake-on-LAN"); }
			else { if (S.pc.gaming) snprintf(s1, 200, "%s", S.pc.game); else snprintf(s1, 200, "%s · không chạy game", S.pc.name); snprintf(s2, 200, "GPU %.0f° · RAM %s GB · âm lượng %d%%", S.pc.gpu_temp, f1s(S.pc.ram, b3), S.pc.vol); }
		} else if (i == 1) {
			static char pls[32]; if (unread) { snprintf(pls, 32, "%d mới", unread); pl = pls; pc = 1; } else pl = "Đã đọc hết";
			snprintf(big, 32, "%d", unread); snprintf(un, 48, "chưa đọc");
			int last=0;if(last<S.nN) { Notif *n = &S.notifs[last]; const char *ti = ST.priv == 2 ? "Thông báo mới" : n->from; const char *tx = ST.priv == 0 ? n->text : ST.priv == 1 ? "Tin nhắn mới" : n->app; snprintf(s1, 200, "%s: %s", ti, tx); }
			else snprintf(s1, 200, "Chưa có thông báo");
			snprintf(s2, 200, "%s Android  %s iPhone  %s PC", S.ph[0].on ? "●" : "○", S.ph[SRC_IOS].on ? "●" : "○", S.pc.link == 2 ? "●" : "○");
		} else {
			if (S.mu.state == 1) { pl = "Đang phát nhạc"; pc = 1; } else pl = THEME_NAMES[ST.th];
			if (d) { snprintf(big, 32, "%.0f°", d->t); snprintf(un, 48, "%s", CITIES[ST.city].n); }
			snprintf(s1, 200, "Đồng hồ %s · %s", FACES[ST.face], d ? wx_cond(d->code) : "");
			snprintf(s2, 200, "♪ %s", S.mu.ok && S.mu.title[0] ? S.mu.title : "Chưa phát nhạc");
		}
		pill(cx + ww - U(2), yy + U(2.4f), pl, pc);
		txt(ui(3.2f, 700), px, py + U(6.4f) + U(1) + U(.4f), pw, t->ink, TT[i]);
		float sy2 = yy + hh - U(2) - LBH(), sy1 = sy2 - U(1) - LBH();
		txt(ui(1.85f, 400), px, sy1, pw, t->mut, s1); txt(ui(1.85f, 400), px, sy2, pw, t->mut, s2);
		TStyle bs = num(6.2f); bs.lh = 1;
        if (i == 2) { bignum(bs,px,sy1-U(1)-U(6.2f),t->ink,big); txt(ui(1.7f,400),px,sy1-U(1)-U(6.2f)-U(2.4f),pw,t->mut,un); }
        else numu_fit(bs, px, sy1 - U(1) - U(6.2f), pw, t->ink, big, un);
	}
}
void key_home(Key k) {
	if (k == K_LEFT || k == K_RIGHT) { S.home_i = (S.home_i + (k == K_RIGHT ? 1 : 2)) % 3; ui_kick(160); }
	if (k == K_DOWN || k == K_A) { static const Sec M[3] = {SEC_PC, SEC_NOTIF, SEC_DESK}; nav_dir = 1; go(M[S.home_i], -1); return; }
	if (k == K_X) sheet_open(SH_SET);
	if (k == K_Y) { ST.th = (ST.th + 1) % THEME_N; settings_save(); theme_apply(); bg_for_screen(); toast("Giao diện: %s", THEME_NAMES[ST.th]); }
}

/* ======================= PC ======================= */
static void discon(float x, float y, float w, float h) {
	const Theme *t = T(); char b[120], hb[8];
	if (S.pc.link == 2) return;
	if (S.pc.link == 1) snprintf(b, sizeof b, "Mất kết nối PC · đang kết nối lại… số liệu lúc %s", hm(time(NULL) - (now_ms() - S.pc.last_ms) / 1000, hb));
	else snprintf(b, sizeof b, "PC chưa kết nối · bật PC hoặc mở NXT Desk trên PC");
	TStyle s = ui(2.55f, 600); float tw = text_w(s, b), pw = tw + U(6), ph = U(2.55f) * 1.35f + U(2.8f), px = x + w / 2 - pw / 2, py = y + h * .48f - ph / 2;
	uint32_t bg = mixc(0xff000000, t->card | 0xff000000u, .4f * A_(t->card) / 255.f);
	g_rrect(S.cv, px, py, pw, ph, ph / 2, bg); g_rrect_stroke(S.cv, px, py, pw, ph, ph / 2, 1, t->warn);
	txt(s, px + U(3), py + U(1.4f), 0, t->warn, b);
}
static void stale_begin(Canvas **saved) { *saved = S.pc.link != 2 ? cv_dup(S.cv) : NULL; }
static void stale_end(Canvas *saved, float x, float y, float w, float h) {
	/* .stale{opacity:.36;filter:grayscale(.6)} applied to the area just drawn */
	if (!saved) return;
	int x0 = (int)x, y0 = (int)y, x1 = (int)(x + w), y1 = (int)(y + h);
	for (int j = y0; j < y1 && j < H_; j++) for (int i = x0; i < x1 && i < W_; i++) {
		uint32_t n = S.cv->p[j * W_ + i], o = saved->p[j * W_ + i];
		int r = R_(n), g = G_(n), bb = B_(n), l = (r * 54 + g * 183 + bb * 19) >> 8;
		r += (l - r) * 6 / 10; g += (l - g) * 6 / 10; bb += (l - bb) * 6 / 10;
		S.cv->p[j * W_ + i] = mixc(o, argb(A_(n), r, g, bb), .36f);   /* premultiplied layer: no forced alpha */
	}
	cv_free(saved);
}
static void rowbar(float x, float y, float w, const char *l, const char *v, float pct, int cls) {
	txt(ui(2, 400), x, y, w * .5f, T()->ink, l); TStyle r = ui(2, 400); r.flags = T_RIGHT; txt(r, x + w, y, 0, T()->ink, v);
	bar(x, y + U(2) * 1.35f + U(.7f), w, U(1), pct, cls);
}
static int tcol(float v, float w, float r) { return v >= r ? 2 : v >= w ? 1 : 0; }

static void pc_arc(float cx, float cy, float r, float a0, float a1, float lw, uint32_t col) {
	int n = (int)fmaxf(2, fabsf(a1 - a0) / 2.5f); float px = cx + sinf(a0 * M_PI / 180) * r, py = cy - cosf(a0 * M_PI / 180) * r;
	for (int i = 1; i <= n; i++) { float a = (a0 + (a1 - a0) * i / n) * M_PI / 180, x = cx + sinf(a) * r, y = cy - cosf(a) * r; g_line(S.cv, px, py, x, y, lw, col); px = x; py = y; }
	g_circle(S.cv, cx + sinf(a0 * M_PI / 180) * r, cy - cosf(a0 * M_PI / 180) * r, lw / 2, col); g_circle(S.cv, px, py, lw / 2, col);
}
/* 270° temperature gauge */
static void gauge(float cx, float cy, float r, float lw, float v, float lo, float hi, uint32_t col) {
	const Theme *t = T(); float k = (v - lo) / (hi - lo); k = k < 0 ? 0 : k > 1 ? 1 : k;
	pc_arc(cx, cy, r, -135, 135, lw, t->trk);
	if (v > 0 && k > .005f) { pc_arc(cx, cy, r, -135, -135 + 270 * k, lw * 1.9f, with_a(col, .16f)); pc_arc(cx, cy, r, -135, -135 + 270 * k, lw, col); }
}
static uint32_t tcolor(float v, float w, float r) { const Theme *t = T(); return v >= r ? t->bad : v >= w ? t->warn : t->ac; }
static void kv(float x, float y, float w, const char *k, const char *v) {
	const Theme *t = T(); txt(ui(1.85f, 400), x, y, w * .5f, t->mut, k); TStyle r = ui(1.95f, 600); r.flags = T_RIGHT; txt(r, x + w, y - U(.05f), 0, t->ink, v);
}
static void pc_overview(float x, float y, float w, float h) {
	const Theme *t = T(); PcState *p = &S.pc; char b[160], b2[32], b3[32];
	Canvas *sv; stale_begin(&sv);
	float gap = U(1.5f), h1 = h * .40f, h2 = h * .36f, h3 = h - h1 - h2 - gap * 2;
	/* hero: FPS now */
	float lw = w * .36f, rw = w - lw - gap, px = x + U(2), pw = lw - U(4), yy = y + U(1.7f);
	card(x, y, lw, h1);
	TStyle gs = ui(2.05f, 700); float sw = 0;
	if (p->gaming && p->sess && p->sess_t0) { snprintf(b, sizeof b, "%u phút", (now_ms() - p->sess_t0) / 60000); TStyle ss = ui(1.7f, 500); sw = text_w(ss, b) + U(1); ss.flags = T_RIGHT; txt(ss, px + pw, yy + U(.25f), 0, t->mut, b); }
	txt(gs, px, yy, pw - sw, t->ink, p->gaming ? p->game : "Màn hình nền");
	float sub = LBH(), avail = h1 - U(1.7f) * 2 - U(2.05f) * 1.35f - sub - U(1.2f);
	TStyle fs = num(fminf(17, avail / CQ / .95f)); fs.lh = .95f; fs.track = -.04f;
	float ny = y + U(1.7f) + U(2.05f) * 1.35f + U(.4f);
	snprintf(b, sizeof b, p->gaming ? "%.0f" : "—", p->fps);
	{ TStyle us = ui(2.4f, 700); us.track = .06f; float uw = text_w(us, "FPS"), nw = text_w(fs, b), room = pw - U(.8f) - uw; if (nw > room) { float base = text_base(fs, ny); fs.px *= room / nw; ny = top_for_base(fs, base); nw = room; }
	  bignum(fs, px, ny, t->ink, b); txt(us, px + nw + U(.8f), top_for_base(us, text_base(fs, ny)), 0, t->ac, "FPS"); }
	if (p->gaming) {
		float so[120]; int n = p->fpsN; memcpy(so, p->fpsH, n * sizeof(float));
		for (int i = 1; i < n; i++) { float v = so[i]; int j = i - 1; while (j >= 0 && so[j] > v) { so[j + 1] = so[j]; j--; } so[j + 1] = v; }
		float avg = 0; for (int i = 0; i < n; i++) avg += so[i]; avg = n ? avg / n : 0;
		snprintf(b, sizeof b, "1%% low %.0f · TB %.0f%s", n ? so[n / 100] : 0, avg, p->fps_target > 0 ? "" : ""); if (p->fps_target > 0) { snprintf(b2, sizeof b2, " · mục tiêu %.0f", p->fps_target); strncat(b, b2, sizeof b - strlen(b) - 1); }
	} else if (p->last_game[0]) snprintf(b, sizeof b, "Phiên trước: %s · %d phút · TB %.0f", p->last_game, p->last_dur, p->last_avg);
	else snprintf(b, sizeof b, "Chưa chạy game");
	txt(ui(1.85f, 400), px, y + h1 - U(1.7f) - sub, pw, t->mut, b);
	/* chart */
	float cx = x + lw + gap; card(cx, y, rw, h1);
	if(p->frame_chart)snprintf(b,sizeof b,"Frame time %.1f ms · %s · X: FPS",p->frame_ms,p->fps_source);else if(p->gaming)snprintf(b,sizeof b,"FPS · 60 giây%s%s · X: frame time",p->fps_source[0]?" · ":"",p->fps_source);else snprintf(b,sizeof b,"FPS · 60 giây");
	txt(ui(1.85f, 400), cx + U(1.8f), y + U(1.5f), rw - U(3.6f), t->mut, b);
	float gx = cx + U(1.8f), gy = y + U(1.5f) + LBH() + U(.8f), gw = rw - U(3.6f), gh = y + h1 - U(1.5f) - gy;
	if (p->gaming && p->fpsN > 1) { float hi = p->fps_target > 0 ? p->fps_target * 1.25f : 0; if (hi <= 0) for (int i = 0; i < p->fpsN; i++) hi = fmaxf(hi, p->fpsH[i] * 1.12f);
		if(p->frame_chart){float maxms=20;for(int i=0;i<p->frameN;i++)maxms=fmaxf(maxms,p->frameH[i]*1.12f);g_chart(S.cv,gx,gy,gw,gh,p->frameH,p->frameN,120,0,maxms,t->ac2,2,16.67f,1);}
		else g_chart(S.cv, gx, gy, gw, gh, p->fpsH, p->fpsN, 120, 0, hi, t->ac, 2, p->fps_target, 1); }
	else { TStyle c = ui(1.85f, 400); c.flags = T_CENTER; txt(c, gx + gw / 2, gy + gh / 2 - LBH() / 2, gw, t->mut, p->fps_status[0]?p->fps_status:"Mở game trên PC để xem biểu đồ FPS"); }
	y += h1 + gap;
	/* CPU / GPU: temperature gauge + load, clock, power */
	float hw = (w - gap) / 2;
	for (int i = 0; i < 2; i++) {
		float hx = x + i * (hw + gap); card(hx, y, hw, h2);
		float temp = i ? p->gpu_temp : p->cpu_temp, load = i ? p->gpu_load : p->cpu_load, clk = i ? p->gpu_clk : p->cpu_clk, pwv = i ? p->gpu_pw : p->cpu_pw;
		float r = fminf(h2 * .34f, U(8.6f)), gcx = hx + U(2.4f) + r, gcy = y + h2 / 2 + r * .1f;
		gauge(gcx, gcy, r, U(1.05f), temp, 30, 100, tcolor(temp, 75, 85));
		TStyle ns = num(r * .62f / CQ); ns.lh = 1; ns.flags |= T_CENTER; if (temp > 0) snprintf(b, sizeof b, "%.0f°", temp); else snprintf(b, sizeof b, "—");
		bignum(ns, gcx, gcy - ns.px * .62f, t->ink, b);
		TStyle ls = ui(1.75f, 700); ls.track = .12f; txt_c(ls, gcx, gcy + r * .42f, tcolor(temp, 75, 85), i ? "GPU" : "CPU");
		float rx = gcx + r + U(2.8f), rwid = hx + hw - U(2) - rx, ry = y + U(1.6f);
		const char *nm = i ? (p->gpu_name[0] ? p->gpu_name : "GPU") : (p->cpu_name[0] ? p->cpu_name : "CPU");
		txt(ui(2.0f, 700), rx, ry, rwid, t->ink, nm); ry += U(2) * 1.35f + U(.4f);
		float rowh = (y + h2 - U(1.6f) - ry) / 3;
		snprintf(b, sizeof b, "%.0f%%", load); kv(rx, ry, rwid, "Tải", b); bar(rx, ry + LBH() + U(.3f), rwid, U(.9f), load, tcol(temp, 75, 85)); ry += rowh;
		if (clk > 0) { if (i) snprintf(b, sizeof b, "%s GHz", f1s(clk, b2)); else snprintf(b, sizeof b, "%.2f GHz", clk); } else snprintf(b, sizeof b, "—");
		kv(rx, ry + U(.3f), rwid, "Xung", b); ry += rowh;
		snprintf(b, sizeof b, "%.0f W", pwv); kv(rx, ry, rwid, i && p->gpu_fan > 0 ? "Công suất · quạt" : "Công suất", i && p->gpu_fan > 0 ? (snprintf(b3, sizeof b3, "%.0f W · %.0f%%", pwv, p->gpu_fan), b3) : b);
	}
	y += h2 + gap;
	/* memory, network */
	float cw = (w - gap * 3) / 4;
	for (int k = 0; k < 4; k++) {
		float kx = x + k * (cw + gap), kp = U(1.6f), iw = cw - kp * 2; card(kx, y, cw, h3);
		const char *L[4] = {"RAM", "VRAM", dv("Ping PC ↔ Brick"), "Mạng tải xuống"};
		txt(ui(1.8f, 400), kx + kp, y + U(1.2f), iw, t->mut, L[k]);
		TStyle vs = num(fminf(4.4f, (h3 - U(1.2f) * 2 - LBH() - U(1.6f)) / CQ)); vs.lh = 1; float vy = y + U(1.2f) + LBH() + U(.2f);
		if (k < 2) {
			float used = k ? p->vram : p->ram, tot = k ? (p->vram_t > 0 ? p->vram_t : 8) : (p->ram_t > 0 ? p->ram_t : 32);
			snprintf(b, sizeof b, "/ %.0f GB", tot); numu_fit(vs, kx + kp, vy, iw, t->ink, f1s(used, b2), b);
			bar(kx + kp, y + h3 - U(1.3f) - U(.9f), iw, U(.9f), tot > 0 ? used / tot * 100 : 0, 0);
		} else if (k == 2) { snprintf(b3, sizeof b3, "%.0f", p->ping); numu_fit(vs, kx + kp, vy, iw, p->ping > 60 ? t->bad : t->ink, b3, "ms"); }
		else numu_fit(vs, kx + kp, vy, iw, t->ink, f1s(p->dn, b2), "Mbps");
	}
	stale_end(sv, x, y - h1 - h2 - gap * 2, w, h + 2);
}

static void pc_detail(float x, float y, float w, float h) {
	const Theme *t = T(); PcState *p = &S.pc; char b[160], b2[32], b3[32];
	Canvas *sv; stale_begin(&sv);
	float gap = U(1.5f), bw = (w - gap) / 2;
	float bh = U(1.6f) * 2 + U(2.6f) * 1.15f + LBH() + U(1.2f) + (LBH() + U(4.6f) * 1.05f) * 2 + U(1) + U(1.2f) + LBH() + U(5.4f);
	for (int i = 0; i < 2; i++) {
		float bx = x + i * (bw + gap), by = y + U(1.6f), ix = bx + U(1.9f), iw = bw - U(3.8f); card(bx, y, bw, bh);
		TStyle nm = ui(2.6f, 700); nm.lh = 1.15f; txt(nm, ix, by, iw, t->ink, i ? (p->gpu_name[0] ? p->gpu_name : "GPU") : (p->cpu_name[0] ? p->cpu_name : "CPU"));
		by += U(2.6f) * 1.15f;
		if (i) { snprintf(b, sizeof b, "%s%squạt %.0f%%", p->gpu_desc, p->gpu_desc[0] ? " · " : "", p->gpu_fan); txt(ui(1.85f, 400), ix, by, iw, t->mut, b); }
		else txt(ui(1.85f, 400), ix, by, iw, t->mut, p->cpu_desc[0] ? p->cpu_desc : "—");
		by += LBH() + U(1.2f);
		const char *L[4]; char V[4][16]; const char *Un[4];
		if (i) { L[0] = "Tải"; L[1] = "Nhiệt độ"; L[2] = "Điểm nóng"; L[3] = "Công suất"; snprintf(V[0], 16, "%.0f", p->gpu_load); snprintf(V[1], 16, "%.0f", p->gpu_temp); snprintf(V[2], 16, "%.0f", p->gpu_hot); snprintf(V[3], 16, "%.0f", p->gpu_pw); Un[0] = "%"; Un[1] = "°C"; Un[2] = "°C"; Un[3] = "W"; }
		else { L[0] = "Tải"; L[1] = "Nhiệt độ"; L[2] = "Xung"; L[3] = "Công suất"; snprintf(V[0], 16, "%.0f", p->cpu_load); if(p->cpu_temp>0)snprintf(V[1],16,"%.0f",p->cpu_temp);else snprintf(V[1],16,"—"); if(p->cpu_clk>0)snprintf(V[2],16,"%.2f",p->cpu_clk);else snprintf(V[2],16,"—"); snprintf(V[3], 16, "%.0f", p->cpu_pw); Un[0] = "%"; Un[1] = "°C"; Un[2] = "GHz"; Un[3] = "W"; }
		float mw = (iw - U(2)) / 2;
		for (int k = 0; k < 4; k++) {
			float mx = ix + (k % 2) * (mw + U(2)), my = by + (k / 2) * (LBH() + U(4.6f) * 1.05f + U(1));
			txt(ui(1.85f, 400), mx, my, mw, t->mut, L[k]); TStyle ns = num(4.6f); ns.lh = 1.05f; numu(ns, mx, my + LBH(), t->ink, V[k], Un[k]);
		}
		by += (LBH() + U(4.6f) * 1.05f) * 2 + U(1) + U(1.2f);
		if (!i) {
			txt(ui(1.85f, 400), ix, by, iw, t->mut, "Tải 16 luồng"); by += LBH();
			int n = p->thN > 0 ? p->thN : 16; float g = U(.45f), tw = (iw - g * (n - 1)) / n, th = U(5.4f);
			for (int k = 0; k < n; k++) { float v = p->thN ? p->th[k] : 0; if (v < 3) v = 3; float hh = th * fminf(v, 100) / 100; g_rrect_v(S.cv, ix + k * (tw + g), by + th - hh, tw, hh, U(.4f), t->ac, with_a(t->ac, .3f)); }
			if (p->thN && p->thN != 16) { /* label already says 16; fix to real count */ }
		} else {
			snprintf(b, sizeof b, "%s / %.0f GB", f1s(p->vram, b2), p->vram_t > 0 ? p->vram_t : 8); rowbar(ix, by - U(.6f), iw, "VRAM", b, p->vram_t > 0 ? p->vram / p->vram_t * 100 : 0, 0);
			snprintf(b, sizeof b, "%.0f vòng/phút", p->gpu_rpm); rowbar(ix, by - U(.6f) + U(2) * 1.35f + U(1.7f) + U(.7f), iw, "Quạt", b, p->gpu_fan, 0);
		}
	}
	y += bh + gap;
	float cw = (w - U(1.3f) * 3) / 4, ch = U(1.3f) * 2 + LBH() + U(5) * 1.05f;
	const char *L[4] = {"RAM", "SSD đọc · ghi", dv("Ping PC ↔ Brick"), "Mạng tải xuống"};
	for (int k = 0; k < 4; k++) {
		float cx = x + k * (cw + U(1.3f)); card(cx, y, cw, ch); txt(ui(1.85f, 400), cx + U(1.7f), y + U(1.3f), cw, t->mut, L[k]);
		TStyle ns = num(5); ns.lh = 1.05f; float ny = y + U(1.3f) + LBH();
		float mw = cw - U(3.4f);
		if (k == 0) { snprintf(b, sizeof b, "/ %.0f GB", p->ram_t > 0 ? p->ram_t : 32); numu_fit(ns, cx + U(1.7f), ny, mw, t->ink, f1s(p->ram, b2), b); }
		if (k == 1) { char r1[16], r2[16]; snprintf(r1, 16, "%.0f", p->ssd_rd); snprintf(r2, 16, "%.0f", p->ssd_wr); float tw = numu_w(ns, r1, "·") + U(.6f) + numu_w(ns, r2, "MB/s"); if (tw > mw) { float base = text_base(ns, ny); ns.px *= mw / tw; ny = top_for_base(ns, base); }
			float w1 = numu(ns, cx + U(1.7f), ny, t->ink, r1, "·"); numu(ns, cx + U(1.7f) + w1 + U(.6f), ny, t->ink, r2, "MB/s"); }
		if (k == 2) { snprintf(b3, sizeof b3, "%.0f", p->ping); numu_fit(ns, cx + U(1.7f), ny, mw, p->ping > 60 ? t->bad : t->ink, b3, "ms"); }
		if (k == 3) numu_fit(ns, cx + U(1.7f), ny, mw, t->ink, f1s(p->dn, b2), "Mbps");
	}
	stale_end(sv, x, VY(), w, y + ch - VY() + 2);
}

/* Điều khiển: rows of tiles */
typedef struct { const char *id, *ic, *l; bool act, dng; } Tile;
static int ctl_row(int r, Tile *o) {
	bool off = S.pc.link != 2;
	if (r == 0) { o[0] = (Tile){"vol", 0, 0, 0, 0}; return 1; }
	if (r == 1) { o[0] = (Tile){"mute", S.pc.mute ? "mute" : "vol", S.pc.mute ? "Bật tiếng" : "Tắt tiếng", S.pc.mute, 0}; o[1] = (Tile){"prev", "prev", "Bài trước", 0, 0}; o[2] = (Tile){"pp", S.pc.playing ? "pause" : "play", S.pc.playing ? "Tạm dừng" : "Phát", 0, 0}; o[3] = (Tile){"next", "next", "Bài sau", 0, 0}; return 4; }
	if (off) { o[0] = (Tile){"wol", "wake", "Bật PC (Wake-on-LAN)", 0, 0}; return 1; }
	o[0] = (Tile){"lock", "lock", "Khóa máy", 0, 0}; o[1] = (Tile){"sleep", "moon", "Ngủ", 0, 0}; o[2] = (Tile){"rst", "restart", "Khởi động lại", 0, 1}; o[3] = (Tile){"off", "power", "Tắt máy", 0, 1}; return 4;
}
static void pc_control(float x, float y, float w, float h) {
	const Theme *t = T(); char b[64]; bool off = S.pc.link != 2;
	if (S.ctl_r > 2) S.ctl_r = 2;
	Tile row[4]; int n = ctl_row(S.ctl_r, row); if (S.ctl_c >= n) S.ctl_c = n - 1;
	/* volume card */
	float vh = U(2) * 2 + U(7);
	Canvas *sv = off ? cv_dup(S.cv) : NULL;
	cardf(x, y, w, vh, U(t->r), S.ctl_r == 0);
	icon(S.pc.mute ? "mute" : "vol", x + U(2.4f), y + vh / 2 - U(2.3f), U(4.6f), t->ac);
	TStyle ns = num(7); ns.lh = 1; ns.flags = T_RIGHT; snprintf(b, sizeof b, S.pc.mute ? "Tắt" : "%d", S.pc.vol);
	float nw = fmaxf(U(13), text_w(ns, b)); bignum(ns, x + w - U(2.4f), y + U(2), t->ink, b);
	float bx = x + U(2.4f) + U(4.6f) + U(2), bw = x + w - U(2.4f) - nw - U(2) - bx;
	txt(ui(1.85f, 400), bx, y + vh / 2 - LBH() / 2 - U(1.5f), bw, t->mut, off ? "Âm lượng Windows · PC chưa kết nối" : "Âm lượng Windows");
	bar(bx, y + vh / 2 - LBH() / 2 - U(1.5f) + LBH() + U(1), bw, U(2), S.pc.mute ? 0 : S.pc.vol, 0);
	if (sv) stale_end(sv, x - U(1), y - U(1), w + U(2), vh + U(2));
	y += vh + U(1.6f);
	static const char *SECT[3] = {"", "Âm thanh và nhạc trên PC", "Nguồn"};
	for (int r = 1; r <= 2; r++) {
		txt(ui(1.8f, 400), x, y, w, t->mut, SECT[r]); y += U(1.8f) * 1.35f - U(.4f) + U(1.6f);
		Tile tl[4]; int m = ctl_row(r, tl); float g = U(1.4f), tw = (w - g * (m - 1)) / m, th = U(2) * 2 + U(4.6f) + U(1) + U(2) * 1.2f * (r == 2 && off ? 1 : 1);
		for (int c = 0; c < m; c++) {
			float tx = x + c * (tw + g); bool f = S.ctl_r == r && S.ctl_c == c, dis = off && strcmp(tl[c].id, "wol");
			float sc = f && lgx() ? 1.035f : 1; float ww = tw * sc, hh = th * sc, xx = tx - (ww - tw) / 2, yy = y - (hh - th) / 2;
			Canvas *s2 = dis ? cv_dup(S.cv) : NULL;
			if (f) g_shadow(S.cv, xx, yy, ww, hh, U(t->r), U(2.4f), 0, with_a(t->ac, .4f));
			card_r(xx, yy, ww, hh, U(t->r));
			if (tl[c].act) { g_rrect(S.cv, xx, yy, ww, hh, U(t->r), with_a(t->ac, .18f)); g_rrect_stroke(S.cv, xx, yy, ww, hh, U(t->r), 1, t->ac); }
			if (f) focus(xx, yy, ww, hh, U(t->r));
			icon(tl[c].ic, xx + ww / 2 - U(2.3f), yy + U(2), U(4.6f), tl[c].dng ? t->bad : t->ink);
			TStyle ls = ui(2, 400); ls.lh = 1.2f; ls.flags = T_CENTER; txt(ls, xx + ww / 2, yy + U(2) + U(4.6f) + U(1), 0, t->ink, tl[c].l);
			if (s2) { /* .dis{opacity:.35} */ for (int j = (int)yy; j < yy + hh && j < H_; j++) for (int i = (int)xx; i < xx + ww && i < W_; i++) S.cv->p[j * W_ + i] = mixc(s2->p[j * W_ + i], S.cv->p[j * W_ + i], .35f); cv_free(s2); }
		}
		y += th + U(1.6f);
	}
}

static void pc_off_sleep(void) { link_pc_cmd("sleep", 0); toast("PC đang ngủ"); }
static void pc_restart(void) { link_pc_cmd("restart", 0); toast("Đang khởi động lại PC…"); }
static void pc_shutdown(void) { link_pc_cmd("shutdown", 0); toast("Đã gửi lệnh tắt máy"); }
void sheet_confirm(const char *title, const char *text, const char *ok, int danger, void (*fn)(void)) {
	sheet_open(SH_CONFIRM); snprintf(S.sh.title, sizeof S.sh.title, "%s", title); snprintf(S.sh.text, sizeof S.sh.text, "%s", text); snprintf(S.sh.ok, sizeof S.sh.ok, "%s", ok); S.sh.danger = danger; S.sh.fn = fn;
}
static void ctl_act(const char *id) {
	char b[200]; const char *nm = S.pc.name[0] ? S.pc.name : "PC";
	if (S.pc.link != 2 && strcmp(id, "wol")) { toast("PC chưa kết nối"); return; }
	if (!strcmp(id, "prev")) { link_pc_cmd("media", -1); toast("PC · bài trước"); }
	else if (!strcmp(id, "next")) { link_pc_cmd("media", 1); toast("PC · bài sau"); }
	else if (!strcmp(id, "pp")) { link_pc_cmd("media", 0); S.pc.playing = !S.pc.playing; toast(S.pc.playing ? "PC · tiếp tục phát" : "PC · tạm dừng"); }
	else if (!strcmp(id, "lock")) { link_pc_cmd("lock", 0); toast("Đã khóa %s", nm); }
	else if (!strcmp(id, "vol") || !strcmp(id, "mute")) { link_pc_cmd("mute", !S.pc.mute); S.pc.mute = !S.pc.mute; toast(S.pc.mute ? "Đã tắt tiếng PC" : "Đã bật tiếng PC"); }
	else if (!strcmp(id, "sleep")) { snprintf(b, sizeof b, "Cho %s ngủ?", nm); sheet_confirm(b, dv("Brick chuyển sang Desk. Bấm “Bật PC” để đánh thức lại."), "Cho ngủ", 0, pc_off_sleep); }
	else if (!strcmp(id, "rst")) { snprintf(b, sizeof b, "Khởi động lại %s?", nm); sheet_confirm(b, "Game và ứng dụng đang mở trên PC sẽ bị đóng.", "Khởi động lại", 1, pc_restart); }
	else if (!strcmp(id, "off")) { snprintf(b, sizeof b, "Tắt máy %s?", nm); sheet_confirm(b, "Mọi ứng dụng đang mở trên PC sẽ bị đóng. Có thể bật lại bằng Wake-on-LAN nếu BIOS hỗ trợ.", "Tắt máy", 1, pc_shutdown); }
	else if (!strcmp(id, "wol")) { if (S.pc.mac[0]) { wol_send(S.pc.mac); toast("Đã gửi gói Wake-on-LAN tới %s…", nm); } else toast("Chưa có địa chỉ MAC · ghép đôi PC một lần trước"); }
}

void scr_pc(int tab) {
	float x = VX, y = VY(), w = VW, h = VH();
	if (S.amb) {   /* full screen while idle: a small header replaces the bars */
		const Theme *t = T(); char b[96], hb[8]; time_t now = time(NULL);
		snprintf(b, sizeof b, "%s  ·  %s", S.pc.name[0] ? S.pc.name : "PC", hm(now, hb));
		TStyle hs = ui(1.8f, 600); hs.track = .04f; txt(hs, x + U(.4f), U(2), w, t->mut, b);
		static const char *TN[3] = {"Tổng quan", "Chi tiết", "Điều khiển"}; TStyle rs = ui(1.7f, 500); rs.flags = T_RIGHT; txt(rs, x + w, U(2.1f), 0, with_a(t->mut, .8f), TN[tab % 3]);
	}
	if (tab == 0) pc_overview(x, y, w, h);
	else {   /* detail and controls keep their natural height, centred in the space */
		float nat = tab == 1 ? U(1.6f) * 2 + U(2.6f) * 1.15f + LBH() + U(1.2f) + (LBH() + U(4.6f) * 1.05f) * 2 + U(1) + U(1.2f) + LBH() + U(5.4f) + U(1.5f) + U(1.3f) * 2 + LBH() + U(5) * 1.05f
		                     : U(2) * 2 + U(7) + U(1.6f) + 2 * (U(1.8f) * 1.35f - U(.4f) + U(1.6f) + U(2) * 2 + U(4.6f) + U(1) + U(2) * 1.2f + U(1.6f));
		float dy = fmaxf(0, (h - nat) / 2);
		if (tab == 1) pc_detail(x, y + dy, w, h - dy); else pc_control(x, y + dy, w, h - dy);
	}
	if (tab != 2) discon(x, y, w, h);
}
void key_pc(int tab, Key k) {
 if(tab==0&&k==K_X){S.pc.frame_chart=!S.pc.frame_chart;dirty();return;}
	if (tab != 2) return;
	int nrows = 3;
	if (k == K_UP) S.ctl_r = (S.ctl_r + nrows - 1) % nrows;
	if (k == K_DOWN) S.ctl_r = (S.ctl_r + 1) % nrows;
	Tile row[4]; int n = ctl_row(S.ctl_r, row);
	if (k == K_LEFT || k == K_RIGHT) {
		if (S.ctl_r == 0) { if (S.pc.link == 2) { S.pc.vol = S.pc.vol + (k == K_RIGHT ? 2 : -2); if (S.pc.vol < 0) S.pc.vol = 0; if (S.pc.vol > 100) S.pc.vol = 100; S.pc.mute = false; link_pc_cmd("vol", S.pc.vol); } dirty(); return; }
		S.ctl_c = (S.ctl_c + (k == K_RIGHT ? 1 : n - 1)) % n;
	}
	if (S.ctl_c >= n) S.ctl_c = n - 1;
	if (k == K_A) ctl_act(row[S.ctl_c].id);
	dirty();
}

/* ======================= THÔNG BÁO ======================= */
static int nfilter(int *idx) {
	static const int F[4] = {-1, SRC_AND, SRC_IOS, SRC_PC}; int f = F[S.tab[SEC_NOTIF] % 4], n = 0;
	for (int i = 0; i < S.nN; i++) if (f < 0 || (int)S.notifs[i].src == f) idx[n++] = i;
	return n;
}
static bool notif_multi;
bool notif_multi_active(void){return notif_multi;}
void notif_multi_cancel(void){notif_multi=false;for(int i=0;i<S.nN;i++)S.notifs[i].selected=false;dirty();}
static int notif_selected(void){int n=0;for(int i=0;i<S.nN;i++)n+=S.notifs[i].selected;return n;}
static void notif_delete_selected(void){int removed=0,keep=0;for(int i=0;i<S.nN;i++){if(S.notifs[i].selected){removed++;continue;}if(keep!=i)S.notifs[keep]=S.notifs[i];keep++;}S.nN=keep;S.notif_i=0;notif_multi_cancel();notifs_save();toast(dv("Đã xóa %d thông báo trên Brick"),removed);}
static void avh(Notif *n, float x, float y, float s, float r, float fs) {
	Canvas *im=asset_notif_icon(n->app,n->icon_key);
    if (im && (n->kind == 0||n->via==VIA_ANCS||asset_bundled_icon(n->app))) { g_image(S.cv,im,x,y,s,s,r,1); return; }
    /* App icon when available; initials are a fallback. */
	extern void avatar_pub(float, float, float, float, uint32_t, const char *, const char *, const char *, float);
	char av[16]; initials(n->from, av);
	avatar_pub(x, y, s, r, app_color(n->app), av, n->kind == 0 ? NULL : n->kind == 2 ? "miss" : "call", src_os(n->src), fs);
}
void scr_notif(void) {
	const Theme *t = T(); float x = VX, y = VY(), w = VW, h = VH(); char b[200], hb[32];
	int idx[NOTIF_MAX]; int n = nfilter(idx);
	if (S.notif_i >= n) S.notif_i = n ? n - 1 : 0; if (S.notif_i < 0) S.notif_i = 0;
	if (n && !notif_multi) { Notif *c = &S.notifs[idx[S.notif_i]]; if (!c->read) { c->read = true; notifs_save(); } }
	float lw = w * .47f, gap = U(1.6f), rx = x + lw + gap, rw = w - lw - gap;
	/* device chips */
	float cx = x; TStyle ds = ui(1.75f, 400);
	for (int s = 0; s < 3; s++) {
		bool on = s == SRC_PC ? S.pc.link == 2 : S.ph[s].on;
		if (s != SRC_PC && on && S.ph[s].bat>=0) snprintf(b, sizeof b, "%s %d%%", src_os(s), S.ph[s].bat); else snprintf(b, sizeof b, "%s", src_os(s));
		float cw = U(1.2f) * 2 + U(1) + U(.6f) + text_w(ds, b), ch = U(1.75f) * 1.35f + U(.8f);
		glass_box(cx, y, cw, ch, ch / 2);
		g_circle(S.cv, cx + U(1.2f) + U(.5f), y + ch / 2, U(.5f), on ? t->ac : with_a(t->mut, .5f));
		txt(ds, cx + U(1.2f) + U(1.6f), y + U(.4f), 0, on ? t->ink : t->mut, b); cx += cw + U(1);
	}
	float ly = y + U(1.75f) * 1.35f + U(.8f) + U(.9f);
	int st = S.notif_i - 2; if (st > n - 5) st = n - 5; if (st < 0) st = 0;
	float ih = U(1.1f) * 2 + U(5);
	for (int j = st; j < n && j < st + 5; j++) {
		Notif *it = &S.notifs[idx[j]]; bool f = j == S.notif_i;
		float sc = f && lgx() ? 1.035f : 1, ww = lw * sc, hh = ih * sc, xx = x - (ww - lw) / 2, yy = ly - (hh - ih) / 2;
		cardf(xx, yy, ww, hh, U(t->r), f);
		avh(it, xx + U(1.4f), yy + hh / 2 - U(2.5f), U(5), U(1.4f), 2);
		float tx = xx + U(1.4f) + U(5) + U(1.4f); if(notif_multi)snprintf(hb,sizeof hb,"%s",it->selected?"✓ Đã chọn":"○ Chưa chọn");else ago(it->t,hb); TStyle tm = ui(1.6f, 400); float tmw = text_w(tm, hb);
		float tw = xx + ww - U(1.4f) - tmw - U(1.4f) - tx;
		float bw = txt(ui(2.1f, 600), tx, yy + U(1.1f), tw - (it->read ? 0 : U(2)), t->ink, it->from);
		if (!it->read) g_circle(S.cv, tx + bw + U(1.5f), yy + U(1.1f) + U(2.1f) * .72f, U(.5f), t->ac);
		snprintf(b, sizeof b, "%s · %s", it->app, it->text); txt(ui(1.8f, 400), tx, yy + U(1.1f) + U(2.1f) * 1.35f, tw, t->mut, b);
		txt(tm, xx + ww - U(1.4f) - tmw, yy + U(1.1f), 0, t->mut, hb);
		ly += ih + U(.9f);
	}
	/* detail card */
	card(rx, y, rw, h); float px = rx + U(2.2f), pw = rw - U(4.4f), py = y + U(2.2f);
	if (!n) {
		text_wrap(S.cv, ui(2.6f, 400), px, py, pw, 3, t->ink, "Chưa có thông báo nào ở đây.");
		text_wrap(S.cv, ui(1.85f, 400), px, py + U(2.6f) * 1.45f + U(1.4f), pw, 4, t->mut, S.ph[0].on || S.ph[1].on || S.pc.link == 2 ? "Tin nhắn, cuộc gọi và thông báo từ thiết bị đã ghép đôi sẽ hiện ở đây." : "Bấm MENU → Ghép đôi điện thoại / PC để nhận tin nhắn, cuộc gọi và thông báo.");
		return;
	}
    if(notif_multi){int chosen=notif_selected();snprintf(b,sizeof b,"Đã chọn %d thông báo",chosen);txt(ui(3,700),px,py,pw,t->ink,b);py+=U(6);
     const char *help[]={"A: Chọn / bỏ thông báo đang trỏ","X: Chọn tất cả / bỏ chọn trong tab","Y: Xóa các mục đã chọn","B: Hủy chọn nhiều"};
     for(int j=0;j<4;j++)py+=text_wrap(S.cv,ui(2.1f,400),px,py,pw,2,t->ink,help[j])+U(1.4f);
     text_wrap(S.cv,ui(1.8f,400),px,y+h-U(12),pw,3,t->mut,dv("L1/R1 đổi nguồn. Các mục đã chọn được giữ lại khi đổi tab. Xóa hàng loạt dọn lịch sử trên Brick."));return;}
	Notif *c = &S.notifs[idx[S.notif_i]];
	avh(c, px, py, U(7), U(1.8f), 2.6f);
	txt(ui(3, 700), px + U(7) + U(1.6f), py + U(.2f), pw - U(8.6f), t->ink, c->from);
	snprintf(b, sizeof b, "%s · %s · %s", c->app, src_via_name(c->src,c->via), hm(c->t, hb)); txt(ui(1.85f, 400), px + U(7) + U(1.6f), py + U(.2f) + U(3) * 1.35f, pw - U(8.6f), t->mut, b);
	py += U(7) + U(1.4f);
	TStyle ms = ui(2.6f, 400); ms.lh = 1.45f; py += text_wrap(S.cv, ms, px, py, pw, 6, t->ink, c->text) + U(1.4f);
	if (c->replied[0]) { icon("check", px, py + U(.2f), U(2.3f), t->ac); snprintf(b, sizeof b, c->reply_pending?"Đang gửi: “%s”":"Đã trả lời: “%s”", c->replied); py += text_wrap(S.cv, ui(1.85f, 400), px + U(3), py, pw - U(3), 2, t->ac, b) + U(1.4f); }
	if (!c->can_reply && c->src == SRC_IOS) text_wrap(S.cv, ui(1.85f, 400), px, py, pw, 3, t->mut, c->via==VIA_ANCS?dv("Thông báo từ iPhone qua Bluetooth. iPhone không cho trả lời từ Brick."):"Thông báo iPhone qua Phone Link trên PC.");
	/* actions pinned to the bottom */
	float ay = y + h - U(2.2f) - U(4.7f), ax = px; TStyle as = ui(1.9f, 400); float row0 = ay;
	const char *A[4][2]; int na = 0;
	if (c->can_reply) { A[na][0] = "A"; A[na][1] = c->kind == 0 ? "Trả lời nhanh" : "Nhắn lại"; na++; }
	A[na][0] = "Y"; A[na][1] = "Xóa"; na++;
	A[na][0]="X";A[na][1]="Chọn nhiều";na++;
	if (c->src != SRC_PC) { A[na][0] = "→"; A[na][1] = "Tìm điện thoại"; na++; }
	{ float tot = 0; for (int i = 0; i < na; i++) tot += U(3.3f) + U(.7f) + text_w(as, A[i][1]) + U(2.8f) + U(1.4f); if (tot - U(1.4f) > pw) ay = row0 - U(4.7f) - U(1); }
	for (int i = 0; i < na; i++) { float aw = U(3.3f) + U(.7f) + text_w(as, A[i][1]) + U(2.8f); if (ax + aw > px + pw + 1) { ax = px; ay = row0; } g_rrect(S.cv, ax, ay, aw, U(4.7f), U(1.2f), t->chip); float kw; keycap(ax + U(1.4f), ay + U(.8f), A[i][0], &kw); txt(as, ax + U(1.4f) + kw + U(.7f), ay + U(1.05f), 0, t->ink, A[i][1]); ax += aw + U(1.4f); }
}
void key_notif(Key k) {
 int idx[NOTIF_MAX],n=nfilter(idx);if(!n){if(notif_multi&&k==K_X)notif_multi_cancel();return;}
 if(S.notif_i>=n)S.notif_i=n-1;if(S.notif_i<0)S.notif_i=0;
 Notif *c=&S.notifs[idx[S.notif_i]];
 if(k==K_UP&&S.notif_i>0)S.notif_i--;if(k==K_DOWN&&S.notif_i<n-1)S.notif_i++;
 if(notif_multi){
  if(k==K_A)c->selected=!c->selected;
  if(k==K_X){bool all=true;for(int j=0;j<n;j++)if(!S.notifs[idx[j]].selected)all=false;for(int j=0;j<n;j++)S.notifs[idx[j]].selected=!all;}
  if(k==K_Y){int count=notif_selected();if(!count)toast("Chưa chọn thông báo nào · A chọn, X chọn tất cả");else{char message[160];snprintf(message,sizeof message,dv("Xóa %d thông báo đã chọn khỏi lịch sử trên Brick?"),count);sheet_confirm("Xóa nhiều thông báo",message,"Xóa đã chọn",1,notif_delete_selected);}}
  dirty();return;
 }
 if(k==K_X){notif_multi_cancel();notif_multi=true;hint_show();dirty();return;}
 if(k==K_A){if(!c->can_reply)toast(c->src==SRC_IOS?dv("iPhone không hỗ trợ trả lời từ Brick"):"Ứng dụng này không cho trả lời nhanh");else{sheet_open(SH_REPLY);S.sh.ni=idx[S.notif_i];S.sh.reply_src=c->src;snprintf(S.sh.reply_id,sizeof S.sh.reply_id,"%s",c->id);}}
 if(k==K_Y){link_notif_action(c->src,"dismiss",c->id,NULL,0);memmove(c,c+1,sizeof *c*(S.nN-idx[S.notif_i]-1));S.nN--;notifs_save();toast("Đã xóa thông báo");}
 if(k==K_RIGHT&&c->via==VIA_ANCS){toast("ANCS không hỗ trợ tìm điện thoại");return;}
 if(k==K_RIGHT&&c->src!=SRC_PC){if(S.ph[c->src].on){link_send(c->src,"{\"t\":\"find\",\"sec\":30}");toast("%s đang đổ chuông 30 giây",src_name(c->src));}else toast("%s chưa kết nối",src_os(c->src));}
 dirty();
}
