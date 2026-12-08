/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — SDL2 platform layer for TrimUI Brick / Brick Pro (tg5040) and
 * Smart Pro S (tg5050, 1280x720) on NX Redux. Input numbers follow NX Redux's platform.h
 * for both: face, shoulder and SELECT/START/MENU indices match; the Smart Pro S sends
 * volume and HOME as keys and its left stick as axes 0/1. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SDL_Window *win; static SDL_Renderer *ren; static SDL_Joystick *joy; static int W, H;
struct PTex { SDL_Texture *t; Canvas *src; int sx, sy, w, h; bool lost; struct PTex *next; };
static struct PTex *all; static SDL_BlendMode PM; static bool pm_ok;
enum { JOY_A = 1, JOY_B = 0, JOY_X = 3, JOY_Y = 2, JOY_L1 = 4, JOY_R1 = 5, JOY_SELECT = 6, JOY_START = 7, JOY_MENU = 8, JOY_MINUS = 13, JOY_PLUS = 14, JOY_HOME = 15 };

static int open_video(void) {
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
	if (SDL_InitSubSystem(SDL_INIT_VIDEO)) { fprintf(stderr, "Desk: SDL video: %s\n", SDL_GetError()); return -1; }
	SDL_ShowCursor(0);
	win = SDL_CreateWindow("NXT Retro Desk", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H, SDL_WINDOW_SHOWN | (getenv("NXT_DESK_WINDOWED") ? 0 : SDL_WINDOW_FULLSCREEN));
	if (!win) return -1;
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
	if (!ren) return -1;
	PM = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD, SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
	SDL_Texture *probe = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 4, 4);
	pm_ok = probe && SDL_SetTextureBlendMode(probe, PM) == 0; if (probe) SDL_DestroyTexture(probe);
	for (PTex *t = all; t; t = t->next) t->lost = true;
	return 0;
}
static void open_input(void) {
	SDL_InitSubSystem(SDL_INIT_JOYSTICK);
	SDL_JoystickEventState(SDL_ENABLE);
	if (SDL_NumJoysticks() > 0) joy = SDL_JoystickOpen(0);
}
int plat_init(int *w, int *h) {
	W = *w; H = *h;
	if (SDL_Init(SDL_INIT_EVENTS)) return -1;
	if (open_video()) return -1;
	SDL_GetRendererOutputSize(ren, &W, &H);
	if (W < 640 || H < 480) { W = *w; H = *h; }
	*w = W; *h = H;
	SDL_RendererInfo info;if(!SDL_GetRendererInfo(ren,&info))fprintf(stderr,"Desk: renderer=%s accelerated=%d output=%dx%d\n",info.name,!!(info.flags&SDL_RENDERER_ACCELERATED),W,H);
	open_input();
	return 0;
}
/* ---------- textures (premultiplied ARGB, linear filtering) ---------- */
PTex *tex_new(int w, int h) { PTex *t = calloc(1, sizeof *t); if (!t) return NULL; t->w = w; t->h = h; t->lost = true; t->next = all; all = t; return t; }
void tex_free(PTex *t) {
	if (!t) return; for (PTex **p = &all; *p; p = &(*p)->next) if (*p == t) { *p = t->next; break; }
	if (t->t) SDL_DestroyTexture(t->t); cv_free(t->src); free(t);
}
int tex_w(const PTex *t) { return t ? t->w : 0; } int tex_h(const PTex *t) { return t ? t->h : 0; }
static void put_pixels(PTex *t) {
	if (!ren || !t->src) return;
	if (!t->t) { t->t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, t->w, t->h); if (!t->t) return; SDL_SetTextureBlendMode(t->t, pm_ok ? PM : SDL_BLENDMODE_BLEND); }
	SDL_Rect r = {0, 0, t->w, t->h};
	SDL_UpdateTexture(t->t, &r, t->src->p + t->sy * t->src->w + t->sx, t->src->w * 4);
	t->lost = false;
}
void tex_upload(PTex *t, const Canvas *c, int x, int y) { if (!t || !c) return; if(!t->src)t->src=cv_new(t->w,t->h);if(!t->src)return;for(int j=0;j<t->h;j++)memcpy(t->src->p+j*t->w,c->p+(y+j)*c->w+x,t->w*4);t->sx=0;t->sy=0;put_pixels(t); }
void plat_begin(void) { if (!ren) return; SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); }
void plat_draw(PTex *t, float dx, float dy, float dw, float dh, float alpha, float angle, uint32_t mod) {
	if (!t || !ren || alpha <= 0.002f) return;
	if (t->lost || !t->t) put_pixels(t); if (!t->t) return;
	if (alpha > 1) alpha = 1;
	int a = (int)(alpha * 255 + .5f);
	/* premultiplied: colour modulation carries the alpha too */
	SDL_SetTextureColorMod(t->t, (Uint8)(R_(mod) * a / 255), (Uint8)(G_(mod) * a / 255), (Uint8)(B_(mod) * a / 255));
	SDL_SetTextureAlphaMod(t->t, (Uint8)a);
	SDL_FRect d = {dx, dy, dw, dh};
	if (angle != 0) SDL_RenderCopyExF(ren, t->t, NULL, &d, angle, NULL, SDL_FLIP_NONE); else SDL_RenderCopyF(ren, t->t, NULL, &d);
}
void plat_fill(float x, float y, float w, float h, uint32_t col) {
	if (!ren || !A_(col)) return;
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, R_(col), G_(col), B_(col), A_(col));
	SDL_FRect r = {x, y, w, h}; SDL_RenderFillRectF(ren, &r);
}
void plat_end(void) { if (ren) SDL_RenderPresent(ren); }

/* key repeat for held directions */
static Key held; static uint32_t held_t, rep_t; static int hat_prev;
static Key pend[16]; static int pn;
static void q(Key k) { if (pn < 16) pend[pn++] = k; }
static Key map_btn(int b) {
	switch (b) {
		case JOY_A: return K_A; case JOY_B: return K_B; case JOY_X: return K_X; case JOY_Y: return K_Y; case JOY_L1: return K_L1; case JOY_R1: return K_R1;
		case JOY_SELECT: return K_SELECT; case JOY_START: return K_START; case JOY_MENU: return K_MENU; case JOY_HOME: return K_HOME; case JOY_PLUS: return K_VOLUP; case JOY_MINUS: return K_VOLDN;
	}
	return K_NONE;
}
static Key map_key(SDL_Keycode k) {
	switch (k) {
		case SDLK_UP: return K_UP; case SDLK_DOWN: return K_DOWN; case SDLK_LEFT: return K_LEFT; case SDLK_RIGHT: return K_RIGHT;
		case SDLK_RETURN: case SDLK_SPACE: return K_A; case SDLK_BACKSPACE: return K_B; case SDLK_ESCAPE: case SDLK_HOME: case SDLK_AC_HOME: return K_HOME; case SDLK_x: return K_X; case SDLK_y: return K_Y;
		case SDLK_q: return K_L1; case SDLK_e: return K_R1; case SDLK_TAB: return K_SELECT; case SDLK_s: return K_START; case SDLK_m: return K_MENU; case SDLK_h: return K_HOME;
		case SDLK_POWER: return K_POWER;
		case SDLK_VOLUMEUP: return K_VOLUP; case SDLK_VOLUMEDOWN: return K_VOLDN;   /* Smart Pro S: volume arrives as keys */
	}
	return K_NONE;
}
static void dir(Key k, bool down) { if (down) { q(k); held = k; held_t = SDL_GetTicks(); rep_t = held_t + 380; } else if (held == k) held = K_NONE; }
Key plat_poll(bool *down) {
	*down = true;
	static bool osd_up; static uint32_t osd_closed;
	bool osd_now=access("/tmp/trimui_osd/osdd_show_up",F_OK)==0;
	if(osd_up&&!osd_now){osd_closed=SDL_GetTicks()+180;held=K_NONE;pn=0;}osd_up=osd_now;
	if (!pn) {
		SDL_Event e;
		while (SDL_PollEvent(&e)) {
			switch (e.type) {
				case SDL_QUIT: q(K_QUIT); break;
				case SDL_JOYBUTTONDOWN: { Key k = map_btn(e.jbutton.button); if (k == K_SELECT) S.shift = true; if (k) q(k); break; }
				case SDL_JOYBUTTONUP: if (map_btn(e.jbutton.button) == K_SELECT) S.shift = false; break;
				case SDL_JOYHATMOTION: {
					int v = e.jhat.value, ch = v ^ hat_prev; hat_prev = v;
					if (ch & SDL_HAT_UP) dir(K_UP, v & SDL_HAT_UP); if (ch & SDL_HAT_DOWN) dir(K_DOWN, v & SDL_HAT_DOWN);
					if (ch & SDL_HAT_LEFT) dir(K_LEFT, v & SDL_HAT_LEFT); if (ch & SDL_HAT_RIGHT) dir(K_RIGHT, v & SDL_HAT_RIGHT);
					break;
				}
				case SDL_JOYAXISMOTION: {
					static int ax[2]; if (e.jaxis.axis > 1) break; int s = e.jaxis.value > 16000 ? 1 : e.jaxis.value < -16000 ? -1 : 0;
					if (s != ax[e.jaxis.axis]) { Key neg = e.jaxis.axis ? K_UP : K_LEFT, pos = e.jaxis.axis ? K_DOWN : K_RIGHT; if (ax[e.jaxis.axis]) dir(ax[e.jaxis.axis] < 0 ? neg : pos, false); if (s) dir(s < 0 ? neg : pos, true); ax[e.jaxis.axis] = s; }
					break;
				}
				case SDL_KEYDOWN: if (!e.key.repeat) { Key k = map_key(e.key.keysym.sym); if (k == K_SELECT) S.shift = true; if (k >= K_UP && k <= K_RIGHT) dir(k, true); else if (k) q(k); } break;
				case SDL_KEYUP: { Key k = map_key(e.key.keysym.sym); if (k == K_SELECT) S.shift = false; if (k >= K_UP && k <= K_RIGHT) dir(k, false); break; }
			}
		}
		uint32_t n = SDL_GetTicks();
		if (held && (int32_t)(n - rep_t) >= 0) { q(held); rep_t = n + 110; }
	}
	if (!pn) return K_NONE;
	Key k = pend[0]; pn--; for (int i = 0; i < pn; i++) pend[i] = pend[i + 1];
	if(osd_up || (int32_t)(SDL_GetTicks()-osd_closed)<0)return K_NONE;
	return k;
}
void plat_release(void) {
	if (ren) { SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); SDL_RenderPresent(ren); }
	if (joy) { SDL_JoystickClose(joy); joy = NULL; }
	SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
	for (PTex *t = all; t; t = t->next) { if (t->t) SDL_DestroyTexture(t->t); t->t = NULL; t->lost = true; }
	if (ren) SDL_DestroyRenderer(ren); if (win) SDL_DestroyWindow(win);
	ren = NULL; win = NULL;
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
	held = K_NONE; pn = 0; hat_prev = 0; S.shift = false;
}
int plat_reclaim(void) {
	if (open_video()) return -1;
	open_input(); SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	return 0;
}
void plat_quit(void) { plat_release(); SDL_Quit(); }
