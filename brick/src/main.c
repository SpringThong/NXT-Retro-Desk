/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk v1.0 — main loop, navigation and input routing (mirrors the approved demo).
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <math.h>

App S;
Settings ST;
static bool g_dirty = true, running = true;
static uint32_t sel_arm, boot_end;
void dirty(void) { g_dirty = true; ui_kick(0); }
void app_lock(void) { pthread_mutex_lock(&S.lock); }
void app_unlock(void) { pthread_mutex_unlock(&S.lock); }

#ifdef HOST
static uint32_t vclock = 1000;
uint32_t now_ms(void) { return vclock; }
void host_advance(uint32_t ms) { vclock += ms; }
#else
uint32_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000); }
#endif

void toast(const char *fmt, ...) {
	va_list ap; va_start(ap, fmt); vsnprintf(S.toast, sizeof S.toast, fmt, ap); va_end(ap);
	S.toast_t = now_ms(); ov_kick();
}

static const int TABN[4] = {0, 3, 4, 6};
int nav_dir;   /* +1 forward (R1, open a section), -1 back (L1, B): direction of the slide */

void bg_for_screen(void) {
	if(S.sh.type==SH_WALL){const Wall *w=(S.wall_i>=0&&S.wall_i<S.wN)?&S.walls[S.wall_i]:wall_current();char k[220];snprintf(k,sizeof k,"wall:%s",w?w->id:"b:karst");set_bg(k,2);return;}
	if (S.show || (S.sec==SEC_DESK&&S.tab[SEC_DESK]==5)) { gallery_bg(); fx_set(NULL, 0, 0, 0, 0, 0); return; }
	char k[240]; const Wall *w = wall_current();
	if (S.sec == SEC_DESK) {
		int t = S.tab[SEC_DESK];
		if (t == 0) { clock_bg(); return; }
		if (t == 1) {   /* a real photo of this kind of sky when available, the illustrated scene otherwise */
			Weather tmp; const Weather *d = wx_view(ST.city, &tmp); const char *ph = d ? weather_photo(wx_photo_key(d)) : NULL;
			if (ph) snprintf(k, sizeof k, "file:%s", ph); else snprintf(k, sizeof k, "scene:%s", d ? wx_scene(wx_kind(d)) : "cloud");
			set_bg(k, 1); return;
		}
		if (t == 2) { if (S.mu.cover) { snprintf(k, sizeof k, "music:%s", S.mu.cover_path); set_bg(k, 0); return; } }
		if (t == 3) { const Wall *x = (S.wN && S.wall_i >= 0 && S.wall_i < S.wN) ? &S.walls[S.wall_i] : w; snprintf(k, sizeof k, "wall:%s", x ? x->id : "b:karst"); set_bg(k, 2); return; }
	}
	/* blurBg(): the blurred layer behind PC, notifications and home */
	if (ST.blur == 1 || (ST.auto_wall == 3 && ST.blur == 0 && !auto_photo())) { Weather tmp; const Weather *d = wx_view(ST.city, &tmp); const char *ph = d ? weather_photo(wx_photo_key(d)) : NULL;
		if (ph) snprintf(k, sizeof k, "file:%s", ph); else snprintf(k, sizeof k, "scene:%s", d ? wx_scene(wx_kind(d)) : "cloud"); set_bg(k, 0); }
	else if (ST.blur == 2 && w) { snprintf(k, sizeof k, "rad:%06x:%06x:25:15:80", w->c0 & 0xffffff, w->c1 & 0xffffff); set_bg(k, 0); }
	else { wall_bg_key(k, sizeof k); set_bg(k, 0); }
}

static void fx_for_screen(void) {
	if (S.sec == SEC_DESK && (S.tab[SEC_DESK] == 1 || (S.tab[SEC_DESK] == 0 && ST.face == 0)) && !S.show) {
		Weather tmp; const Weather *d = wx_view(ST.city, &tmp);
		if (d) {
			const char *k = wx_kind(d); bool hot = !strcmp(k, "hot"); extern int fx_wcode; extern float fx_temp; fx_wcode = d->code; fx_temp = d->t;
			float in = S.tab[SEC_DESK] == 1 ? (d->code >= 65 || d->code == 82 ? 1.7f : 1) : (d->code >= 65 ? 1.6f : 1);
			fx_set(k, d->w, in, d->code == 2, hot ? .5f : .76f, hot ? .27f : .21f); return;
		}
	}
	fx_set(NULL, 0, 0, 0, 0, 0);
}

void go(Sec s, int tab) {
 if(S.sec==SEC_NOTIF&&s!=SEC_NOTIF)notif_multi_cancel();
	if(s==SEC_DESK&&tab==3)tab=5;
	if (s == SEC_NOTIF) { S.held = 0; S.missed = 0; }
	S.sec = s; if (tab >= 0 && s != SEC_HOME) S.tab[s] = tab;
	S.show = false; bg_for_screen(); fx_for_screen(); hint_show(); chrome_kick(); scene_change_dir(nav_dir); nav_dir = 0;
}

/* ---------- life-cycle ---------- */
static void route(void) {
	if (S.ph[0].on || S.ph[1].on) { char b[120]; snprintf(b, sizeof b, "Đã kết nối %s%s%s", S.ph[0].on ? S.ph[0].name : "", S.ph[0].on && S.ph[1].on ? ", " : "", S.ph[1].on ? S.ph[1].name : ""); go(SEC_HOME, -1); toast("%s", b); return; }
	static const int T3[] = {0, 1, 5}; go(SEC_DESK, T3[ST.start % 3]);
	if (ST.start == 2) { bg_for_screen(); }
	toast(S.pc.link == 2 ? "Chưa kết nối điện thoại · MENU để ghép đôi" : "Chưa kết nối với thiết bị nào · MENU để ghép đôi");
}
static void enter_background(void) {
	toast("Desk đang chạy nền · vẫn nhận thông báo khi chơi game");
	settings_save(); notifs_save();
	if (session_background()) {   /* re-attached from the Tools list */
		compose_reclaimed(); S.bg_key[0] = 0; bg_for_screen(); toast("Đã mở lại NXT Retro Desk"); hint_show();
	} else running = false;
}
void exit_now(int bg) { if (bg) enter_background(); else { toast("Đã tắt Desk · sẽ không nhận thông báo"); running = false; } }
void exit_app(void) {
	if (ST.exit_mode == 0) { sheet_open(SH_EXIT); return; }
	exit_now(ST.exit_mode == 1);
}

/* ---------- hint bar contents ---------- */
void hints_for(const char *h[][2], int *n) {
	int k = 0;
	if (osk_active()) { osk_hints(h, n); return; }
 if(S.sh.type==SH_WALL){h[k][0]="↑↓";h[k++][1]="Chọn hàng";h[k][0]="←→";h[k++][1]="Đổi";h[k][0]="A";h[k++][1]="Áp dụng";h[k][0]="X";h[k++][1]="Chủ đề";h[k][0]="Y";h[k++][1]="Tải thêm";h[k][0]="B";h[k++][1]="Cài đặt";*n=k;return;}
#define H(a, b) do { h[k][0] = a; h[k][1] = b; k++; } while (0)
	if (S.sec == SEC_HOME) { H("←→", "Chọn"); H("A", "Mở"); H("Y", "Đổi giao diện"); H("X", "Cài đặt"); H("MENU", "Bảng nhanh"); *n = k; return; }
	if (S.sec == SEC_PC) {
		int t = S.tab[SEC_PC];
		if (t == 0) H("L1/R1", "Chi tiết · Điều khiển"); else if (t == 1) H("L1/R1", "Đổi tab");
		else if (S.ctl_r == 0) { H("←→", "Âm lượng"); H("A", "Tắt tiếng"); H("↓", "Nút khác"); } else { H("↑↓←→", "Chọn"); H("A", "Thực hiện"); }
	} else if(S.sec==SEC_NOTIF){if(notif_multi_active()){H("↑↓","Di chuyển");H("A","Chọn/bỏ");H("X","Chọn tất cả");H("Y","Xóa đã chọn");H("B","Hủy chọn");*n=k;return;}H("↑↓","Chọn");H("A","Trả lời");H("X","Chọn nhiều");H("Y","Xóa");H("L1/R1","Lọc nguồn");}
	else if (S.tab[SEC_DESK] == 6) { int m = 0; notes_hints(h, &m); *n = m; return; }
	else switch (S.tab[SEC_DESK]) {
		case 0: H("←→", "Đổi đồng hồ"); if (ST.face == 11) { H("↑↓", "Chọn ô"); H("Y", "Đổi thành phố"); } H("X", "Google Calendar"); break;
		case 1: H("←→", "Thành phố"); H("A", "Làm mới"); break;
		case 2: H("A", "Phát/Dừng"); H("←→", "Đổi bài · giữ: tua"); H("↑↓", "Âm lượng"); H("X", "Nguồn"); break;
		case 5: H("A", "Toàn màn hình"); H("←→", "Đổi ảnh"); H("↑↓", "Thời gian"); H("X", "Chủ đề"); H("Y", "Tải ảnh"); break;
		case 4: if (S.fo.mode == 3) { H("A", S.fo.cd_run ? "Tạm dừng" : "Bắt đầu"); H("←→", "Chế độ"); H("↑↓", "Số phút"); H("X", "Chọn nhanh"); H("Y", "Đặt lại"); } else if (S.fo.mode == 4) { H("A", S.fo.sw_run ? "Dừng" : "Bắt đầu"); H("←→", "Chế độ"); H("X", "Ghi vòng"); H("Y", "Đặt lại"); } else { H("A", S.fo.run ? "Tạm dừng" : "Bắt đầu"); H("←→", "Chế độ"); H("↑↓", "Số phút"); H("X", S.fo.block ? "Bỏ chặn thông báo" : "Chặn thông báo"); H("Y", "Đặt lại"); } break;
		default: H("↑↓", "Chọn hàng"); H("←→", "Đổi"); H("A", "Đặt làm hình nền"); H("Y", ST.wsrc == 2 ? "Tải ảnh" : ST.wsrc == 1 ? "Quét lại" : "Thêm ảnh"); H("X", ST.wsrc == 2 ? "Chọn chủ đề" : "Nền thời tiết"); break;
	}
	H("B", "Màn hình chính"); *n = k;
#undef H
}

/* ---------- input ---------- */
static bool wake(void) { bool amb = S.amb; S.last_input = now_ms(); if (S.dim) { S.dim = false; return true; } return amb; }
extern bool call_key(Key k);
extern bool call_card_visible(void);
void press(Key k) {
	if (k == K_NONE || k == K_HOME) return; /* HOME belongs to NX Redux, including while a sheet is open. */
	if (k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN) S.last_input = now_ms();
	if (k == K_QUIT) { running = false; return; }
	if (S.booting) return;
	bool was_dim=S.dim,was_ambient=S.amb;if (wake() && was_dim) return;
 if(was_ambient&&!S.sh.type&&!S.call.active&&k!=K_VOLUP&&k!=K_VOLDN&&k!=K_POWER){S.amb=false;S.amb_t=now_ms();dirty();chrome_kick();ov_kick();hint_show();return;}
	dirty();
	if (k == K_VOLUP || k == K_VOLDN) { S.osd_vol = hw_volume(0); S.osd_t = now_ms(); ov_kick(); return; }
	if (k == K_POWER) { S.dim = true; return; }
	if (osk_active()) { osk_key(k); hint_show(); return; }
	if (S.sh.type) { key_sheet(k); return; }
	if (S.call.active && call_card_visible() && (k == K_A || k == K_B || k == K_X || k == K_Y) && call_key(k)) return;
	if (S.sec == SEC_DESK && S.tab[SEC_DESK] == 6 && notes_modal() && !S.show && !S.sh.type) { key_notes(k); hint_show(); return; }
	if ((S.shift || now_ms() < sel_arm) && (k == K_UP || k == K_DOWN)) { S.osd_vol = hw_volume(k == K_UP ? 1 : -1); S.osd_t = now_ms(); sel_arm = now_ms() + 1600; ov_kick(); return; }
	if (k == K_SELECT) { sel_arm = now_ms() + 1600; toast(dv("SELECT + ↑/↓ chỉnh âm lượng Brick")); return; }
	if (k == K_MENU) { sheet_open(SH_QUICK); return; }
	if (S.show) {if(k==K_B||k==K_START||k==K_A){S.show=false;bg_for_screen();hint_show();dirty();}else if(k==K_LEFT||k==K_RIGHT)key_gallery(k);return;}
	if (S.sec == SEC_HOME) { if (k == K_B) { exit_app(); return; } key_home(k); hint_show(); return; }
	if (k == K_L1 || k == K_R1) { if(S.sec==SEC_DESK){static const int order[]={0,1,2,4,6,5};int i=0;for(int j=0;j<6;j++)if(order[j]==S.tab[SEC_DESK])i=j;nav_dir=k==K_R1?1:-1;go(SEC_DESK,order[(i+(k==K_R1?1:5))%6]);return;}int n = TABN[S.sec]; nav_dir = k == K_R1 ? 1 : -1; go(S.sec, (S.tab[S.sec] + (k == K_R1 ? 1 : n - 1)) % n); return; }
	if(S.sec==SEC_NOTIF&&notif_multi_active()&&(k==K_B||k==K_START)){notif_multi_cancel();hint_show();return;}
	if (k == K_B || k == K_START) { nav_dir = -1; go(SEC_HOME, -1); return; }
	
	switch (S.sec) {
		case SEC_PC: key_pc(S.tab[SEC_PC], k); break;
		case SEC_NOTIF: key_notif(k); break;
		case SEC_DESK: switch (S.tab[SEC_DESK]) { case 0: key_clock(k); break; case 1: key_weather(k); break; case 2: key_music(k); break; case 3: key_wall(k); break; case 5: key_gallery(k); break; case 6: key_notes(k); break; default: key_focus(k); } break;
		default: break;
	}
	hint_show();
}

static void tick_second(void) {
	static time_t last; time_t t = time(NULL); if (t == last) return; last = t;
	struct tm lt; localtime_r(&t, &lt);
	{ extern int photopool_poll(void); if (photopool_poll() && !S.sh.type) bg_for_screen(); }   /* new online photos: show them */
	if (lt.tm_sec == 0) {
		if (ST.th == 2) theme_apply();
		if (lt.tm_min == 0) bg_for_screen();   /* weather photo rotates every hour */
		if (ST.auto_wall) { S.bg_key[0] = 0; bg_for_screen(); }
	}
	static const int LIM[] = {0, 30, 120};
	int lim = LIM[ST.dim % 3];
	if (lim && S.sec != SEC_DESK && !(S.sec == SEC_PC && S.pc.link == 2) && !S.dim && !S.call.active && !S.sh.type && now_ms() - S.last_input > (uint32_t)lim * 1000) S.dim = true;
	if(S.sh.type==SH_WALL){const Wall *w=(S.wall_i>=0&&S.wall_i<S.wN)?&S.walls[S.wall_i]:wall_current();char k[220];snprintf(k,sizeof k,"wall:%s",w?w->id:"b:karst");set_bg(k,2);return;}
	if (S.show || (S.sec==SEC_DESK&&S.tab[SEC_DESK]==5)) wall_show_tick();
	/* software passes only when something visible changed */
	if (lt.tm_sec == 0) { dirty(); chrome_kick(); }
	/* clock seconds are GPU sprites (clockgpu.c): no software pass per second on any face */
	else if (S.sec == SEC_DESK && ((S.tab[SEC_DESK] == 2 && S.mu.state == 1) || S.tab[SEC_DESK] == 4)) ui_kick(0);
	else if (S.sec == SEC_PC && S.pc.link == 1) ui_kick(0);
}

volatile sig_atomic_t desk_stop;
static void on_signal(int sig) { (void)sig; desk_stop = 1; }
static void paths(void) {
	char exe[400] = {0}; ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
	const char *env = getenv("NXT_DESK_RES");
	if (env) snprintf(S.res, sizeof S.res, "%s", env);
	else if (n > 0) { char *p = strrchr(exe, '/'); if (p) *p = 0; snprintf(S.res, sizeof S.res, "%s/../../res", exe); if (access(S.res, R_OK)) snprintf(S.res, sizeof S.res, "%s/res", exe); if (access(S.res, R_OK)) snprintf(S.res, sizeof S.res, "res"); }
	const char *ud = getenv("SHARED_USERDATA_PATH"), *sd = getenv("SDCARD_PATH");
	if (getenv("NXT_DESK_DATA")) snprintf(S.data, sizeof S.data, "%s", getenv("NXT_DESK_DATA"));
	else if (ud) snprintf(S.data, sizeof S.data, "%s/nxt-retro-desk", ud);
	else snprintf(S.data, sizeof S.data, "%s/data", S.res);
	snprintf(S.pics, sizeof S.pics, "%s/Desk/Wallpapers", sd ? sd : "/mnt/SDCARD");
	if (getenv("NXT_DESK_PICS")) snprintf(S.pics, sizeof S.pics, "%s", getenv("NXT_DESK_PICS"));
	mkdir(S.data, 0755);
	char p[520]; snprintf(p, sizeof p, "%s/wallhaven", S.data); mkdir(p, 0755);
}

#ifdef HOST
extern int host_script_step(void);   /* returns 0 when the script has finished */
#endif

int main(int argc, char **argv) {
 if(argc==6&&!strcmp(argv[1],"--install-update"))return ota_install(argv[2],argv[3],argv[4],argv[5]);
 if(argc>1&&!strcmp(argv[1],"--session-version")){puts(DESK_SESSION_ID);return 0;}
 if(argc>1&&!strcmp(argv[1],"--version")){puts(DESK_VERSION);return 0;}
	if(!getenv("TZ")){setenv("TZ","UTC-7",0);tzset();}
	int ss = session_start(argc, argv);
	if (ss == 1) return 0;                 /* an existing background session took the display */
	if (ss < 0) return 1;
	signal(SIGTERM, on_signal); signal(SIGINT, on_signal); signal(SIGPIPE, SIG_IGN);
	pthread_mutex_init(&S.lock, NULL);
	paths();
	char fd[520]; snprintf(fd, sizeof fd, "%s/fonts", S.res); if (font_init(fd)) { fprintf(stderr, "Desk: fonts missing in %s\n", fd); return 1; }
	snprintf(fd, sizeof fd, "%s/icons", S.res); icon_init(fd);
	settings_load();S.ph[SRC_AND].bat=S.ph[SRC_IOS].bat=-1;S.ph[SRC_AND].missed=S.ph[SRC_IOS].missed=-1;extern void bt_ancs_boot(void);bt_ancs_boot();
	int w = 1024, h = 768; if (plat_init(&w, &h)) return 1;
	S.cv = cv_new(w, h);
	theme_apply(); hw_init(); walls_scan(); notifs_load(); focus_load(); notes_load(); replies_load(); weather_init(); asset_start(); music_worker_start(); link_start();
	S.booting = true; boot_end = now_ms() + 1400; S.last_input = now_ms(); S.lens_sec = -1;
	compose_init();
	uint32_t last = now_ms(); static Key pend[32];static uint32_t queued_at[32]; int pn = 0;
	while (running && !desk_stop) {
#ifdef HOST
		if (!host_script_step()) break;
#endif
#ifndef HOST
		uint32_t f0 = now_ms();
#endif
		bool down; Key k;
		while ((k = plat_poll(&down)) != K_NONE) if (down && pn < 32){queued_at[pn]=now_ms();pend[pn++] = k;}
		/* the UI worker may hold the lock for a pass: never block a frame on it, keys wait for the next frame */
		if (pthread_mutex_trylock(&S.lock) == 0) {
			uint32_t n = now_ms(); S.dt = fminf(.05f, (n - last) / 1000.f); last = n; S.now_ms = n;
			for (int i = 0; i < pn; i++){extern void perf_key_wait(double);perf_key_wait(n-queued_at[i]);press(pend[i]);} pn = 0;
			if (S.booting && n >= boot_end) { S.booting = false; route(); ui_kick(400); }
			data_tick(); link_tick(); session_poll(); tick_second(); banner_tick(); compose_update();
			app_unlock();
		}
		if (compose_busy() || g_dirty) { g_dirty = false; compose_frame(); plat_end(); perf_frame(); }
#ifndef HOST
		else usleep(12000);
		uint32_t spent = now_ms() - f0; int budget=compose_budget_ms(); if (spent < (uint32_t)budget) usleep((budget - spent) * 1000);   /* pacing when vsync is unavailable */
#endif
		S.frame++;
	}
	settings_save(); notifs_save();
	bt_ancs_stop(); plat_quit(); session_quit();
	return 0;
}
