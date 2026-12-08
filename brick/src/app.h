/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — shared application state. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#ifndef NXT_APP_H
#define NXT_APP_H
#include "gfx.h"
#include "font.h"
#include "img.h"
#include <stdbool.h>
#include <pthread.h>
#include <time.h>

#define DESK_VERSION "2.1.1-test1"
#define DESK_BUILD 21101
#define DESK_STR_(x) #x
#define DESK_STR(x) DESK_STR_(x)
#define DESK_SESSION_ID DESK_VERSION "-" DESK_STR(DESK_BUILD)
extern int SW, SH;
#define W_ SW
#define H_ SH
/* layout unit: 1% of the 4:3 width the panel height allows. Brick 1024x768: 10.24 px
   (100 x 75 units). 2.1.1 Smart Pro S 1280x720: 9.6 px, so the screen is 133 x 75 units
   and layouts that measure from W_ use the full 16:9 width. */
#define CQ (((SW) * 3 < (SH) * 4 ? (SW) : (SH) * 4 / 3) / 100.f)
#define U(v) ((v) * CQ)

typedef enum { K_NONE, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_X, K_Y, K_L1, K_R1, K_SELECT, K_START, K_MENU, K_HOME, K_VOLUP, K_VOLDN, K_POWER, K_QUIT } Key;

/* ---------------- theme ---------------- */
typedef struct {
	const char *id, *name; int glass;
	uint32_t ac, ac2, acink, ink, mut, card, bd, chip, trk, kc, warn, bad, pg;
	float r; FontId fu, fn; int fnw, glow; uint32_t glowc;
	Filter bgf, wbf, bgfg; float blur;
	uint32_t sh0, sh1, sh2; float shs1, shs2; uint32_t sb0;
	uint32_t gl, gl2, gls1, gls2, spec, spec2, rim1, rim2, gsh;
	int cut, overlay; /* 1 neon grid, 2 retro scanlines, 3 sunset floor */
} Theme;
extern const Theme THEMES[];
extern const int THEME_N;
extern const char *THEME_NAMES[];   /* includes "Tối giản tự động" */
const Theme *T(void);
void theme_apply(void);

/* ---------------- settings ---------------- */
typedef struct {
	int overlay, perf, th, glass, auto_pc, gnot, priv, alerts, dim, night, face, city, exit_mode, start, auto_wall, blur, wsrc, wh_topic, gallery_interval, bt_ancs, gallery_topic, desk_idle;
	int wc[3], wc_sel;
	int telex, tsync, wall_every;         /* 2.1: Telex keyboard, internet time, auto wallpaper interval */                   /* world clock cities (slots 2..4) and the selected slot */
	char wall_id[160];
	char ical_url[300], gcal_url[300];   /* calendar links: UI in v1.0, sync later */
} Settings;
extern Settings ST;
void desk_gpu_stage_begin(void);void desk_gpu_commit(bool);bool desk_gpu_viz_active(void);
void scr_gallery(void); void key_gallery(Key k); void gallery_bg(void);
void compose_hidden_free(void); void ui_hidden_free(void); void data_hidden_free(void); void asset_hidden_free(void);
bool link_test_wifi(void); void link_new_code(void);
void bt_ancs_counts(char*,size_t); bool bt_ancs_answer(bool); bool bt_ancs_prompting(void); const char *bt_ancs_code(void); int bt_ancs_link(void); bool bt_ancs_paired(void); bool bt_ancs_pairing(void); void bt_ancs_forget(void);
void bt_ancs_pair_watch(void);bool bt_ancs_cancel_pair(void);void bt_ancs_start(void);void bt_ancs_stop(void);void bt_ancs_poll(void);bool bt_ancs_connected(void);const char *bt_ancs_status(void);
const char *desk_rom(void);
const char *desk_rom_label(void);
int music_brick_link(void);      /* 0 none, 1 NX music service, 2 NXT Retro Music status only */
void about_sheet_draw(float,float,float,bool,float*);
void ota_sheet_draw(float,float,float,bool,float*);
void ota_sheet_key(Key);
int ota_install(const char*,const char*,const char*,const char*);
void settings_load(void);
void settings_save(void);

/* ---------------- devices / data ---------------- */
typedef enum { SRC_AND, SRC_IOS, SRC_PC } Src;
typedef enum { VIA_WIFI, VIA_PHONE_LINK, VIA_ANCS } LinkPath;
typedef struct { bool on; char name[48]; int bat; char token[40]; int chg; time_t alarm; int missed; char missed_from[96]; time_t missed_at; } Phone;   /* chg: 1 charging; alarm: next phone alarm (Android); missed: unseen missed calls in the phone's call log, -1 unknown */
typedef struct {
	char id[384], app[64], from[96], text[600], replied[200], icon_key[72];
	Src src; LinkPath via; time_t t; bool read, reply_pending, selected; uint32_t reply_at; int kind; /* 0 msg 1 call 2 missed 3 reminder */ bool can_reply;
} Notif;
#define NOTIF_MAX 60
typedef struct { LinkPath via; unsigned flags; bool active, silent; char from[96], num[48], app[32], id[384]; Src src; uint32_t t0; } Call;

typedef struct {
	int link; /* 0 off 1 lost 2 ok */ uint32_t last_ms; char name[48], mac[20], ip[40];
	float fps, fps_target, frame_ms,frameH[120];int frameN;bool frame_chart;char fps_source[32]; char game[64]; char fps_status[160]; bool gaming;
	float fpsH[120]; int fpsN; float cpuH[120]; int cpuN; float gpuH[120]; int gpuN; float pingH[120]; int pingN;
	char cpu_name[64], gpu_name[64], cpu_desc[64], gpu_desc[64];
	float cpu_load, cpu_temp, cpu_clk, cpu_pw, th[32]; int thN;
	float gpu_load, gpu_temp, gpu_hot, gpu_clk, gpu_pw, gpu_fan, gpu_rpm, vram, vram_t;
	float sample_age;
	float ram, ram_t, ssd_rd, ssd_wr, ssd_used, ssd_total, ssd_temp, ping, jit, loss, dn, up;
	char net_name[48], server[48];
	int vol; bool mute, playing;
	/* session summary */
	bool sess; uint32_t sess_t0; double fps_sum; int fps_cnt; float fps_min, max_c, max_g, max_r, max_v; int drops;
	char last_game[64]; int last_dur; float last_avg; int hotN, lowN;
} PcState;

typedef struct { float t, feel, h, w, wd, g, hi, lo, aq; int code, day; bool aq_live; char src[16]; time_t at;
	struct { char t[8]; float v; int c, day, p; } hours[8];
	struct { char d[8]; int c; float lo, hi; } days[5]; bool ok; } Weather;
typedef struct { const char *n; float la, lo; } City;
extern City CITIES[]; extern const int CITY_N; void loc_set(float la, float lo, const char *name, int src); int loc_source(void);
void loc_update(float la, float lo, const char *name, int src, float accuracy, time_t stamp);
const char *loc_detail(char *buf, size_t n);
void location_refresh(void);

typedef struct { bool ok; int state; char title[160], artist[160], album[160], art[400]; int pos, dur, vol; uint32_t at; Canvas *cover; char cover_path[400]; } MusicSnap;

typedef struct { char id[200], name[96], src[96], path[400]; int kind,topic; /* 0 builtin scene 1 my photo 2 wallhaven */ uint32_t c0, c1; bool full; } Wall;
#define WALL_MAX 256

/* ---------------- app ---------------- */
typedef enum { SEC_HOME, SEC_PC, SEC_NOTIF, SEC_DESK } Sec;
typedef enum { SH_NONE, SH_QUICK, SH_SET, SH_CONFIRM, SH_SUM, SH_REPLY, SH_EXIT, SH_PAIR, SH_TOPICS, SH_CAL, SH_WALL, SH_AGENDA, SH_ENTRY, SH_ABOUT, SH_OTA, SH_WIFI, SH_IPHONE, SH_REMIND, SH_REPLIES, SH_CALLSMS, SH_CITY } SheetType;
typedef struct { SheetType type; int i; int danger; char title[96], text[200], ok[40]; void (*fn)(void); int ni; char reply_id[384]; Src reply_src; } Sheet;

typedef struct {
	Canvas *cv, *bg, *bgb;            /* frame, background layer, blurred background */
	char bg_key[220]; int bg_mode;    /* 0 blur 1 weather-crisp 2 kenburns-raw */
	Sec sec; int tab[4], home_i; Sheet sh;
	bool visible, booting, dim, dnd, show; uint32_t boot_t, idle_ms, last_input;
	char toast[160]; uint32_t toast_t; int osd_vol; uint32_t osd_t;
	int held, missed; Notif notifs[NOTIF_MAX]; int nN; Call call;
	Phone ph[2]; PcState pc; Weather wx[8]; int wx_pv; MusicSnap mu;
	Wall walls[WALL_MAX]; int wN; int wall_i; int wall_r;
	int notif_i, ctl_r, ctl_c, set_i;
	char pair_code[8];
	float lens_x, lens_w, lens_tx, lens_tw; int lens_sec; uint32_t lens_t;
	struct { char app[64], title[96], text[200], icon_key[72]; uint32_t col; Src src; LinkPath via; int warn; uint32_t t; } ban[8]; int banN; uint32_t ban_t;
	uint32_t now_ms; float dt; int frame;
	pthread_mutex_t lock;
	char res[400], data[400], pics[400];   /* resource dir, data dir, wallpaper dir */
	bool shift;
	bool amb; uint32_t amb_t;            /* Desk ambient mode: only the chosen view stays on screen */
	struct { int phase, preset, mins, done_today, sessions, streak; bool run, block; uint32_t left_ms, total_ms; time_t day; int focus_min_today;
		int mode;                                     /* 2.1: 0..2 presets, 3 countdown, 4 stopwatch */
		int cd_mins; bool cd_run; uint32_t cd_left, cd_total;
		bool sw_run; uint32_t sw_ms, laps[8]; int nlaps; } fo;
} App;
extern App S;

/* main / navigation */
void go(Sec s, int tab);
void press(Key k);
void toast(const char *fmt, ...);
void dirty(void);
uint32_t now_ms(void);
void app_lock(void); void app_unlock(void);

/* ui.c */
typedef struct { float x, y, w, h; } Rect;
TStyle sty(FontId f, float cq, int w);
TStyle ui(float cq, int w);
TStyle num(float cq);
float txt(TStyle s, float x, float y, float maxw, uint32_t col, const char *str);
float txt_c(TStyle s, float cx, float y, uint32_t col, const char *str);
void card(float x, float y, float w, float h);
void card_r(float x, float y, float w, float h, float r);
void card_focused(float x,float y,float w,float h,float r,bool selected);
void card_strong(float x, float y, float w, float h, float r);
void focus(float x, float y, float w, float h, float r);
float chip(float x, float y, const char *t, bool on, float fs);
void bar(float x, float y, float w, float h, float pct, int cls);
void keycap(float x, float y, const char *k, float *adv);
float hint_item(float x, float y, const char *k, const char *label);
void bignum(TStyle s, float x, float y, uint32_t col, const char *str);
float numu(TStyle ns, float x, float y, uint32_t col, const char *n, const char *u);   /* .n + .u */
float numu_w(TStyle ns, const char *n, const char *u);
float numu_fit(TStyle ns, float x, float y, float maxw, uint32_t col, const char *n, const char *u);
const char *f1s(float v, char *b);   /* 7,6 */
const char *hm(time_t t, char *b);
const char *ago(time_t t, char *b);
void exit_app(void); void exit_now(int bg);
Sec prev_sec_get(void); int prev_tab_get(void); void prev_set(void);
void call_show(void); void link_new_code(void);
void hints_for(const char *h[][2], int *n);
void glass_box(float x, float y, float w, float h, float r);   /* chip-like Liquid Glass fill or plain chip */
const char *link_ip(void);
bool session_hidden(void);
void music_bands(float *out, int n);
void draw_status(void); void draw_tabs(void); void draw_hint(void); void hint_show(void);
extern Canvas *bga; void banner_tick(void); uint32_t hint_time(void);
int bg_service(void); void bg_cache_purge(const char *needle); void scene_change(void); void scene_change_dir(int dir); extern int nav_dir;
void compose_init(void); void compose_update(void); void compose_frame(void); bool compose_busy(void); void compose_reclaimed(void);
void set_bg(const char *key, int mode);
void bg_for_screen(void);
void draw_background(void);
void icon(const char *n, float x, float y, float size, uint32_t col);
float lb(float x, float y, float maxw, const char *t);
void ban_push_via(const char*,const char*,const char*,uint32_t,Src,int,LinkPath);
void ban_push(const char *app, const char *title, const char *text, uint32_t col, Src src, int warn);
const char *src_os(Src s);
const char *src_name(Src s);const char *src_via_name(Src,LinkPath);
void iphone_relay_update(bool,const char*,int);void iphone_state_refresh(void);bool bt_ancs_command(const char *);
uint32_t app_color(const char *app);
void initials(const char *name, char *out);

/* screens */
void scr_home(void); void key_home(Key k);
void scr_pc(int tab); void key_pc(int tab, Key k);
void scr_notif(void); void key_notif(Key k);bool notif_multi_active(void);void notif_multi_cancel(void);
void scr_clock(void); void key_clock(Key k); void clock_bg(void);
void scr_weather(void); void key_weather(Key k);
void scr_music(void); void key_music(Key k);
void scr_wall(void); void key_wall(Key k); void wall_show_tick(void);
void scr_focus(void); void key_focus(Key k); void focus_tick(void); void focus_load(void);
void gpu_extras(void);   /* per-frame GPU parts of the current screen (clock hands, visualiser) */
void ui_kick(int fade_ms); void chrome_kick(void); void ov_kick(void);
void sheet_confirm(const char*,const char*,const char*,int,void (*)(void));
void sheet_open(SheetType t); void sheet_close(void); void scr_sheet(void); void key_sheet(Key k);
void scr_boot(void);
extern const char *FACES[]; extern const int FACE_N;
bool phone_charging(Src s);
int brick_battery(void); bool brick_charging(void);
bool music_peek(Src src, char *title, size_t n, char *artist, size_t m, int *state);
time_t phone_next_alarm(void);
int missed_calls(Src s, char *who, size_t n, time_t *at);   /* 2.1: per phone; -1 = phone not connected */
void face_nixie(struct tm *q); void face_lcd(struct tm *q); void face_words(struct tm *q); void face_info(struct tm *q); void face_world(struct tm *q);
void face_world_key(Key k); float world_city_body(float x, float y, float w, bool draw); void world_city_key(Key k); void face_cache_free(void);
/* notes.c (2.1) */
/* osk.c (2.1): on-screen keyboard with Telex */
void osk_open(const char *title, const char *text, const char *placeholder, int max, void (*done)(const char *)); bool osk_active(void); void osk_key(Key k); void osk_hints(const char *h[][2], int *n); void scr_osk(void);
/* replies.c (2.1): your own quick replies, decline-with-SMS */
void replies_load(void); int custom_reply_n(void); const char *custom_reply(int i); int call_sms_n(void); const char *call_sms(int i);
void call_sms_choose(const char *m); const char *call_sms_take(void);
float replies_body(float x, float y, float w, bool draw); void replies_key(Key k); float callsms_body(float x, float y, float w, bool draw); void callsms_key(Key k);
void notes_load(void); void notes_tick(void); void scr_notes(void); void key_notes(Key k); bool notes_modal(void);
void notes_hints(const char *h[][2], int *n);
const char *note_next_line(char *b, size_t n);
bool note_next_parts(char *when, size_t wn, char *task, size_t tn, char *place, size_t pn);
bool notes_done_id(int id, char *msg, size_t cap); bool notes_snooze_id(int id, char *msg, size_t cap);
float notes_remind_body(float x, float y, float w, bool draw); void notes_remind_key(Key k);
void time_sync_apply(time_t truth, int src); const char *time_sync_line(char *b, size_t n);
int desk_tab_pos(int tab);
/* photopool.c (2.1): Wallhaven photo pools for the automatic wallpaper modes */
const char *auto_photo(void); const char *weather_photo(const char *k); void wall_bg_key(char *k, size_t n);
const char *auto_photo_line(char *b, size_t n); const char *wall_every_name(void);
const char *wx_photo(const char *cond); const char *wx_photo_key(const Weather *d);

/* fx.c */
void fx_set(const char *kind, float wind, float intensity, int clouds, float sx, float sy);
void fx_init(void); void fx_draw(float dt);

/* lunar.c */
typedef struct { int d, m, y, leap; } Lunar;
Lunar lunar(int d, int m, int y);
const char *year_name(int y, char *buf);
const char *day_name(int d, int m, int y, char *buf);
typedef struct { char n[48]; int off, lu; time_t when; int in; } Holiday;
int holidays_on(int d, int m, int y, Holiday *out, int max);
int holidays_upcoming(Holiday *out, int n);
typedef struct { time_t t; char n[384], w[384], cal[160]; int src; time_t end; bool all_day; char id[160]; } CalEvent;
typedef struct { char n[384], due[32], app[160]; int src, done; char id[160], body[4096]; } CalNote;
#define CAL_MAX 64
#define CAL_NOTE_MAX 32
struct cJSON;void cal_ingest(struct cJSON *m,const char *from);
const char *cal_source_status(int kind);
void agenda_sheet_draw(float x,float y,float w,bool draw,float *height);
bool agenda_sheet_key(Key k);
int cal_events(CalEvent *out, int max);
int cal_notes(CalNote *out, int max);
const char *cal_sync_line(char *buf, size_t n);
const char *next_event(char *buf, size_t n);
const char *dshort(time_t t, char *buf);
extern const char *LM[], *DOW[], *DOWS[];
void cal_store(const CalEvent *e, int n, const CalNote *no, int nn, const char *from); void cal_load(void); bool cal_has_sync(void);
int agenda_with_notes(CalEvent *out, int max);   /* notes.c: Google events + Brick notes */

/* data.c — weather, wallpapers, music, settings */
extern const char *WX_PV[];
void weather_init(void); void weather_request(int city); const Weather *wx_view(int city, Weather *tmp);
const char *wx_cond(int code); const char *wx_icon(int code, int day); const char *wx_kind(const Weather *w); const char *wx_scene(const char *kind);
void walls_scan(void); int wall_find(const char *id); const Wall *wall_current(void); Canvas *wall_image(const Wall *w, int thumb);
void wallhaven_topic(int topic); void wallhaven_more(void); void wallhaven_full(const Wall *w); int wallhaven_count(void); bool wallhaven_has_more(void);
extern const char *WH_TOPICS[]; extern const int WH_N; bool wallhaven_busy(void);
void music_poll(void); void music_cmd(int cmd, int value);
void notif_push(Src src, const char *app, const char *from, const char *text, const char *id, bool can_reply);
void call_incoming_via(Src,const char*,const char*,const char*,LinkPath);
void notif_push_via(Src,const char*,const char*,const char*,const char*,bool,LinkPath);
void call_incoming(Src src, const char *app, const char *from, const char *num);
void call_end(int how);
bool notif_import_ios(const char*,const char*,const char*,const char*,time_t,int);
void notifs_load(void); void notifs_save(void);
void data_tick(void); void perf_tick(void); void perf_frame(void); void perf_ui(double ms);
void asset_start(void); void asset_receive(Src src, const char *id, const char *kind, const char *data);
void asset_key(Src src, const char *id, char *out, size_t n);
Canvas *asset_image(const char *key);
void asset_map_app(Src src, Src origin, const char *app, const char *id); const char *asset_app_icon(Src src, const char *app);
const char *asset_bundled_icon(const char *app); Canvas *asset_notif_icon(const char *app, const char *icon_key);
void music_remote_art(Src src, const char *id); void music_asset_ready(const char *key);
void music_select(int source); void music_offline(Src src);
void music_remote(Src, const char *, const char *, const char *, int, int, int, int);
bool iphone_music_send(int cmd); bool iphone_music_ready(void); bool iphone_music_can(int cmd);
bool music_can_seek(void); void music_seek(int seconds); void music_key_tick(void); void music_remote_seek(Src src, bool can);
void music_worker_start(void); void music_publish(void);
void compose_suspend(bool on); int compose_budget_ms(void);
void osd_publish(const Notif *n); bool osd_install(bool enable);

/* net.c */
int http_get(const char *url, char **body, size_t *len, int timeout_s);
int http_download(const char *url, const char *path, int timeout_s);
void link_start(void);
void link_send(Src to, const char *json);
void link_notif_action(Src src,const char *op,const char *id,const char *text,int sms);
void link_pc_cmd(const char *cmd, int value);
void wol_send(const char *mac);
void link_tick(void);

/* hw.c */
void hw_init(void);
void hw_notify(Src src, int call);      /* LED flash + rumble while hidden */
int hw_volume(int delta);               /* -1/+1, returns 0..20 */
void hw_backlight(bool on);

/* session.c */
int session_start(int argc, char **argv);
void session_poll(void);
bool session_background(void);         /* releases display; returns true when re-attached */
void session_quit(void);

/* platform: GPU compositing of premultiplied ARGB textures */
typedef struct PTex PTex;
PTex *tex_new(int w, int h);
void tex_free(PTex *t);
void tex_upload(PTex *t, const Canvas *c, int x, int y);   /* copies the rect (x, y, w, h) of c; re-uploaded automatically after the display comes back */
int tex_w(const PTex *t); int tex_h(const PTex *t);
void plat_begin(void);
void plat_draw(PTex *t, float dx, float dy, float dw, float dh, float alpha, float angle, uint32_t mod);
void plat_fill(float x, float y, float w, float h, uint32_t col);
void plat_end(void);
int plat_init(int *w, int *h);
Key plat_poll(bool *down);
void plat_release(void);
int plat_reclaim(void);
void plat_quit(void);
const char *dev_model(void);   /* "brick" or "smartpros" (2.1.1) */
const char *dv(const char *s);   /* Desk UI text: "Brick" → the device it runs on */
#endif
