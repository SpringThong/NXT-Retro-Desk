/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — the eight themes of the approved demo. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"

#define RGBA(r, g, b, a) ((uint32_t)(((uint32_t)(int)((a) * 255 + .5) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define W(a) RGBA(255, 255, 255, a)
#define K(a) RGBA(0, 0, 0, a)
const char *THEME_NAMES[] = {"Tối giản sáng", "Tối giản tối", "Tối giản tự động", "Neon Cyber", "Kính bạc hà", "CRT hổ phách", "Carbon đỏ", "Synthwave"};
const int THEME_N = 8;

/* order: paper, dark, (auto), neon, mint, retro, carbon, sunset */
const Theme THEMES[] = {
	{"paper", "Tối giản sáng", 1, 0xffff5a36, 0xff2f6fed, 0xffffffff, 0xff15181a, 0x9915181a, 0xbdffffff, K(.07), K(.06), K(.10), K(.10), 0xffc77700, 0xffd62828, 0xffeceeea,
		2.2f, F_UI, F_UI, 200, 0, 0,
		{1.15f, .85f, 0, 0, 0}, {1.08f, .9f, 0, 0, 0}, {1.04f, 1.15f, 0, 0, 0}, 1.6f,
		W(.5), W(.28), W(.4), .4f, .4f, W(.55),
		W(.3), W(.1), W(.7), W(.5), W(.95), W(.55), W(1), W(.3), RGBA(30, 40, 50, .18), 0, 0},
	{"dark", "Tối giản tối", 1, 0xffff7a50, 0xff5ac8fa, 0xffffffff, 0xfff5f5f7, RGBA(245, 245, 247, .62), RGBA(28, 28, 30, .6), W(.12), W(.09), W(.15), W(.15), 0xffffb340, 0xffff5f57, 0xff0c0c0e,
		2.2f, F_UI, F_UI, 200, 0, 0,
		{.5f, 1.3f, 0, 0, 0}, {.62f, 1.1f, 0, 0, 0}, {.66f, 1.2f, 0, 0, 0}, 1.6f,
		K(.4), K(.1), K(.42), .4f, .4f, K(.42),
		W(.11), W(.03), RGBA(44, 44, 48, .66), RGBA(28, 28, 30, .55), W(.55), W(.16), W(.6), W(.08), K(.45), 0, 0},
	{"neon", "Neon Cyber", 0, 0xff22e5ff, 0xffff3fd2, 0xff001318, 0xffe8f8ff, RGBA(200, 236, 255, .62), RGBA(5, 8, 22, .62), RGBA(34, 229, 255, .26), RGBA(34, 229, 255, .08), RGBA(34, 229, 255, .13), RGBA(34, 229, 255, .2), 0xfff6b84b, 0xffff6b6b, 0xff05060b,
		.5f, F_TECH, F_NUM, 500, 1, 0xff22e5ff,
		{.32f, 1.6f, 175, 0, 0}, {.5f, 1.3f, 0, 0, 0}, {1, 1, 0, 0, 0}, 1.0f,
		RGBA(10, 0, 30, .5), RGBA(10, 0, 30, 0), RGBA(40, 0, 50, .45), .26f, .66f, K(.42), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
	{"mint", "Kính bạc hà", 0, 0xff7fe0c3, 0xff86c8ff, 0xff0b1512, 0xfff2eee6, RGBA(242, 238, 230, .64), RGBA(13, 18, 21, .56), W(.09), W(.07), W(.11), W(.16), 0xfff6b84b, 0xffff6b6b, 0xff0d1114,
		1.8f, F_UI, F_UI, 250, 0, 0,
		{.42f, 1.1f, 0, 0, 0}, {.7f, 1.05f, 0, 0, 0}, {1, 1, 0, 0, 0}, 1.1f,
		K(.38), K(0), K(.42), .24f, .7f, K(.42), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
	{"retro", "CRT hổ phách", 0, 0xffffb000, 0xffff7a00, 0xff160d00, 0xffffcd6b, RGBA(255, 190, 80, .62), RGBA(24, 14, 0, .58), RGBA(255, 176, 0, .3), RGBA(255, 176, 0, .08), RGBA(255, 176, 0, .14), RGBA(255, 176, 0, .2), 0xffffe066, 0xffff5a2a, 0xff0e0b06,
		.3f, F_UI, F_PIXEL, 400, 1, 0xffffb000,
		{.3f, 2.6f, -12, 1, 1}, {.5f, 2.4f, -12, 1, 1}, {1, 1, 0, 0, 0}, .9f,
		K(.25), K(0), K(.55), .3f, .6f, K(.42), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2},
	{"carbon", "Carbon đỏ", 0, 0xffff2d3d, 0xffff8a00, 0xffffffff, 0xfff6f6f6, RGBA(246, 246, 246, .6), RGBA(14, 14, 16, .74), W(.1), W(.06), W(.1), RGBA(255, 45, 61, .28), 0xfff6b84b, 0xffff6b6b, 0xff0a0a0b,
		0.0f, F_NUM, F_NUMI, 600, 0, 0,
		{.3f, .4f, 0, 0, 0}, {.55f, .7f, 0, 0, 0}, {1, 1, 0, 0, 0}, 1.0f,
		K(.5), K(0), RGBA(60, 0, 5, .45), .25f, .7f, K(.42), 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0},
	{"sunset", "Synthwave", 0, 0xffff6fb5, 0xffffd166, 0xff2a0a24, 0xfffff1f8, RGBA(255, 226, 242, .68), RGBA(42, 10, 52, .48), RGBA(255, 111, 181, .28), RGBA(255, 111, 181, .1), W(.14), RGBA(255, 111, 181, .25), 0xfff6b84b, 0xffff6b6b, 0xff12061a,
		2.6f, F_UI, F_UI, 200, 1, 0xffff6fb5,
		{.5f, 1.4f, 0, 0, 0}, {.78f, 1.3f, 0, 0, 0}, {1, 1, 0, 0, 0}, 1.1f,
		RGBA(70, 10, 110, .55), RGBA(255, 90, 140, .12), RGBA(30, 0, 50, .55), .55f, .56f, K(.42), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3},
};
/* settings index → THEMES index (index 2 = automatic light/dark) */
static const int MAP[] = {0, 1, -1, 2, 3, 4, 5, 6};
static const Theme *cur = &THEMES[0];
const Theme *T(void) { return cur; }
void theme_apply(void) {
	int i = ST.th < 0 || ST.th >= THEME_N ? 0 : ST.th, m = MAP[i];
	if (m < 0) { time_t t = time(NULL); struct tm lt; localtime_r(&t, &lt); m = lt.tm_hour >= 6 && lt.tm_hour < 18 ? 0 : 1; }
	cur = &THEMES[m];
	S.bg_key[0] = 0; dirty();
}
