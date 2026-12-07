/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk v1.1 — GPU compositor. The software renderer only redraws a layer when its content changes
 * (on a worker thread); every frame is assembled on the GPU at 60 Hz: background with Ken Burns motion,
 * weather FX sprites, shade, UI, chrome, overlays. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

extern bool call_card_visible(void);
void draw_banner_at(void); void draw_call_at(void); void draw_toast_at(void); void draw_osd_at(void);
void draw_theme_layer(Canvas *c); void draw_shade_layer(Canvas *c, float op); void draw_floor_lines(void);

/* ---------- layers ---------- */
typedef struct { PTex *t; int kb; } BgL;
static BgL bg_cur, bg_old; static int bg_gen_seen = -1;
static PTex *t_shade, *t_theme, *t_ui, *t_uio, *t_chrome, *t_hint, *t_ban, *t_call, *t_toast, *t_osd, *t_ring, *t_spin;
static Canvas *cui, *cchrome, *chint, *cban, *ccall, *ctoast, *cosd, *snap, *cring, *cspin;
static char shade_key[64], theme_key[32];
static uint32_t tr_t, tr_ms; static bool tr_bg; static int tr_dir; _Atomic int trans_dir, ui_dir; static float amb_k; static _Atomic int trans_req, ui_trans;
static _Atomic int want_ui, want_chrome, want_ov, ui_ready, chrome_ready, ov_ready, fade_req;
static pthread_mutex_t rm __attribute__((unused)) = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t rc = PTHREAD_COND_INITIALIZER;
static int shown_sec=-1,shown_tab=-1;
static int ui_sec,ui_tab,ui_sheet,ui_bg,chrome_sec,chrome_tab;static bool ui_show,chrome_show;
static int CH;   /* chrome height: status bar + tabs */
int SW = 1024, SH = 768;   /* screen size: the worker swaps S.cv, so the main thread never uses W_/H_ */
extern int bg_gen; extern Canvas *bg_kb;

static void render_signal(void){pthread_mutex_lock(&rm);pthread_cond_signal(&rc);pthread_mutex_unlock(&rm);}
void scene_change(void) { trans_req = 1; ui_kick(0); }
void scene_change_dir(int dir) { trans_dir = dir; scene_change(); }
/* a canvas is about to be freed: drop texture references that could re-upload from it */
void compose_forget(const Canvas *c) { (void)c; }
void ui_kick(int fade_ms) { if (fade_ms > fade_req) fade_req = fade_ms; want_ui = 1; if (!session_hidden()) render_signal(); }
void chrome_kick(void) { want_chrome = 1; render_signal(); }
void ov_kick(void) { want_ov = 1; render_signal(); }

static bool night_on(void) {
	if (!(S.sec == SEC_DESK && S.tab[SEC_DESK] == 0) || S.show) return false;
	time_t t = time(NULL); struct tm lt; localtime_r(&t, &lt);
	return ST.night == 1 || (ST.night == 0 && (lt.tm_hour >= 22 || lt.tm_hour < 6));
}

/* ---------- software passes (worker thread, app lock held) ---------- */
static void render_ui(void) {
 desk_gpu_stage_begin();
 ui_sec=S.sec;ui_tab=S.tab[S.sec];ui_sheet=S.sh.type;ui_show=S.show;ui_bg=bg_gen;
	struct timespec render_start;clock_gettime(CLOCK_MONOTONIC,&render_start);
	S.cv = cui; g_clear(cui, 0);
	if (S.booting) { scr_boot(); goto measured; }
	if (S.show) goto measured;
 if(osk_active()){scr_osk();goto measured;}
 if(S.sh.type==SH_WALL){scr_wall();goto measured;}
	if (S.sh.type && snap) { g_copy(cui, snap); scr_sheet(); goto measured; }
	switch (S.sec) {
		case SEC_HOME: scr_home(); break;
		case SEC_PC: scr_pc(S.tab[SEC_PC]); break;
		case SEC_NOTIF: scr_notif(); break;
		case SEC_DESK: switch (S.tab[SEC_DESK]) { case 0: scr_clock(); break; case 1: scr_weather(); break; case 2: scr_music(); break; case 3: scr_wall(); break; case 5: scr_gallery(); break; case 6: scr_notes(); break; default: scr_focus(); } break;
	}
	if (S.sh.type) {   /* freeze a blurred, dimmed copy of the screen (with its status bar and tabs) behind the sheet */
		draw_status(); draw_tabs();
		if (!snap) snap = cv_new(W_, H_);
		g_copy(snap,cui); /* backdrop is already blurred; no full-frame blur under the input mutex */
		g_fill(snap, 0, 0, W_, H_, rgba(3, 6, 8, .5f));
		g_copy(cui, snap); scr_sheet();
	}
measured: ;
    struct timespec render_end;clock_gettime(CLOCK_MONOTONIC,&render_end);perf_ui((render_end.tv_sec-render_start.tv_sec)*1000.+(render_end.tv_nsec-render_start.tv_nsec)/1e6);
}
#ifdef HOST
void host_bench_ui(int n){if(n<1)n=1;if(n>200)n=200;app_lock();bg_service();for(int i=0;i<3;i++)render_ui();struct timespec a,b;clock_gettime(CLOCK_MONOTONIC,&a);for(int i=0;i<n;i++)render_ui();clock_gettime(CLOCK_MONOTONIC,&b);double ms=(b.tv_sec-a.tv_sec)*1000.+(b.tv_nsec-a.tv_nsec)/1e6;fprintf(stderr,"BENCH_UI sec=%d tab=%d n=%d mean_ms=%.4f\n",S.sec,S.tab[S.sec],n,ms/n);app_unlock();}
#endif
static void render_chrome(void) {
 chrome_sec=S.sec;chrome_tab=S.tab[S.sec];chrome_show=S.show;
	S.cv = cchrome; g_clear(cchrome, 0);
	if (!S.booting && !S.show) { draw_status(); draw_tabs(); }
	S.cv = cui;
}
static void render_overlays(void) {
	S.cv = chint; g_clear(chint, 0); if (!S.booting && !S.show && !S.amb) draw_hint();
	S.cv = cban; g_clear(cban, 0); draw_banner_at();
	S.cv = ccall; g_clear(ccall, 0); draw_call_at();
	S.cv = ctoast; g_clear(ctoast, 0); draw_toast_at();
	S.cv = cosd; g_clear(cosd, 0); draw_osd_at();
	S.cv = cui;
}
static void passes(void) {
	if (want_chrome && !chrome_ready) { want_chrome = 0; render_chrome(); chrome_ready = 1; }
	if (want_ov && !ov_ready) { want_ov = 0; render_overlays(); ov_ready = 1; }
	if (want_ui && !ui_ready) { want_ui = 0; int tr = trans_req, dr = trans_dir; trans_req = 0; trans_dir = 0; bg_service(); render_ui(); ui_trans = tr; ui_dir = dr; ui_ready = 1; }
}
#ifndef HOST
static void *worker(void *a) {
	(void)a;
	for (;;) {
		pthread_mutex_lock(&rm);
		while (session_hidden() || !((want_ui && !ui_ready) || (want_chrome && !chrome_ready) || (want_ov && !ov_ready))) pthread_cond_wait(&rc, &rm);
		pthread_mutex_unlock(&rm);
		app_lock(); if(!session_hidden())passes(); app_unlock();
	}
	return NULL;
}
#endif

void compose_init(void) {
	SW = S.cv->w; SH = S.cv->h; int w = SW, h = SH; CH = (int)U(13.6f) + 2;
	cui = S.cv; cchrome = cv_new(w, h);   /* full height so every canvas the worker draws on has the screen size */ chint = cv_new(w, h); cban = cv_new(w, h); ccall = cv_new(w, h); ctoast = cv_new(w, h); cosd = cv_new(w, h);
	t_ui = tex_new(w, h); t_uio = tex_new(w, h); t_chrome = tex_new(w, CH);
	t_hint = tex_new(w, (int)U(6.4f) + 1); t_ban = tex_new(w, (int)U(17)); t_toast = tex_new(w, (int)U(12));
	t_call = tex_new((int)U(72), (int)U(54)); t_osd = tex_new((int)U(10), (int)U(40));
	/* call pulse ring and boot spinner sprites */
	int rs = 256; cring = cv_new(rs, rs); g_clear(cring, 0); g_ring(cring, rs / 2.f, rs / 2.f, rs / 2.f - 4, 3, 0xffffffff); t_ring = tex_new(rs, rs); tex_upload(t_ring, cring, 0, 0);
	cspin = cv_new(64, 64); g_clear(cspin, 0); for (int i = 0; i < 24; i++) { float q = i * .065f; g_circle(cspin, 32 + cosf(q) * 26, 32 + sinf(q) * 26, 4, 0xffffffff); } t_spin = tex_new(64, 64); tex_upload(t_spin, cspin, 0, 0);
	fx_init();
#ifndef HOST
	static bool started; if(!started){pthread_t th; if (!pthread_create(&th, NULL, worker, NULL)){pthread_detach(th);started=true;}}
#endif
	ui_kick(0); ov_kick();
}

/* ---------- per-frame (main thread) ---------- */
static float easeback(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; float c = 1.70158f * 1.1f; return 1 + (c + 1) * powf(t - 1, 3) + c * powf(t - 1, 2); }
static void kb_rect(float t, float *x, float *y, float *w, float *h) {
	float k = fmodf(t / 18000.f, 2.f); if (k > 1) k = 2 - k; k = k * k * (3 - 2 * k);
	float z = 1.04f * (1.02f + .12f * k); *w = SW * z; *h = SH * z; *x = SW / 2.f - *w / 2 - .03f * k * SW; *y = SH / 2.f - *h / 2 - .02f * k * SH;
}
static void draw_bg(BgL *b, float a, uint32_t mod) {
	if (!b->t) return;
	if (b->kb) { float x, y, w, h; kb_rect(S.now_ms, &x, &y, &w, &h); plat_draw(b->t, x, y, w, h, a, 0, mod); }
	else plat_draw(b->t, 0, 0, SW, SH, a, 0, mod);
}
static void refresh_static_layers(void) {
	const Theme *t = T();
	float op = S.bg_mode == 2 ? (!strcmp(t->id, "paper") ? .85f : .35f) : S.bg_mode == 3 ? (!strcmp(t->id, "paper") ? .06f : .22f) : 1.f; char k[64];
	snprintf(k, sizeof k, "%s|%.2f|%d", t->id, op, S.bg_mode == 3);
	if (strcmp(k, shade_key)) { snprintf(shade_key, sizeof shade_key, "%s", k); Canvas *c = cv_new(SW, SH); g_clear(c, 0); draw_shade_layer(c, op);
		if (S.bg_mode == 3 && !strcmp(t->id, "paper")) g_vgrad(c, 0, 0, SW, U(17), rgba(255, 255, 255, .5f), rgba(255, 255, 255, 0));   /* dark face backdrop: keep the light theme's header readable */ if (!t_shade) t_shade = tex_new(SW, SH); tex_upload(t_shade, c, 0, 0); cv_free(c); }
	if (strcmp(t->id, theme_key)) {
		snprintf(theme_key, sizeof theme_key, "%s", t->id);
		tex_free(t_theme); t_theme = NULL;
		if (t->overlay) { Canvas *c = cv_new(SW, SH); g_clear(c, 0); draw_theme_layer(c); t_theme = tex_new(SW, SH); tex_upload(t_theme, c, 0, 0); cv_free(c); }
	}
}
static bool want_amb(void) {
	return ST.desk_idle>0 && (S.sec == SEC_DESK || (S.sec == SEC_PC && S.pc.link == 2)) && !S.sh.type && !S.call.active && !S.booting && !S.show && now_ms() - S.last_input >= (uint32_t)ST.desk_idle*1000;
}
/* called with the app lock held: decides what needs a software pass */
void compose_update(void) {
	bool a = want_amb();
	if (a != S.amb) { S.amb = a; S.amb_t = now_ms(); ui_kick(a ? 700 : 300); ov_kick(); }
	
	static uint32_t blink; if (!S.ph[0].on && !S.ph[1].on && !S.amb && now_ms()-blink >= 1000) { blink=now_ms(); chrome_kick(); }   /* blinking “not connected” dot */
#ifdef HOST
	passes();
#endif
}
/* uploads finished passes; runs without the lock */
void compose_frame(void) {
	uint32_t n = now_ms();
	bool upload_lock=pthread_mutex_trylock(&S.lock)==0;
	if(upload_lock && ui_ready && (ui_sec!=(int)S.sec||ui_tab!=S.tab[S.sec]||ui_sheet!=(int)S.sh.type||ui_show!=S.show||ui_bg!=bg_gen)){ui_ready=0;want_ui=1;render_signal();}
 if(upload_lock&&chrome_ready&&(chrome_sec!=(int)S.sec||chrome_tab!=S.tab[S.sec]||chrome_show!=S.show)){chrome_ready=0;want_chrome=1;render_signal();}
	if (upload_lock && ui_ready) {
		/* background and UI change together, as one scene crossfade (no frame shows new background + old UI) */
		bool bgchg = bg_gen != bg_gen_seen && S.bg, first = !bg_cur.t;
		int ms = 0; /* atomic scene commit; data/volume refresh must never swap old/new surfaces */ fade_req = 0;
		if (ms && !first) { PTex *x = t_uio; t_uio = t_ui; t_ui = x; tr_t = n; tr_ms = ui_dir ? 160 : ms; tr_bg = false; tr_dir = ui_dir; }
		if (bgchg) {
			bg_gen_seen = bg_gen;
			if (ms && !first) { BgL tmp = bg_old; bg_old = bg_cur; bg_cur = tmp; tr_bg = true; }
			Canvas *src = S.bg_mode == 2 && bg_kb ? bg_kb : S.bg;
			if (!bg_cur.t || tex_w(bg_cur.t) != src->w || tex_h(bg_cur.t) != src->h) { tex_free(bg_cur.t); bg_cur.t = tex_new(src->w, src->h); }
			tex_upload(bg_cur.t, src, 0, 0); bg_cur.kb = S.bg_mode == 2 && bg_kb && ST.perf==1;
		}
		tex_upload(t_ui,cui,0,0);desk_gpu_commit(ui_sec==SEC_DESK&&ui_tab==2&&!ui_sheet&&!ui_show&&!S.booting);{extern void clock_plan_commit(bool);clock_plan_commit(ui_sec==SEC_DESK&&ui_tab==0&&!ui_sheet&&!ui_show&&!S.booting);}shown_sec=ui_sec;shown_tab=ui_tab; ui_ready = 0;
		if (!S.sh.type && snap) { cv_free(snap); snap = NULL; }
		render_signal();
	}
	if (upload_lock && chrome_ready) { tex_upload(t_chrome, cchrome, 0, 0); chrome_ready = 0; render_signal(); }
	if (upload_lock && ov_ready) {
		tex_upload(t_hint, chint, 0, SH - tex_h(t_hint)); tex_upload(t_ban, cban, 0, 0); tex_upload(t_toast, ctoast, 0, SH - tex_h(t_toast));
		tex_upload(t_call, ccall, (int)(SW / 2 - tex_w(t_call) / 2), (int)(SH / 2 - tex_h(t_call) / 2)); tex_upload(t_osd, cosd, SW - tex_w(t_osd), (int)(SH / 2 - tex_h(t_osd) / 2));
		ov_ready = 0; render_signal();
	}
	if(upload_lock){ refresh_static_layers();app_unlock(); }
	float ak = S.amb ? fminf(1, (n - S.amb_t) / 700.f) : 1 - fminf(1, (n - S.amb_t) / 300.f); if (!S.amb_t) ak = 0; amb_k = ak;
	uint32_t mod = night_on() ? argb(255, 150, 62, 38) : 0xffffffff;

	plat_begin();
	/* new scene: background, FX, shade, UI */
	draw_bg(&bg_cur, 1, mod);
 if(S.show)goto alerts; /* photo-only, with urgent incoming notifications still available */
	fx_draw(S.dt);
	plat_draw(t_shade, 0, 0, SW, SH, 1, 0, 0xffffffff);
	if (T()->overlay == 3) draw_floor_lines();
	bool tr = tr_t && n - tr_t < tr_ms; float k = tr ? (n - tr_t) / (float)tr_ms : 1;
	k = 1 - powf(1 - k, 3);   /* ease-out cubic: fast start, soft landing */
	float slide = SW * .07f * tr_dir;   /* tabs slide in from the side they come from */
	plat_draw(t_ui, tr ? slide * (1 - k) : 0, 0, SW, SH, tr && tr_dir ? .35f + .65f * k : 1, 0, mod);
	if (!S.booting && !S.show && !S.sh.type && shown_sec==(int)S.sec&&shown_tab==S.tab[S.sec]) { gpu_extras(); extern void clock_gpu_draw(float, float, uint32_t); clock_gpu_draw(tr ? slide * (1 - k) : 0, tr && tr_dir ? .35f + .65f * k : 1, mod); }
	/* old scene fading out on top */
	if (tr) {
		float a = 1 - k;
		if (tr_bg || !tr_dir) { draw_bg(tr_bg ? &bg_old : &bg_cur, a, mod); plat_draw(t_shade, 0, 0, SW, SH, a, 0, 0xffffffff); }
		plat_draw(t_uio, -slide * k * .6f, 0, SW, SH, tr_dir ? a * a : a, 0, mod);
	}
	if (S.booting) { float a = n / 900.f * 360; plat_draw(t_spin, SW / 2 - U(2.25f), SH / 2 + U(14.6f), U(4.5f), U(4.5f), 1, a, T()->ac); }

	/* chrome fades away in Desk ambient mode */
	if (!S.booting && !S.sh.type) plat_draw(t_chrome, 0, 0, SW, CH, 1 - amb_k, 0, 0xffffffff);
	/* hint bar: 3.8 s then fade */
	{ extern uint32_t hint_time(void); uint32_t age = n - hint_time(); if (age < 4300 && !S.amb && !S.show && !S.sh.type) plat_draw(t_hint, 0, SH - tex_h(t_hint), SW, tex_h(t_hint), age < 3800 ? 1 : 1 - (age - 3800) / 500.f, 0, 0xffffffff); }
	if (t_theme) plat_draw(t_theme, 0, 0, SW, SH, 1, 0, 0xffffffff);
alerts:
	/* overlays */
	if (S.banN) { uint32_t age = n - S.ban_t; float k = age < 4800 ? easeback(age / 450.f) : 1 - fminf(1, (age - 4800) / 450.f); plat_draw(t_ban, 0, -(U(24) + U(2.2f)) * (1 - k), SW, tex_h(t_ban), 1, 0, 0xffffffff); }
	if (call_card_visible()) {
		float k = fminf(1, (n - S.call.t0) / 350.f), sc = .9f + .1f * k, w = tex_w(t_call) * sc, h = tex_h(t_call) * sc;
		plat_draw(t_call, SW / 2 - w / 2, SH / 2 - h / 2, w, h, k, 0, 0xffffffff);
		float ph = fmodf(n / 1400.f, 1.f), r = U(6.5f) * (1 + ph * .55f) + U(1) * (.85f + ph * .5f), cy = SH / 2 - U(43) / 2 + U(3.5f) + U(6.5f);
		plat_draw(t_ring, SW / 2 - r, cy - r, r * 2, r * 2, (1 - ph) * k, 0, T()->ac);
	}
	{ uint32_t age = n - S.osd_t; if (S.osd_t && age < 1800) plat_draw(t_osd, SW - tex_w(t_osd), SH / 2 - tex_h(t_osd) / 2, tex_w(t_osd), tex_h(t_osd), age < 1500 ? 1 : 1 - (age - 1500) / 300.f, 0, 0xffffffff); }
	{ uint32_t age = n - S.toast_t; if (!S.show && S.toast[0] && age < 3150) { float k = age < 2800 ? fminf(1, age / 350.f) : 1 - (age - 2800) / 350.f; plat_draw(t_toast, 0, SH - tex_h(t_toast) + U(3) * (1 - k), SW, tex_h(t_toast), k, 0, 0xffffffff); } }
	if (S.dim) plat_fill(0, 0, SW, SH, rgba(0, 0, 0, .78f));
}
/* true while something on screen moves: otherwise the loop can idle */
bool compose_busy(void) {
	uint32_t n = now_ms();
	if (S.booting || bg_cur.kb || (tr_t && n - tr_t < tr_ms + 50)) return true;
	if (S.banN || S.call.active || n - S.toast_t < 3200 || n - S.osd_t < 1900 || n - S.amb_t < 800) return true;
	extern uint32_t hint_time(void); if (n - hint_time() < 4400) return true;
	extern bool fx_active(void); if (fx_active() || T()->overlay == 3) return true;
	if (S.sec == SEC_DESK && ((S.tab[SEC_DESK] == 0 && ST.face == 1) || (S.tab[SEC_DESK] == 2 && S.mu.state == 1))) return true;
	extern bool clock_gpu_busy(void); if (clock_gpu_busy()) return true;
	return want_ui || want_chrome || want_ov || ui_ready || chrome_ready || ov_ready;
}
/* after the display returns from the background every texture is re-uploaded lazily; ask for fresh passes too */
void compose_suspend(bool on) { (void)on; render_signal(); }
int compose_budget_ms(void) {
    uint32_t n=now_ms();
    extern bool clock_gpu_animating(void);
    if (n-S.last_input<1400 || (tr_t && n-tr_t<tr_ms+30) || S.banN || S.call.active || S.booting || clock_gpu_animating()) return 16;
    if (ST.perf==1) return 16;
    return ST.perf==2 ? 66 : 33;
}
void compose_reclaimed(void) { chrome_kick(); bg_gen_seen = -1; tex_free(bg_old.t); bg_old.t = NULL; tr_t = 0; trans_req = 1; shade_key[0] = 0; theme_key[0] = 0; ui_kick(0); ov_kick(); }

void compose_hidden_free(void){
 PTex **textures[]={&bg_cur.t,&bg_old.t,&t_shade,&t_theme,&t_ui,&t_uio,&t_chrome,&t_hint,&t_ban,&t_call,&t_toast,&t_osd,&t_ring,&t_spin};
 for(unsigned i=0;i<sizeof textures/sizeof *textures;i++){tex_free(*textures[i]);*textures[i]=NULL;}
 Canvas **canvases[]={&cui,&cchrome,&chint,&cban,&ccall,&ctoast,&cosd,&snap,&cring,&cspin};
 for(unsigned i=0;i<sizeof canvases/sizeof *canvases;i++){cv_free(*canvases[i]);*canvases[i]=NULL;}
 ui_ready=chrome_ready=ov_ready=0;S.cv=NULL;bg_gen_seen=-1;shade_key[0]=theme_key[0]=0;tr_t=0;
 extern void fx_free(void),desk_gpu_free(void),panel_cache_free(void);fx_free();desk_gpu_free();panel_cache_free();
}
void compose_hidden_restore(void){S.cv=cv_new(SW,SH);compose_init();}
