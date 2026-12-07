/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — quick replies of your own.
 * Cài đặt › Tin nhắn nhanh: add, edit and delete lines with the on-screen
 * keyboard. They come first wherever Desk offers quick replies: answering a
 * message, and declining an Android call with an SMS (in Desk and in game).
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CR_MAX 12
static char CR[CR_MAX][200]; static int crn;
static const char *CALL_SMS[] = {"Mình đang bận, gọi lại sau nhé", "Mình đang chơi game, lát mình gọi lại nhé", "Mình đang lái xe, lát gọi lại sau", "Mình đang họp, nhắn tin giúp mình nhé", "Mình sẽ gọi lại sau 30 phút"};
#define CALL_SMS_N ((int)(sizeof CALL_SMS / sizeof *CALL_SMS))

static void save(void) {
	cJSON *a = cJSON_CreateArray(); for (int i = 0; i < crn; i++) cJSON_AddItemToArray(a, cJSON_CreateString(CR[i]));
	char *s = cJSON_PrintUnformatted(a), p[520], tmp[530]; snprintf(p, sizeof p, "%s/replies.json", S.data); snprintf(tmp, sizeof tmp, "%s.tmp", p);
	FILE *f = fopen(tmp, "w"); bool ok = f && s && fputs(s, f) >= 0; if (f) ok = fclose(f) == 0 && ok; if (ok) rename(tmp, p); else unlink(tmp);
	free(s); cJSON_Delete(a);
}
void replies_load(void) {
	crn = 0; char p[520]; snprintf(p, sizeof p, "%s/replies.json", S.data); FILE *f = fopen(p, "r"); if (!f) return;
	char b[8192]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
	cJSON *a = cJSON_Parse(b), *it; cJSON_ArrayForEach(it, a) if (cJSON_IsString(it) && it->valuestring[0] && crn < CR_MAX) snprintf(CR[crn++], sizeof CR[0], "%s", it->valuestring);
	cJSON_Delete(a);
}
int custom_reply_n(void) { return crn; }
const char *custom_reply(int i) { return i >= 0 && i < crn ? CR[i] : ""; }

/* messages for "decline and text back": yours first, then the call phrases */
int call_sms_n(void) { return crn + CALL_SMS_N; }
const char *call_sms(int i) { return i < crn ? CR[i] : i - crn < CALL_SMS_N ? CALL_SMS[i - crn] : ""; }
/* what the next Android "reject" sends as SMS; "" = none. Reset after use. */
static char next_sms[200] = "";
static bool next_set;
void call_sms_choose(const char *m) { snprintf(next_sms, sizeof next_sms, "%s", m ? m : ""); next_set = true; }
const char *call_sms_take(void) { static char out[200]; snprintf(out, sizeof out, "%s", next_set ? next_sms : CALL_SMS[0]); next_set = false; return out; }

/* ---------- Cài đặt › Tin nhắn nhanh ---------- */
static int edit_i;   /* row being edited; crn = new */
static void edited(const char *text) {
	if (!text[0]) { toast("Chưa có chữ · không lưu"); return; }
	if (edit_i < crn) snprintf(CR[edit_i], sizeof CR[0], "%s", text);
	else if (crn < CR_MAX) { snprintf(CR[crn++], sizeof CR[0], "%s", text); }
	save(); toast("Đã lưu tin nhắn nhanh"); dirty();
}
static int del_i;
static void delete_now(void) {
	if (del_i < crn) { memmove(CR[del_i], CR[del_i + 1], sizeof CR[0] * (size_t)(crn - del_i - 1)); crn--; save(); toast("Đã xóa"); }
	sheet_open(SH_REPLIES); S.sh.i = del_i < crn ? del_i : crn;
}
float replies_body(float x, float y, float w, bool draw) {
	const Theme *t = T(); float y0 = y; char b[64];
	if (draw) txt(ui(3, 600), x, y, w, t->ink, "Tin nhắn nhanh của bạn"); y += U(3) * 1.35f + U(.6f);
	if (draw) text_wrap(S.cv, ui(1.75f, 400), x, y, w, 2, t->mut, "Dùng khi trả lời tin nhắn và khi từ chối cuộc gọi Android kèm SMS (trong Desk và khi giữ SELECT lúc chơi game). Câu của bạn hiện trước các câu có sẵn.");
	y += U(1.75f) * 1.35f * 2 + U(1.2f);
	int rows = crn + (crn < CR_MAX ? 1 : 0), first = S.sh.i > 5 ? S.sh.i - 5 : 0;
	float rh = U(2.1f) * 1.35f + U(1.6f);
	for (int i = first; i < rows && i < first + 6; i++) {
		bool on = S.sh.i == i, add = i == crn;
		if (draw) {
			g_rrect(S.cv, x, y, w, rh, U(1.2f), on ? with_a(t->ac, .22f) : t->chip); if (on) focus(x, y, w, rh, U(1.2f));
			if (add) txt(ui(2.1f, 600), x + U(1.6f), y + U(.8f), w - U(3.2f), t->ac, "+  Thêm câu mới");
			else { snprintf(b, sizeof b, "%d", i + 1); txt(ui(1.7f, 600), x + U(1.4f), y + U(1.05f), U(3), t->mut, b); txt(ui(2.1f, 500), x + U(4.4f), y + U(.8f), w - U(6), t->ink, CR[i]); }
		}
		y += rh + U(.6f);
	}
	if (!crn && draw) txt(ui(1.75f, 400), x, y + U(.2f), w, t->mut, "Chưa có câu nào · bấm A ở dòng trên để tạo");
	if (!crn) y += U(1.75f) * 1.35f + U(.6f);
	y += U(.8f);
	if (draw) { const char *k[4][2] = {{"A", S.sh.i < crn ? "Sửa" : "Thêm"}, {"Y", "Xóa"}, {"↑↓", "Chọn"}, {"B", "Quay lại"}}; float kx = x; TStyle as = ui(1.75f, 400);
		for (int i = 0; i < 4; i++) { if (i == 1 && S.sh.i >= crn) continue; float kw; keycap(kx, y, k[i][0], &kw); kx += kw + U(.6f); kx += txt(as, kx, y + U(.2f), 0, t->mut, k[i][1]) + U(2); } }
	y += U(3.4f);
	return y - y0;
}
void replies_key(Key k) {
	int rows = crn + (crn < CR_MAX ? 1 : 0);
	if (k == K_UP || k == K_DOWN) { S.sh.i = (S.sh.i + (k == K_DOWN ? 1 : rows - 1)) % rows; dirty(); return; }
	if (k == K_B) { sheet_open(SH_SET); S.sh.i = 19; return; }
	if (k == K_A) {
		edit_i = S.sh.i;
		osk_open(edit_i < crn ? "Sửa tin nhắn nhanh" : "Tin nhắn nhanh mới", edit_i < crn ? CR[edit_i] : "", "Ví dụ: Mình đang ăn cơm, lát gọi lại nhé", 150, edited);
		return;
	}
	if (k == K_Y && S.sh.i < crn) { del_i = S.sh.i; sheet_confirm("Xóa câu này?", CR[del_i], "Xóa", 1, delete_now); }
}

/* ---------- Desk call card › X: decline with a text ---------- */
float callsms_body(float x, float y, float w, bool draw) {
	const Theme *t = T(); float y0 = y; char b[160];
	snprintf(b, sizeof b, "Từ chối %s và nhắn", S.call.from[0] && ST.priv != 2 ? S.call.from : "cuộc gọi");
	if (draw) txt(ui(3, 600), x, y, w, t->ink, b); y += U(3) * 1.35f + U(1);
	int n = call_sms_n() + 1, first = S.sh.i > 5 ? S.sh.i - 5 : 0; float rh = U(2.1f) * 1.35f + U(1.5f);
	for (int i = first; i < n && i < first + 6; i++) {
		bool on = S.sh.i == i;
		if (draw) { g_rrect(S.cv, x, y, w, rh, U(1.2f), on ? with_a(t->ac, .22f) : t->chip); if (on) focus(x, y, w, rh, U(1.2f));
			txt(ui(2.1f, i < call_sms_n() ? 500 : 600), x + U(1.6f), y + U(.75f), w - U(3.2f), i < call_sms_n() ? t->ink : t->mut, i < call_sms_n() ? call_sms(i) : "Chỉ từ chối, không nhắn"); }
		y += rh + U(.6f);
	}
	if (draw) { snprintf(b, sizeof b, "A gửi SMS và từ chối · B quay lại · %d/%d", S.sh.i + 1, n); txt(ui(1.7f, 400), x, y + U(.4f), w, t->mut, b); }
	y += U(3);
	return y - y0;
}
bool call_reject_now(char *msg, size_t n);
void callsms_key(Key k) {
	int n = call_sms_n() + 1;
	if (k == K_UP || k == K_DOWN) { S.sh.i = (S.sh.i + (k == K_DOWN ? 1 : n - 1)) % n; dirty(); return; }
	if (k == K_B) { sheet_close(); ov_kick(); return; }
	if (k != K_A) return;
	int i = S.sh.i; sheet_close();
	if (!S.call.active) { toast("Cuộc gọi đã kết thúc"); return; }
	call_sms_choose(i < call_sms_n() ? call_sms(i) : "");
	char msg[160]; call_reject_now(msg, sizeof msg);
	if (i < call_sms_n()) toast("Đã từ chối và nhắn: “%s”", call_sms(i)); else toast("%s", msg);
}
