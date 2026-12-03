/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — FreeType text with variable-font weights and a glyph cache.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "font.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* F__N themed faces, then fallbacks for Chinese / Japanese / Korean, Thai and symbols */
#define NF (F__N + 3)
static const char *FILES[NF] = {"ui.ttf", "serif.ttf", "tech.ttf", "num.ttf", "num-italic.ttf", "pixel.otf", "cjk.ttc", "thai.ttf", "symbols.ttf"};
static FT_Library lib;
static FT_Face face[NF];
static int cur_size[NF], cur_wght[NF];

typedef struct Glyph { struct Glyph *next; uint32_t key[4]; int w, h, left, top; float adv; uint8_t *bm; } Glyph;
#define NB 4096
static Glyph *table[NB];
static size_t cache_bytes;

int font_init(const char *dir) {
	if (FT_Init_FreeType(&lib)) return -1;
	char path[512];
	for (int i = 0; i < NF; i++) {
		snprintf(path, sizeof path, "%s/%s", dir, FILES[i]);
		if (FT_New_Face(lib, path, 0, &face[i])) { face[i] = NULL; fprintf(stderr, "font: cannot open %s\n", path); }
	}
	return face[F_UI] ? 0 : -1;
}

static void clear_cache(void) {
	for (int i = 0; i < NB; i++) { Glyph *g = table[i]; while (g) { Glyph *n = g->next; free(g->bm); free(g); g = n; } table[i] = NULL; }
	cache_bytes = 0;
}

static void set_style(int fi, int size26, int wght) {
	FT_Face f = face[fi];
	if (cur_size[fi] != size26) { FT_Set_Char_Size(f, 0, size26, 72, 72); cur_size[fi] = size26; cur_wght[fi] = -1; }
	if (cur_wght[fi] == wght) return;
	cur_wght[fi] = wght;
	if (!FT_HAS_MULTIPLE_MASTERS(f)) return;
	FT_MM_Var *mm; if (FT_Get_MM_Var(f, &mm)) return;
	FT_Fixed co[8]; unsigned n = mm->num_axis > 8 ? 8 : mm->num_axis;
	for (unsigned a = 0; a < n; a++) {
		FT_Var_Axis *ax = &mm->axis[a]; FT_Fixed v = ax->def;
		if (ax->tag == FT_MAKE_TAG('w', 'g', 'h', 't')) v = (FT_Fixed)wght << 16;
		if (ax->tag == FT_MAKE_TAG('o', 'p', 's', 'z')) v = (FT_Fixed)((size26 / 64.f) * .75f * 65536);
		if (ax->tag == FT_MAKE_TAG('W', 'O', 'N', 'K')) v = 0;
		if (v < ax->minimum) v = ax->minimum; if (v > ax->maximum) v = ax->maximum;
		co[a] = v;
	}
	FT_Set_Var_Design_Coordinates(f, n, co);
	FT_Done_MM_Var(lib, mm);
}

static Glyph *glyph(int fi, int size26, int wght, uint32_t cp) {
	int use = fi; FT_UInt gi = face[fi] ? FT_Get_Char_Index(face[fi], cp) : 0;
	if (!gi && fi != F_UI && face[F_UI]) { use = F_UI; gi = FT_Get_Char_Index(face[F_UI], cp); }
	for (int k = F__N; !gi && k < NF; k++) if (face[k]) { gi = FT_Get_Char_Index(face[k], cp); if (gi) use = k; }
	if (!gi && face[F_PIXEL]) { use = F_PIXEL; gi = FT_Get_Char_Index(face[F_PIXEL], cp); }
	uint32_t key[4] = {(uint32_t)use, (uint32_t)size26, (uint32_t)wght, gi};
	uint32_t h = (key[0] * 73856093u ^ key[1] * 19349663u ^ key[2] * 83492791u ^ gi * 2654435761u) % NB;
	for (Glyph *g = table[h]; g; g = g->next) if (!memcmp(g->key, key, sizeof key)) return g;
	if (cache_bytes > 24u << 20) clear_cache();
	FT_Face f = face[use]; if (!f) return NULL;
	set_style(use, size26, wght);
	if (FT_Load_Glyph(f, gi, FT_LOAD_TARGET_LIGHT | FT_LOAD_NO_BITMAP)) return NULL;
	FT_GlyphSlot s = f->glyph; float extra = 0;
	if (!FT_HAS_MULTIPLE_MASTERS(f) && wght >= 560 && s->format == FT_GLYPH_FORMAT_OUTLINE) {
		FT_Pos str = (FT_Pos)(size26 * (wght >= 680 ? .045f : .03f));
		FT_Outline_Embolden(&s->outline, str); extra = str / 64.f;
	}
	if (FT_Render_Glyph(s, FT_RENDER_MODE_NORMAL)) return NULL;
	Glyph *g = calloc(1, sizeof *g); if (!g) return NULL;
	memcpy(g->key, key, sizeof key);
	g->w = s->bitmap.width; g->h = s->bitmap.rows; g->left = s->bitmap_left; g->top = s->bitmap_top; g->adv = s->advance.x / 64.f + extra;
	if (g->w && g->h) {
		g->bm = malloc((size_t)g->w * g->h);
		for (int y = 0; y < g->h; y++) memcpy(g->bm + y * g->w, s->bitmap.buffer + y * s->bitmap.pitch, g->w);
		cache_bytes += (size_t)g->w * g->h;
	}
	g->next = table[h]; table[h] = g;
	return g;
}

static uint32_t utf8(const char **s) {
	const unsigned char *p = (const unsigned char *)*s; uint32_t c = *p++;
	if (c >= 0xf0 && p[0] && p[1] && p[2]) { c = (c & 7) << 18 | (p[0] & 63) << 12 | (p[1] & 63) << 6 | (p[2] & 63); p += 3; }
	else if (c >= 0xe0 && p[0] && p[1]) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
	else if (c >= 0xc0 && p[0]) { c = (c & 31) << 6 | (p[0] & 63); p += 1; }
	*s = (const char *)p; return c;
}

static int sz26(TStyle s) { int v = (int)(s.px * 64 + .5f); return v < 64 ? 64 : v; }
static float tab_w(TStyle s) { float m = 0; for (int d = '0'; d <= '9'; d++) { Glyph *g = glyph(s.f, sz26(s), s.wght, d); if (g && g->adv > m) m = g->adv; } return m; }
static float adv_of(TStyle s, uint32_t cp, float tw) {
	if ((s.flags & T_TAB) && cp >= '0' && cp <= '9') return tw;
	Glyph *g = glyph(s.f, sz26(s), s.wght, cp); return g ? g->adv : s.px * .3f;
}

float text_w(TStyle s, const char *str) {
	if (!str) return 0;
	float w = 0, tw = (s.flags & T_TAB) ? tab_w(s) : 0; int n = 0;
	while (*str) { uint32_t cp = utf8(&str); w += adv_of(s, cp, tw) + s.track * s.px; n++; }
	return n ? w - s.track * s.px : 0;
}
float font_ascent(TStyle s) { FT_Face f = face[s.f] ? face[s.f] : face[F_UI]; set_style(s.f, sz26(s), s.wght); return f->size->metrics.ascender / 64.f; }

static float draw_run(Canvas *c, TStyle s, float x, float base, uint32_t col, const char *str, const char *end) {
	float tw = (s.flags & T_TAB) ? tab_w(s) : 0, pen = x;
	while (*str && (!end || str < end)) {
		uint32_t cp = utf8(&str); Glyph *g = glyph(s.f, sz26(s), s.wght, cp); if (!g) continue;
		float a = adv_of(s, cp, tw), off = ((s.flags & T_TAB) && cp >= '0' && cp <= '9') ? (tw - g->adv) * .5f : 0;
		if (g->bm) g_blit_mask(c, g->bm, g->w, g->h, (int)lroundf(pen + off + g->left), (int)lroundf(base - g->top), col);
		pen += a + s.track * s.px;
	}
	return pen - x;
}

static float baseline(TStyle s, float y) {
	FT_Face f = face[s.f] ? face[s.f] : face[F_UI]; set_style(s.f, sz26(s), s.wght);
	float asc = f->size->metrics.ascender / 64.f, desc = -f->size->metrics.descender / 64.f, lh = (s.lh > 0 ? s.lh : 1.35f) * s.px;
	return y + (lh - (asc + desc)) * .5f + asc;
}

float text_base(TStyle s, float y) { return baseline(s, y); }
float top_for_base(TStyle s, float base) { return base - (baseline(s, 0)); }
float text_draw(Canvas *c, TStyle s, float x, float y, float maxw, uint32_t col, const char *str) {
	if (!str || !*str || !A_(col)) return 0;
	float w = text_w(s, str), base = baseline(s, y);
	if (maxw > 0 && w > maxw) {
		float ell = text_w(s, "…"); const char *p = str, *cut = str; float acc = 0, tw = (s.flags & T_TAB) ? tab_w(s) : 0;
		while (*p) { const char *q = p; uint32_t cp = utf8(&q); float a = adv_of(s, cp, tw) + s.track * s.px; if (acc + a + ell > maxw) break; acc += a; p = q; cut = p; }
		float ax = (s.flags & T_RIGHT) ? x - (acc + ell) : (s.flags & T_CENTER) ? x - (acc + ell) * .5f : x;
		float d = draw_run(c, s, ax, base, col, str, cut);
		draw_run(c, s, ax + d, base, col, "…", NULL);
		return acc + ell;
	}
	float ax = (s.flags & T_RIGHT) ? x - w : (s.flags & T_CENTER) ? x - w * .5f : x;
	draw_run(c, s, ax, base, col, str, NULL);
	return w;
}

float text_wrap(Canvas *c, TStyle s, float x, float y, float w, int lines, uint32_t col, const char *str) {
	float lh = (s.lh > 0 ? s.lh : 1.35f) * s.px; int line = 0; char buf[1024];
	const char *p = str;
	while (*p && line < lines) {
		const char *start = p, *lastsp = NULL, *q = p;
		while (*q) {
			const char *n = q; utf8(&n);
			size_t len = (size_t)(n - start); if (len >= sizeof buf) break;
			memcpy(buf, start, len); buf[len] = 0;
			if (text_w(s, buf) > w && lastsp) break;
			if (*q == ' ') lastsp = q;
			q = n;
		}
		const char *end = *q ? (lastsp ? lastsp : q) : q;
		size_t len = (size_t)(end - start); if (len >= sizeof buf) len = sizeof buf - 1;
		memcpy(buf, start, len); buf[len] = 0;
		int last = line == lines - 1 && *end;
		if (last) { size_t rl = strlen(start); if (rl >= sizeof buf) rl = sizeof buf - 1; memcpy(buf, start, rl); buf[rl] = 0; }
		text_draw(c, s, x, y + line * lh, last ? w : 0, col, buf);
		line++; p = end; while (*p == ' ') p++;
	}
	return line * lh;
}

void font_trim(void){clear_cache();}
