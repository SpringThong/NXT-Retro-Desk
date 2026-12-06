/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — Desk › Ghi chú: notes and reminders made on the Brick.
 * Each note has a task, a date and time, how early to remind, repeat, a place
 * and free text. Reminders rumble, light the LED and show a banner, also over
 * games (hold SELECT there: Xong / Báo lại). Text is typed on an on-screen
 * keyboard with Vietnamese Telex. The clock can follow internet time.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "telex.h"
#include "third_party/cJSON.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

typedef struct { int id; char task[200], place[160], extra[600]; time_t at, fired_for, snooze; int before, rep; bool done; } Note;
#define NOTE_MAX 64
static Note NT[NOTE_MAX]; static int nn, next_id = 1;
static const int BEFORE[] = {0, 5, 15, 30, 60};
static const char *REP[] = {"Không lặp", "Hằng ngày", "Hằng tuần"};
static int ring_id; static time_t ring_since; static bool ring_sheet;
void http_time_poll(void);

/* ---------- storage ---------- */
static void save(void) {
	cJSON *a = cJSON_CreateArray();
	for (int i = 0; i < nn; i++) {
		Note *n = &NT[i]; cJSON *o = cJSON_CreateObject();
		cJSON_AddNumberToObject(o, "id", n->id); cJSON_AddStringToObject(o, "task", n->task); cJSON_AddStringToObject(o, "place", n->place); cJSON_AddStringToObject(o, "extra", n->extra);
		cJSON_AddNumberToObject(o, "at", (double)n->at); cJSON_AddNumberToObject(o, "fired", (double)n->fired_for); cJSON_AddNumberToObject(o, "snooze", (double)n->snooze);
		cJSON_AddNumberToObject(o, "before", n->before); cJSON_AddNumberToObject(o, "rep", n->rep); cJSON_AddBoolToObject(o, "done", n->done);
		cJSON_AddItemToArray(a, o);
	}
	char *s = cJSON_PrintUnformatted(a), p[520], tmp[530]; snprintf(p, sizeof p, "%s/notes.json", S.data); snprintf(tmp, sizeof tmp, "%s.tmp", p);
	FILE *f = fopen(tmp, "w"); bool ok = f && s && fputs(s, f) >= 0; if (f) { ok = fclose(f) == 0 && ok; } if (ok) rename(tmp, p); else unlink(tmp);
	free(s); cJSON_Delete(a);
}
static const char *js(cJSON *o, const char *k) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsString(v) ? v->valuestring : ""; }
static double jnum(cJSON *o, const char *k) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsNumber(v) ? v->valuedouble : 0; }
void notes_load(void) {
	nn = 0; char p[520]; snprintf(p, sizeof p, "%s/notes.json", S.data);
	FILE *f = fopen(p, "r"); if (!f) return;
	fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
	if (len <= 0 || len > (1 << 20)) { fclose(f); return; }
	char *b = malloc((size_t)len + 1); if (!b) { fclose(f); return; }
	size_t r = fread(b, 1, (size_t)len, f); fclose(f); b[r] = 0;
	cJSON *a = cJSON_Parse(b); free(b); cJSON *o;
	cJSON_ArrayForEach(o, a) {
		if (nn >= NOTE_MAX) break;
		Note *n = &NT[nn]; memset(n, 0, sizeof *n);
		n->id = (int)jnum(o, "id"); snprintf(n->task, sizeof n->task, "%s", js(o, "task")); snprintf(n->place, sizeof n->place, "%s", js(o, "place")); snprintf(n->extra, sizeof n->extra, "%s", js(o, "extra"));
		n->at = (time_t)jnum(o, "at"); n->fired_for = (time_t)jnum(o, "fired"); n->snooze = (time_t)jnum(o, "snooze");
		n->before = (int)jnum(o, "before"); n->rep = (int)jnum(o, "rep") % 3; n->done = cJSON_IsTrue(cJSON_GetObjectItem(o, "done"));
		if (n->id <= 0 || !n->task[0] || n->at <= 0) continue;
		if (n->id >= next_id) next_id = n->id + 1;
		nn++;
	}
	cJSON_Delete(a);
}
static Note *by_id(int id) { for (int i = 0; i < nn; i++) if (NT[i].id == id) return &NT[i]; return NULL; }

/* ---------- time words ---------- */
static const char *when_short(time_t t, char *b, size_t n) {   /* "15:00", "Mai 09:00", "T5 12/12 09:00" */
	char d[32], h[8]; dshort(t, d); hm(t, h);
	if (!strcmp(d, "Hôm nay")) snprintf(b, n, "%s", h);
	else if (!strcmp(d, "Mai")) snprintf(b, n, "Mai %s", h);
	else { struct tm q; localtime_r(&t, &q); snprintf(b, n, "%s %d/%d %s", DOWS[q.tm_wday], q.tm_mday, q.tm_mon + 1, h); }
	return b;
}
static const char *left_words(time_t t, char *b, size_t n) {
	long s = (long)(t - time(NULL)); bool past = s < 0; if (past) s = -s;
	long m = (s + 59) / 60;
	if (m < 1) snprintf(b, n, "Ngay bây giờ");
	else if (m < 60) snprintf(b, n, past ? "Đã qua %ld phút" : "Còn %ld phút", m);
	else if (m < 48 * 60) snprintf(b, n, past ? "Đã qua %ld giờ %ld phút" : "Còn %ld giờ %ld phút", m / 60, m % 60);
	else snprintf(b, n, past ? "Đã qua %ld ngày" : "Còn %ld ngày", m / 1440);
	return b;
}
static const char *before_words(int m) { static char b[32]; if (!m) return "Nhắc đúng giờ"; snprintf(b, sizeof b, "Nhắc trước %d phút", m); return b; }

/* ---------- next items for the clock faces ---------- */
static int order[NOTE_MAX];
static int sorted(bool include_done) {
	int k = 0; for (int i = 0; i < nn; i++) if (include_done || !NT[i].done) order[k++] = i;
	for (int i = 1; i < k; i++) { int v = order[i], j = i - 1; while (j >= 0 && (NT[order[j]].done > NT[v].done || (NT[order[j]].done == NT[v].done && NT[order[j]].at > NT[v].at))) { order[j + 1] = order[j]; j--; } order[j + 1] = v; }
	return k;
}
static const Note *next_note(void) {
	time_t now = time(NULL); const Note *best = NULL;
	for (int i = 0; i < nn; i++) { const Note *n = &NT[i]; if (n->done || n->at < now - 30 * 60) continue; if (!best || n->at < best->at) best = n; }
	return best;
}
const char *note_next_line(char *b, size_t n) {
	const Note *x = next_note(); if (!x) { if (n) b[0] = 0; return b; }
	char w[48]; snprintf(b, n, "%s · %s", when_short(x->at, w, sizeof w), x->task); return b;
}
bool note_next_parts(char *when, size_t wn, char *task, size_t tn, char *place, size_t pn) {
	const Note *x = next_note(); if (!x) return false;
	when_short(x->at, when, wn); snprintf(task, tn, "%s", x->task); snprintf(place, pn, "%s", x->place); return true;
}
int agenda_with_notes(CalEvent *out, int max) {
	int n = cal_events(out, max); time_t now = time(NULL);
	for (int i = 0; i < nn && n < max; i++) {
		const Note *x = &NT[i]; if (x->done || x->at < now - 30 * 60 || x->at > now + 30 * 86400) continue;
		CalEvent *e = &out[n++]; memset(e, 0, sizeof *e);
		e->t = x->at; e->end = x->at + 30 * 60; e->src = 3; snprintf(e->n, sizeof e->n, "%s", x->task); snprintf(e->w, sizeof e->w, "%s", x->place); snprintf(e->cal, sizeof e->cal, "Ghi chú"); snprintf(e->id, sizeof e->id, "note:%d", x->id);
	}
	for (int i = 1; i < n; i++) { CalEvent v = out[i]; int k = i - 1; while (k >= 0 && out[k].t > v.t) { out[k + 1] = out[k]; k--; } out[k + 1] = v; }
	return n;
}

/* ---------- reminders ---------- */
extern void hw_remind(void); extern void osd_publish(const Notif *n);
static void advance(Note *n) {
	time_t now = time(NULL); int step = n->rep == 1 ? 86400 : 7 * 86400;
	while (n->at <= now) { struct tm q; localtime_r(&n->at, &q); q.tm_mday += step / 86400; q.tm_isdst = -1; n->at = mktime(&q); }
	n->fired_for = 0; n->snooze = 0;
}
static void remind_text(const Note *n, char *b, size_t cap) {
	char w[48]; when_short(n->at, w, sizeof w);
	snprintf(b, cap, "%s%s%s%s%s", w, n->place[0] ? " · " : "", n->place, n->extra[0] ? " · " : "", n->extra);
}
static void fire(Note *n) {
	n->fired_for = n->at; n->snooze = 0; save();
	ring_id = n->id; ring_since = time(NULL); ring_sheet = false;
	hw_remind();
	char text[400]; remind_text(n, text, sizeof text);
	if (session_hidden()) {
		Notif x; memset(&x, 0, sizeof x); x.src = SRC_PC; x.kind = 3; x.t = time(NULL);
		snprintf(x.app, sizeof x.app, "Nhắc việc"); snprintf(x.from, sizeof x.from, "%s", n->task); snprintf(x.text, sizeof x.text, "%s", text); snprintf(x.id, sizeof x.id, "note:%d", n->id);
		osd_publish(&x);
	} else { S.dim = false; S.last_input = now_ms(); dirty(); }
}
static void close_ring(void) { if (S.sh.type == SH_REMIND) sheet_close(); ring_id = 0; ring_sheet = false; dirty(); }
bool notes_done_id(int id, char *msg, size_t cap) {
	Note *n = by_id(id); if (!n) { snprintf(msg, cap, "Không còn ghi chú này"); if (ring_id == id) close_ring(); return false; }
	if (n->rep) { advance(n); char w[48]; snprintf(msg, cap, "Xong · lần tới %s", when_short(n->at, w, sizeof w)); }
	else { n->done = true; n->snooze = 0; snprintf(msg, cap, "Đã xong: %s", n->task); }
	save(); if (ring_id == id) close_ring(); dirty(); return true;
}
bool notes_snooze_id(int id, char *msg, size_t cap) {
	Note *n = by_id(id); if (!n) { snprintf(msg, cap, "Không còn ghi chú này"); if (ring_id == id) close_ring(); return false; }
	n->snooze = time(NULL) + 5 * 60; save(); char h[8]; snprintf(msg, cap, "Sẽ nhắc lại lúc %s", hm(n->snooze, h));
	if (ring_id == id) close_ring(); dirty(); return true;
}
static time_t last_tick; static int last_min = -1;
void notes_tick(void) {
	http_time_poll();
	time_t now = time(NULL); if (now == last_tick) return; last_tick = now;
	for (int i = 0; i < nn; i++) {
		Note *n = &NT[i]; if (n->done) continue;
		time_t rt = n->at - (time_t)n->before * 60;
		if (n->snooze) { if (now >= n->snooze) fire(n); continue; }
		if (n->fired_for != n->at && now >= rt) {
			/* Desk was off at reminder time: ring only if still relevant */
			if (now > n->at + 2 * 3600 && now - rt > 2 * 3600) { n->fired_for = n->at; save(); }
			else fire(n);
			continue;
		}
		if (n->rep && n->fired_for == n->at && now > n->at + 3600 && ring_id != n->id) { advance(n); save(); }
	}
	if (ring_id && now - ring_since > 10 * 60) close_ring();   /* stop ringing; the note stays */
	if (ring_id && !session_hidden() && !ring_sheet && !S.sh.type && !S.booting) { ring_sheet = true; sheet_open(SH_REMIND); }
	struct tm q; localtime_r(&now, &q);
	if (q.tm_min != last_min) { last_min = q.tm_min; if (!session_hidden() && S.sec == SEC_DESK && S.tab[SEC_DESK] == 6) dirty(); }
}
/* the reminder sheet over whatever Desk shows */
float notes_remind_body(float x, float y, float w, bool draw) {
	const Theme *t = T(); Note *n = by_id(ring_id); float y0 = y; char b[400];
	if (!n) { if (draw) txt(ui(2.3f, 600), x, y, w, t->ink, "Nhắc việc"); return U(4); }
	if (draw) { icon("bell", x, y + U(.3f), U(3.2f), t->warn); txt(ui(1.85f, 700), x + U(4.4f), y + U(.6f), w, t->warn, "NHẮC VIỆC"); }
	y += U(4.2f);
	TStyle ts = ui(3.0f, 700); int lines = text_w(ts, n->task) > w ? 2 : 1;
	if (draw) text_wrap(S.cv, ts, x, y, w, 2, t->ink, n->task);
	y += U(3.0f) * 1.35f * lines + U(.8f);
	char wbuf[48], lb[64]; snprintf(b, sizeof b, "%s · %s", when_short(n->at, wbuf, sizeof wbuf), left_words(n->at, lb, sizeof lb));
	if (draw) { icon("clock", x, y + U(.2f), U(2.4f), t->mut); txt(ui(2.1f, 500), x + U(3.4f), y, w - U(3.4f), t->ink, b); }
	y += U(2.1f) * 1.35f + U(.6f);
	if (n->place[0]) { if (draw) { icon("arrow", x, y + U(.2f), U(2.4f), t->mut); txt(ui(2.0f, 400), x + U(3.4f), y, w - U(3.4f), t->mut, n->place); } y += U(2.0f) * 1.35f + U(.6f); }
	if (n->extra[0]) { TStyle es = ui(1.9f, 400); int l = text_w(es, n->extra) > w ? 2 : 1; if (draw) text_wrap(S.cv, es, x, y, w, 2, t->mut, n->extra); y += U(1.9f) * 1.35f * l + U(.6f); }
	y += U(1.2f);
	if (draw) {
		TStyle as = ui(1.9f, 400); float ax = x;
		const char *L[2][2] = {{"A", n->rep ? "Xong lần này" : "Xong"}, {"B", "Báo lại 5 phút"}};
		for (int i = 0; i < 2; i++) {
			float aw = U(3.3f) + U(.7f) + text_w(as, L[i][1]) + U(2.8f);
			g_rrect(S.cv, ax, y, aw, U(4.7f), U(1.2f), i ? t->chip : with_a(t->ac, .28f));
			float kw; keycap(ax + U(1.4f), y + U(.8f), L[i][0], &kw); txt(as, ax + U(1.4f) + kw + U(.7f), y + U(1.05f), 0, t->ink, L[i][1]); ax += aw + U(1.4f);
		}
	}
	y += U(4.7f);
	return y - y0;
}
void notes_remind_key(Key k) {
	char msg[200] = "";
	if (k == K_A) notes_done_id(ring_id, msg, sizeof msg);
	else if (k == K_B) notes_snooze_id(ring_id, msg, sizeof msg);
	else return;
	if (msg[0]) toast("%s", msg);
}

/* ---------- internet time ---------- */
static time_t sync_at; static long sync_diff; static int sync_src;
extern volatile long long http_date_utc; extern volatile uint32_t http_date_ms;
void http_time_poll(void) {
	long long d = __atomic_exchange_n(&http_date_utc, 0, __ATOMIC_ACQUIRE); if (!d) return;
	time_sync_apply((time_t)d + (time_t)((now_ms() - http_date_ms) / 1000), 0);
}
void time_sync_apply(time_t truth, int src) {
	if (!ST.tsync || truth < 1700000000) return;
	time_t now = time(NULL); long d = (long)(truth - now);
	if (sync_at && now - sync_at < 600 && labs(d) < 600) return;   /* at most every 10 minutes */
	sync_at = now; sync_diff = d; sync_src = src;
	if (labs(d) < 20) return;
#ifndef HOST
	struct timeval tv; gettimeofday(&tv, NULL); tv.tv_sec += d;
	if (settimeofday(&tv, NULL) == 0) {
		fprintf(stderr, "Desk: clock moved %+lds (%s)\n", d, src ? "phone" : "internet");
		if (access("/sbin/hwclock", X_OK) == 0 || access("/bin/hwclock", X_OK) == 0) { if (system("hwclock -w >/dev/null 2>&1")) {} }
	} else fprintf(stderr, "Desk: cannot set the clock (%+lds)\n", d);
#else
	fprintf(stderr, "host: clock would move %+lds\n", d);
#endif
	sync_at = time(NULL);
}
const char *time_sync_line(char *b, size_t n) {
	char h[8];
	if (!ST.tsync) snprintf(b, n, "Đồng bộ giờ qua mạng: tắt (Cài đặt)");
	else if (!sync_at) snprintf(b, n, "Giờ Brick sẽ tự đồng bộ khi có mạng");
	else snprintf(b, n, "Giờ đã đồng bộ %s lúc %s%s", sync_src ? "theo điện thoại" : "qua mạng", hm(sync_at, h), labs(sync_diff) >= 20 ? " · đã chỉnh lại" : " · chính xác");
	return b;
}

/* ---------- the tab ---------- */
enum { V_LIST, V_FORM, V_KEYS };
static int view, sel, top, frow, kr, kc; static bool editing_new, shift;
static Note ed;                        /* the note in the form */
static Telex tx; static int field;     /* keyboard: 0 task, 5 place, 6 extra */
#define FORM_N (editing_new ? 8 : 9)
bool notes_modal(void) { return view != V_LIST; }

static const char *KROW[4] = {"1234567890", "qwertyuiop", "asdfghjkl:", "zxcvbnm,.?"};
/* bottom row: Hoa, Telex, Cách, Xóa, Xong with widths in key units */
static const float KB_W[5] = {1.5f, 2, 3.5f, 1.5f, 1.5f};
static int krow_n(int r) { return r < 4 ? 10 : 5; }

static void open_form(Note *src) {
	editing_new = !src; frow = 0; view = V_FORM;
	if (src) ed = *src;
	else {
		memset(&ed, 0, sizeof ed); time_t now = time(NULL) + 3600; struct tm q; localtime_r(&now, &q);
		q.tm_min = q.tm_min < 30 ? 30 : 0; if (!q.tm_min) q.tm_hour++; q.tm_sec = 0; q.tm_isdst = -1; ed.at = mktime(&q); ed.before = 15;
	}
	dirty();
}
static void open_keys(int f) {
	field = f; view = V_KEYS; kr = 1; kc = 0; shift = f == 0 && !ed.task[0];
	tx.on = ST.telex; tx.w_at = -1;
	telex_set(&tx, f == 0 ? ed.task : f == 5 ? ed.place : ed.extra); dirty();
}
static void keys_done(bool keep) {
	if (keep) { char *dst = field == 0 ? ed.task : field == 5 ? ed.place : ed.extra; size_t cap = field == 0 ? sizeof ed.task : field == 5 ? sizeof ed.place : sizeof ed.extra; telex_get(&tx, dst, cap);
		/* trim spaces */ size_t l = strlen(dst); while (l && dst[l - 1] == ' ') dst[--l] = 0; }
	view = V_FORM; dirty();
}
static void form_save(void) {
	if (!ed.task[0]) { toast("Nhập tên công việc trước"); frow = 0; return; }
	if (ed.at < time(NULL) - 60 && !ed.rep) toast("Lưu ý: giờ làm đã qua");
	ed.fired_for = 0; ed.snooze = 0; ed.done = false;
	if (editing_new) {
		if (nn >= NOTE_MAX) { toast("Đã đủ %d ghi chú · xóa bớt việc đã xong", NOTE_MAX); return; }
		ed.id = next_id++; NT[nn++] = ed;
	} else { Note *n = by_id(ed.id); if (n) *n = ed; }
	/* reminder time already passed when saving: do not ring at once */
	Note *n = by_id(ed.id); if (n && n->at - (time_t)n->before * 60 <= time(NULL) && n->at <= time(NULL)) n->fired_for = n->at;
	save(); view = V_LIST;
	int k = sorted(true); for (int i = 0; i < k; i++) if (NT[order[i]].id == ed.id) sel = i;
	char w[48]; toast("Đã lưu · %s", when_short(ed.at, w, sizeof w)); dirty();
}
static void form_delete(void) {
	for (int i = 0; i < nn; i++) if (NT[i].id == ed.id) { if (ring_id == ed.id) close_ring(); memmove(&NT[i], &NT[i + 1], sizeof *NT * (size_t)(nn - i - 1)); nn--; break; }
	save(); view = V_LIST; if (sel >= nn) sel = nn ? nn - 1 : 0; toast("Đã xóa ghi chú"); dirty();
}
static void shift_time(int days, int hours, int mins) {
	struct tm q; localtime_r(&ed.at, &q);
	if (hours) q.tm_hour = (q.tm_hour + hours + 24) % 24;
	if (mins) { int m = q.tm_min - q.tm_min % 5 + mins; q.tm_min = (m + 60) % 60; }
	q.tm_mday += days; q.tm_sec = 0; q.tm_isdst = -1; ed.at = mktime(&q);
}
static void place_here(void) {
	const char *p = loc_source() > 0 ? CITIES[0].n : ST.city > 0 ? CITIES[ST.city].n : NULL;
	if (!p || !*p) { toast("Chưa có vị trí · mở NXT Desk trên điện thoại để gửi GPS"); return; }
	snprintf(ed.place, sizeof ed.place, "%s", p); toast("Vị trí: %s", p); dirty();
}

/* keyboard */
static void key_type(void) {
	if (kr < 4) {
		uint32_t c = (uint32_t)(unsigned char)KROW[kr][kc];
		if (shift && c >= 'a' && c <= 'z') c -= 32;
		telex_type(&tx, c);
		if (shift && kr > 0) shift = false;
		return;
	}
	switch (kc) {
		case 0: shift = !shift; break;
		case 1: tx.on = !tx.on; ST.telex = tx.on; settings_save(); toast(tx.on ? "Gõ tiếng Việt (Telex): bật" : "Gõ tiếng Việt: tắt"); break;
		case 2: telex_type(&tx, ' '); break;
		case 3: telex_backspace(&tx); break;
		default: keys_done(true); break;
	}
}
static void key_keys(Key k) {
	if (k == K_UP || k == K_DOWN) {
		int nr = (kr + (k == K_DOWN ? 1 : 4)) % 5;
		if (nr == 4) { float pos = (kc + .5f), acc = 0; int c = 0; for (int i = 0; i < 5; i++) { acc += KB_W[i]; if (pos <= acc) { c = i; break; } c = i; } kc = c; }
		else if (kr == 4) { float acc = 0; for (int i = 0; i < kc; i++) acc += KB_W[i]; kc = (int)(acc + KB_W[kc] / 2); if (kc > 9) kc = 9; }
		kr = nr;
	}
	else if (k == K_LEFT || k == K_RIGHT) { int n = krow_n(kr); kc = (kc + (k == K_RIGHT ? 1 : n - 1)) % n; }
	else if (k == K_A) key_type();
	else if (k == K_B) telex_backspace(&tx);
	else if (k == K_Y) telex_type(&tx, ' ');
	else if (k == K_X) shift = !shift;
	else if (k == K_SELECT) { tx.on = !tx.on; ST.telex = tx.on; settings_save(); toast(tx.on ? "Gõ tiếng Việt (Telex): bật" : "Gõ tiếng Việt: tắt"); }
	else if (k == K_L1) { if (tx.cur > 0) tx.cur--; tx.w_at = -1; }
	else if (k == K_R1) { if (tx.cur < tx.n) tx.cur++; tx.w_at = -1; }
	else if (k == K_START) keys_done(true);
	else if (k == K_MENU) { keys_done(false); toast("Đã bỏ thay đổi"); }
	dirty();
}
static void key_form(Key k) {
	int n = FORM_N;
	if (k == K_UP || k == K_DOWN) { frow = (frow + (k == K_DOWN ? 1 : n - 1)) % n; dirty(); return; }
	if (k == K_B) { view = V_LIST; toast(editing_new ? "Đã hủy ghi chú mới" : "Đã bỏ thay đổi"); dirty(); return; }
	if (k == K_START) { form_save(); return; }
	int d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
	switch (frow) {
		case 0: case 6: if (k == K_A) open_keys(frow); break;
		case 1: if (d) shift_time(d, 0, 0); break;
		case 2: if (d) shift_time(0, d, 0); else if (k == K_L1 || k == K_R1) shift_time(0, 0, k == K_R1 ? 5 : -5); else if (k == K_A) toast("←→ đổi giờ · L1/R1 đổi phút"); break;
		case 3: if (d || k == K_A) { int i = 0; for (int j = 0; j < 5; j++) if (BEFORE[j] == ed.before) i = j; ed.before = BEFORE[(i + (d < 0 ? 4 : 1)) % 5]; } break;
		case 4: if (d || k == K_A) ed.rep = (ed.rep + (d < 0 ? 2 : 1)) % 3; break;
		case 5: if (k == K_A) open_keys(5); else if (k == K_X) place_here(); else if (k == K_Y) { ed.place[0] = 0; } break;
		case 7: if (k == K_A) form_save(); break;
		case 8: if (k == K_A) sheet_confirm("Xóa ghi chú?", ed.task, "Xóa", 1, form_delete); break;
	}
	dirty();
}
void key_notes(Key k) {
	if (view == V_KEYS) { key_keys(k); return; }
	if (view == V_FORM) { key_form(k); return; }
	int n = sorted(true);
	if ((k == K_UP || k == K_DOWN) && n) { sel = (sel + (k == K_DOWN ? 1 : n - 1)) % n; dirty(); return; }
	if (k == K_X) { open_form(NULL); return; }
	if (!n) { if (k == K_A) open_form(NULL); return; }
	if (sel >= n) sel = n - 1;
	Note *cur = &NT[order[sel]];
	if (k == K_A) open_form(cur);
	else if (k == K_Y) {
		char msg[200];
		if (cur->done) { cur->done = false; cur->snooze = 0; cur->fired_for = cur->at - (time_t)cur->before * 60 <= time(NULL) ? cur->at : 0; save(); toast("Đã mở lại: %s", cur->task); }
		else { int id = cur->id; notes_done_id(id, msg, sizeof msg); toast("%s", msg); }
		int k2 = sorted(true); for (int i = 0; i < k2; i++) if (NT[order[i]].id == cur->id) sel = i;
		dirty();
	}
}
void notes_hints(const char *h[][2], int *n) {
	int k = 0;
#define H(a, b) do { h[k][0] = a; h[k][1] = b; k++; } while (0)
	if (view == V_KEYS) { H("A", "Gõ"); H("B", "Xóa"); H("Y", "Cách"); H("X", "Hoa"); H("L1/R1", "Con trỏ"); H("SELECT", tx.on ? "Telex: bật" : "Telex: tắt"); H("START", "Xong"); H("MENU", "Bỏ"); }
	else if (view == V_FORM) {
		H("↑↓", "Chọn");
		if (frow == 0 || frow == 6) H("A", "Nhập chữ");
		else if (frow == 1) H("←→", "Đổi ngày");
		else if (frow == 2) { H("←→", "Giờ"); H("L1/R1", "Phút"); }
		else if (frow == 3 || frow == 4) H("←→", "Đổi");
		else if (frow == 5) { H("A", "Nhập"); H("X", "Vị trí hiện tại"); H("Y", "Bỏ vị trí"); }
		else H("A", frow == 7 ? "Lưu" : "Xóa");
		H("START", "Lưu"); H("B", "Hủy");
	} else { H("↑↓", "Chọn"); H("A", "Sửa"); H("X", "Thêm ghi chú"); H("Y", "Xong / mở lại"); H("B", "Màn hình chính"); }
#undef H
	*n = k;
}

/* ---------- drawing ---------- */
#define GX U(3.6f)
#define GY U(13.6f)
#define GW (W_ - U(7.2f))
#define GH (H_ - U(13.6f) - U(3.4f))
static void list_item(const Note *n, float x, float y, float w, float h, bool on) {
	const Theme *t = T(); char b[200], d[32], hb[8];
	card_focused(x, y, w, h, U(t->r), on);
	float tx = x + U(1.4f), ty = y + U(1.0f);
	uint32_t ink = n->done ? t->mut : t->ink;
	TStyle tb = ui(2.4f, 700); txt(tb, tx, ty, U(9), ink, hm(n->at, hb));
	dshort(n->at, d); txt(ui(1.55f, 400), tx, ty + U(2.4f) * 1.35f, U(9.4f), t->mut, d);
	tx += U(9.8f);
	uint32_t bar_col = n->done ? with_a(t->mut, .5f) : n->at < time(NULL) ? t->warn : t->ac;
	g_rrect(S.cv, tx, y + U(1.0f), U(.5f), h - U(2.0f), U(.25f), bar_col); tx += U(1.6f);
	float tw = x + w - U(1.4f) - tx;
	if (n->done) { icon("check", x + w - U(4), y + h / 2 - U(1.2f), U(2.4f), t->ac); tw -= U(3.2f); }
	txt(ui(2.05f, 600), tx, ty, tw, ink, n->task);
	snprintf(b, sizeof b, "%s%s%s%s%s", n->done ? "Đã xong" : before_words(n->before), n->rep ? " · " : "", n->rep ? REP[n->rep] : "", n->place[0] ? " · " : "", n->place);
	txt(ui(1.6f, 400), tx, ty + U(2.05f) * 1.35f + U(.2f), tw, t->mut, b);
}
static void detail_row(float x, float *y, float w, const char *ic, const char *s, uint32_t col) {
	icon(ic, x, *y + U(.15f), U(2.3f), T()->mut); float h = text_wrap(S.cv, ui(2.0f, 400), x + U(3.4f), *y, w - U(3.4f), 2, col, s); *y += fmaxf(h, U(2.0f) * 1.35f) + U(.7f);
}
static void scr_list(void) {
	const Theme *t = T(); char b[400], w[48], lw_[64];
	float x = GX, y = GY, W = GW, H = GH;
	int n = sorted(true), open = 0, today = 0; time_t now = time(NULL); struct tm a; localtime_r(&now, &a);
	for (int i = 0; i < nn; i++) if (!NT[i].done) { open++; struct tm q; localtime_r(&NT[i].at, &q); if (q.tm_yday == a.tm_yday && q.tm_year == a.tm_year) today++; }
	if (!n) {
		float cy = y + H / 2 - U(9);
		icon("clock", x + W / 2 - U(3.5f), cy, U(7), with_a(t->ink, .55f));
		txt_c(ui(2.8f, 700), x + W / 2, cy + U(9), t->ink, "Chưa có ghi chú nào");
		txt_c(ui(2.0f, 400), x + W / 2, cy + U(13), t->mut, "Bấm X để tạo việc cần làm: giờ làm, nhắc trước, lặp lại, vị trí.");
		txt_c(ui(1.8f, 400), x + W / 2, cy + U(16.4f), t->mut, "Brick sẽ rung, nháy đèn và hiện thông báo khi tới giờ, kể cả lúc đang chơi game.");
		txt_c(ui(1.6f, 400), x + W / 2, y + H - U(3), with_a(t->mut, .8f), time_sync_line(b, sizeof b));
		return;
	}
	if (sel >= n) sel = n - 1;
	float lw = W * .52f, rx = x + lw + U(2.4f), rw = W - lw - U(2.4f);
	snprintf(b, sizeof b, "%d việc chưa xong · %d việc hôm nay", open, today);
	txt(ui(1.85f, 600), x, y, lw, t->mut, b);
	float ly = y + U(1.85f) * 1.35f + U(.9f), ih = U(1.0f) * 2 + U(2.4f) * 1.35f + U(1.55f) * 1.35f + U(.2f), gap = U(.8f);
	int vis = (int)((y + H - ly + gap) / (ih + gap)); if (vis < 1) vis = 1;
	if (sel < top) top = sel; if (sel >= top + vis) top = sel - vis + 1; if (top > n - vis) top = n - vis > 0 ? n - vis : 0;
	for (int i = top; i < n && i < top + vis; i++) { list_item(&NT[order[i]], x, ly, lw, ih, i == sel); ly += ih + gap; }
	if (top > 0) txt_c(ui(1.6f, 600), x + lw / 2, y + U(1.85f) * 1.35f - U(.4f), t->mut, "▲");
	if (top + vis < n) txt_c(ui(1.6f, 600), x + lw / 2, y + H - U(1.4f), t->mut, "▼");
	/* detail */
	const Note *c = &NT[order[sel]];
	float cy = y, ch = H; card(rx, cy, rw, ch);
	float px = rx + U(2), pw = rw - U(4), py = cy + U(1.8f);
	const char *status = c->done ? "Đã xong" : left_words(c->at, lw_, sizeof lw_);
	chip(px, py, status, !c->done && c->at >= now, 1.7f); py += U(1.7f) * 1.35f + U(1.1f) + U(1.2f);
	TStyle ts = ui(2.8f, 700); float th = text_wrap(S.cv, ts, px, py, pw, 3, c->done ? t->mut : t->ink, c->task); py += th + U(1.4f);
	struct tm q; localtime_r(&c->at, &q); char hb[8];
	snprintf(b, sizeof b, "%s, %d/%d · %s", DOW[q.tm_wday], q.tm_mday, q.tm_mon + 1, hm(c->at, hb)); detail_row(px, &py, pw, "clock", b, t->ink);
	snprintf(b, sizeof b, "%s%s", before_words(c->before), c->snooze ? " · đang báo lại" : ""); detail_row(px, &py, pw, "bell", b, t->ink);
	if (c->rep) { snprintf(b, sizeof b, "Lặp lại %s · lần tới %s", c->rep == 1 ? "hằng ngày" : "hằng tuần", when_short(c->at, w, sizeof w)); detail_row(px, &py, pw, "restart", b, t->ink); }
	if (c->place[0]) detail_row(px, &py, pw, "arrow", c->place, t->ink);
	if (c->extra[0]) { py += U(.4f); g_fill(S.cv, px, py, pw, 1, with_a(t->ink, .12f)); py += U(1.0f); text_wrap(S.cv, ui(1.95f, 400), px, py, pw, 5, t->mut, c->extra); }
	txt(ui(1.55f, 400), px, cy + ch - U(1.6f) - U(1.55f) * 1.35f, pw, with_a(t->mut, .85f), time_sync_line(b, sizeof b));
}
static void scr_form(void) {
	const Theme *t = T(); char v[300], w[48], hb[8];
	float x = GX + U(6), W = GW - U(12), y = GY;
	txt(ui(2.4f, 700), x, y, W, t->ink, editing_new ? "Ghi chú mới" : "Sửa ghi chú"); y += U(2.4f) * 1.35f + U(1);
	static const char *L[9] = {"Công việc", "Ngày", "Giờ làm", "Nhắc trước", "Lặp lại", "Vị trí", "Ghi chú thêm", "Lưu ghi chú", "Xóa ghi chú"};
	float rh = U(2.15f) * 1.35f + U(1.7f), gap = U(.55f);
	for (int i = 0; i < FORM_N; i++) {
		bool on = i == frow; v[0] = 0; struct tm q; localtime_r(&ed.at, &q);
		switch (i) {
			case 0: snprintf(v, sizeof v, "%s", ed.task[0] ? ed.task : "A để nhập"); break;
			case 1: { char d[32]; dshort(ed.at, d); snprintf(v, sizeof v, "%s · %s %d/%d/%d  ‹›", d, DOWS[q.tm_wday], q.tm_mday, q.tm_mon + 1, q.tm_year + 1900); break; }
			case 2: snprintf(v, sizeof v, "%s  ‹›", hm(ed.at, hb)); break;
			case 3: snprintf(v, sizeof v, "%s  ‹›", ed.before ? (snprintf(w, sizeof w, "%d phút", ed.before), w) : "Đúng giờ"); break;
			case 4: snprintf(v, sizeof v, "%s  ‹›", REP[ed.rep]); break;
			case 5: snprintf(v, sizeof v, "%s", ed.place[0] ? ed.place : "A nhập · X vị trí hiện tại"); break;
			case 6: snprintf(v, sizeof v, "%s", ed.extra[0] ? ed.extra : "Không bắt buộc"); break;
		}
		bool button = i >= 7;
		if (button) {
			uint32_t bg = i == 8 ? rgba(255, 90, 90, .22f) : with_a(t->ac, .25f);
			g_rrect(S.cv, x, y, W, rh, U(1.4f), bg); if (on) focus(x, y, W, rh, U(1.4f));
			txt_c(ui(2.15f, 600), x + W / 2, y + U(.85f), i == 8 ? 0xffff8a8a : t->ink, L[i]);
		} else {
			card_focused(x, y, W, rh, U(1.4f), on);
			txt(ui(2.0f, 500), x + U(1.6f), y + U(.95f), U(18), t->mut, L[i]);
			bool placeholder = (i == 0 && !ed.task[0]) || (i == 5 && !ed.place[0]) || (i == 6 && !ed.extra[0]);
			TStyle vs = ui(2.15f, placeholder ? 400 : 600); vs.flags = T_RIGHT;
			txt(vs, x + W - U(1.6f), y + U(.85f), W - U(22), placeholder ? with_a(t->mut, .8f) : (i >= 1 && i <= 4 ? t->ac : t->ink), v);
		}
		y += rh + gap;
	}
	char nb[80]; time_t rt = ed.at - (time_t)ed.before * 60;
	snprintf(nb, sizeof nb, "Brick sẽ nhắc lúc %s, %s", hm(rt, hb), dshort(rt, w));
	txt(ui(1.75f, 400), x, y + U(.4f), W, t->mut, nb);
}
static void scr_keys(void) {
	const Theme *t = T(); char pre[1600], post[1600];
	float x = GX + U(2), W = GW - U(4), y = GY;
	static const char *FN[7] = {"Công việc", "", "", "", "", "Vị trí", "Ghi chú thêm"};
	txt(ui(2.0f, 600), x, y, W, t->mut, FN[field]); y += U(2.0f) * 1.35f + U(.6f);
	/* text box with cursor; scrolls to keep the cursor visible */
	float bh = U(2.6f) * 1.35f + U(2.2f); card_focused(x, y, W, bh, U(1.4f), true);
	cps_to_utf8(tx.c, tx.cur, pre, sizeof pre); cps_to_utf8(tx.c + tx.cur, tx.n - tx.cur, post, sizeof post);
	TStyle ts = ui(2.6f, 500); float room = W - U(3.2f); const char *p = pre;
	while (*p && text_w(ts, p) > room - U(2)) { uint32_t c; int k = utf8_dec(p, &c); p += k ? k : 1; }
	float tx0 = x + U(1.6f), pw = text_w(ts, p), ty = y + U(1.1f);
	if (!tx.n) txt(ts, tx0 + U(.6f), ty, room, with_a(t->mut, .6f), field == 0 ? "Ví dụ: Họp nhóm" : field == 5 ? "Ví dụ: Quán cà phê quận 1" : "Ví dụ: Mang laptop");
	else { txt(ts, tx0, ty, room, t->ink, p); if (*post && pw < room) txt(ts, tx0 + pw + U(.4f), ty, room - pw, t->ink, post); }
	g_fill(S.cv, tx0 + pw + U(.1f), ty + U(.2f), U(.25f), U(2.6f) * 1.2f, t->ac);
	y += bh + U(1.6f);
	/* keys */
	float gap = U(.7f), kw = (W - gap * 9) / 10, kh = U(5.4f);
	for (int r = 0; r < 5; r++) {
		float kx = x;
		for (int c = 0; c < krow_n(r); c++) {
			float w = r < 4 ? kw : kw * KB_W[c] + gap * (KB_W[c] - 1);
			bool on = r == kr && c == kc; char lab[24];
			if (r < 4) { char ch = KROW[r][c]; if (shift && ch >= 'a' && ch <= 'z') ch -= 32; lab[0] = ch; lab[1] = 0; }
			else { static const char *B[5] = {"Hoa", "Telex", "Cách", "Xóa", "Xong"}; snprintf(lab, sizeof lab, "%s", B[c]); }
			bool lit = (r == 4 && c == 0 && shift) || (r == 4 && c == 1 && tx.on);
			g_rrect(S.cv, kx, y, w, kh, U(1.1f), on ? t->ac : lit ? with_a(t->ac, .35f) : r == 4 ? with_a(t->chip, 1) : t->chip);
			if (on) focus(kx, y, w, kh, U(1.1f));
			txt_c(ui(r < 4 ? 2.5f : 2.0f, on ? 700 : 500), kx + w / 2, y + kh / 2 - U(r < 4 ? 2.5f : 2.0f) * .68f, on ? t->acink : t->ink, lab);
			kx += w + gap;
		}
		y += kh + gap;
	}
	txt(ui(1.65f, 400), x, y + U(.3f), W, t->mut, tx.on ? "Telex: aa=â aw=ă ee=ê oo=ô ow=ơ uw=ư dd=đ · s sắc f huyền r hỏi x ngã j nặng z bỏ dấu" : "Gõ không dấu · SELECT để bật Telex");
}
void scr_notes(void) { if (view == V_KEYS) scr_keys(); else if (view == V_FORM) scr_form(); else scr_list(); }

#ifdef HOST
/* host harness: L:type:<keys> (_ = space), L:due (selected note reminds now), L:osd (its in-game banner) */
void notes_host(const char *cmd) {
	if (!strncmp(cmd, "type:", 5) && view == V_KEYS) { for (const char *p = cmd + 5; *p; p++) telex_type(&tx, *p == '_' ? ' ' : (uint32_t)(unsigned char)*p); dirty(); return; }
	int n = sorted(true); if (!n) return; if (sel >= n) sel = n - 1; Note *c = &NT[order[sel]];
	if (!strcmp(cmd, "due")) { c->at = time(NULL) + (time_t)c->before * 60 + 1; c->fired_for = 0; c->snooze = 0; c->done = false; save(); last_tick = 0; }
	if (!strcmp(cmd, "osd")) {
		Notif x; memset(&x, 0, sizeof x); x.src = SRC_PC; x.kind = 3; char text[400]; remind_text(c, text, sizeof text);
		snprintf(x.app, sizeof x.app, "Nhắc việc"); snprintf(x.from, sizeof x.from, "%s", c->task); snprintf(x.text, sizeof x.text, "%s", text); snprintf(x.id, sizeof x.id, "note:%d", c->id);
		osd_publish(&x);
	}
}
#endif
