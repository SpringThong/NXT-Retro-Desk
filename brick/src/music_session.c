/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.0 — read-only view of NXT Retro Music when it does not
 * offer the NX music service (Music 2.5.x on Stock / NextUI). Its session
 * socket answers "STATUS" with play state, position and the file; title,
 * artist, album, cover and length come from the file itself.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/nx_music_protocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>

static int session_status(const char *path, char *out, size_t n) {
	int fd = socket(AF_UNIX, SOCK_STREAM, 0); if (fd < 0) return -1;
	struct sockaddr_un a = {.sun_family = AF_UNIX};
	if (snprintf(a.sun_path, sizeof a.sun_path, "%s", path) >= (int)sizeof a.sun_path) { close(fd); return -1; }
	struct timeval tv = {0, 150000}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0 || send(fd, "STATUS\n", 7, MSG_NOSIGNAL) != 7) { close(fd); return -1; }
	size_t got = 0;
	while (got + 1 < n) { ssize_t k = recv(fd, out + got, n - 1 - got, 0); if (k <= 0) break; got += (size_t)k; if (memchr(out, '\n', got)) break; }
	close(fd); out[got] = 0;
	return got ? 0 : -1;
}

/* ---------- tags, length and cover from the file ---------- */
typedef struct { char path[MUSIC_SERVICE_MAX_PATH], title[256], artist[256], album[256], cover[MUSIC_SERVICE_MAX_PATH]; int dur_ms; } FileInfo;
static FileInfo cache;
static unsigned cover_serial;

static void put_utf8(char *dst, size_t n, size_t *len, unsigned cp) {
	char b[4]; int k;
	if (cp < 0x80) { b[0] = (char)cp; k = 1; }
	else if (cp < 0x800) { b[0] = (char)(0xC0 | cp >> 6); b[1] = (char)(0x80 | (cp & 63)); k = 2; }
	else if (cp < 0x10000) { b[0] = (char)(0xE0 | cp >> 12); b[1] = (char)(0x80 | ((cp >> 6) & 63)); b[2] = (char)(0x80 | (cp & 63)); k = 3; }
	else { b[0] = (char)(0xF0 | cp >> 18); b[1] = (char)(0x80 | ((cp >> 12) & 63)); b[2] = (char)(0x80 | ((cp >> 6) & 63)); b[3] = (char)(0x80 | (cp & 63)); k = 4; }
	if (*len + (size_t)k + 1 > n) return;
	memcpy(dst + *len, b, (size_t)k); *len += (size_t)k; dst[*len] = 0;
}
/* ID3v2 text: 0 Latin-1, 1 UTF-16 with BOM, 2 UTF-16BE, 3 UTF-8. */
static void id3_text(const unsigned char *p, size_t n, char *dst, size_t cap) {
	size_t len = 0; dst[0] = 0; if (!n) return;
	int enc = p[0]; p++; n--;
	if (enc == 0) { for (size_t i = 0; i < n && p[i]; i++) put_utf8(dst, cap, &len, p[i]); }
	else if (enc == 3) { size_t k = 0; while (k < n && p[k]) k++; if (k >= cap) k = cap - 1; memcpy(dst, p, k); dst[k] = 0; }
	else {
		bool le = false; size_t i = 0;
		if (enc == 1 && n >= 2) { le = p[0] == 0xFF && p[1] == 0xFE; i = 2; }
		for (; i + 1 < n; i += 2) {
			unsigned u = le ? (unsigned)(p[i] | p[i + 1] << 8) : (unsigned)(p[i] << 8 | p[i + 1]);
			if (!u) break;
			if (u >= 0xD800 && u < 0xDC00 && i + 3 < n) { unsigned l = le ? (unsigned)(p[i + 2] | p[i + 3] << 8) : (unsigned)(p[i + 2] << 8 | p[i + 3]); if (l >= 0xDC00 && l < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); i += 2; } }
			put_utf8(dst, cap, &len, u);
		}
	}
}
static bool save_cover(const unsigned char *data, size_t n, const char *mime) {
	if (n < 64 || n > (4u << 20)) return false;
	bool png = n > 8 && !memcmp(data, "\x89PNG", 4); bool jpg = n > 3 && data[0] == 0xFF && data[1] == 0xD8;
	if (!png && !jpg) { (void)mime; return false; }
	const char *run = getenv("NXT_DESK_RUN"); char tmp[600];
	/* A new name each track so the cover cache sees a new key. */
	snprintf(cache.cover, sizeof cache.cover, "%s/music-cover-%u.%s", run && *run ? run : "/tmp", ++cover_serial % 4, png ? "png" : "jpg");
	snprintf(tmp, sizeof tmp, "%s.tmp", cache.cover);
	FILE *f = fopen(tmp, "wb"); if (!f) { cache.cover[0] = 0; return false; }
	bool ok = fwrite(data, 1, n, f) == n; if (fclose(f)) ok = false;
	if (!ok || rename(tmp, cache.cover)) { unlink(tmp); cache.cover[0] = 0; return false; }
	return true;
}
static uint32_t be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le32(const unsigned char *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static uint32_t syncsafe(const unsigned char *p) { return (uint32_t)(p[0] & 127) << 21 | (uint32_t)(p[1] & 127) << 14 | (uint32_t)(p[2] & 127) << 7 | (p[3] & 127); }

static size_t read_id3(FILE *f) {
	unsigned char h[10]; if (fseek(f, 0, SEEK_SET) || fread(h, 1, 10, f) != 10 || memcmp(h, "ID3", 3) || h[3] < 2 || h[3] > 4) return 0;
	uint32_t size = syncsafe(h + 6); size_t total = 10 + size + (h[5] & 0x10 ? 10 : 0);
	if (size > (8u << 20)) return total;
	unsigned char *b = malloc(size); if (!b) return total;
	if (fread(b, 1, size, f) != size) { free(b); return total; }
	size_t pos = 0; int ver = h[3];
	if (h[5] & 0x40 && ver >= 3) { uint32_t ext = ver == 4 ? syncsafe(b) : be32(b) + 4; pos = ext < size ? ext : size; }
	while (pos + (ver == 2 ? 6 : 10) <= size) {
		const unsigned char *fr = b + pos; char id[5] = {0}; uint32_t len; size_t head;
		if (ver == 2) { memcpy(id, fr, 3); len = (uint32_t)fr[3] << 16 | fr[4] << 8 | fr[5]; head = 6; }
		else { memcpy(id, fr, 4); len = ver == 4 ? syncsafe(fr + 4) : be32(fr + 4); head = 10; }
		if (!id[0] || len > size - pos - head) break;
		const unsigned char *d = fr + head;
		if (!strcmp(id, "TIT2") || !strcmp(id, "TT2")) id3_text(d, len, cache.title, sizeof cache.title);
		else if (!strcmp(id, "TPE1") || !strcmp(id, "TP1")) id3_text(d, len, cache.artist, sizeof cache.artist);
		else if (!strcmp(id, "TALB") || !strcmp(id, "TAL")) id3_text(d, len, cache.album, sizeof cache.album);
		else if ((!strcmp(id, "APIC") || !strcmp(id, "PIC")) && !cache.cover[0] && len > 4) {
			/* encoding, mime (or 3-byte format), picture type, description, data */
			size_t i = 1; int enc = d[0];
			if (ver == 2) i += 3; else { while (i < len && d[i]) i++; i++; }
			i++; /* picture type */
			if (enc == 1 || enc == 2) { while (i + 1 < len && (d[i] || d[i + 1])) i += 2; i += 2; }
			else { while (i < len && d[i]) i++; i++; }
			if (i < len) save_cover(d + i, len - i, NULL);
		}
		pos += head + len;
	}
	free(b); return total;
}
static const int MP3_RATES[3][3] = {{44100, 48000, 32000}, {22050, 24000, 16000}, {11025, 12000, 8000}};
static const int MP3_KBPS[2][3][15] = {
	{{0,32,64,96,128,160,192,224,256,288,320,352,384,416,448},{0,32,48,56,64,80,96,112,128,160,192,224,256,320,384},{0,32,40,48,56,64,80,96,112,128,160,192,224,256,320}},
	{{0,32,48,56,64,80,96,112,128,144,160,176,192,224,256},{0,8,16,24,32,40,48,56,64,80,96,112,128,144,160},{0,8,16,24,32,40,48,56,64,80,96,112,128,144,160}}};
static void mp3_length(FILE *f, size_t start, long file_size) {
	unsigned char b[4096]; if (fseek(f, (long)start, SEEK_SET)) return;
	size_t n = fread(b, 1, sizeof b, f);
	for (size_t i = 0; i + 4 <= n; i++) {
		if (b[i] != 0xFF || (b[i + 1] & 0xE0) != 0xE0) continue;
		int v = (b[i + 1] >> 3) & 3, layer = (b[i + 1] >> 1) & 3, bi = b[i + 2] >> 4, ri = (b[i + 2] >> 2) & 3, mode = b[i + 3] >> 6;
		if (v == 1 || layer == 0 || bi == 0 || bi == 15 || ri == 3) continue;
		int vi = v == 3 ? 0 : v == 2 ? 1 : 2, li = 3 - layer, rate = MP3_RATES[vi][ri], kbps = MP3_KBPS[vi ? 1 : 0][li][bi];
		int spf = li == 0 ? 384 : (li == 2 && vi) ? 576 : 1152;
		size_t side = vi == 0 ? (mode == 3 ? 17 : 32) : (mode == 3 ? 9 : 17);
		const unsigned char *x = b + i + 4 + side;
		if (x + 12 <= b + n && (!memcmp(x, "Xing", 4) || !memcmp(x, "Info", 4)) && (be32(x + 4) & 1)) { cache.dur_ms = (int)((double)be32(x + 8) * spf * 1000 / rate); return; }
		const unsigned char *vb = b + i + 36;
		if (vb + 18 <= b + n && !memcmp(vb, "VBRI", 4)) { cache.dur_ms = (int)((double)be32(vb + 14) * spf * 1000 / rate); return; }
		if (kbps > 0 && file_size > (long)(start + i)) cache.dur_ms = (int)((double)(file_size - (long)(start + i)) * 8 / kbps);
		return;
	}
}
static void read_flac(FILE *f) {
	unsigned char h[4]; if (fseek(f, 4, SEEK_SET)) return;
	for (int guard = 0; guard < 64 && fread(h, 1, 4, f) == 4; guard++) {
		int type = h[0] & 127; uint32_t len = (uint32_t)h[1] << 16 | h[2] << 8 | h[3]; long next = ftell(f) + (long)len;
		if (type == 0 && len >= 18) {
			unsigned char s[18]; if (fread(s, 1, 18, f) == 18) {
				uint32_t rate = (uint32_t)s[10] << 12 | s[11] << 4 | s[12] >> 4; uint64_t total = (uint64_t)(s[13] & 15) << 32 | be32(s + 14);
				if (rate) cache.dur_ms = (int)(total * 1000 / rate);
			}
		} else if ((type == 4 || type == 6) && len < (4u << 20)) {
			unsigned char *b = malloc(len); if (b && fread(b, 1, len, f) == len) {
				if (type == 4 && len >= 8) {
					uint32_t vlen = le32(b), pos = 4 + vlen, count = pos + 4 <= len ? le32(b + pos) : 0; pos += 4;
					for (uint32_t c = 0; c < count && pos + 4 <= len; c++) {
						uint32_t l = le32(b + pos); pos += 4; if (l > len - pos) break;
						char *e = (char *)b + pos; size_t k;
#define TAG(name, dst) if (l > sizeof name - 1 && !strncasecmp(e, name, sizeof name - 1)) { k = l - (sizeof name - 1); if (k >= sizeof dst) k = sizeof dst - 1; memcpy(dst, e + sizeof name - 1, k); dst[k] = 0; }
						TAG("TITLE=", cache.title) else TAG("ARTIST=", cache.artist) else TAG("ALBUM=", cache.album)
#undef TAG
						pos += l;
					}
				} else if (type == 6 && !cache.cover[0] && len > 32) {
					uint32_t pos = 4, ml = be32(b + pos); pos += 4 + ml; if (pos + 4 <= len) { uint32_t dl = be32(b + pos); pos += 4 + dl + 16; if (pos + 4 <= len) { uint32_t pl = be32(b + pos); pos += 4; if (pl <= len - pos) save_cover(b + pos, pl, NULL); } }
				}
			}
			free(b);
		}
		if (h[0] & 0x80 || fseek(f, next, SEEK_SET)) break;
	}
}
static void read_wav(FILE *f) {
	unsigned char h[12]; if (fseek(f, 0, SEEK_SET) || fread(h, 1, 12, f) != 12 || memcmp(h + 8, "WAVE", 4)) return;
	uint32_t rate = 0; unsigned char c[8];
	while (fread(c, 1, 8, f) == 8) {
		uint32_t len = le32(c + 4);
		if (!memcmp(c, "fmt ", 4) && len >= 16) { unsigned char m[16]; if (fread(m, 1, 16, f) != 16) return; rate = le32(m + 8); if (fseek(f, (long)len - 16 + (len & 1), SEEK_CUR)) return; }
		else if (!memcmp(c, "data", 4)) { if (rate) cache.dur_ms = (int)((double)len * 1000 / rate); return; }
		else if (fseek(f, (long)len + (len & 1), SEEK_CUR)) return;
	}
}
static void folder_cover(const char *path) {
	static const char *NAMES[] = {"cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png", "AlbumArt.jpg", "album.jpg", "Cover.jpg", "Folder.jpg"};
	char dir[MUSIC_SERVICE_MAX_PATH]; snprintf(dir, sizeof dir, "%s", path); char *s = strrchr(dir, '/'); if (!s) return; *s = 0;
	for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) {
		char p[MUSIC_SERVICE_MAX_PATH + 16]; snprintf(p, sizeof p, "%s/%s", dir, NAMES[i]);
		if (!access(p, R_OK)) { snprintf(cache.cover, sizeof cache.cover, "%s", p); return; }
	}
}
static void file_info(const char *path) {
	if (!strcmp(cache.path, path)) return;
	memset(&cache, 0, sizeof cache); snprintf(cache.path, sizeof cache.path, "%s", path);
	FILE *f = path[0] == '/' ? fopen(path, "rb") : NULL;
	if (f) {
		unsigned char m[4] = {0}; struct stat st; long size = fstat(fileno(f), &st) ? 0 : (long)st.st_size;
		if (fread(m, 1, 4, f) == 4) {
			if (!memcmp(m, "fLaC", 4)) read_flac(f);
			else if (!memcmp(m, "RIFF", 4)) read_wav(f);
			else { size_t start = read_id3(f); const char *ext = strrchr(path, '.'); if (ext && !strcasecmp(ext, ".mp3")) mp3_length(f, start, size); }
		}
		fclose(f);
	}
	if (!cache.cover[0]) folder_cover(path);
	if (!cache.title[0]) {
		const char *b = strrchr(path, '/'); b = b ? b + 1 : path;
		snprintf(cache.title, sizeof cache.title, "%s", b); char *dot = strrchr(cache.title, '.'); if (dot && dot != cache.title) *dot = 0;
	}
}

/* Fills r like a SNAPSHOT reply (no controls). *build gets the frontend tag. */
int music_session_snapshot(MusicResponseWire *r) {
	char reply[1400]; const char *custom = getenv("NXT_MUSIC_SESSION_SOCKET");
	unsigned uid = (unsigned)getuid(); char paths[4][120]; int n = 0;
	if (custom && *custom) snprintf(paths[n++], sizeof paths[0], "%s", custom);
	else {
		snprintf(paths[n++], sizeof paths[0], "/tmp/nxt-retro-music-stock-%u/session.sock", uid);
		snprintf(paths[n++], sizeof paths[0], "/tmp/nxt-retro-music-spotify-%u.sock", uid);
		snprintf(paths[n++], sizeof paths[0], "/tmp/nxt-retro-music-nxredux-%u.sock", uid);
		snprintf(paths[n++], sizeof paths[0], "/tmp/nxt-retro-music-%u.sock", uid);
	}
	int i = 0; for (; i < n; i++) if (!session_status(paths[i], reply, sizeof reply)) break;
	if (i == n) return -1;
	memset(r, 0, sizeof *r);
	const char *pb = strstr(reply, " playback="), *pos = strstr(reply, " position_ms="), *tr = strstr(reply, " track=");
	if (!pb || !pos || !tr) { r->status = MUSIC_STATUS_UNAVAILABLE; return 0; }
	char track[MUSIC_SERVICE_MAX_PATH]; snprintf(track, sizeof track, "%s", tr + 7); track[strcspn(track, "\r\n")] = 0;
	int state = atoi(pb + 10);
	if (!track[0] || state < 1 || state > 2) { r->status = MUSIC_STATUS_OK; return 0; } /* running, nothing loaded */
	file_info(track);
	MusicSnapshotWire *s = &r->snapshot;
	s->state = state; s->source_state = state; s->loaded = 1; s->source = MUSIC_SOURCE_LOCAL; s->audio_open = 1;
	s->position_ms = atoi(pos + 13); s->duration_ms = cache.dur_ms; s->volume = hw_volume(0) / 20.f; s->capabilities = 0;
	if (s->duration_ms > 0 && s->position_ms > s->duration_ms) s->position_ms = s->duration_ms;
	snprintf(s->current_file, sizeof s->current_file, "%s", track);
	snprintf(s->title, sizeof s->title, "%s", cache.title); snprintf(s->artist, sizeof s->artist, "%s", cache.artist); snprintf(s->album, sizeof s->album, "%s", cache.album);
	snprintf(s->artwork_path, sizeof s->artwork_path, "%s", cache.cover);
	r->status = MUSIC_STATUS_OK; return 0;
}
