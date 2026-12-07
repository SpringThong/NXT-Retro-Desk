/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — real photos for the automatic wallpaper modes.
 * "Theo thời tiết" and "Sáng / chiều / đêm" draw from pools of up to 30
 * Wallhaven photos (SFW, top rated) per kind: rain by day, clear night,
 * morning… Photos are shrunk to the screen (JPEG) when downloaded, shown in a
 * shuffled order without repeats, refreshed weekly, and the whole cache is
 * capped. Built-in scenes stay the offline fallback.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "img.h"
#include "third_party/cJSON.h"
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#define POOL_N 30
#define POOL_CAP (160L * 1024 * 1024)
#define POOL_W 1200
#define POOL_H 900
static const struct { const char *k, *q, *n; } TOD[] = {
	{"tod-sang", "morning landscape", "buổi sáng"},
	{"tod-chieu", "sunny landscape", "buổi chiều"},
	{"tod-dem", "night city", "ban đêm"},
};
const char *wx_photo_query(const char *cond); const char *wx_photo_name(const char *cond);
static const char *query_for(const char *k) { for (int i = 0; i < 3; i++) if (!strcmp(TOD[i].k, k)) return TOD[i].q; return wx_photo_query(k); }
static const char *name_for(const char *k) { for (int i = 0; i < 3; i++) if (!strcmp(TOD[i].k, k)) return TOD[i].n; return wx_photo_name(k); }

/* ---------- download worker ---------- */
/* One worker, a small queue of kinds. Each run downloads at most BATCH new
   photos so every kind someone looks at gets pictures quickly; a kind that
   still misses photos goes back to the end of the queue. */
#define BATCH 6
static pthread_mutex_t qm = PTHREAD_MUTEX_INITIALIZER;
static char queue[8][24]; static int qn; static volatile int busy, changed;
static void pool_dir(const char *k, char *b, size_t n) { snprintf(b, n, "%s/photo_pool/%s", S.data, k); }
static int is_photo(const char *n) { const char *e = strrchr(n, '.'); return e && (!strcasecmp(e, ".jpg") || !strcasecmp(e, ".png")) && n[0] != '.'; }
static long dir_bytes(const char *d) { long t = 0; DIR *h = opendir(d); struct dirent *e; char p[700]; struct stat st;
	if (!h) return 0; while ((e = readdir(h))) { if (e->d_name[0] == '.') continue; snprintf(p, sizeof p, "%s/%s", d, e->d_name); if (!stat(p, &st) && S_ISREG(st.st_mode)) t += st.st_size; } closedir(h); return t; }
static time_t stamp(const char *d, const char *name) { char p[600]; struct stat st; snprintf(p, sizeof p, "%s/%s", d, name); return stat(p, &st) ? 0 : st.st_mtime; }
static void touch(const char *d, const char *name) { char p[600]; snprintf(p, sizeof p, "%s/%s", d, name); FILE *f = fopen(p, "a"); if (f) fclose(f); utime(p, NULL); }
/* keep the whole cache under the cap: drop the pools used longest ago, never the one in use */
static void enforce_cap(const char *keep) {
	char root[520]; snprintf(root, sizeof root, "%s/photo_pool", S.data);
	for (int guard = 0; guard < 40; guard++) {
		DIR *h = opendir(root); if (!h) return; struct dirent *e; long total = 0; char old[64] = ""; time_t oldt = 0;
		while ((e = readdir(h))) {
			if (e->d_name[0] == '.') continue; char d[600]; snprintf(d, sizeof d, "%s/%s", root, e->d_name);
			total += dir_bytes(d); time_t u = stamp(d, ".used");
			if (strcmp(e->d_name, keep) && (!old[0] || u < oldt)) { snprintf(old, sizeof old, "%.60s", e->d_name); oldt = u; }
		}
		closedir(h);
		if (total <= POOL_CAP || !old[0]) return;
		char d[600]; snprintf(d, sizeof d, "%s/%s", root, old); DIR *x = opendir(d);
		if (x) { while ((e = readdir(x))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; char p[700]; snprintf(p, sizeof p, "%s/%s", d, e->d_name); unlink(p); } closedir(x); }
		rmdir(d); fprintf(stderr, "Desk: photo cache over %ld MB, removed %s\n", POOL_CAP >> 20, old);
	}
}
/* more than POOL_N photos after a weekly refresh: the oldest go */
static int prune(const char *dir) {
	int n = 0;
	for (int guard = 0; guard < 64; guard++) {
		DIR *h = opendir(dir); if (!h) return 0; struct dirent *e; char old[300] = ""; time_t ot = 0; n = 0;
		while ((e = readdir(h))) { if (!is_photo(e->d_name)) continue; n++; time_t m = stamp(dir, e->d_name); if (!old[0] || m < ot) { snprintf(old, sizeof old, "%.250s", e->d_name); ot = m; } }
		closedir(h);
		if (n <= POOL_N || !old[0]) return n;
		char p[700]; snprintf(p, sizeof p, "%s/%s", dir, old); unlink(p); changed = 1;
	}
	return n;
}
static bool enqueue(const char *k, bool front) {
	bool added = false; pthread_mutex_lock(&qm);
	int at = -1; for (int i = 0; i < qn; i++) if (!strcmp(queue[i], k)) at = i;
	if (at >= 0 && front && at > 0) { char t[24]; memcpy(t, queue[at], 24); memmove(queue[1], queue[0], 24 * (size_t)at); memcpy(queue[0], t, 24); }
	else if (at < 0 && qn < 8) {
		if (front) { memmove(queue[1], queue[0], 24 * (size_t)qn); snprintf(queue[0], 24, "%s", k); } else snprintf(queue[qn], 24, "%s", k);
		qn++; added = true;
	}
	pthread_mutex_unlock(&qm); return added;
}
static bool dequeue(char *k) { bool ok = false; pthread_mutex_lock(&qm); if (qn) { snprintf(k, 24, "%s", queue[0]); memmove(queue[0], queue[1], 24 * (size_t)(qn - 1)); qn--; ok = true; } pthread_mutex_unlock(&qm); return ok; }
static void run_one(const char *k) {
	const char *q = query_for(k); char dir[520], root[520];
	snprintf(root, sizeof root, "%s/photo_pool", S.data); mkdir(root, 0755); pool_dir(k, dir, sizeof dir); mkdir(dir, 0755);
	char qq[160]; int j = 0; for (const char *p = q ? q : ""; *p && j < 150; p++) { if (*p == ' ') { qq[j++] = '%'; qq[j++] = '2'; qq[j++] = '0'; } else qq[j++] = *p; } qq[j] = 0;
	/* most-favourited photos; the pages move on each week so the pool changes */
	int week = (int)(time(NULL) / 604800), p0 = 1 + week % 4, got = 0, missing = 0, listed = 0;
	for (int page = p0; q && page <= p0 + 1 && listed < POOL_N; page++) {
		char url[700], *body = NULL; size_t len;
		snprintf(url, sizeof url, "https://wallhaven.cc/api/v1/search?q=%s&categories=100&purity=100&atleast=1280x720&ratios=16x9,16x10,4x3,3x2&sorting=favorites&page=%d", qq, page);
		int code = http_get(url, &body, &len, 15);
		cJSON *js = code == 200 ? cJSON_Parse(body) : NULL, *it, *arr = js ? cJSON_GetObjectItem(js, "data") : NULL; free(body);
		if (code == 200 && cJSON_GetArraySize(arr) == 0 && page == p0 && p0 > 1) { cJSON_Delete(js); p0 = 0; page = 0; continue; }   /* few results: start at page 1 */
		if (code != 200) { fprintf(stderr, "Desk: photo pool %s search failed (%d)\n", k, code); cJSON_Delete(js); break; }
		cJSON_ArrayForEach(it, arr) {
			if (listed >= POOL_N) break;
			cJSON *idv = cJSON_GetObjectItem(it, "id"), *pv = cJSON_GetObjectItem(it, "path"), *fs = cJSON_GetObjectItem(it, "file_size");
			if (!cJSON_IsString(idv) || !cJSON_IsString(pv) || strlen(idv->valuestring) > 14 || strchr(idv->valuestring, '/') || strchr(idv->valuestring, '.')) continue;
			if (cJSON_IsNumber(fs) && fs->valuedouble > 12e6) continue;   /* skip huge originals */
			listed++;
			char dst[700], tmp[700]; snprintf(dst, sizeof dst, "%s/%s.jpg", dir, idv->valuestring); snprintf(tmp, sizeof tmp, "%s/.dl-%s", dir, idv->valuestring);
			struct stat st; if (!stat(dst, &st)) continue;
			if (got >= BATCH) { missing++; continue; }
			if (http_download(pv->valuestring, tmp, 90) == 200) {
				Canvas *src = img_load(tmp, POOL_W), *fit = src ? img_fit_hq(src, POOL_W, POOL_H, 1) : NULL;
				char part[710]; snprintf(part, sizeof part, "%s.part", dst);
				if (fit && img_save_jpg(fit, part, 84) == 0 && !rename(part, dst)) { got++; changed = 1; } else unlink(part);
				cv_free(src); cv_free(fit);
			}
			unlink(tmp);
		}
		cJSON_Delete(js);
	}
	int have = prune(dir);
	if (listed && !missing) touch(dir, ".fetched");   /* this week's list is complete */
	touch(dir, ".used"); enforce_cap(k);
	fprintf(stderr, "Desk: photo pool %s +%d (now %d, %d still to fetch)\n", k, got, have, missing);
	if (missing && got) enqueue(k, false);
}
static void *worker(void *arg) {
	(void)arg; char k[24];
	while (dequeue(k)) run_one(k);
	busy = 0; changed = 1; return NULL;
}
static void fetch(const char *k, bool front) {
	enqueue(k, front);
	if (busy) return;
	busy = 1; pthread_t th; if (pthread_create(&th, NULL, worker, NULL)) busy = 0; else pthread_detach(th);
}
/* main thread, once a second: new photos arrived → the caller refreshes the background */
int photopool_poll(void) { static int seen; int c = changed; if (c && !seen) { seen = 1; return 1; } if (!c) seen = 0; return 0; }

/* ---------- choosing (main thread) ---------- */
typedef struct { char k[24]; char names[POOL_N][24]; int n, bag[POOL_N], bn, cur; bool scanned; time_t since; uint32_t tried; } Pool;
static Pool P[24]; static int pn; static Pool *last[2];   /* slot 0: wallpaper mode, 1: weather tab / blur */
static Pool *pool(const char *k) {
	for (int i = 0; i < pn; i++) if (!strcmp(P[i].k, k)) return &P[i];
	if (pn == 24) { pn = 0; last[0] = last[1] = NULL; }
	Pool *p = &P[pn++]; memset(p, 0, sizeof *p); snprintf(p->k, sizeof p->k, "%s", k); p->cur = -1; return p;
}
static void scan(Pool *p) {
	char dir[520]; pool_dir(p->k, dir, sizeof dir); char cur[24] = ""; if (p->cur >= 0 && p->cur < p->n) snprintf(cur, sizeof cur, "%s", p->names[p->cur]);
	p->n = 0; DIR *h = opendir(dir); struct dirent *e;
	if (h) { while ((e = readdir(h)) && p->n < POOL_N) if (is_photo(e->d_name) && strlen(e->d_name) < 24) snprintf(p->names[p->n++], 24, "%s", e->d_name); closedir(h); }
	qsort(p->names, p->n, 24, (int (*)(const void *, const void *))strcmp);
	p->cur = -1; for (int i = 0; i < p->n; i++) if (!strcmp(p->names[i], cur)) p->cur = i;
	/* the bag keeps only photos that still exist */
	p->bn = 0; p->scanned = true;
}
static void refill(Pool *p) {
	p->bn = 0; for (int i = 0; i < p->n; i++) if (i != p->cur || p->n == 1) p->bag[p->bn++] = i;
	for (int i = p->bn - 1; i > 0; i--) { int j = rand() % (i + 1), t = p->bag[i]; p->bag[i] = p->bag[j]; p->bag[j] = t; }
}
static void next_photo(Pool *p) { if (!p->n) return; if (!p->bn) refill(p); if (p->bn) p->cur = p->bag[--p->bn]; p->since = time(NULL); }
static const char *tod_key(void) { time_t t = time(NULL); struct tm q; localtime_r(&t, &q); return q.tm_hour >= 5 && q.tm_hour < 11 ? "tod-sang" : q.tm_hour >= 11 && q.tm_hour < 18 ? "tod-chieu" : "tod-dem"; }
static const char *wx_key(void) { Weather tmp; const Weather *d = wx_view(ST.city, &tmp); return d ? wx_photo_key(d) : NULL; }
static const int EVERY[4] = {15, 30, 60, 0};
static char out[720];
static const char *pool_photo(const char *k, int slot) {
	if (!k || !*k) return NULL;
	if (changed) { changed = 0; for (int i = 0; i < pn; i++) P[i].scanned = false; }
	Pool *p = pool(k); if (!p->scanned) scan(p);
	char dir[520]; pool_dir(k, dir, sizeof dir);
	time_t now = time(NULL), f = stamp(dir, ".fetched");
	/* fetch when empty, top up when short, refresh weekly; retry at most every 10 minutes */
	bool need = !p->n || (p->n < POOL_N && now - f > 6 * 3600) || now - f > 7 * 86400;
	if (need && (!p->tried || now_ms() - p->tried > 10 * 60000)) { p->tried = now_ms() | 1; fetch(k, !p->n); }   /* empty pools jump the queue */
	if (!p->n) return NULL;
	int every = EVERY[ST.wall_every & 3];
	if (p != last[slot]) { if (last[slot] || p->cur < 0) next_photo(p); last[slot] = p; touch(dir, ".used"); }
	else if (p->cur < 0 || (every && now - p->since >= every * 60)) next_photo(p);
	snprintf(out, sizeof out, "%s/%s", dir, p->names[p->cur]);
	if (access(out, R_OK)) { scan(p); if (!p->n) return NULL; next_photo(p); snprintf(out, sizeof out, "%s/%s", dir, p->names[p->cur]); }
	return out;
}
/* the photo for the current automatic wallpaper mode, or NULL */
const char *auto_photo(void) {
	if (ST.auto_wall == 3) return pool_photo(wx_key(), 0);
	if (ST.auto_wall == 4) return pool_photo(tod_key(), 0);
	return NULL;
}
/* weather photo for the weather tab and the "Theo thời tiết" blur: pool first, then the 2.0 pair */
const char *weather_photo(const char *k) { const char *p = pool_photo(k, 1); return p ? p : wx_photo(k); }
/* "wall:<id>" or "file:<photo>" for the wallpaper layer */
void wall_bg_key(char *k, size_t n) {
	const char *p = auto_photo();
	if (p) { snprintf(k, n, "file:%s", p); return; }
	const Wall *w = wall_current(); snprintf(k, n, "wall:%s", w ? w->id : "b:karst");
}
const char *auto_photo_line(char *b, size_t n) {
	const char *k = ST.auto_wall == 3 ? wx_key() : ST.auto_wall == 4 ? tod_key() : NULL; if (!k) { b[0] = 0; return b; }
	Pool *p = pool(k); if (!p->scanned) scan(p);
	static const char *EV[4] = {"mỗi 15 phút", "mỗi 30 phút", "mỗi giờ", ""};
	const char *ev = ST.wall_every == 3 ? (ST.auto_wall == 3 ? "khi thời tiết đổi" : "khi sang buổi mới") : EV[ST.wall_every & 3];
	if (!p->n) snprintf(b, n, busy ? "Đang tải ảnh thật (%s) từ Wallhaven…" : "Ảnh thật (%s) sẽ tải khi có Wi-Fi · đang dùng cảnh có sẵn", name_for(k));
	else snprintf(b, n, "Ảnh thật %s · %d/%d ảnh · đổi %s%s", name_for(k), p->n - p->bn, p->n, ev, busy ? " · đang tải thêm" : "");
	return b;
}
const char *wall_every_name(void) { static const char *E[4] = {"15 phút", "30 phút", "60 phút", "Khi đổi"}; return E[ST.wall_every & 3]; }
