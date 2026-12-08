/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.0 — iPhone over Bluetooth LE (ANCS notifications, AMS music).
 * The Bluetooth work runs in the helper bin/tg5040/nxt-desk-ancs; this file
 * starts it, reads its JSON lines and turns them into Desk notifications, calls
 * and music. The iPhone stays on LE: pairing happens in a short window where the
 * helper turns Classic Bluetooth off, then Classic comes back for pads/headsets.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/cJSON.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t worker;
static int channel = -1, events, details, prompt, link_kind; /* link_kind: 0 none, 1 LE, 2 Classic */
static bool online, restart, media_ready, enabled, pairing, forget_after_stop;
static uint32_t retry_at, retry_delay = 2000;
static bool supported[16], supported_known;

static char pending_ring[384], music_session[24], code[16];
static unsigned pending_flags; static int ios_battery = -1;
static uint32_t ring_since;
static char state[384] = "Chưa ghép iPhone", question[160];
static char stream[16384];
static size_t used;

static void bond_path(char *out, size_t n) { snprintf(out, n, "%s/iphone-bond", S.data); }
bool bt_ancs_paired(void) { char p[640]; bond_path(p, sizeof p); return access(p, R_OK) == 0; }
bool bt_ancs_pairing(void) { return pairing; }
int bt_ancs_link(void) { return online ? link_kind : 0; }
bool bt_ancs_prompting(void) { return prompt != 0; }
const char *bt_ancs_code(void) { return code; }
bool iphone_music_ready(void) { return media_ready; }
/* AMS commands the current iPhone player accepts (9/10 = skip forward/backward). */
bool iphone_music_can(int cmd) { return media_ready && cmd >= 0 && cmd < 16 && (!supported_known || supported[cmd]); }
bool iphone_music_send(int cmd) {
	if (channel < 0 || !media_ready || cmd < 0 || cmd > 15) return false;
	char line[48]; int len = snprintf(line, sizeof line, "media %s %d\n", music_session, cmd);
	return send(channel, line, len, MSG_NOSIGNAL) == len;
}

const char *bt_ancs_status(void) { return prompt ? question : state; }
bool bt_ancs_connected(void) { return online; }
void bt_ancs_counts(char *out, size_t cap) { snprintf(out, cap, "Sự kiện: %d   ·   Đã đọc nội dung: %d", events, details); }
void iphone_state_refresh(void) {
	Phone *p = &S.ph[SRC_IOS];
	p->on = online && link_kind != 2; p->bat = p->on ? ios_battery : -1; p->chg = -1;
	snprintf(p->name, sizeof p->name, "iPhone");
}
void iphone_relay_update(bool on, const char *name, int bat) { (void)on; (void)name; (void)bat; }
static const char *str(cJSON *j, const char *k);
static int number(cJSON *j, const char *k);
/* 2.1: overlay call actions -> ANCS Perform Notification Action (1 = negative/decline). */
bool bt_ancs_command(const char *json) {
	cJSON *j = cJSON_Parse(json); bool ok = false;
#ifdef HOST
	if (j && channel < 0) { fprintf(stderr, "host ANCS> %s\n", json); cJSON_Delete(j); return true; }
#endif
	if (j && channel >= 0 && online) {
		const char *t = str(j, "t"), *op = str(j, "op"), *id = str(j, "id");
		int action = !strcmp(op, "reject") ? 1 : !strcmp(op, "accept") ? 0 : -1;
		if (!strcmp(t, "call") && action >= 0 && *id && !strchr(id, ' ') && !strchr(id, '\n')) {
			char line[440]; int len = snprintf(line, sizeof line, "action %s %d\n", id, action);
			ok = len > 0 && len < (int)sizeof line && send(channel, line, len, MSG_NOSIGNAL) == len;
		}
	}
	cJSON_Delete(j); return ok;
}
static void end_ring(void) {
	if (S.call.active && S.call.via == VIA_ANCS) { S.call.active = false; ov_kick(); dirty(); }
}
static void disconnected(void) {
	ios_battery = -1;
	pending_ring[0] = 0; media_ready = false; supported_known = false; music_offline(SRC_IOS); online = false; link_kind = 0; prompt = 0;
	iphone_state_refresh(); end_ring();
}

/* Keep the helper log next to the Desk logs; rotate at 256 KiB. */
static void log_path(char *out, size_t n) {
	char dir[600]; snprintf(dir, sizeof dir, "%s/logs", S.data); mkdir(dir, 0755);
	snprintf(out, n, "%s/iphone.txt", dir);
	struct stat st;
	if (!stat(out, &st) && st.st_size > 262144) { char old[700]; snprintf(old, sizeof old, "%s.old", out); rename(out, old); }
}

static void launch(bool pair) {
	char exe[700], logfile[700], certs[700];
	snprintf(exe, sizeof exe, "%s/../bin/tg5040/nxt-desk-ancs", S.res);
	snprintf(certs, sizeof certs, "%s/cacert.pem", S.res);
	log_path(logfile, sizeof logfile);
	chmod(exe, 0755); /* OTA from 1.6 installs extra binaries as 0644 */
	int pairfd[2];
	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pairfd) < 0) goto failed;
	worker = fork();
	if (!worker) {
		close(pairfd[0]);
		dup2(pairfd[1], STDIN_FILENO); dup2(pairfd[1], STDOUT_FILENO); close(pairfd[1]);
		int log = open(logfile, O_APPEND | O_CREAT | O_WRONLY, 0600);
		if (log >= 0) { dup2(log, STDERR_FILENO); close(log); }
		if (!access(certs, R_OK)) setenv("SSL_CERT_FILE", certs, 1);
		execl(exe, exe, S.data, pair ? "pair" : "resume", (char *)NULL);
		_exit(127);
	}
	close(pairfd[1]);
	if (worker < 0) { close(pairfd[0]); goto failed; }
	channel = pairfd[0]; fcntl(channel, F_SETFL, O_NONBLOCK); fcntl(channel, F_SETFD, FD_CLOEXEC);
	pairing = pair; used = 0; events = details = 0;
	snprintf(state, sizeof state, pair ? "Đang mở ghép đôi Bluetooth LE…" : "Đang chờ iPhone nối lại…");
	return;
failed:
	worker = 0; snprintf(state, sizeof state, "Không khởi động được bộ nhận Bluetooth");
}
/* A pairing window that was cut short (power loss, crash) may have left
 * Classic Bluetooth off; the helper's restore mode turns it back on. */
static pid_t restorer;
static void restore_classic(void) {
	char marker[640], exe[700]; snprintf(marker, sizeof marker, "%s/bredr-off", S.data);
	if (access(marker, R_OK) || worker > 0 || restorer > 0) return;
	snprintf(exe, sizeof exe, "%s/../bin/tg5040/nxt-desk-ancs", S.res); chmod(exe, 0755);
	restorer = fork();
	if (!restorer) { int null = open("/dev/null", O_RDWR); if (null >= 0) { dup2(null, 0); dup2(null, 1); } execl(exe, exe, S.data, "restore", (char *)NULL); _exit(127); }
	if (restorer < 0) restorer = 0;
}
void bt_ancs_start(void) {
	enabled = true;
	if (!worker && bt_ancs_paired()) launch(false);
	else restore_classic();
}
void bt_ancs_boot(void) { if (ST.bt_ancs) bt_ancs_start(); else restore_classic(); }
void bt_ancs_stop(void) {
	restart = false; enabled = false; retry_at = 0; pairing = false;
	if (channel >= 0) { close(channel); channel = -1; }
	if (worker > 0) kill(worker, SIGTERM);
	disconnected();
	snprintf(state, sizeof state, bt_ancs_paired() ? "Đã tắt · A để bật lại" : "Chưa ghép iPhone");
}
void bt_ancs_pair_watch(void) {
	if (worker > 0) { bt_ancs_stop(); restart = true; snprintf(state, sizeof state, "Đang mở lại ghép đôi…"); }
	else launch(true);
	enabled = true; retry_at = 0; ST.bt_ancs = 1; settings_save(); dirty();
}
bool bt_ancs_cancel_pair(void) {
	bool was = pairing;
	bt_ancs_stop(); pairing = false;
	if (bt_ancs_paired()) { enabled = true; retry_at = now_ms() + 1500; snprintf(state, sizeof state, "Đã hủy ghép · dùng iPhone đã lưu"); }
	dirty(); return was;
}
/* Forget the stored iPhone: the helper removes the bond from BlueZ, then exits. */
void bt_ancs_forget(void) {
	if (worker > 0 && channel >= 0) {
		static const char line[] = "forget\n";
		if (send(channel, line, sizeof line - 1, MSG_NOSIGNAL) == (ssize_t)(sizeof line - 1)) { forget_after_stop = true; enabled = false; snprintf(state, sizeof state, "Đang xóa iPhone đã lưu…"); dirty(); return; }
	}
	bt_ancs_stop();
	char p[640]; bond_path(p, sizeof p); unlink(p);
	forget_after_stop = false; ST.bt_ancs = 0; settings_save();
	snprintf(state, sizeof state, "%s", dv("Đã xóa iPhone trên Brick · quên thiết bị trên iPhone nữa"));
	dirty();
}
bool bt_ancs_answer(bool yes) {
	if (!prompt || channel < 0) return false;
	char msg[48]; int n = snprintf(msg, sizeof msg, "%d %d\n", prompt, yes ? 1 : 0);
	if (write(channel, msg, n) == n) prompt = 0;
	dirty(); return true;
}
static const char *str(cJSON *j, const char *k) { cJSON *v = cJSON_GetObjectItem(j, k); return cJSON_IsString(v) ? v->valuestring : ""; }
static int number(cJSON *j, const char *k) { cJSON *v = cJSON_GetObjectItem(j, k); return cJSON_IsNumber(v) ? v->valueint : 0; }
static void ring(const char *id, const char *app, const char *from, unsigned flags) {
	if (S.call.active && S.call.via == VIA_ANCS && strcmp(id, S.call.id)) end_ring();
	if (S.call.active && S.call.via != VIA_ANCS) return;
	/* flags first: the in-game banner reads them to offer "hold SELECT: decline" */
	extern void call_preset(const char *id, unsigned flags);
	if (S.call.active) S.call.flags = flags; else call_preset(id, flags);
	call_incoming_via(SRC_IOS, app, from, "", VIA_ANCS);
	snprintf(S.call.id, sizeof S.call.id, "%s", id); S.call.flags = flags;
}
static void item(cJSON *j) {
	const char *id = str(j, "id"), *app = str(j, "app"), *from = str(j, "from"), *body = str(j, "body");
	int cat = number(j, "category");
	if (!*from || !strcmp(from, app)) from = cat == 1 ? "Chưa xác định người gọi" : "Thông báo mới";
	if (cat == 1) { if (!strcmp(id, pending_ring)) pending_ring[0] = 0; ring(id, app, from, (unsigned)number(j, "flags")); return; }
	for (int i = 0; i < S.nN; i++) {
		Notif *n = &S.notifs[i]; if (n->via != VIA_ANCS || strcmp(n->id, id)) continue;
		snprintf(n->app, sizeof n->app, "%s", app); snprintf(n->icon_key, sizeof n->icon_key, "%s", asset_app_icon(SRC_IOS, app));
		snprintf(n->from, sizeof n->from, "%s", from); snprintf(n->text, sizeof n->text, "%s", body);
		notifs_save(); return;
	}
	if (number(j, "flags") & 1) { notif_import_ios(app, from, body, id, time(NULL), cat); notifs_save(); return; }
	notif_push_via(SRC_IOS, app, from, body, id, false, VIA_ANCS);
	if (cat == 2 && S.nN) { S.notifs[0].kind = 2; notifs_save(); }
}
static void receive(cJSON *j) {
	const char *t = str(j, "t"), *id = str(j, "id");
	if (!strcmp(t, "state")) {
		online = cJSON_IsTrue(cJSON_GetObjectItem(j, "on"));
		const char *lk = str(j, "link"); link_kind = !strcmp(lk, "classic") ? 2 : online ? 1 : 0;
		iphone_state_refresh(); if (online) retry_delay = 2000;
		events = number(j, "raw"); details = number(j, "complete"); snprintf(state, sizeof state, "%s", str(j, "text"));
	} else if (!strcmp(t, "classic")) {
		/* iPhone reached the Brick over Classic Bluetooth: iOS gives only the
		 * old notification list there. Tell the user how to re-pair over LE. */
		online = true; link_kind = 2; iphone_state_refresh();
		snprintf(state, sizeof state, "%s", str(j, "text"));
		static uint32_t warned; if (!warned || now_ms() - warned > 600000) { warned = now_ms(); toast("iPhone đang nối qua Bluetooth thường · vào Kết nối › iPhone để ghép lại"); }
	} else if (!strcmp(t, "prompt")) {
		prompt = number(j, "token"); snprintf(code, sizeof code, "%s", str(j, "code"));
		snprintf(question, sizeof question, *code ? "Mã %s · kiểm tra giống mã trên iPhone · A đồng ý, Y từ chối" : "Ghép với iPhone đang nối? A đồng ý, Y từ chối", code);
		if (session_hidden()) { bt_ancs_answer(false); return; }
		sheet_open(SH_IPHONE);
	} else if (!strcmp(t, "prompt_end")) { if (prompt == number(j, "token")) prompt = 0; }
	else if (!strcmp(t, "paired")) { pairing = false; ST.bt_ancs = 1; settings_save(); toast("Đã ghép iPhone qua Bluetooth LE"); }
	else if (!strcmp(t, "pair_window")) { pairing = cJSON_IsTrue(cJSON_GetObjectItem(j, "on")); }
	else if (!strcmp(t, "forgotten")) {
		char p[640]; bond_path(p, sizeof p); unlink(p); forget_after_stop = false; ST.bt_ancs = 0; settings_save();
		toast(dv("Đã xóa iPhone trên Brick"));
	}
	else if (!strcmp(t, "ring")) { snprintf(pending_ring, sizeof pending_ring, "%s", id); pending_flags = (unsigned)number(j, "flags"); ring_since = now_ms(); }
	else if (!strcmp(t, "battery")) { int v = number(j, "v"); if (v >= 0 && v <= 100) { ios_battery = v; iphone_state_refresh(); dirty(); } }
	else if (!strcmp(t, "action_result")) { if (!cJSON_IsTrue(cJSON_GetObjectItem(j, "ok"))) toast("iPhone chưa nhận lệnh từ chối"); }
	else if (!strcmp(t, "app_icon")) {
		const char *name = str(j, "app"); asset_map_app(SRC_IOS, SRC_IOS, name, str(j, "hash"));
		const char *key = asset_app_icon(SRC_IOS, name); bool changed = false;
		for (int i = 0; i < S.nN; i++) if (S.notifs[i].via == VIA_ANCS && !strcmp(name, S.notifs[i].app) && strcmp(key, S.notifs[i].icon_key)) { snprintf(S.notifs[i].icon_key, sizeof S.notifs[i].icon_key, "%s", key); changed = true; }
		for (int i = 0; i < S.banN; i++) if (S.ban[i].via == VIA_ANCS && !strcmp(name, S.ban[i].app)) snprintf(S.ban[i].icon_key, sizeof S.ban[i].icon_key, "%s", key);
		if (changed) notifs_save();
	}
	else if (!strcmp(t, "music_ready")) { snprintf(music_session, sizeof music_session, "%s", str(j, "session")); media_ready = music_session[0] != 0; }
	else if (!strcmp(t, "music_cmds")) {
		memset(supported, 0, sizeof supported); supported_known = true;
		cJSON *a = cJSON_GetObjectItem(j, "list"), *v;
		cJSON_ArrayForEach(v, a) if (cJSON_IsNumber(v) && v->valueint >= 0 && v->valueint < 16) supported[v->valueint] = true;
	}
	else if (!strcmp(t, "music_off")) { media_ready = false; supported_known = false; music_offline(SRC_IOS); }
	else if (!strcmp(t, "music_error")) toast("%s", str(j, "text"));
	else if (!strcmp(t, "music")) music_remote(SRC_IOS, str(j, "title"), str(j, "artist"), str(j, "album"), number(j, "state"), number(j, "pos"), number(j, "dur"), number(j, "vol"));
	else if (!strcmp(t, "music_art")) music_remote_art(SRC_IOS, str(j, "hash"));
	else if (!strcmp(t, "ancs_reset")) { pending_ring[0] = 0; end_ring(); }
	else if (!strcmp(t, "disconnect")) disconnected();
	else if (!strcmp(t, "removed")) {
		if (!strcmp(id, pending_ring)) pending_ring[0] = 0;
		if (S.call.active && S.call.via == VIA_ANCS && !strcmp(id, S.call.id)) end_ring();
		for (int i = 0; i < S.nN; i++) if (S.notifs[i].via == VIA_ANCS && !strcmp(id, S.notifs[i].id)) { S.notifs[i].read = true; notifs_save(); break; }
	} else if (!strcmp(t, "detail")) item(j);
	if (!session_hidden()) { dirty(); ov_kick(); chrome_kick(); }
}
/* Host screenshots and tests feed helper lines directly. */
void bt_ancs_feed(const char *line) { cJSON *j = cJSON_Parse(line); if (j) { receive(j); cJSON_Delete(j); } }
void bt_ancs_poll(void) {
	if (channel >= 0) {
		ssize_t n;
		while ((n = read(channel, stream + used, sizeof stream - used - 1)) > 0) {
			used += (size_t)n; stream[used] = 0; char *p = stream, *e;
			while ((e = strchr(p, '\n'))) { *e = 0; cJSON *j = cJSON_Parse(p); if (j) { receive(j); cJSON_Delete(j); } p = e + 1; }
			used -= p - stream; memmove(stream, p, used); if (used == sizeof stream - 1) used = 0;
		}
		if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) { close(channel); channel = -1; disconnected(); }
	}
	if (restorer > 0 && waitpid(restorer, NULL, WNOHANG) == restorer) restorer = 0;
	if (*pending_ring && (uint32_t)(now_ms() - ring_since) >= 900) {
		ring(pending_ring, "Cuộc gọi", "Chưa xác định người gọi", pending_flags); pending_ring[0] = 0;
	}
	if (worker > 0 && channel < 0) {
		int st = 0;
		if (waitpid(worker, &st, WNOHANG) == worker) {
			worker = 0; pairing = false;
			if (WIFEXITED(st) && WEXITSTATUS(st) == 127) snprintf(state, sizeof state, "Thiếu file nxt-desk-ancs hoặc chưa có quyền chạy");
			if (forget_after_stop) { char p[640]; bond_path(p, sizeof p); unlink(p); forget_after_stop = false; ST.bt_ancs = 0; settings_save(); snprintf(state, sizeof state, "%s", dv("Đã xóa iPhone trên Brick · quên thiết bị trên iPhone nữa")); }
			else if (restart) { restart = false; launch(true); }
			else if (enabled && bt_ancs_paired()) { retry_at = now_ms() + retry_delay; if (retry_delay < 32000) retry_delay *= 2; }
			if (!session_hidden()) dirty();
		}
	}
	if (enabled && !worker && retry_at && (int32_t)(now_ms() - retry_at) >= 0) { retry_at = 0; if (bt_ancs_paired()) launch(false); if (!worker && bt_ancs_paired()) retry_at = now_ms() + 32000; }
}
