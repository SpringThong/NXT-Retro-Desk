/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — Vietnamese Telex for the on-screen keyboard.
 * Works on Unicode code points: the word before the cursor is re-marked after
 * every key, so tones move as the word grows (hoaf → hòa, + n → hoàn).
 * Tone placement follows the common "old style" (hòa, thủy, khỏe).
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "telex.h"
#include <string.h>

/* 12 vowel variants × 6 tones (none, sắc, huyền, hỏi, ngã, nặng) */
static const char *VT[24] = {
	"aáàảãạ", "ăắằẳẵặ", "âấầẩẫậ", "eéèẻẽẹ", "êếềểễệ", "iíìỉĩị", "oóòỏõọ", "ôốồổỗộ", "ơớờởỡợ", "uúùủũụ", "ưứừửữự", "yýỳỷỹỵ",
	"AÁÀẢÃẠ", "ĂẮẰẲẴẶ", "ÂẤẦẨẪẬ", "EÉÈẺẼẸ", "ÊẾỀỂỄỆ", "IÍÌỈĨỊ", "OÓÒỎÕỌ", "ÔỐỒỔỖỘ", "ƠỚỜỞỠỢ", "UÚÙỦŨỤ", "ƯỨỪỬỮỰ", "YÝỲỶỸỴ"};
static const char BASE[12] = {'a', 'a', 'a', 'e', 'e', 'i', 'o', 'o', 'o', 'u', 'u', 'y'};
/* mark: 0 none, 1 circumflex, 2 breve, 3 horn */
static const int MARK[12] = {0, 2, 1, 0, 1, 0, 0, 1, 3, 0, 3, 0};
static uint32_t V[24][6]; static int ready;

int utf8_dec(const char *s, uint32_t *cp) {
	const unsigned char *u = (const unsigned char *)s;
	if (u[0] < 0x80) { *cp = u[0]; return u[0] ? 1 : 0; }
	if ((u[0] & 0xe0) == 0xc0 && (u[1] & 0xc0) == 0x80) { *cp = (uint32_t)(u[0] & 0x1f) << 6 | (u[1] & 0x3f); return 2; }
	if ((u[0] & 0xf0) == 0xe0 && (u[1] & 0xc0) == 0x80 && (u[2] & 0xc0) == 0x80) { *cp = (uint32_t)(u[0] & 0x0f) << 12 | (uint32_t)(u[1] & 0x3f) << 6 | (u[2] & 0x3f); return 3; }
	if ((u[0] & 0xf8) == 0xf0 && (u[1] & 0xc0) == 0x80 && (u[2] & 0xc0) == 0x80 && (u[3] & 0xc0) == 0x80) { *cp = (uint32_t)(u[0] & 7) << 18 | (uint32_t)(u[1] & 0x3f) << 12 | (uint32_t)(u[2] & 0x3f) << 6 | (u[3] & 0x3f); return 4; }
	*cp = 0xfffd; return 1;
}
int utf8_enc(uint32_t c, char *o) {
	if (c < 0x80) { o[0] = (char)c; return 1; }
	if (c < 0x800) { o[0] = (char)(0xc0 | c >> 6); o[1] = (char)(0x80 | (c & 0x3f)); return 2; }
	if (c < 0x10000) { o[0] = (char)(0xe0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 0x3f)); o[2] = (char)(0x80 | (c & 0x3f)); return 3; }
	o[0] = (char)(0xf0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 0x3f)); o[2] = (char)(0x80 | (c >> 6 & 0x3f)); o[3] = (char)(0x80 | (c & 0x3f)); return 4;
}
int cps_from_utf8(const char *s, uint32_t *out, int max) {
	int n = 0; while (*s && n < max) { uint32_t c; int k = utf8_dec(s, &c); if (!k) break; out[n++] = c; s += k; }
	return n;
}
void cps_to_utf8(const uint32_t *c, int n, char *out, size_t cap) {
	size_t o = 0; for (int i = 0; i < n; i++) { char b[4]; int k = utf8_enc(c[i], b); if (o + (size_t)k >= cap) break; memcpy(out + o, b, (size_t)k); o += (size_t)k; }
	if (cap) out[o] = 0;
}
static void init(void) {
	if (ready) return;
	for (int v = 0; v < 24; v++) { const char *s = VT[v]; for (int t = 0; t < 6; t++) s += utf8_dec(s, &V[v][t]); }
	ready = 1;
}
/* vowel lookup: variant 0..11, tone 0..5, upper */
static int vowel(uint32_t c, int *var, int *tone, int *up) {
	init();
	for (int v = 0; v < 24; v++) for (int t = 0; t < 6; t++) if (V[v][t] == c) { if (var) *var = v % 12; if (tone) *tone = t; if (up) *up = v >= 12; return 1; }
	return 0;
}
static uint32_t make(int var, int tone, int up) { init(); return V[var + (up ? 12 : 0)][tone]; }
static int lower_ascii(uint32_t c) { return c >= 'A' && c <= 'Z' ? (int)(c + 32) : (int)c; }
static int is_letter(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == 0x111 || c == 0x110 || vowel(c, 0, 0, 0); }
static int with_mark(int var, int mark) {   /* same base letter, another mark; -1 when impossible */
	for (int v = 0; v < 12; v++) if (BASE[v] == BASE[var] && MARK[v] == mark) return v;
	return -1;
}

/* the vowel cluster of word w[0..n): first index and length; u after q and
   i after g belong to the consonant when another vowel follows */
static int cluster(const uint32_t *w, int n, int *start) {
	int s = -1, e = -1;
	for (int i = n - 1; i >= 0; i--) {
		if (vowel(w[i], 0, 0, 0)) { if (e < 0) e = i; s = i; }
		else if (e >= 0) break;
	}
	if (s < 0) return 0;
	if (e > s && s > 0) {
		int var; vowel(w[s], &var, 0, 0); int prev = lower_ascii(w[s - 1]);
		if ((var == 9 && prev == 'q') || (var == 5 && prev == 'g')) s++;
	}
	*start = s; return e - s + 1;
}
static int valid_tail(const uint32_t *w, int from, int n) {
	char t[4] = {0}; int k = n - from; if (k > 2) return 0;
	for (int i = 0; i < k; i++) { int c = lower_ascii(w[from + i]); if (c < 'a' || c > 'z') return 0; t[i] = (char)c; }
	static const char *ok[] = {"", "c", "ch", "m", "n", "ng", "nh", "p", "t"};
	for (unsigned i = 0; i < sizeof ok / sizeof *ok; i++) if (!strcmp(t, ok[i])) return 1;
	return 0;
}
static int tone_target(const uint32_t *w, int n) {
	int s, len = cluster(w, n, &s); if (!len) return -1;
	int horn_o = -1, marked = -1;
	for (int i = s; i < s + len; i++) { int var; vowel(w[i], &var, 0, 0); if (MARK[var]) marked = i; if (var == 8) horn_o = i; }
	if (horn_o >= 0) return horn_o;
	if (marked >= 0) return marked;
	if (len == 1) return s;
	if (len >= 3) return s + 1;
	return s + len < n ? s + 1 : s;   /* hoàn but hòa, tuần but tùy */
}
static int word_tone(const uint32_t *w, int n) {
	for (int i = 0; i < n; i++) { int t; if (vowel(w[i], 0, &t, 0) && t) return t; }
	return 0;
}
static void set_tone(uint32_t *w, int n, int tone) {
	int at = tone_target(w, n);
	for (int i = 0; i < n; i++) { int var, t, up; if (vowel(w[i], &var, &t, &up)) w[i] = make(var, i == at ? tone : 0, up); }
}

static int insert(Telex *x, uint32_t c) {
	if (x->n >= TELEX_MAX) return 0;
	memmove(x->c + x->cur + 1, x->c + x->cur, sizeof *x->c * (size_t)(x->n - x->cur));
	x->c[x->cur++] = c; x->n++; return 1;
}
void telex_backspace(Telex *x) {
	if (x->cur <= 0) return;
	memmove(x->c + x->cur - 1, x->c + x->cur, sizeof *x->c * (size_t)(x->n - x->cur));
	x->cur--; x->n--; x->w_at = -1;
}
void telex_set(Telex *x, const char *utf8) { x->n = cps_from_utf8(utf8, x->c, TELEX_MAX); x->cur = x->n; x->w_at = -1; }
void telex_get(const Telex *x, char *out, size_t cap) { cps_to_utf8(x->c, x->n, out, cap); }

void telex_type(Telex *x, uint32_t key) {
	int ws = x->cur; while (ws > 0 && is_letter(x->c[ws - 1])) ws--;
	uint32_t *w = x->c + ws; int n = x->cur - ws, k = lower_ascii(key), up = key >= 'A' && key <= 'Z';
	int w_at = x->w_at; x->w_at = -1;
	if (!x->on || key > 0x7f || !is_letter(key)) { insert(x, key); return; }
	if (strchr("sfrxjz", k) && k) {
		int tone = k == 's' ? 1 : k == 'f' ? 2 : k == 'r' ? 3 : k == 'x' ? 4 : k == 'j' ? 5 : 0;
		int s, len = cluster(w, n, &s), at = tone_target(w, n);
		if (len && valid_tail(w, s + len, n)) {
			int cur_t = 0; vowel(w[at], 0, &cur_t, 0);
			if (k == 'z') { if (word_tone(w, n)) { set_tone(w, n, 0); return; } }
			else if (cur_t == tone) { set_tone(w, n, 0); insert(x, key); return; }   /* ss: undo, type s */
			else { set_tone(w, n, tone); return; }
		}
		insert(x, key); return;
	}
	if (k == 'a' || k == 'e' || k == 'o') {
		int s, len = cluster(w, n, &s);
		for (int i = s + len - 1; len && i >= s; i--) {
			int var, t, u; vowel(w[i], &var, &t, &u); if (BASE[var] != k) continue;
			if (MARK[var] == 1) { w[i] = make(with_mark(var, 0), t, u); insert(x, key); return; }   /* aaa → aa */
			w[i] = make(with_mark(var, 1), t, u); { int tt = word_tone(w, n); if (tt) set_tone(w, n, tt); } return;
		}
		insert(x, key); { int tt = word_tone(w, n + 1); if (tt) set_tone(w, n + 1, tt); } return;
	}
	if (k == 'w') {
		/* ww: the ư that a lone w produced turns back into w */
		if (w_at >= 0 && w_at == x->cur - 1) { int var, t, u; if (vowel(x->c[w_at], &var, &t, &u) && var == 10) { x->c[w_at] = up ? 'W' : 'w'; return; } }
		int s, len = cluster(w, n, &s);
		if (len) {
			for (int i = s; i + 1 < s + len; i++) {   /* uo → ươ together */
				int a, b, ta, tb, ua, ub; vowel(w[i], &a, &ta, &ua); vowel(w[i + 1], &b, &tb, &ub);
				if ((a == 9 || a == 10) && (b == 6 || b == 7 || b == 8)) {
					if (a == 10 && b == 8) { w[i] = make(9, ta, ua); w[i + 1] = make(6, tb, ub); insert(x, key); return; }
					w[i] = make(10, ta, ua); w[i + 1] = make(8, tb, ub); { int tt = word_tone(w, n); if (tt) set_tone(w, n, tt); } return;
				}
			}
			for (int i = s + len - 1; i >= s; i--) {
				int var, t, u; vowel(w[i], &var, &t, &u); int base = BASE[var];
				if (base != 'a' && base != 'o' && base != 'u') continue;
				int want = base == 'a' ? 2 : 3;
				if (MARK[var] == want) { w[i] = make(with_mark(var, 0), t, u); insert(x, key); return; }
				w[i] = make(with_mark(var, want), t, u); { int tt = word_tone(w, n); if (tt) set_tone(w, n, tt); } return;
			}
			insert(x, key); return;
		}
		if (insert(x, make(10, 0, up))) x->w_at = x->cur - 1;   /* lone w → ư */
		return;
	}
	if (k == 'd') {
		if (n && (w[0] == 'd' || w[0] == 'D')) { w[0] = w[0] == 'D' ? 0x110 : 0x111; return; }
		if (n && (w[0] == 0x111 || w[0] == 0x110)) { w[0] = w[0] == 0x110 ? 'D' : 'd'; insert(x, key); return; }
	}
	insert(x, key);
	{ int tt = word_tone(w, n + 1); if (tt) set_tone(w, n + 1, tt); }
}
