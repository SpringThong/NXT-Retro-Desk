/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — shared widgets, chrome and overlays (mirrors the demo CSS).
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

TStyle sty(FontId f, float cq, int w) { TStyle s = {f, U(cq), w, 0, 0, 1.35f}; return s; }
TStyle ui(float cq, int w) { return sty(T()->fu, cq, w); }
TStyle num(float cq) { TStyle s = sty(T()->fn, cq, T()->fnw); s.flags = T_TAB; s.lh = 1; return s; }
static int brick_bat=82,brick_chg;static uint32_t brick_bat_at;
static void brick_bat_read(void){if(brick_bat_at&&now_ms()-brick_bat_at<=15000)return;brick_bat_at=now_ms();FILE *f=fopen("/sys/class/power_supply/axp2202-battery/capacity","r");if(f){if(fscanf(f,"%d",&brick_bat)!=1)brick_bat=82;fclose(f);}f=fopen("/sys/class/power_supply/axp2202-battery/status","r");if(f){char s[24]={0};brick_chg=fgets(s,sizeof s,f)&&!strncmp(s,"Charging",8);fclose(f);}}
int brick_battery(void){brick_bat_read();return brick_bat;}
bool brick_charging(void){brick_bat_read();return brick_chg;}
float txt(TStyle s, float x, float y, float maxw, uint32_t col, const char *str) { return text_draw(S.cv, s, x, y, maxw, col, str); }
float txt_c(TStyle s, float cx, float y, uint32_t col, const char *str) { s.flags |= T_CENTER; return text_draw(S.cv, s, cx, y, 0, col, str); }
void icon(const char *n, float x, float y, float size, uint32_t col) { icon_draw(S.cv, n, x, y, size, col); }
float lb(float x, float y, float maxw, const char *t) { return txt(ui(1.85f, 400), x, y, maxw, T()->mut, t); }

void bignum(TStyle s, float x, float y, uint32_t col, const char *str) {
	const Theme *t = T();
	if (t->glow) {   /* text-shadow glow: draw into a mask, blur, tint */
		float w = text_w(s, str), h = s.px * (s.lh > 0 ? s.lh : 1.35f), pad = s.px * .35f;
		int cw = (int)(w + pad * 2) + 2, ch = (int)(h + pad * 2) + 2;
		float ox = (s.flags & T_RIGHT) ? x - w : (s.flags & T_CENTER) ? x - w / 2 : x;
		Canvas *m = cv_new(cw, ch);
		if (m) {
			TStyle s2 = s; s2.flags &= ~(T_RIGHT | T_CENTER);
			text_draw(m, s2, pad, pad, 0, 0xffffffff, str);
			g_blur(m, (int)(s.px * .08f) + 1);
			/* glow as a coverage mask: correct on the transparent UI layer */
			uint8_t *mk = malloc((size_t)cw * ch);
			if (mk) { for (int i = 0; i < cw * ch; i++) mk[i] = (uint8_t)R_(m->p[i]); g_blit_mask(S.cv, mk, cw, ch, (int)(ox - pad), (int)(y - pad), with_a(t->glowc, .75f)); free(mk); }
			cv_free(m);
		}
	}
	text_draw(S.cv, s, x, y, 0, col, str);
}

float numu_w(TStyle ns, const char *n, const char *u) {
	float w = text_w(ns, n); if (u && *u) { TStyle us = ui(ns.px / CQ * .5f, 400); w += ns.px * .125f + text_w(us, u); } return w;
}
float numu(TStyle ns, float x, float y, uint32_t col, const char *n, const char *u) {
	if (ns.flags & (T_RIGHT | T_CENTER)) { float w = numu_w(ns, n, u); x -= (ns.flags & T_RIGHT) ? w : w / 2; ns.flags &= ~(T_RIGHT | T_CENTER); }
	bignum(ns, x, y, col, n); float w = text_w(ns, n);
	if (u && *u) { TStyle us = ui(ns.px / CQ * .5f, 400); float b = text_base(ns, y), ux = x + w + ns.px * .125f; txt(us, ux, top_for_base(us, b), 0, T()->mut, u); w = ux - x + text_w(us, u); }
	return w;
}
float numu_fit(TStyle ns, float x, float y, float maxw, uint32_t col, const char *n, const char *u) {
	float w = numu_w(ns, n, u); if (w > maxw && w > 0) ns.px *= maxw / w;
	return numu(ns, x, y, col, n, u);
}
const char *f1s(float v, char *b) { snprintf(b, 16, "%.1f", v); char *d = strchr(b, '.'); if (d) *d = ','; return b; }
const char *hm(time_t t, char *b) { struct tm q; localtime_r(&t, &q); snprintf(b, 8, "%02d:%02d", q.tm_hour, q.tm_min); return b; }
const char *ago(time_t t, char *b) { long m = (long)((time(NULL) - t + 30) / 60); if (!t) snprintf(b, 16, "Có sẵn"); else if (m < 1) snprintf(b, 16, "vừa xong"); else if (m < 60) snprintf(b, 16, "%ld phút", m); else hm(t, b); return b; }
static void glass_box_raw(float x, float y, float w, float h, float r) {
	const Theme *t = T();
	if (t->glass && ST.glass) { g_glass(S.cv, bga, x, y, w, h, r, t->gl, t->gl2, 1, 1); g_rrect_rim(S.cv, x, y, w, h, r, 1, t->rim1, t->rim2); }
	else { g_rrect(S.cv, x, y, w, h, r, t->chip); g_rrect_stroke(S.cv, x, y, w, h, r, 1, t->bd); }
}

/* ---------- cards ---------- */
static void card_raw(float x, float y, float w, float h, float r, int strong) {
	const Theme *t = T(); Canvas *c = S.cv;
	if (t->cut) g_cut_corner(1), r = U(1.8f);
	if (t->glass && ST.glass) {
		g_shadow(c, x, y, w, h, r, U(strong ? 3 : 1.8f), U(strong ? 1.6f : .9f), t->gsh);
		g_glass(c, bga, x, y, w, h, r, strong ? t->gls1 : t->gl, strong ? t->gls2 : t->gl2, 1, 1);
		g_radial(c, x, y, w, h, r, x + w * .18f, y - h * .12f, w * 1.3f, h * .7f, t->spec2);
		g_rrect_rim(c, x, y, w, h, r, 1.2f, t->rim1, t->rim2);
	} else {
		uint32_t tint = strong ? mixc(t->card, 0xff000000, .3f) : t->card;
		if (strong && t->glass) tint = t->gls1;
		g_glass(c, S.bgb, x, y, w, h, r, tint, tint, 1, 1);
		g_rrect_stroke(c, x, y, w, h, r, 1, t->bd);
	}
	g_cut_corner(0);
}
static void card_paint(float x,float y,float w,float h,float r,int mode){
 if(mode==3){glass_box_raw(x,y,w,h,r);return;}
    if(mode==2)g_shadow(S.cv,x,y,w,h,r,U(T()->glass&&ST.glass?3.2f:2.4f),0,with_a(T()->ac,T()->glass&&ST.glass?.38f:.4f));
    card_raw(x,y,w,h,r,mode==1);
    if(mode==2)focus(x,y,w,h,r);
}
/* Cache the costly glass, shadow and rim rasterization, keeping text fully dynamic. */
extern int bg_gen,bg_visual_id;
static struct {Canvas *im;float x,y,w,h,r;int strong,gen,glass;const Theme *theme;uint32_t at;int bx,by;} cards[48];
static Canvas *card_scratch;static uint32_t card_clock;
static void card_impl(float x,float y,float w,float h,float r,int strong) {
    
    int slot=0;
    for(int i=0;i<48;i++) {
        if(cards[i].im&&cards[i].gen==bg_visual_id&&cards[i].theme==T()&&cards[i].glass==ST.glass&&cards[i].strong==strong&&cards[i].x==x&&cards[i].y==y&&cards[i].w==w&&cards[i].h==h&&cards[i].r==r){cards[i].at=++card_clock;g_blit_pm(S.cv,cards[i].im,cards[i].bx,cards[i].by);return;}
        if(!cards[i].im||cards[i].at<cards[slot].at)slot=i;
    }
    if(!card_scratch)card_scratch=cv_new(W_,H_);
    if(!card_scratch){card_paint(x,y,w,h,r,strong);return;}
    Canvas *dst=S.cv;S.cv=card_scratch;g_clear(card_scratch,0);card_paint(x,y,w,h,r,strong);S.cv=dst;
    int pad=(int)U(6)+2,bx=(int)fmaxf(0,x-pad),by=(int)fmaxf(0,y-pad),bw=(int)fminf(W_-bx,w+pad*2+2),bh=(int)fminf(H_-by,h+pad*2+2);
    Canvas *im=cv_new(bw,bh);if(!im){card_paint(x,y,w,h,r,strong);return;}
    for(int j=0;j<bh;j++)memcpy(im->p+j*bw,card_scratch->p+(by+j)*W_+bx,bw*4);
    cv_free(cards[slot].im);cards[slot]=(typeof(cards[0])){im,x,y,w,h,r,strong,bg_visual_id,ST.glass,T(),++card_clock,bx,by};g_blit_pm(dst,im,bx,by);
}
void glass_box(float x,float y,float w,float h,float r){card_impl(x,y,w,h,r,3);}
void card_focused(float x,float y,float w,float h,float r,bool selected){card_impl(x,y,w,h,r,selected?2:0);}
void card(float x, float y, float w, float h) { card_impl(x, y, w, h, U(T()->r), 0); }
void card_r(float x, float y, float w, float h, float r) { card_impl(x, y, w, h, r, 0); }
void card_strong(float x, float y, float w, float h, float r) { card_impl(x, y, w, h, r, 1); }

void focus(float x, float y, float w, float h, float r) {
	const Theme *t = T(); Canvas *c = S.cv;
	if (t->cut) { g_cut_corner(1); g_rrect_stroke(c, x, y, w, h, U(1.8f), U(.36f), t->ac); g_cut_corner(0); return; }
	float o = U(.2f);
	g_rrect_stroke(c, x - o - U(.8f), y - o - U(.8f), w + 2 * o + U(1.6f), h + 2 * o + U(1.6f), r + o + U(.8f), U(1.6f), with_a(t->ac, .12f));
	g_rrect_stroke(c, x - o - U(.36f), y - o - U(.36f), w + 2 * o + U(.72f), h + 2 * o + U(.72f), r + o + U(.36f), U(.36f), t->ac);
}

float chip(float x, float y, const char *s, bool on, float fs) {
	const Theme *t = T(); TStyle st = ui(fs, on ? 600 : 400);
	float w = text_w(st, s) + U(3.4f), h = fs * CQ * 1.35f + U(1.1f);
	if (on) g_rrect(S.cv, x, y, w, h, h / 2, t->ac);
	else { if (t->glass && ST.glass) g_glass(S.cv, bga, x, y, w, h, h / 2, t->gl, t->gl2, 1, 1), g_rrect_rim(S.cv, x, y, w, h, h / 2, 1, t->rim1, t->rim2); else { g_rrect(S.cv, x, y, w, h, h / 2, t->chip); g_rrect_stroke(S.cv, x, y, w, h, h / 2, 1, t->bd); } }
	txt(st, x + U(1.7f), y + U(.55f), 0, on ? t->acink : t->ink, s);
	return w;
}

void bar(float x, float y, float w, float h, float pct, int cls) {
	const Theme *t = T(); if (pct < 0) pct = 0; if (pct > 100) pct = 100;
	g_rrect(S.cv, x, y, w, h, h / 2, t->trk);
	if (pct <= 0) return;
	float fw = w * pct / 100; if (fw < h) fw = h;
	if (cls == 1) g_rrect(S.cv, x, y, fw, h, h / 2, t->warn);
	else if (cls == 2) g_rrect(S.cv, x, y, fw, h, h / 2, t->bad);
	else g_rrect_h(S.cv, x, y, fw, h, h / 2, t->ac, mixc(t->ac, t->ac2, .4f));
}

void keycap(float x, float y, const char *k, float *adv) {
	TStyle s = sty(F_UI, 1.65f, 700); float tw = text_w(s, k), w = tw + U(1.6f); if (w < U(3.3f)) w = U(3.3f);
	g_rrect(S.cv, x, y, w, U(3.1f), U(.8f), T()->kc);
	s.lh = 1; text_draw(S.cv, s, x + w / 2 - tw / 2, y + U(.55f), 0, T()->ink, k);
	if (adv) *adv = w;
}
float hint_item(float x, float y, const char *k, const char *label) {
	float kw; keycap(x, y, k, &kw);
	return kw + U(.7f) + txt(ui(1.85f, 400), x + kw + U(.7f), y + U(.15f), 0, T()->ink, label);
}

/* ---------- misc helpers ---------- */
const char *src_os(Src s) { return s == SRC_AND ? "Android" : s == SRC_IOS ? "iPhone" : "PC"; }
const char *src_name(Src s) { return s == SRC_PC ? (S.pc.name[0] ? S.pc.name : "PC") : S.ph[s].name[0] ? S.ph[s].name : src_os(s); }
const char *src_via_name(Src src,LinkPath via){return src==SRC_IOS?(via==VIA_ANCS?"iPhone":"iPhone · Phone Link"):src_name(src);}
uint32_t app_color(const char *a) {
	static const struct { const char *n; uint32_t c; } M[] = {{"Zalo", 0xff2f80ed}, {"Messenger", 0xffd9508f}, {"SMS", 0xff2fa86a}, {"Tin nhắn", 0xff2fb457}, {"Shopee", 0xffee4d2d}, {"Discord", 0xff6b74f5}, {"Steam", 0xff2a475e}, {"Windows Update", 0xff2b7bd6}, {"Outlook", 0xff1f6fd0}, {"Điện thoại", 0xff2fa86a}, {"Cuộc gọi Discord", 0xff6b74f5}, {"Gmail", 0xffd9533d}, {"Facebook", 0xff1877f2}, {"Telegram", 0xff229ed9}};
	for (unsigned i = 0; i < sizeof M / sizeof *M; i++) if (!strcmp(M[i].n, a)) return M[i].c;
	uint32_t h = 2166136261u; for (const char *p = a; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
	return argb(255, 60 + h % 120, 70 + (h >> 8) % 110, 90 + (h >> 16) % 120);
}
void initials(const char *name, char *out) {
	/* last two words, first letter of each (UTF-8 aware) */
	const char *w[16]; int n = 0; const char *p = name;
	while (*p) { while (*p == ' ' || *p == '#') p++; if (!*p) break; if (n < 16) w[n++] = p; while (*p && *p != ' ') p++; }
	out[0] = 0; int st = n > 2 ? n - 2 : 0;
	for (int i = st; i < n; i++) {
		const unsigned char *c = (const unsigned char *)w[i]; int len = *c < 0x80 ? 1 : *c < 0xe0 ? 2 : *c < 0xf0 ? 3 : 4;
		char ch[8] = {0}; memcpy(ch, c, len);
		if (len == 1 && ch[0] >= 'a' && ch[0] <= 'z') ch[0] -= 32;
		strcat(out, ch);
	}
}

/* ---------- background ---------- */
/* computed backgrounds are kept (LRU of 4) so switching tabs back and forth is instant */
int bg_gen,bg_visual_id;static int bg_identity; Canvas *bg_kb, *bga;
typedef struct { char key[220]; Canvas *bg, *bgb, *bga, *kb; int mode,id; uint32_t used; } BgC;
static BgC BC[4];
/* key: "scene:<name>", "wall:<id>", "music:<path>", "lin:<top>:<bot>", "rad:<inner>:<outer>:<cx%>:<cy%>:<stop%>"
 * mode: 0 blurred (--bgf / --bgfg), 1 weather (--wbf), 2 Ken Burns raw (moved by the GPU), 3 plain */
/* set_bg only queues the request: the heavy work (area filter, blur, filters) runs on the UI worker
 * right before the UI pass, so the screen never freezes and background + UI change together */
static char req_key[220], req_full[220]; static int req_mode; static volatile int req_pending;
typedef struct {char key[220],full[220],file[600];int mode,glass,serial,w,h;const Theme *theme;Canvas *source;} BgJob;
static int bg_serial,bg_busy;
/* 2.1: procedural backdrops for the clock faces that are "objects" (tex:<name>), with grain against banding */
static uint32_t hsh(uint32_t x, uint32_t y) { uint32_t h = x * 73856093u ^ y * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h; }
static Canvas *bg_tex(const char *name, int w, int h) {
	Canvas *c = cv_new(w, h); if (!c) return NULL;
	uint32_t in = 0xff1e2a36, out = 0xff070a0e, glow = 0; float cx = .5f, cy = .4f, reach = .95f; int kind = 0;
	if (!strcmp(name, "walnut")) { in = 0xff3d2b1d; out = 0xff0d0805; cy = .45f; kind = 1; }
	else if (!strcmp(name, "amber")) { in = 0xff3a2416; out = 0xff070403; cy = .42f; kind = 1; }
	else if (!strcmp(name, "steel")) { in = 0xff2b3537; out = 0xff0a0e0f; kind = 2; }
	else if (!strcmp(name, "ink")) { in = 0xff17191e; out = 0xff050607; }
	else if (!strcmp(name, "night")) { kind = 3; }
	else if (!strncmp(name, "glow:", 5)) { unsigned v = 0; sscanf(name + 5, "%x", &v); in = 0xff0b0b0c; out = 0xff030303; glow = 0xff000000 | v; cy = .48f; }
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		float fx = (float)x / w, fy = (float)y / h, d = hypotf((fx - cx) * 1.25f, fy - cy) / reach; if (d > 1) d = 1;
		uint32_t col;
		if (kind == 3) {   /* night sky: indigo to near black, a violet glow low on the horizon */
			col = mixc(0xff0e1c40, 0xff04070f, fy); float hz = fmaxf(0, 1 - fabsf(fy - .92f) / .25f); col = mixc(col, 0xff2a1f4a, hz * .35f);
		} else col = mixc(in, out, d * d * (3 - 2 * d));
		if (glow) col = mixc(col, glow, .13f * fmaxf(0, 1 - d * 1.6f));
		int g = (int)(hsh(x, y) & 7) - 3;
		if (kind == 1) g += (int)(3 * sinf(fy * 140 + 6 * sinf(fx * 3.1f + fy * 9)) + 2 * sinf(fy * 410 + fx * 7));   /* wood grain */
		if (kind == 2) g += (int)((hsh(0, y) & 7) - 3);                                                            /* brushed metal */
		int r = R_(col) + g, gg = (col >> 8 & 255) + g, b = (col & 255) + g;
		c->p[y * w + x] = argb(255, r < 0 ? 0 : r > 255 ? 255 : r, gg < 0 ? 0 : gg > 255 ? 255 : gg, b < 0 ? 0 : b > 255 ? 255 : b);
	}
	if (kind == 3) for (int i = 0; i < 260; i++) {   /* stars */
		uint32_t hh = hsh(i, 977); float x = (float)(hh % (unsigned)w), y = (float)((hh >> 11) % (unsigned)(h * 7 / 10)), a = .25f + (hh >> 24) / 255.f * .6f;
		g_circle(c, x, y, (hh & 3) == 0 ? 1.3f : .8f, rgba(220, 230, 255, a * (1 - y / h)));
	}
	return c;
}
static void *bg_worker(void *arg) {
    BgJob *j=arg;Canvas *src=j->source?j->source:!strncmp(j->key,"tex:",4)?bg_tex(j->key+4,j->w,j->h):img_load(j->file,1280);
    if(!src){src=cv_new(j->w,j->h);if(src)g_clear(src,j->theme->pg);}
    BgC e={0};const Theme *t=j->theme;
    if(src){e.bg=img_fit_hq(src,j->w,j->h,1.04f);
        if(j->mode==2){e.kb=img_fit_hq(src,(int)(j->w*1.12f),(int)(j->h*1.12f),1);if(!strcmp(t->id,"retro")){if(e.kb)g_filter(e.kb,t->wbf);if(e.bg)g_filter(e.bg,t->wbf);}}
        if(e.bg&&j->mode==0){bool lg=t->glass&&j->glass;Canvas *small=img_fit(e.bg,j->w/3,j->h/3);if(small){g_blur(small,lg?1:(int)(t->blur*j->w/300)+1);Canvas *back=img_fit(small,j->w,j->h);cv_free(small);if(back){g_copy(e.bg,back);cv_free(back);}}g_filter(e.bg,lg?t->bgfg:t->bgf);}
        else if(e.bg&&j->mode==1)g_filter(e.bg,t->wbf);
        if(e.bg){Canvas *small=img_fit(e.bg,j->w/3,j->h/3);if(small){g_blur(small,(int)(j->w*.015f/3)+1);e.bgb=img_fit(small,j->w,j->h);cv_free(small);}if(!e.bgb)e.bgb=cv_dup(e.bg);e.bga=cv_dup(e.bgb);Filter f={1.04f,1.9f,0,0,0};if(e.bga)g_filter(e.bga,f);}
        cv_free(src);
    }
    app_lock();bg_busy=0;
    if(!session_hidden()&&j->serial==bg_serial&&e.bg){int slot=0;for(int i=0;i<4;i++)if(!BC[i].bg||BC[i].used<BC[slot].used)slot=i;
        BgC *old=&BC[slot];cv_free(old->bg);cv_free(old->bgb);cv_free(old->bga);cv_free(old->kb);*old=e;e=(BgC){0};
        snprintf(old->key,sizeof old->key,"%s",j->full);old->mode=j->mode;old->used=now_ms();old->id=++bg_identity;bg_visual_id=old->id;
        S.bg=old->bg;S.bgb=old->bgb;bga=old->bga;bg_kb=old->kb;S.bg_mode=j->mode;snprintf(S.bg_key,sizeof S.bg_key,"%s",j->full);bg_gen++;dirty();
    }
    if(req_pending)ui_kick(0);app_unlock();cv_free(e.bg);cv_free(e.bgb);cv_free(e.bga);cv_free(e.kb);free(j);return NULL;
}
void set_bg(const char *key,int mode) {
    char full[220];snprintf(full,sizeof full,"%s|%d|%s|%d",key,mode,T()->id,ST.glass);
    if((req_pending||bg_busy)?!strcmp(full,req_full):(!strcmp(full,S.bg_key)&&S.bg))return;
    snprintf(req_key,sizeof req_key,"%s",key);snprintf(req_full,sizeof req_full,"%s",full);req_mode=mode;req_pending=1;bg_serial++;ui_kick(0);
}
void bg_cache_purge(const char *needle) {for(int i=0;i<4;i++)if(BC[i].bg&&strstr(BC[i].key,needle))BC[i].key[0]=0;if(strstr(S.bg_key,needle))S.bg_key[0]=0;}
int bg_service(void) {
    if(!req_pending||bg_busy||session_hidden())return 0;
    req_pending=0;
    for(int i=0;i<4;i++)if(BC[i].bg&&!strcmp(BC[i].key,req_full)){BC[i].used=now_ms();S.bg=BC[i].bg;S.bgb=BC[i].bgb;bga=BC[i].bga;bg_kb=BC[i].kb;S.bg_mode=BC[i].mode;bg_visual_id=BC[i].id;snprintf(S.bg_key,sizeof S.bg_key,"%s",req_full);bg_gen++;return 1;}
    BgJob *j=calloc(1,sizeof *j);if(!j)return 0;
    snprintf(j->key,sizeof j->key,"%s",req_key);snprintf(j->full,sizeof j->full,"%s",req_full);j->mode=req_mode;j->glass=ST.glass;j->serial=bg_serial;j->w=W_;j->h=H_;j->theme=T();
    if(!strncmp(req_key,"scene:",6))snprintf(j->file,sizeof j->file,"%s/scenes/%s.png",S.res,req_key+6);
    else if(!strncmp(req_key,"file:",5))snprintf(j->file,sizeof j->file,"%s",req_key+5);
    else if(!strncmp(req_key,"music:",6)&&S.mu.cover)j->source=cv_dup(S.mu.cover);
    else if(!strncmp(req_key,"wall:",5)){int i=wall_find(req_key+5);if(i>=0)snprintf(j->file,sizeof j->file,"%s",S.walls[i].path);}
    else if(!strncmp(req_key,"lin:",4)){unsigned a=0,b=0;sscanf(req_key+4,"%x:%x",&a,&b);j->source=cv_new(W_,H_);if(j->source)g_vgrad(j->source,0,0,W_,H_,a|0xff000000,b|0xff000000);}
    else if(!strncmp(req_key,"rad:",4)){unsigned a=0,b=0;float cx=50,cy=50,stop=75;sscanf(req_key+4,"%x:%x:%f:%f:%f",&a,&b,&cx,&cy,&stop);j->source=cv_new(320,240);if(j->source){float fx=cx*3.2f,fy=cy*2.4f,rad=320*stop/100;for(int y=0;y<240;y++)for(int x=0;x<320;x++)j->source->p[y*320+x]=mixc(a|0xff000000,b|0xff000000,hypotf(x-fx,y-fy)/rad);}}
    bg_busy=1;
#ifdef HOST
    app_unlock();bg_worker(j);app_lock();
#else
    pthread_t th;if(pthread_create(&th,NULL,bg_worker,j)){bg_busy=0;cv_free(j->source);free(j);}else pthread_detach(th);
#endif
    return 0;
}

/* shade gradient (or CRT vignette) as a transparent layer */
void draw_shade_layer(Canvas *c, float op) {
	const Theme *t = T(); float h = c->h; int W = c->w, H = c->h;
	if (!strcmp(t->id, "retro")) {
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
			float dx = (i - W / 2.f) / (W / 2.f), dy = (j - H / 2.f) / (H / 2.f), d = sqrtf(dx * dx + dy * dy) / 1.414f;
			if (d > .55f) c->p[j * W + i] = (uint32_t)(int)((d - .55f) / .45f * .6f * op * 255) << 24;
		}
		return;
	}
	uint32_t a = with_a(t->sh0, op), b = with_a(t->sh1, op), d = with_a(t->sh2, op);
	int j1 = (int)(h * t->shs1), j2 = (int)(h * t->shs2);
	for (int j = 0; j < H; j++) {
		uint32_t col = j < j1 ? mixc(a, b, (j + .5f) / j1) : j < j2 ? b : mixc(b, d, (j - j2 + .5f) / (H - j2));
		if (A_(col)) g_fill(c, 0, j, W, 1, col);
	}
}
/* synthwave floor: receding lines animated by the GPU, converging lines are part of the theme layer */
void draw_floor_lines(void) {
	float top = H_ * .62f, sp = fmodf(S.now_ms / 3000.f, 1.f);
	for (int k = 0; k < 14; k++) { float t = (k + sp) / 14.f, y = top + (H_ * 1.06f - top) * t * t; plat_fill(0, y, W_, 2, with_a(0xffff6fb5, .45f * t)); }
}

static const char *SEC_NAME[] = {"NXT Retro Desk", "PC", "Thông báo", "Desk"};
static const char *SEC_ICON[] = {"gear", "pc", "bell", "clock"};
static const char *TABS[4][7] = {{0}, {"Tổng quan", "Chi tiết", "Điều khiển"}, {"Tất cả", "Android", "iPhone", "PC"}, {"Đồng hồ", "Thời tiết", "Nghe nhạc", "Tập trung", "Ghi chú", "Thư viện ảnh"}};
/* Desk tabs keep their 1.x numbers: 0 clock 1 weather 2 music 4 focus 6 notes 5 gallery */
int desk_tab_pos(int tab) { static const int P[7] = {0, 1, 2, 5, 3, 5, 4}; return tab >= 0 && tab < 7 ? P[tab] : 0; }
int tab_count(Sec s) { int n = 0; while (n < 6 && TABS[s][n]) n++; return n; }

void draw_status(void) {
	const Theme *t = T(); Canvas *c = S.cv; float h = U(7.6f), fs = 2.1f;
	g_vgrad(c, 0, 0, W_, h, t->sb0, t->sb0 & 0xffffff);
	float x = U(3.6f), y = (h - U(fs) * 1.35f) / 2;
	icon(SEC_ICON[S.sec], x, h / 2 - U(1.3f), U(2.6f), t->ac);
	x += U(3.8f); x += txt(ui(fs, 600), x, y, U(30), t->ink, SEC_NAME[S.sec]);
	bool phones = S.ph[0].on;
	if (!phones) {
		const char *msg = S.pc.link == 2 ? "Chưa kết nối điện thoại" : "Chưa kết nối với thiết bị nào";
		TStyle ps = ui(1.7f, 600); float pw = text_w(ps, msg) + U(3.6f), px = x + U(1.2f), ph = U(1.7f) * 1.35f + U(.5f), py = h / 2 - ph / 2;
		g_rrect(c, px, py, pw, ph, ph / 2, with_a(t->warn, .14f)); g_rrect_stroke(c, px, py, pw, ph, ph / 2, 1, with_a(t->warn, .4f));
		float blink = .25f + .75f * (.5f + .5f * cosf(S.now_ms / 1600.f * 6.283f));
		g_circle(c, px + U(1.2f) + U(.45f), h / 2, U(.45f), with_a(t->warn, blink));
		txt(ps, px + U(2.4f), py + U(.25f), 0, t->warn, msg);
	}
	/* right side, laid out right-to-left */
	TStyle st = ui(fs, 400); char buf[64]; float rx = W_ - U(3.6f);
	time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt); snprintf(buf, sizeof buf, "%02d:%02d", lt.tm_hour, lt.tm_min);
	rx -= text_w(st, buf); txt(st, rx, y, 0, t->ink, buf); rx -= U(1.6f);
	int bat=brick_battery();
	snprintf(buf, sizeof buf, "%d%%", bat); rx -= text_w(st, buf); txt(st, rx, y, 0, t->ink, buf);
	rx -= U(.5f) + U(3.6f); float by = h / 2 - U(.9f);
	g_rrect_stroke(c, rx, by, U(3.6f), U(1.8f), U(.5f), U(.25f), t->ink); g_rrect(c, rx + U(.5f), by + U(.5f), (U(3.6f) - U(1)) * bat / 100.f, U(.8f), U(.2f), t->ink);
	rx -= U(1.6f);
	/* Always list the three device kinds; "iOS" covers iPhone and iPad.
	 * Coloured dot = connected, plain dark dot = not connected, amber = needs attention. */
	const char *dv[3] = {"Android", "PC", "iOS"}; int on[3] = {S.ph[0].on, S.pc.link, S.ph[SRC_IOS].on};
	for (int i = 0; i < 3; i++) {
		float tw = text_w(st, dv[i]); rx -= tw; bool ok = i == 1 ? on[i] == 2 : on[i], wait = (i == 1 && on[i] == 1) || (i == 2 && bt_ancs_link() == 2);
		uint32_t col = wait ? t->warn : ok ? t->ink : with_a(t->ink, .5f);
		txt(st, rx, y, 0, col, dv[i]); rx -= U(1.5f);
		g_circle(c, rx + U(.5f), h / 2, U(.5f), wait ? t->warn : ok ? t->ac : with_a(t->ink, .7f)); rx -= U(1.6f);
	}
	if (S.dnd) { rx -= U(2.6f); icon("dnd", rx, h / 2 - U(1.3f), U(2.6f), t->ink); rx -= U(1.2f); }
	if (S.held) { snprintf(buf, sizeof buf, "%d", S.held); rx -= text_w(st, buf); txt(st, rx, y, 0, t->ink, buf); rx -= U(3.2f); icon("bell", rx, h / 2 - U(1.3f), U(2.6f), t->ink); rx -= U(1.6f); }
	if (S.missed) { snprintf(buf, sizeof buf, "%d", S.missed); rx -= text_w(st, buf); txt(st, rx, y, 0, t->bad, buf); rx -= U(3.0f); icon("miss", rx, h / 2 - U(1.3f), U(2.6f), t->bad); }
}

void draw_tabs(void) {
	if (S.sec == SEC_HOME) return;
	const Theme *t = T(); Canvas *c = S.cv; int n = tab_count(S.sec), cur = S.tab[S.sec];if(S.sec==SEC_DESK)cur=desk_tab_pos(cur);
	float x = U(3.6f), y = U(7.6f), h = U(5), kw;
	keycap(x, y + (h - U(3.1f)) / 2, "L1", &kw); x += kw + U(1);
	TStyle st = ui(2.05f, 600); float tabh = U(2.05f) * 1.35f + U(1.1f), gh = tabh + U(.9f), gy = y + (h - gh) / 2;
	float tw[6],pad=U(3.8f), total = U(.9f); for (int i = 0; i < n; i++) { tw[i] = text_w(st, TABS[S.sec][i]) + pad; total += tw[i] + (i ? U(.3f) : 0); }
 float available=W_-U(3.6f)-kw-U(1)-x;if(total>available){float scale=(available-U(.9f)-U(.3f)*(n-1))/(total-U(.9f)-U(.3f)*(n-1));st.px*=scale;pad*=scale;total=U(.9f);for(int i=0;i<n;i++){tw[i]=text_w(st,TABS[S.sec][i])+pad;total+=tw[i]+(i?U(.3f):0);}}
	float rg = U(t->r) + U(1.2f);
	if (t->glass && ST.glass) { g_glass(c, bga, x, gy, total, gh, rg, t->gl, t->gl2, 1, 1); g_rrect_rim(c, x, gy, total, gh, rg, 1, t->rim1, t->rim2); }
	else g_rrect(c, x, gy, total, gh, rg, t->chip);
	float tx = x + U(.45f), target_x = 0, target_w = 0;
	for (int i = 0; i < n; i++) { if (i == cur) { target_x = tx; target_w = tw[i]; } tx += tw[i] + U(.3f); }
	float lx=target_x,lw=target_w,ly=gy+U(.45f),lh=tabh;
 S.lens_x=target_x;S.lens_w=target_w;S.lens_t=0;S.lens_sec=S.sec;
 g_rrect_v(c,lx,ly,lw,lh,rg-U(.4f),mixc(t->ac,0xffffffff,.15f),t->ac);

	tx = x + U(.45f);
	for (int i = 0; i < n; i++) { txt(st, tx + pad/2, gy + (gh-st.px*1.35f)/2, 0, i == cur ? t->acink : t->mut, TABS[S.sec][i]); tx += tw[i] + U(.3f); }
	x += total + U(1);
	keycap(x, y + (h - U(3.1f)) / 2, "R1", &kw);
	if (S.sec == SEC_PC && S.pc.name[0]) { TStyle r = ui(1.8f, 400); r.flags = T_RIGHT; txt(r, W_ - U(3.6f), y + U(1.4f), 0, t->mut, S.pc.name); }
}

/* hint bar: drawn at full opacity, the compositor shows it for 3.8 s after input and fades it out */
static uint32_t hint_t;
void hint_show(void) { hint_t = now_ms(); ov_kick(); }
uint32_t hint_time(void) { return hint_t; }
extern void hints_for(const char *out[][2], int *n);
void draw_hint(void) {
	const char *h[8][2]; int n = 0; hints_for(h, &n); if (!n) return;
	Canvas *c = S.cv; float bh = U(6.4f), y = H_ - bh, a = T()->glass ? 1.3f : 1.f;
	g_vgrad(c, 0, y, W_, bh * .55f, T()->card & 0xffffff, with_a(T()->card, a));
	g_fill(c, 0, y + bh * .55f, W_, bh * .45f, with_a(T()->card, a));
	float total = 0; TStyle st = ui(1.85f, 400);
	for (int i = 0; i < n; i++) { float kw = text_w(sty(F_UI, 1.65f, 700), h[i][0]) + U(1.6f); if (kw < U(3.3f)) kw = U(3.3f); total += kw + U(.7f) + text_w(st, h[i][1]) + (i ? U(2.4f) : 0); }
	float x = W_ / 2 - total / 2;
	for (int i = 0; i < n; i++) x += hint_item(x, y + bh / 2 - U(1.55f), h[i][0], h[i][1]) + U(2.4f);
}

/* html[data-th=…] #s::after as a static layer: CRT scanlines + vignette (retro), cyan grid + magenta inner glow (neon),
 * converging floor lines (synthwave; the moving lines are drawn per frame) */
void draw_theme_layer(Canvas *c) {
	const Theme *t = T(); int W = c->w, H = c->h;
	if (t->overlay == 2) {
		float per = U(.55f), on = U(.25f);
		for (int j = 0; j < H; j++) { float m = fmodf(j + .5f, per); if (m < on) g_fill(c, 0, j, W, 1, rgba(0, 0, 0, .28f)); }
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
			float dx = (i - W / 2.f) / (W / 2.f), dy = (j - H / 2.f) / (H / 2.f), d = sqrtf(dx * dx + dy * dy) / 1.414f;
			if (d > .6f) { uint32_t *p = &c->p[j * W + i]; float a = (d - .6f) / .4f * .55f, pa = A_(*p) / 255.f; *p = (uint32_t)(int)((a + pa * (1 - a)) * 255) << 24; }
		}
	} else if (t->overlay == 1) {
		float g = U(3.2f); uint32_t gc = rgba(34, 229, 255, .05f);
		for (float y = 0; y < H; y += g) g_fill(c, 0, y, W, 1, gc);
		for (float x = 0; x < W; x += g) g_fill(c, x, 0, 1, H, gc);
		float e = U(6);
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
			float d = fminf(fminf(j, H - 1 - j), fminf(i, W - 1 - i)); if (d >= e) continue;
			uint32_t *p = &c->p[j * W + i]; *p = mixc(*p, 0xffff3fd2, .18f * (1 - d / e) * (1 - d / e));
			/* mixc lerps alpha as well: the result stays a valid premultiplied colour only for small amounts, so clamp */
			if (R_(*p) > A_(*p) || G_(*p) > A_(*p) || B_(*p) > A_(*p)) { int a = A_(*p); *p = argb(a, R_(*p) > a ? a : R_(*p), G_(*p) > a ? a : G_(*p), B_(*p) > a ? a : B_(*p)); }
		}
	} else if (t->overlay == 3) {
		float top = H * .62f, vx = W / 2.f;
		for (int k = -14; k <= 14; k++) { float bx = vx + k * U(5) * 3.2f; g_line(c, vx + k * U(5) * .35f, top, bx, H, 1.6f, with_a(0xffff6fb5, .22f)); }
	}
}

void ui_hidden_free(void){
 bg_serial++;req_pending=0;req_full[0]=req_key[0]=0;
 for(int i=0;i<4;i++){cv_free(BC[i].bg);cv_free(BC[i].bgb);cv_free(BC[i].bga);cv_free(BC[i].kb);BC[i]=(BgC){0};}
 S.bg=S.bgb=bga=bg_kb=NULL;S.bg_key[0]=0;
 for(int i=0;i<48;i++){cv_free(cards[i].im);cards[i].im=NULL;}cv_free(card_scratch);card_scratch=NULL;
}
