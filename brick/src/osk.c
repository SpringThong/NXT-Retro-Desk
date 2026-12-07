/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — on-screen keyboard with Vietnamese Telex.
 * A full-screen modal any screen can open (Ghi chú, Tin nhắn nhanh…): it
 * returns the text through a callback when the user presses Xong / START.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "telex.h"
#include <stdio.h>
#include <string.h>

static bool open_; static Telex tx; static int kr, kc, maxlen; static bool shift;
static char title[96], hint_ph[120]; static void (*done_cb)(const char *);
static const char *KROW[4] = {"1234567890", "qwertyuiop", "asdfghjkl:", "zxcvbnm,.?"};
static const float KB_W[5] = {1.5f, 2, 3.5f, 1.5f, 1.5f};   /* Hoa, Telex, Cách, Xóa, Xong */
static int krow_n(int r) { return r < 4 ? 10 : 5; }

bool osk_active(void) { return open_; }
void osk_open(const char *ttl, const char *text, const char *placeholder, int max, void (*done)(const char *)) {
	open_ = true; kr = 1; kc = 0; maxlen = max > 0 && max < TELEX_MAX ? max : TELEX_MAX - 1; done_cb = done;
	snprintf(title, sizeof title, "%s", ttl ? ttl : ""); snprintf(hint_ph, sizeof hint_ph, "%s", placeholder ? placeholder : "");
	tx.on = ST.telex; tx.w_at = -1; telex_set(&tx, text ? text : ""); shift = !tx.n;
	dirty(); hint_show();
}
static void finish(bool keep) {
	open_ = false;
	if (keep && done_cb) {
		char out[TELEX_MAX * 4 + 4]; telex_get(&tx, out, sizeof out);
		size_t l = strlen(out); while (l && out[l - 1] == ' ') out[--l] = 0;
		const char *p = out; while (*p == ' ') p++;
		done_cb(p);
	}
	dirty(); hint_show();
}
static void type_char(uint32_t c) { if (tx.n >= maxlen) { toast("Đã đủ độ dài"); return; } telex_type(&tx, c); }
static void telex_toggle(void) { tx.on = !tx.on; ST.telex = tx.on; settings_save(); toast(tx.on ? "Gõ tiếng Việt (Telex): bật" : "Gõ tiếng Việt: tắt"); }
static void press_key(void) {
	if (kr < 4) {
		uint32_t c = (uint32_t)(unsigned char)KROW[kr][kc];
		if (shift && c >= 'a' && c <= 'z') c -= 32;
		type_char(c); if (shift && kr > 0) shift = false;
		return;
	}
	switch (kc) {
		case 0: shift = !shift; break;
		case 1: telex_toggle(); break;
		case 2: type_char(' '); break;
		case 3: telex_backspace(&tx); break;
		default: finish(true); break;
	}
}
void osk_key(Key k) {
	if (!open_) return;
	if (k == K_UP || k == K_DOWN) {
		int nr = (kr + (k == K_DOWN ? 1 : 4)) % 5;
		if (nr == 4) { float pos = kc + .5f, acc = 0; int c = 0; for (int i = 0; i < 5; i++) { acc += KB_W[i]; c = i; if (pos <= acc) break; } kc = c; }
		else if (kr == 4) { float acc = 0; for (int i = 0; i < kc; i++) acc += KB_W[i]; kc = (int)(acc + KB_W[kc] / 2); if (kc > 9) kc = 9; }
		kr = nr;
	}
	else if (k == K_LEFT || k == K_RIGHT) { int n = krow_n(kr); kc = (kc + (k == K_RIGHT ? 1 : n - 1)) % n; }
	else if (k == K_A) press_key();
	else if (k == K_B) telex_backspace(&tx);
	else if (k == K_Y) type_char(' ');
	else if (k == K_X) shift = !shift;
	else if (k == K_SELECT) telex_toggle();
	else if (k == K_L1) { if (tx.cur > 0) tx.cur--; tx.w_at = -1; }
	else if (k == K_R1) { if (tx.cur < tx.n) tx.cur++; tx.w_at = -1; }
	else if (k == K_START) { finish(true); return; }
	else if (k == K_MENU) { finish(false); toast("Đã bỏ thay đổi"); return; }
	dirty();
}
void osk_hints(const char *h[][2], int *n) {
	int k = 0;
	h[k][0] = "A"; h[k++][1] = "Gõ"; h[k][0] = "B"; h[k++][1] = "Xóa"; h[k][0] = "Y"; h[k++][1] = "Cách"; h[k][0] = "X"; h[k++][1] = "Hoa";
	h[k][0] = "L1/R1"; h[k++][1] = "Con trỏ"; h[k][0] = "SELECT"; h[k++][1] = tx.on ? "Telex: bật" : "Telex: tắt";
	h[k][0] = "START"; h[k++][1] = "Xong"; h[k][0] = "MENU"; h[k++][1] = "Bỏ";
	*n = k;
}
#ifdef HOST
void osk_host_type(const char *keys) { if (!open_) return; for (const char *p = keys; *p; p++) type_char(*p == '_' ? ' ' : (uint32_t)(unsigned char)*p); dirty(); }
#endif

void scr_osk(void) {
	const Theme *t = T(); char pre[1600], post[1600];
	float x = U(5.6f), W = W_ - U(11.2f), y = U(13.6f);
	g_fill(S.cv, 0, 0, W_, H_, rgba(4, 6, 9, !strcmp(t->id, "paper") ? .25f : .45f));
	txt(ui(2.0f, 600), x, y, W, t->mut, title); y += U(2.0f) * 1.35f + U(.6f);
	/* the text box keeps the cursor in view */
	float bh = U(2.6f) * 1.35f + U(2.2f); card_focused(x, y, W, bh, U(1.4f), true);
	cps_to_utf8(tx.c, tx.cur, pre, sizeof pre); cps_to_utf8(tx.c + tx.cur, tx.n - tx.cur, post, sizeof post);
	TStyle ts = ui(2.6f, 500); float room = W - U(3.2f); const char *p = pre;
	while (*p && text_w(ts, p) > room - U(2)) { uint32_t c; int k = utf8_dec(p, &c); p += k ? k : 1; }
	float tx0 = x + U(1.6f), pw = text_w(ts, p), ty = y + U(1.1f);
	if (!tx.n) txt(ts, tx0 + U(.6f), ty, room, with_a(t->mut, .6f), hint_ph);
	else { txt(ts, tx0, ty, room, t->ink, p); if (*post && pw < room) txt(ts, tx0 + pw + U(.4f), ty, room - pw, t->ink, post); }
	g_fill(S.cv, tx0 + pw + U(.1f), ty + U(.2f), U(.25f), U(2.6f) * 1.2f, t->ac);
	{ char cnt[24]; snprintf(cnt, sizeof cnt, "%d/%d", tx.n, maxlen); TStyle cs = ui(1.5f, 400); cs.flags = T_RIGHT; txt(cs, x + W, y - U(2.0f) * 1.35f - U(.6f) + U(.4f), 0, t->mut, cnt); }
	y += bh + U(1.6f);
	float gap = U(.7f), kw = (W - gap * 9) / 10, kh = U(5.4f);
	for (int r = 0; r < 5; r++) {
		float kx = x;
		for (int c = 0; c < krow_n(r); c++) {
			float w = r < 4 ? kw : kw * KB_W[c] + gap * (KB_W[c] - 1);
			bool on = r == kr && c == kc; char lab[24];
			if (r < 4) { char ch = KROW[r][c]; if (shift && ch >= 'a' && ch <= 'z') ch -= 32; lab[0] = ch; lab[1] = 0; }
			else { static const char *B[5] = {"Hoa", "Telex", "Cách", "Xóa", "Xong"}; snprintf(lab, sizeof lab, "%s", B[c]); }
			bool lit = (r == 4 && c == 0 && shift) || (r == 4 && c == 1 && tx.on);
			g_rrect(S.cv, kx, y, w, kh, U(1.1f), on ? t->ac : lit ? with_a(t->ac, .35f) : t->chip);
			if (on) focus(kx, y, w, kh, U(1.1f));
			txt_c(ui(r < 4 ? 2.5f : 2.0f, on ? 700 : 500), kx + w / 2, y + kh / 2 - U(r < 4 ? 2.5f : 2.0f) * .68f, on ? t->acink : t->ink, lab);
			kx += w + gap;
		}
		y += kh + gap;
	}
	txt(ui(1.65f, 400), x, y + U(.3f), W, t->mut, tx.on ? "Telex: aa=â aw=ă ee=ê oo=ô ow=ơ uw=ư dd=đ · s sắc f huyền r hỏi x ngã j nặng z bỏ dấu" : "Gõ không dấu · SELECT để bật Telex");
}
