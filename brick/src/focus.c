/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk v1.1 — Desk › Tập trung: a Pomodoro-style focus timer with automatic breaks,
 * optional notification blocking (calls still ring), daily minutes, sessions and streak.
 * Keeps running in the background session; LED + rumble when a phase ends.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/cJSON.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct { const char *n; int f, s, l; } PRE[] = {{"Pomodoro", 25, 5, 15}, {"Làm sâu", 50, 10, 20}, {"Siêu tập trung", 90, 20, 30}};
static const char *PHASE[] = {"TẬP TRUNG", "NGHỈ NGẮN", "NGHỈ DÀI"};
static uint32_t last_tick; static int last_shown = -1;
#define FO S.fo

static int day_num(time_t t) { struct tm q; localtime_r(&t, &q); return (q.tm_year + 1900) * 1000 + q.tm_yday; }
static int phase_min(int ph) { return ph == 0 ? FO.mins : ph == 1 ? PRE[FO.preset].s : PRE[FO.preset].l; }
static void set_phase(int ph) { FO.phase = ph; FO.total_ms = FO.left_ms = (uint32_t)phase_min(ph) * 60000u; }
bool focus_blocking(void) { return FO.block && FO.run && FO.phase == 0; }

static void save(void) {
	cJSON *j = cJSON_CreateObject();
	cJSON_AddNumberToObject(j, "preset", FO.preset); cJSON_AddNumberToObject(j, "mins", FO.mins); cJSON_AddNumberToObject(j, "block", FO.block);
	cJSON_AddNumberToObject(j, "day", (double)FO.day); cJSON_AddNumberToObject(j, "today", FO.focus_min_today); cJSON_AddNumberToObject(j, "done", FO.done_today); cJSON_AddNumberToObject(j, "streak", FO.streak);
	char *s = cJSON_PrintUnformatted(j), p[520]; snprintf(p, sizeof p, "%s/focus.json", S.data);
	FILE *f = fopen(p, "w"); if (f && s) fputs(s, f); if (f) fclose(f); free(s); cJSON_Delete(j);
}
void focus_load(void) {
	FO.preset = 0; FO.mins = 25; FO.block = true;
	char p[520]; snprintf(p, sizeof p, "%s/focus.json", S.data); FILE *f = fopen(p, "r");
	if (f) {
		char b[1024]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; cJSON *j = cJSON_Parse(b);
		if (j) {
#define G(k, d) (cJSON_IsNumber(cJSON_GetObjectItem(j, k)) ? cJSON_GetObjectItem(j, k)->valuedouble : (d))
			FO.preset = (int)G("preset", 0) % 3; FO.mins = (int)G("mins", 25); FO.block = G("block", 1) != 0;
			FO.day = (time_t)G("day", 0); FO.focus_min_today = (int)G("today", 0); FO.done_today = (int)G("done", 0); FO.streak = (int)G("streak", 0);
#undef G
			cJSON_Delete(j);
		}
	}
	if (FO.mins < 5 || FO.mins > 180) FO.mins = PRE[FO.preset].f;
	if (FO.day != day_num(time(NULL))) { if (FO.day && day_num(time(NULL)) - FO.day > 1) FO.streak = 0; FO.focus_min_today = 0; FO.done_today = 0; }
	set_phase(0); FO.run = false;
}
static void finished(void) {
	int today = day_num(time(NULL));
	if (FO.phase == 0) {
		if (FO.day != today) { FO.streak = FO.day && today - FO.day == 1 ? FO.streak + 1 : 1; FO.day = today; FO.focus_min_today = 0; FO.done_today = 0; }
		else if (!FO.streak) FO.streak = 1;
		FO.focus_min_today += FO.mins; FO.done_today++; FO.sessions++;
		int brk = FO.sessions % 4 == 0 ? 2 : 1; set_phase(brk); FO.run = true;   /* breaks start by themselves */
		char t[120]; snprintf(t, sizeof t, "Xong %d phút tập trung · nghỉ %d phút", FO.mins, phase_min(brk));
		ban_push("Tập trung", "Hết giờ tập trung", t, T()->ac, SRC_PC, 1);
	} else {
		set_phase(0); FO.run = false;
		ban_push("Tập trung", "Hết giờ nghỉ", "Bấm A để bắt đầu phiên tiếp theo", T()->ac2, SRC_PC, 1);
	}
	hw_notify(SRC_IOS, 0); save(); dirty();
}
void focus_tick(void) {
	uint32_t n = now_ms(); if (!last_tick) last_tick = n;
	uint32_t d = n - last_tick; last_tick = n;
	if (!FO.run) return;
	if (d >= FO.left_ms) { FO.left_ms = 0; finished(); return; }
	FO.left_ms -= d;
	int sec = (int)(FO.left_ms / 1000); if (sec != last_shown) { last_shown = sec; if (S.sec == SEC_DESK && S.tab[SEC_DESK] == 4) ui_kick(0); }
}

/* ---------- screen ---------- */
static void arc(float cx, float cy, float r, float a0, float a1, float lw, uint32_t col) {
	int n = (int)fmaxf(2, fabsf(a1 - a0) / 2.5f); float px = cx + sinf(a0 * M_PI / 180) * r, py = cy - cosf(a0 * M_PI / 180) * r;
	for (int i = 1; i <= n; i++) { float a = (a0 + (a1 - a0) * i / n) * M_PI / 180, x = cx + sinf(a) * r, y = cy - cosf(a) * r; g_line(S.cv, px, py, x, y, lw, col); px = x; py = y; }
	g_circle(S.cv, cx + sinf(a0 * M_PI / 180) * r, cy - cosf(a0 * M_PI / 180) * r, lw / 2, col); g_circle(S.cv, px, py, lw / 2, col);
}
void scr_focus(void) {
	const Theme *t = T(); char b[160];
	float x = U(3.6f), y = U(13.6f), w = W_ - U(7.2f), h = H_ - U(13.6f) - U(3.4f);
	uint32_t col = FO.phase == 0 ? t->ac : t->ac2;
	float R = U(20), cx = S.amb ? x + w / 2 : x + U(1) + R + U(2), cy = y + h / 2;
	/* ring: track, glow, progress */
	float prog = FO.total_ms ? 1 - FO.left_ms / (float)FO.total_ms : 0;
	g_ring(S.cv, cx, cy, R, U(1.4f), t->trk);
	if (prog > .002f) { arc(cx, cy, R, 0, 360 * prog, U(2.6f), with_a(col, .22f)); arc(cx, cy, R, 0, 360 * prog, U(1.4f), col); }
	for (int i = 0; i < 60; i++) { float a = i * 6 * M_PI / 180, r1 = R - U(2.6f), r2 = R - U(i % 5 ? 3.2f : 3.8f); g_line(S.cv, cx + sinf(a) * r1, cy - cosf(a) * r1, cx + sinf(a) * r2, cy - cosf(a) * r2, i % 5 ? 1 : 1.6f, with_a(t->ink, i % 5 ? .12f : .28f)); }
	/* centre */
	TStyle ps = ui(1.9f, 700); ps.track = .18f; txt_c(ps, cx, cy - U(9), col, FO.run ? PHASE[FO.phase] : FO.left_ms == FO.total_ms ? "SẴN SÀNG" : "TẠM DỪNG");
	int sec = (int)((FO.left_ms + 999) / 1000); snprintf(b, sizeof b, "%02d:%02d", sec / 60, sec % 60);
	TStyle ts = num(11); ts.lh = 1; ts.track = -.02f; ts.flags |= T_CENTER; bignum(ts, cx, cy - U(5.6f), t->ink, b);
	float dy = cy + U(6.6f), dw = U(1.2f), gap = U(1.2f), dx = cx - (4 * dw + 3 * gap) / 2;
	for (int i = 0; i < 4; i++) { bool done = i < FO.sessions % 4 || (FO.phase == 2 && FO.sessions % 4 == 0 && FO.sessions); g_circle(S.cv, dx + dw / 2 + i * (dw + gap), dy, dw / 2, done ? col : with_a(t->ink, .2f)); }
	snprintf(b, sizeof b, "%s · %d/%d phút", PRE[FO.preset].n, FO.mins, PRE[FO.preset].s); txt_c(ui(1.85f, 400), cx, dy + U(1.6f), t->mut, b);
	if (S.amb) return;
	/* right column */
	float rx = cx + R + U(5), rw = x + w - rx, ry = y + U(1);
	txt(ui(1.75f, 700), rx, ry, rw, t->mut, "Chế độ"); ry += U(1.75f) * 1.35f + U(.7f);
	float chx = rx; for (int i = 0; i < 3; i++) { char c[40]; snprintf(c, sizeof c, "%s %d/%d", PRE[i].n, PRE[i].f, PRE[i].s); float cw = text_w(ui(1.8f, i == FO.preset ? 600 : 400), c) + U(3.4f); if (chx + cw > rx + rw) { chx = rx; ry += U(1.8f) * 1.35f + U(1.1f) + U(.8f); } chx += chip(chx, ry, c, i == FO.preset, 1.8f) + U(.8f); }
	ry += U(1.8f) * 1.35f + U(1.1f) + U(1.6f);
	float chh = U(1.4f) * 2 + U(1.85f) * 1.35f + U(5) * 1.05f + U(1.85f) * 1.35f;
	card(rx, ry, rw, chh); txt(ui(1.85f, 400), rx + U(1.8f), ry + U(1.4f), rw, t->mut, "Hôm nay");
	int hmn = FO.focus_min_today; char v[32], u[32];
	if (hmn >= 60) { snprintf(v, sizeof v, "%d", hmn / 60); snprintf(u, sizeof u, "giờ %d phút", hmn % 60); } else { snprintf(v, sizeof v, "%d", hmn); snprintf(u, sizeof u, "phút"); }
	TStyle ns = num(5); ns.lh = 1.05f; numu(ns, rx + U(1.8f), ry + U(1.4f) + U(1.85f) * 1.35f, t->ink, v, u);
	snprintf(b, sizeof b, "%d phiên · chuỗi %d ngày", FO.done_today, FO.streak); txt(ui(1.85f, 400), rx + U(1.8f), ry + U(1.4f) + U(1.85f) * 1.35f + U(5) * 1.05f, rw, t->mut, b);
	ry += chh + U(1.2f);
	float bh = U(1.2f) * 2 + U(2.15f) * 1.35f + U(1.85f) * 1.35f;
	card(rx, ry, rw, bh); icon("dnd", rx + U(1.8f), ry + bh / 2 - U(1.4f), U(2.8f), FO.block ? col : t->mut);
	txt(ui(2.15f, 600), rx + U(5.6f), ry + U(1.2f), rw - U(7), t->ink, FO.block ? "Chặn thông báo khi tập trung" : "Không chặn thông báo");
	txt(ui(1.85f, 400), rx + U(5.6f), ry + U(1.2f) + U(2.15f) * 1.35f, rw - U(7), t->mut, FO.block ? "Cuộc gọi vẫn hiện · tin nhắn chờ tới giờ nghỉ" : "Tin nhắn vẫn hiện như bình thường");
	ry += bh + U(1.2f);
	text_wrap(S.cv, ui(1.85f, 400), rx, ry, rw, 3, t->mut, "Nghỉ tự bắt đầu khi hết giờ, cứ 4 phiên có một lần nghỉ dài. Đồng hồ vẫn chạy khi Desk chạy nền: đèn LED nháy và máy rung lúc hết giờ.");
}
void key_focus(Key k) {
	if (k == K_A) { if (!FO.run && FO.left_ms == 0) set_phase(0); FO.run = !FO.run; last_tick = now_ms(); toast(FO.run ? (FO.phase == 0 ? "Bắt đầu tập trung %d phút" : "Tiếp tục nghỉ") : "Đã tạm dừng", FO.mins); }
	if (k == K_LEFT || k == K_RIGHT) {
		if (FO.run) { toast("Tạm dừng (A) trước khi đổi chế độ"); return; }
		FO.preset = (FO.preset + (k == K_RIGHT ? 1 : 2)) % 3; FO.mins = PRE[FO.preset].f; FO.sessions = 0; set_phase(0); save(); toast("Chế độ: %s %d/%d", PRE[FO.preset].n, PRE[FO.preset].f, PRE[FO.preset].s);
	}
	if (k == K_UP || k == K_DOWN) {
		if (FO.run || FO.phase != 0) { toast("Tạm dừng (A) trước khi chỉnh số phút"); return; }
		FO.mins += k == K_UP ? 5 : -5; if (FO.mins < 5) FO.mins = 5; if (FO.mins > 180) FO.mins = 180; set_phase(0); save();
	}
	if (k == K_X) { FO.block = !FO.block; save(); toast(FO.block ? "Sẽ chặn tin nhắn trong lúc tập trung" : "Không chặn thông báo"); }
	if (k == K_Y) { FO.run = false; FO.sessions = 0; set_phase(0); toast("Đã đặt lại đồng hồ tập trung"); }
	dirty();
}
