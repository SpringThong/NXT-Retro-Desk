/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — act on a banner while a game runs.
 * While a call or an answerable message banner is up, holding SELECT opens a
 * small panel: ↑↓ choose, A confirm, B close. Only while the panel is open does
 * Desk grab the pad (EVIOCGRAB), so the game never sees those presses; when it
 * closes, the keys still held are released towards the game.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef HOST
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

void osd_panel(const char *title, const char *sub, const char *app, const char *icon_key, const char *const *items, int n, int sel, const char *hint, int ms);
const char *quick_reply(int i); int quick_reply_n(void);
bool call_reject_now(char *msg, size_t n); void call_silence_now(char *msg, size_t n);
void notif_quick_reply(Notif *n, const char *text);

enum { ACT_NONE, ACT_CALL, ACT_MSG, ACT_NOTE };
static struct { int kind; Src src; char id[384], app[64], from[96], icon[72]; } act;
static uint32_t armed_until, panel_until;
#ifndef HOST
static uint32_t select_t0;
#endif
static bool panel, select_down;
static int sel, nitems;
static const char *items[24];
#define HOLD_MS 450
#define PANEL_IDLE_MS 9000

bool bgact_active(void) { return panel || (act.kind && (int32_t)(now_ms() - armed_until) < 0); }
int bgact_wait_ms(void) { return bgact_active() ? 25 : -1; }

/* text for the banner: which key opens the panel, or NULL when there is nothing to do */
const char *bgact_hint(const Notif *n) {
	if (n->kind == 1) return (n->via == VIA_ANCS && !(S.call.flags & 16)) || !S.call.active ? NULL : "Giữ SELECT: từ chối";
	if (n->kind == 3) return "Giữ SELECT: xong · báo lại 5 phút";
	if (n->src == SRC_AND && n->can_reply && n->kind == 0) return "Giữ SELECT: trả lời nhanh";
	return NULL;
}
void bgact_arm(const Notif *n) {
	if (!bgact_hint(n)) return;
	memset(&act, 0, sizeof act); act.kind = n->kind == 1 ? ACT_CALL : n->kind == 3 ? ACT_NOTE : ACT_MSG; act.src = n->src;
	snprintf(act.id, sizeof act.id, "%s", n->id); snprintf(act.app, sizeof act.app, "%s", n->app); snprintf(act.from, sizeof act.from, "%s", n->from); snprintf(act.icon, sizeof act.icon, "%s", n->icon_key);
	armed_until = now_ms() + (act.kind == ACT_MSG ? 5500 : 10000);
}

static int nsms;   /* Android phone call: the first nsms rows are "decline + this SMS" */
static void build_items(void) {
	nitems = 0; nsms = 0;
	if (act.kind == ACT_CALL) {
		bool ios = S.call.src == SRC_IOS;
		if (!ios && S.call.via != VIA_ANCS && !S.call.id[0]) {
			for (int i = 0; i < call_sms_n() && nitems < 20; i++) items[nitems++] = call_sms(i);
			nsms = nitems; items[nitems++] = "Chỉ từ chối, không nhắn";
		} else items[nitems++] = "Từ chối cuộc gọi";
		{ static char off[64]; snprintf(off, sizeof off, "%s", dv("Tắt báo trên Brick")); items[nitems++] = ios ? off : "Tắt chuông điện thoại"; }
	} else if (act.kind == ACT_NOTE) { items[nitems++] = "Xong"; items[nitems++] = "Báo lại 5 phút"; }
	else for (int i = 0; i < quick_reply_n() && nitems < 24; i++) items[nitems++] = quick_reply(i);
}
static void draw_panel(void) {
	const char *title = act.from[0] ? act.from : act.app;
	char sub[140]; snprintf(sub, sizeof sub, "%s · %s", act.app, act.kind == ACT_CALL ? (nsms ? "Cuộc gọi đến · từ chối kèm tin nhắn" : "Cuộc gọi đến") : act.kind == ACT_NOTE ? "Nhắc việc" : "Chọn câu trả lời");
	int first = sel > 2 ? sel - 2 : 0; if (first + 5 > nitems) first = nitems > 5 ? nitems - 5 : 0;
	char hint[96]; snprintf(hint, sizeof hint, "↑↓ chọn%s%s · A %s · B đóng", nitems > 5 ? " " : "", "", act.kind != ACT_MSG ? "thực hiện" : "gửi");
	if (nitems > 5) snprintf(hint, sizeof hint, "↑↓ chọn (%d/%d) · A %s · B đóng", sel + 1, nitems, act.kind != ACT_MSG ? "thực hiện" : "gửi");
	osd_panel(title, sub, act.app, act.icon, items + first, nitems - first < 5 ? nitems - first : 5, sel - first, hint, PANEL_IDLE_MS + 500);
}
static void result(const char *msg) { osd_panel(msg, act.app, act.app, act.icon, NULL, 0, 0, NULL, 1800); }

/* ---------------- the pad ---------------- */
#ifndef HOST
static int fd = -1; static int code[16]; static bool grabbed;
/* phys: what the pad reports now; game: what the game last saw (only changes while not grabbed) */
static bool phys[KEY_CNT], game[KEY_CNT]; static int phat[2], ghat[2];
enum { I_A = 1, I_B = 0, I_SELECT = 6 };   /* SDL button indices, as in plat_sdl.c */
static int open_pad(void) {
	for (int i = 0; i < 32 && fd < 0; i++) {
		char p[32]; snprintf(p, sizeof p, "/dev/input/event%d", i);
		int f = open(p, O_RDWR | O_NONBLOCK | O_CLOEXEC); if (f < 0) continue;
		unsigned long bits[KEY_CNT / (8 * sizeof(long)) + 1] = {0};
		if (ioctl(f, EVIOCGBIT(EV_KEY, sizeof bits), bits) < 0) { close(f); continue; }
#define HAS(k) (bits[(k) / (8 * sizeof(long))] >> ((k) % (8 * sizeof(long))) & 1)
		/* SDL numbers buttons from BTN_JOYSTICK upwards, then the codes below it */
		int n = 0;
		for (int k = BTN_JOYSTICK; k < KEY_MAX && n < 16; k++) if (HAS(k)) code[n++] = k;
		for (int k = 0; k < BTN_JOYSTICK && n < 16; k++) if (HAS(k)) code[n++] = k;
#undef HAS
		if (n >= 9) {
			fd = f;
			/* start from the real state: keys already down are down for the game too */
			unsigned long kb[KEY_CNT / (8 * sizeof(long)) + 1] = {0};
			memset(phys, 0, sizeof phys);
			if (ioctl(f, EVIOCGKEY(sizeof kb), kb) >= 0)
				for (int k = 0; k < KEY_CNT; k++) phys[k] = kb[k / (8 * sizeof(long))] >> (k % (8 * sizeof(long))) & 1;
			memcpy(game, phys, sizeof game);
			struct input_absinfo ai;
			for (int a = 0; a < 2; a++) phat[a] = ioctl(f, EVIOCGABS(ABS_HAT0X + a), &ai) >= 0 ? ai.value : 0;
			memcpy(ghat, phat, sizeof ghat);
		} else close(f);
	}
	return fd;
}
static void inject(int type, int c, int v) {
	struct input_event ev[2]; memset(ev, 0, sizeof ev);
	ev[0].type = type; ev[0].code = c; ev[0].value = v; ev[1].type = EV_SYN; ev[1].code = SYN_REPORT;
	if (write(fd, ev, sizeof ev) < 0) {}
}
static void release_to_game(void) {
	if (fd < 0 || !grabbed) return;
	ioctl(fd, EVIOCGRAB, 0); grabbed = false;
	/* the game saw presses before the grab but not their releases: settle them */
	for (int k = 0; k < KEY_CNT; k++) if (game[k] && !phys[k]) { inject(EV_KEY, k, 0); game[k] = false; }
	for (int a = 0; a < 2; a++) if (ghat[a] && !phat[a]) { inject(EV_ABS, ABS_HAT0X + a, 0); ghat[a] = 0; }
}
static void close_pad(void) { if (fd < 0) return; release_to_game(); close(fd); fd = -1; }
#endif

static void close_panel(void) {
	panel = false; select_down = false; act.kind = ACT_NONE;
#ifndef HOST
	close_pad();
#endif
}
/* the panel's own keys; also used by the host test harness */
void bgact_key(Key k) {
	if (!panel) return;
	panel_until = now_ms() + PANEL_IDLE_MS;
	if (k == K_UP || k == K_DOWN) { if (nitems) { sel = (sel + (k == K_DOWN ? 1 : nitems - 1)) % nitems; draw_panel(); } return; }
	if (k == K_B) { result("Đã đóng"); close_panel(); return; }
	if (k != K_A || !nitems) return;
	char msg[160] = "";
	if (act.kind == ACT_CALL) {
		if (!S.call.active) snprintf(msg, sizeof msg, "Cuộc gọi đã kết thúc");
		else if (sel < nsms) { call_sms_choose(items[sel]); if (call_reject_now(msg, sizeof msg)) snprintf(msg, sizeof msg, "Đã từ chối và nhắn: %s", items[sel]); }
		else if (sel == nsms && nsms) { call_sms_choose(""); call_reject_now(msg, sizeof msg); }
		else if (sel == 0) call_reject_now(msg, sizeof msg);
		else call_silence_now(msg, sizeof msg);
	} else if (act.kind == ACT_NOTE) {
		int id = atoi(act.id + 5);
		if (sel == 0) notes_done_id(id, msg, sizeof msg); else notes_snooze_id(id, msg, sizeof msg);
	} else {
		Notif *n = NULL; for (int i = 0; i < S.nN; i++) if (S.notifs[i].src == act.src && !strcmp(S.notifs[i].id, act.id)) { n = &S.notifs[i]; break; }
		if (n) { notif_quick_reply(n, items[sel]); snprintf(msg, sizeof msg, "Đã gửi: %s", items[sel]); }
		else snprintf(msg, sizeof msg, "Không còn tin nhắn này");
	}
	result(msg); close_panel();
}
static void open_panel(void) {
	panel = true; sel = 0; build_items(); panel_until = now_ms() + PANEL_IDLE_MS;
#ifndef HOST
	if (fd >= 0 && !grabbed) grabbed = ioctl(fd, EVIOCGRAB, 1) == 0;
#endif
	draw_panel();
}
/* host harness: pretend SELECT was held long enough */
void bgact_open_for_test(void) { if (act.kind && !panel) open_panel(); }

void bgact_tick(void) {
	uint32_t now = now_ms();
	if (panel && (int32_t)(now - panel_until) >= 0) { result("Đã đóng"); close_panel(); return; }
	if (!panel && (!act.kind || (int32_t)(now - armed_until) >= 0)) {
		act.kind = ACT_NONE;
#ifndef HOST
		close_pad();
#endif
		return;
	}
	if (act.kind == ACT_CALL && !S.call.active && !panel) { act.kind = ACT_NONE; return; }
#ifndef HOST
	if (open_pad() < 0) return;
	struct input_event ev[32]; ssize_t r;
	while ((r = read(fd, ev, sizeof ev)) > 0) {
		for (int i = 0; i < (int)(r / sizeof *ev); i++) {
			const struct input_event *e = &ev[i];
			if (e->type == EV_KEY && e->code < KEY_CNT) {
				phys[e->code] = e->value != 0; if (!grabbed) game[e->code] = e->value != 0;
				if (e->code == code[I_SELECT]) { if (e->value == 1) { select_down = true; select_t0 = now; } else if (!e->value) select_down = false; }
				if (panel && e->value == 1) { if (e->code == code[I_A]) bgact_key(K_A); else if (e->code == code[I_B]) bgact_key(K_B); else if (e->code == BTN_DPAD_UP) bgact_key(K_UP); else if (e->code == BTN_DPAD_DOWN) bgact_key(K_DOWN); }
			} else if (e->type == EV_ABS && (e->code == ABS_HAT0X || e->code == ABS_HAT0Y)) {
				int a = e->code - ABS_HAT0X; phat[a] = e->value; if (!grabbed) ghat[a] = e->value;
				if (panel && a == 1 && e->value) bgact_key(e->value < 0 ? K_UP : K_DOWN);
			}
			if (fd < 0) return;   /* the panel closed and released the pad */
		}
	}
	if (!panel && select_down && (int32_t)(now - select_t0) >= HOLD_MS) open_panel();
#endif
}
