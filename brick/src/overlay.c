/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — toast, banner, incoming call, volume OSD, dimming, boot splash and all sheets.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "third_party/cJSON.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern void exit_now(int bg);
static inline float easeback_unused(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; float c = 1.70158f * 1.1f; return 1 + (c + 1) * powf(t - 1, 3) + c * powf(t - 1, 2); }
static bool lg(void) { return T()->glass && ST.glass; }
static bool paper(void) { return !strcmp(T()->id, "paper"); }

/* overlay panel background: --card mixed with black, white on paper, Liquid Glass when enabled */
static void panel_raw(float x, float y, float w, float h, float r, float card_pct, uint32_t border) {
	const Theme *t = T(); Canvas *c = S.cv;
	g_shadow(c, x, y, w, h, r, U(3), U(2), rgba(0, 0, 0, lg() ? .28f : .5f));
	if (lg()) { g_glass(c, bga, x, y, w, h, r, t->gls1, t->gls2, 1, 1); g_radial(c, x, y, w, h, r, x + w * .18f, y - h * .12f, w * 1.3f, h * .7f, t->spec2); g_rrect_rim(c, x, y, w, h, r, 1.2f, t->rim1, t->rim2); if (border) g_rrect_stroke(c, x, y, w, h, r, 1.4f, border); return; }
	uint32_t bg = paper() ? rgba(255, 255, 255, .94f) : mixc(t->card | 0xff000000u, 0xff000000u, 1 - card_pct);
	if (!paper()) bg = with_a(bg, fminf(1, A_(t->card) / 255.f * card_pct + (1 - card_pct)));
	g_glass(c, S.bgb, x, y, w, h, r, bg, bg, 1, 1);
	g_rrect_stroke(c, x, y, w, h, r, 1, border ? border : t->bd);
}
static Canvas *pane_cache;static struct {float x,y,w,h,r,pct;uint32_t border;int bg,glass;const Theme *theme;} pane_key;
void panel_cache_free(void){cv_free(pane_cache);pane_cache=NULL;}
static void panel(float x,float y,float w,float h,float r,float pct,uint32_t border){
 extern int bg_visual_id;typeof(pane_key) k;memset(&k,0,sizeof k);k.x=x;k.y=y;k.w=w;k.h=h;k.r=r;k.pct=pct;k.border=border;k.bg=bg_visual_id;k.glass=ST.glass;k.theme=T();
 if(!pane_cache||memcmp(&k,&pane_key,sizeof k)){panel_cache_free();Canvas *old=S.cv;pane_cache=cv_new(W_,H_);if(!pane_cache){panel_raw(x,y,w,h,r,pct,border);return;}S.cv=pane_cache;g_clear(S.cv,0);panel_raw(x,y,w,h,r,pct,border);S.cv=old;pane_key=k;}
 g_blit_pm(S.cv,pane_cache,0,0);
}
static void avatar(float x, float y, float s, float r, uint32_t col, const char *txt_, const char *ic_, const char *os, float fs);
void avatar_pub(float x, float y, float s, float r, uint32_t col, const char *t, const char *ic, const char *os, float fs) { avatar(x, y, s, r, col, t, ic, os, fs); }
static void avatar(float x, float y, float s, float r, uint32_t col, const char *txt_, const char *ic_, const char *os, float fs) {
	g_rrect(S.cv, x, y, s, s, r, col | 0xff000000u);
	if (ic_) icon(ic_, x + s * .25f, y + s * .25f, s * .5f, 0xffffffff);
	else { TStyle st = sty(F_UI, fs, 700); st.lh = 1; float tw = text_w(st, txt_); text_draw(S.cv, st, x + s / 2 - tw / 2, y + s / 2 - st.px / 2, 0, 0xffffffff, txt_); }
	if (os) {
		TStyle st = sty(F_UI, 1.3f, 700); st.lh = 1; float tw = text_w(st, os), bw = tw + U(1.2f), bh = U(1.3f) + U(.8f);
		float bx = x + s + U(.8f) - bw, by = y + s + U(.8f) - bh;
		g_rrect(S.cv, bx, by, bw, bh, U(.8f), 0xff0c0f11); g_rrect_stroke(S.cv, bx, by, bw, bh, U(.8f), 1, rgba(255, 255, 255, .25f));
		text_draw(S.cv, st, bx + U(.6f), by + U(.4f), 0, 0xffffffff, os);
	}
}

/* ---------- banner queue ---------- */
void ban_push(const char *app,const char *title,const char *text,uint32_t col,Src src,int warn){ban_push_via(app,title,text,col,src,warn,src==SRC_IOS?VIA_PHONE_LINK:VIA_WIFI);}
void ban_push_via(const char *app,const char *title,const char *text,uint32_t col,Src src,int warn,LinkPath via){
	if (S.banN >= 8) return;
	typeof(S.ban[0]) *b = &S.ban[S.banN++];
	snprintf(b->app, sizeof b->app, "%s", app); snprintf(b->title, sizeof b->title, "%s", title); snprintf(b->text, sizeof b->text, "%s", text ? text : "");
	b->col=col;b->src=src;b->via=via; b->warn = warn; snprintf(b->icon_key,sizeof b->icon_key,"%s",asset_app_icon(src,app));
	if (S.banN == 1) S.ban_t = now_ms();
	ov_kick();
}
/* the compositor slides the banner in and out; the queue advances in banner_tick() */
void banner_tick(void) {
	if (S.banN && now_ms() - S.ban_t > 4800 + 520) { memmove(&S.ban[0], &S.ban[1], sizeof S.ban[0] * (S.banN - 1)); S.banN--; S.ban_t = now_ms(); ov_kick(); }
}
void draw_banner_at(void) {
	if (!S.banN) return;
	typeof(S.ban[0]) *b = &S.ban[0]; const Theme *t = T();
	float x = U(3), w = W_ - U(6), h = U(11.4f), y = U(2.2f);
	if (b->text[0] == 0) h = U(9);
	panel(x, y, w, h, U(t->r + .6f), .7f, b->warn ? t->warn : 0);
	char av[16]; initials(ST.priv == 2 ? b->app : b->title, av);
	bool sys = b->warn;
	float ay = y + h / 2 - U(3.3f);
	avatar(x + U(2.2f), ay, U(6.6f), U(1.8f), b->col, av, sys ? "bolt" : NULL, sys ? NULL : src_os(b->src), 2.4f);
	Canvas *logo=asset_notif_icon(b->app,b->icon_key);if(logo&&!sys)g_image(S.cv,logo,x+U(2.2f),ay,U(6.6f),U(6.6f),U(1.8f),1);
	float tx = x + U(2.2f) + U(6.6f) + U(2), tw = w - (tx - x) - U(2.2f), ty = y + U(1.6f);
	char l1[160]; if (sys) snprintf(l1, sizeof l1, "%s · bây giờ", b->app); else snprintf(l1, sizeof l1, "%s · %s", b->app, src_via_name(b->src,b->via));
	const char *title = ST.priv == 2 && !sys ? "Thông báo mới" : b->title;
	/* Same card for Android, PC and iPhone: sender first, then app and device. */
	if (!sys) { txt(ui(2.4f, 600), tx, ty, tw, t->ink, title); ty += U(2.4f) * 1.35f; txt(ui(1.8f, 400), tx, ty, tw, t->mut, l1); ty += U(1.8f) * 1.35f; }
	else { txt(ui(1.8f, 400), tx, ty, tw, t->mut, l1); ty += U(1.8f) * 1.35f; txt(ui(2.4f, 600), tx, ty, tw, t->ink, title); ty += U(2.4f) * 1.35f; }
	const char *body = sys ? b->text : ST.priv == 0 ? b->text : ST.priv == 1 ? "Tin nhắn mới" : "";
	if (body[0]) text_wrap(S.cv, ui(2.15f, 400), tx, ty, tw, 2, with_a(t->ink, .88f), body);
}

/* ---------- incoming call ---------- */
static bool call_hidden;
bool call_card_visible(void) { return S.call.active && !call_hidden && S.sh.type != SH_CALLSMS; }
void call_show(void) { call_hidden = false; dirty(); ov_kick(); }
static bool call_command(const char *op){if(S.call.via==VIA_ANCS){cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"t","call");cJSON_AddStringToObject(j,"op",op);cJSON_AddStringToObject(j,"id",S.call.id);char *json=cJSON_PrintUnformatted(j);bool ok=json&&bt_ancs_command(json);free(json);cJSON_Delete(j);return ok;}extern void link_call_action(Src,const char*,const char*,const char*);link_call_action(S.call.src,op,S.call.id,S.call.app);return true;}
bool call_reject_now(char *msg,size_t n){
	bool ios=S.call.src==SRC_IOS;
	if(S.call.via==VIA_ANCS&&!(S.call.flags&16)){snprintf(msg,n,"iPhone không cho từ chối cuộc gọi này");return false;}
	if(!call_command("reject")){snprintf(msg,n,"%s",ios?"Chưa gửi được lệnh tới iPhone":"Chưa gửi được lệnh tới điện thoại");return false;}
	call_end(1);snprintf(msg,n,"%s",ios?"Đã từ chối cuộc gọi trên iPhone":"Đã từ chối cuộc gọi");return true;
}
void call_silence_now(char *msg,size_t n){S.call.silent=true;if(S.call.via!=VIA_ANCS)call_command("silence");snprintf(msg,n,"%s",S.call.via==VIA_ANCS?dv("Đã tắt báo cuộc gọi trên Brick"):"Đã tắt chuông");}
bool call_key(Key k) {
	if(k==K_A&&S.call.via==VIA_ANCS){S.call.silent=true;toast(dv("Đã tắt báo cuộc gọi trên Brick"));return true;}
	if(k==K_B&&S.call.via==VIA_ANCS&&!(S.call.flags&16)){call_hidden=true;ov_kick();return true;}
	if (k == K_A) { S.call.silent = true; call_command("silence"); toast("Đã tắt chuông"); return true; }
	if (k == K_B) {
		bool ios=S.call.src==SRC_IOS;if(S.call.via==VIA_ANCS&&!(S.call.flags&16)){toast("iPhone không cung cấp nút từ chối cho cuộc gọi này");return true;}if(!call_command("reject")){toast("Chưa gửi được lệnh tới iPhone Bluetooth");return true;}
		call_end(1); toast(ios ? "Đã gửi yêu cầu từ chối tới iPhone" : "Đã gửi yêu cầu từ chối cuộc gọi"); return true;
	}
	if (k == K_X && S.call.src == SRC_AND && S.call.via != VIA_ANCS && !S.call.id[0]) { sheet_open(SH_CALLSMS); S.sh.i = 0; ov_kick(); return true; }
	if (k == K_Y) { call_hidden = true; ov_kick(); return true; }
	return false;
}
void draw_call_at(void) {
	if (!S.call.active || call_hidden) return;
	const Theme *t = T(); Canvas *c = S.cv; Call *cl = &S.call;
	float w = U(62), h = U(43), x = W_ / 2 - w / 2, y = H_ / 2 - h / 2;
	g_shadow(c, x, y, w, h, U(t->r + 1.2f), U(4), U(3), rgba(0, 0, 0, .6f));
	g_shadow(c, x, y, w, h, U(t->r + 1.2f), U(3), 0, with_a(t->ac, .25f));
	panel(x, y, w, h, U(t->r + 1.2f), .6f, t->ac);
	float cx = W_ / 2, cy = y + U(3.5f) + U(6.5f);
	for (int j = (int)(cy - U(6.5f)); j < cy + U(6.5f); j++) { float tt = (j - (cy - U(6.5f))) / U(13); float hw = sqrtf(fmaxf(0, U(6.5f) * U(6.5f) - (j + .5f - cy) * (j + .5f - cy))); g_fill(c, cx - hw, j, hw * 2, 1, mixc(t->ac, t->ac2, tt)); }
	char av[16]; initials(cl->from, av); TStyle is = ui(4.4f, 600); is.lh = 1; float tw = text_w(is, av); text_draw(c, is, cx - tw / 2, cy - is.px / 2, 0, t->acink, av);
	Canvas *logo = asset_notif_icon(cl->app, ""); if (logo) g_image(c, logo, cx - U(6.5f), cy - U(6.5f), U(13), U(13), U(3), 1);
	float ty = cy + U(6.5f) + U(1.6f); char l[200];
	if (cl->via == VIA_ANCS) snprintf(l, sizeof l, "%s · iPhone%s", cl->app, cl->silent ? dv(" · tắt báo Brick") : "");
	else if(cl->src==SRC_IOS)snprintf(l,sizeof l,"%s đến · %s%s",cl->app,src_via_name(cl->src,cl->via),cl->silent?" · đã tắt chuông" : "");
	else if (strcmp(src_via_name(cl->src,cl->via), src_os(cl->src))) snprintf(l, sizeof l, "%s · %s (%s)%s", cl->app, src_via_name(cl->src,cl->via), src_os(cl->src), cl->silent ? " · đã tắt chuông" : "");
	else snprintf(l, sizeof l, "%s · %s%s", cl->app, src_os(cl->src), cl->silent ? " · đã tắt chuông" : "");
	/* Caller first, then app and device: the same card as iPhone calls. */
	txt_c(ui(4.4f, 700), cx, ty, t->ink, ST.priv == 2 ? "Cuộc gọi đến" : cl->from); ty += U(4.4f) * 1.35f + U(.3f);
	txt_c(ui(1.8f, 400), cx, ty, t->mut, l); ty += U(1.8f) * 1.35f + U(.3f);
	txt_c(ui(1.8f, 400), cx, ty, t->mut, cl->num); ty += U(1.8f) * 1.35f + U(2);
	bool sms = cl->src == SRC_AND && cl->via != VIA_ANCS && !cl->id[0];   /* phone call on Android: decline with a text */
	const char *acts[4][2] = {{"A", cl->via==VIA_ANCS?dv("Tắt báo Brick"):"Tắt chuông"}, {"B", cl->via==VIA_ANCS&&!(cl->flags&16)?"Ẩn":"Từ chối"}, {"X", "Từ chối + nhắn"}, {"Y", "Ẩn"}};
	if (!sms) { acts[2][0] = acts[3][0]; acts[2][1] = acts[3][1]; }
	int na = sms ? 4 : 3; float aw[4], tot = 0; TStyle as = ui(1.9f, 400);
	for (int i = 0; i < na; i++) { aw[i] = U(3.3f) + U(.7f) + text_w(as, acts[i][1]) + U(2.8f); tot += aw[i] + (i ? U(1.4f) : 0); }
	float ax = cx - tot / 2;
	for (int i = 0; i < na; i++) { g_rrect(c, ax, ty, aw[i], U(4.7f), U(1.2f), t->chip); float kw; keycap(ax + U(1.4f), ty + U(.8f), acts[i][0], &kw); txt(as, ax + U(1.4f) + kw + U(.7f), ty + U(1.05f), 0, t->ink, acts[i][1]); ax += aw[i] + U(1.4f); }
	ty += U(4.7f) + U(1.4f);
	txt_c(ui(1.8f, 400), cx, ty, t->mut, cl->src == SRC_PC ? "Nghe trên PC" : "Nghe máy trên điện thoại");
}

/* ---------- toast, OSD, dim ---------- */
void draw_toast_at(void) {
	if (!S.toast[0]) return;
	float k = 1;
	TStyle st = ui(2, 400); float tw = fminf(text_w(st, S.toast), U(92) - U(4.8f)), w = tw + U(4.8f), h = U(2) * 1.35f + U(2.2f);
	float x = W_ / 2 - w / 2, y = H_ - U(4.5f) - h + U(3) * (1 - k);
	Canvas *tmp = S.cv; (void)tmp;
	panel(x, y, w, h, h / 2, .6f, 0);
	txt(st, x + U(2.4f), y + U(1.1f), U(92) - U(4.8f), with_a(T()->ink, k), S.toast);
}
void draw_osd_at(void) {
	if (!S.osd_t) return;
	const Theme *t = T(); float w = U(5.6f), h = U(34), x = W_ - U(3) - w, y = H_ / 2 - h / 2;
	panel(x, y, w, h, U(3), 1, 0);
	float pct = S.osd_vol * 5.f;   /* msettings volume 0..20 */
	icon(pct <= 0 ? "mute" : "vol", x + w / 2 - U(1.1f), y + U(1.2f), U(2.2f), t->ink);
	float tx = x + w / 2 - U(.6f), ty = y + U(4.6f), th = h - U(4.6f) - U(4.2f);
	g_rrect(S.cv, tx, ty, U(1.2f), th, U(.6f), t->trk);
	g_rrect(S.cv, tx, ty + th * (1 - pct / 100), U(1.2f), th * pct / 100, U(.6f), t->ac);
	char b[8]; snprintf(b, sizeof b, "%d", (int)pct); txt_c(sty(F_UI, 1.7f, 700), x + w / 2, y + h - U(3.4f), t->ink, b);
}

void scr_boot(void) {
	const Theme *t = T(); Canvas *c = S.cv; g_clear(c, t->pg);
	float s = U(13), cx = W_ / 2, cy = H_ / 2 - U(6);
	float sc = 1, ss = s;
	g_shadow(c, cx - ss / 2, cy - ss / 2, ss, ss, U(3.4f) * sc, U(3), U(2), with_a(t->ac, .4f));
	g_rrect_v(c, cx - ss / 2, cy - ss / 2, ss, ss, U(3.4f) * sc, t->ac, t->ac2);
	static Canvas *brand; if(!brand){char path[600];snprintf(path,sizeof path,"%s/branding/icon.png",S.res);brand=img_load(path,256);}if(brand)g_image(c,brand,cx-U(5.4f),cy-U(5.4f),U(10.8f),U(10.8f),U(2),1);else icon("clock", cx-U(3.5f), cy-U(3.5f), U(7),t->acink);
	float y = cy + s / 2 + U(1.2f) + U(1.2f);
	txt_c(ui(4, 700), cx, y, t->ink, "NXT Retro Desk"); y += U(4) * 1.35f + U(1.2f);
	txt_c(ui(2.1f, 400), cx, y, t->mut, "Đang tìm điện thoại và PC…");
}

/* ======================= sheets ======================= */
static const char *EXITS[2][2] = {{"Chạy nền", "Vẫn nhận tin nhắn, cuộc gọi, thông báo PC khi chơi game"}, {"Tắt hẳn", "Không nhận thông báo cho tới khi mở lại app"}};
static Notif *reply_target(void){for(int i=0;i<S.nN;i++)if(S.notifs[i].src==S.sh.reply_src&&!strcmp(S.notifs[i].id,S.sh.reply_id))return &S.notifs[i];return NULL;}
static const char *QR[] = {
 "Mình đang chơi game, lát nữa trả lời nhé", "Mình đang bận, lát nữa nhắn lại nhé", "OK, mình đã nhận được", "Cảm ơn nha!",
 "Đợi mình 5 phút nhé", "Khoảng 15 phút nữa mình trả lời", "Mình sẽ gọi lại sau 30 phút", "Có việc gấp thì gọi cho mình nhé",
 "Mình đang làm việc, chưa nhắn được", "Mình đang họp, lát nữa gọi lại", "Mình đang đi đường, sẽ nhắn sau", "Mình đang tập gym, xong mình trả lời nhé",
 "Mình đang về rồi", "Bạn gửi địa chỉ cho mình nhé", "Để mình xem rồi báo lại nha", "Chúc bạn một ngày tốt lành!"};
#define QR_N ((int)(sizeof QR/sizeof *QR))
/* yours first (Cài đặt › Tin nhắn nhanh), then the built-in lines */
const char *quick_reply(int i){int c=custom_reply_n();return i<0?"":i<c?custom_reply(i):i-c<QR_N?QR[i-c]:"";}
int quick_reply_n(void){return custom_reply_n()+QR_N;}
void notif_quick_reply(Notif *n,const char *text){link_notif_action(n->src,"reply",n->id,text,n->kind!=0);snprintf(n->replied,sizeof n->replied,"%s",text);n->read=true;n->reply_pending=true;n->reply_at=now_ms();notifs_save();}
extern const char *WH_TOPICS[];
typedef struct { char l[120], v[80]; } Row;

static int quick_rows(Row *r) {
	int n = 0;
#define R(a, ...) do { snprintf(r[n].l, sizeof r[n].l, "%s", a); snprintf(r[n].v, sizeof r[n].v, __VA_ARGS__); n++; } while (0)
	R("Kết nối thiết bị", "Android · iPhone · PC");
	R("Thông báo khi chơi game", "%s", ST.gnot ? "Chỉ cuộc gọi" : "Hiện tất cả");
	R("Không làm phiền", "%s", S.dnd ? "Bật" : "Tắt");
	{ char l[120]; snprintf(l, sizeof l, "Nhạc · %s", S.mu.ok && S.mu.title[0] ? S.mu.title : "chưa có bài"); R(l, "%s", S.mu.state == 1 ? "Đang phát" : "Tạm dừng"); }
	if (S.pc.link == 2) { if (S.pc.mute) R("Âm lượng PC", "Tắt tiếng"); else R("Âm lượng PC", "%d%%", S.pc.vol); } else R("Âm lượng PC", "—");
	R("Giao diện", "%s", THEME_NAMES[ST.th]);
	static const char *EM[] = {"Hỏi", "Chạy nền", "Tắt hẳn"}; R("Thoát app", "%s", EM[ST.exit_mode % 3]);
#undef R
	return n;
}
static const char *ONOFF(int v) { return v ? "Bật" : "Tắt"; }
#define SET_N 20
static void set_row(int i, Row *r) {
 if(i==19){snprintf(r->l,sizeof r->l,"Tin nhắn nhanh");snprintf(r->v,sizeof r->v,"%d câu của bạn ›",custom_reply_n());return;}
 if(i==18){snprintf(r->l,sizeof r->l,"Đồng bộ giờ qua mạng");snprintf(r->v,sizeof r->v,"%s ‹›",ST.tsync?"Bật":"Tắt");return;}
 if(i==17){snprintf(r->l,sizeof r->l,"Tự ẩn thanh tab khi không thao tác");if(ST.desk_idle)snprintf(r->v,sizeof r->v,"%d giây ‹›",ST.desk_idle);else snprintf(r->v,sizeof r->v,"Tắt ‹›");return;}
 if(i==15){snprintf(r->l,sizeof r->l,"Cập nhật OTA");snprintf(r->v,sizeof r->v,"Kiểm tra bản mới");return;}if(i==16){snprintf(r->l,sizeof r->l,"Thông tin / Tác giả / Donate");snprintf(r->v,sizeof r->v,"v" DESK_VERSION " · %s",desk_rom_label());return;}
 if(i==0){snprintf(r->l,sizeof r->l,"Kết nối thiết bị");snprintf(r->v,sizeof r->v,"Android · iPhone · PC");return;}if(i==1){snprintf(r->l,sizeof r->l,"Hình nền và nền mờ");snprintf(r->v,sizeof r->v,"Có sẵn · Online · Tự đổi");return;}i-=2;
	static const char *EM[] = {"Hỏi mỗi lần", "Luôn chạy nền", "Luôn tắt hẳn"}, *SM[] = {"Đồng hồ", "Thời tiết", "Thư viện ảnh online"}, *PR[] = {"Hiện đầy đủ", "Chỉ tên người gửi", "Ẩn hết"}, *DM[] = {"Tắt", "Sau 30 giây", "Sau 2 phút"}, *NM[] = {"Tự động 22h–6h", "Luôn bật", "Tắt"};
	const char *L[13] = {"Giao diện", "Hiệu ứng Liquid Glass (bộ Tối giản)", "Khi thoát app", "Mở app khi chưa kết nối", "Thông báo khi chơi game", "Nội dung trên banner", "Tự mở PC khi chạy game", "Cảnh báo nhiệt độ và tụt FPS", "Tự giảm sáng khi không dùng", "Đồng hồ ban đêm (tông đỏ)", "Đồng bộ Google Calendar", "Đồ họa và nhiệt độ", "Thông báo nổi khi chạy nền"};
	const char *V[13] = {THEME_NAMES[ST.th], ONOFF(ST.glass), EM[ST.exit_mode % 3], SM[ST.start % 3], ST.gnot ? "Chỉ cuộc gọi" : "Hiện tất cả", PR[ST.priv % 3], ONOFF(ST.auto_pc), ONOFF(ST.alerts), DM[ST.dim % 3], NM[ST.night % 3], "Mở", ST.perf==1?"Ưu tiên 60 FPS":ST.perf==2?"Tiết kiệm điện":"Tự động cân bằng", ST.overlay?"Bật · Y để kiểm tra":"Tắt · chỉ LED và rung"};
	snprintf(r->l, sizeof r->l, "%s", L[i]); snprintf(r->v, sizeof r->v, "%s ‹›", V[i]);
}
static void set_change(int i, int d) {
 if(i==19){sheet_open(SH_REPLIES);S.sh.i=0;return;}
 if(i==18){ST.tsync=!ST.tsync;settings_save();toast(ST.tsync?dv("Giờ Brick sẽ theo giờ mạng"):"Đã tắt đồng bộ giờ");dirty();return;}
 if(i==17){static const int secs[]={0,5,10,15,30,60};int k=0;for(int j=0;j<6;j++)if(secs[j]==ST.desk_idle)k=j;ST.desk_idle=secs[(k+(d>0?1:5))%6];settings_save();dirty();return;}if(i==15){sheet_open(SH_OTA);return;}if(i==16){sheet_open(SH_ABOUT);return;}if(i==0){sheet_open(SH_PAIR);return;}if(i==1){sheet_open(SH_WALL);bg_for_screen();return;}i-=2;
	switch (i) {
		case 0: ST.th = (ST.th + d + THEME_N) % THEME_N; theme_apply(); break;
		case 1: ST.glass = !ST.glass; theme_apply(); break;
		case 2: ST.exit_mode = (ST.exit_mode + d + 3) % 3; break;
		case 3: ST.start = (ST.start + d + 3) % 3; break;
		case 4: ST.gnot = !ST.gnot; break;
		case 5: ST.priv = (ST.priv + d + 3) % 3; break;
		case 6: ST.auto_pc = !ST.auto_pc; break;
		case 7: ST.alerts = !ST.alerts; break;
		case 8: ST.dim = (ST.dim + d + 3) % 3; break;
		case 9: ST.night = (ST.night + d + 3) % 3; break;
		case 10: sheet_open(SH_CAL); return;
		case 11: ST.perf=(ST.perf+d+3)%3; break;
        case 12: if(osd_install(!ST.overlay)){ST.overlay=!ST.overlay;toast(ST.overlay?"Đã bật banner hệ thống · Y để kiểm tra":"Đã tắt banner nổi");}else toast("Không bật được banner · kiểm tra file thư viện");break;
	}
	settings_save(); bg_for_screen();
}
/* Calendar sources available in the PC/Android build. */
static const char *CALR[][3] = {
 {"Google Calendar", "Cấp quyền Lịch trong app Android", "Android"},
 {"Ngày lễ và lịch âm", "Tính sẵn trên Brick", "Đang bật"},
};
#define CAL_N 2

static bool topics_wall;
void sheet_open(SheetType t) { if(t==SH_TOPICS)topics_wall=S.sh.type==SH_WALL; memset(&S.sh, 0, sizeof S.sh); S.sh.type = t; if (t == SH_TOPICS) S.sh.i = topics_wall?ST.wh_topic:ST.gallery_topic;if(t==SH_WALL){S.wall_i=-1;for(int i=0;i<S.wN;i++)if(S.walls[i].kind==ST.wsrc&&(ST.wsrc!=2||S.walls[i].topic==ST.wh_topic)){S.wall_i=i;break;}} dirty(); }
void sheet_close(void) { S.sh.type = SH_NONE; dirty(); }

static float foot(float x, float y, bool draw, const char *keys[][2], int n, const char *tail) {
	if (!draw) return U(.8f) + U(3.1f);
	y += U(.8f); float cx = x;
	for (int i = 0; i < n; i++) { float kw; keycap(cx, y, keys[i][0], &kw); cx += kw + U(.7f); cx += txt(ui(1.85f, 400), cx, y + U(.15f), 0, T()->mut, keys[i][1]) + U(1.2f); }
	if (tail) txt(ui(1.85f, 400), cx - U(.8f), y + U(.15f), W_ - cx - U(10), T()->mut, tail);
	return U(.8f) + U(3.1f);
}
static float qi(float x, float y, float w, bool draw, const char *l, const char *v, bool f, const char *ic_) {
	float h = U(2.15f) * 1.35f + U(1.9f);
	if (!draw) return h + U(.6f);
	const Theme *t = T();
	if (lg()) { g_glass(S.cv, bga, x, y, w, h, U(1.4f), t->gl, t->gl2, 1, 1); g_rrect_rim(S.cv, x, y, w, h, U(1.4f), 1, t->rim1, t->rim2); }
	else g_rrect(S.cv, x, y, w, h, U(1.4f), t->chip);
	if (f) focus(x, y, w, h, U(1.4f));
	float tx = x + U(1.6f); TStyle st = ui(2.15f, 400);
	if (ic_) { icon(ic_, tx, y + h / 2 - U(1.35f), U(2.7f), t->ink); tx += U(2.7f) + U(1.6f); }
	float vw = 0; if (v && v[0]) { TStyle vs = ui(2.15f, 600); vs.flags = T_RIGHT; vw = text_w(vs, v); text_draw(S.cv, vs, x + w - U(1.6f), y + U(.95f), 0, t->ac, v); }
	txt(st, tx, y + U(.95f), w - (tx - x) - vw - U(3.4f), t->ink, l);
	return h + U(.6f);
}

static float sheet_body(float x, float y, float w, bool draw) {
	const Theme *t = T(); Sheet *sh = &S.sh; float y0 = y; char b[200];
	TStyle h3 = ui(3, 600);
#define H3(str) do { if (draw) txt(h3, x, y, w, t->ink, str); y += U(3) * 1.35f + U(1.4f); } while (0)
	if(sh->type==SH_ABOUT){float h;about_sheet_draw(x,y,w,draw,&h);return h;}
	if(sh->type==SH_OTA){float h;ota_sheet_draw(x,y,w,draw,&h);return h;}
	switch (sh->type) {
		case SH_QUICK: {
			time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt);
			if (draw) { float tw = txt(h3, x, y, 0, t->ink, "Bảng nhanh "); snprintf(b, sizeof b, "· %02d:%02d", lt.tm_hour, lt.tm_min); txt(ui(1.85f, 400), x + tw, y + U(.9f), 0, t->mut, b); }
			y += U(3) * 1.35f + U(1.4f);
			if (S.pc.link == 2) { if (S.pc.gaming) snprintf(b, sizeof b, "%s · %.0f FPS · GPU %.0f°C", S.pc.game, S.pc.fps, S.pc.gpu_temp); else snprintf(b, sizeof b, "PC đã kết nối · không chạy game"); }
			else snprintf(b, sizeof b, "PC chưa kết nối");
			if (draw) { icon("pc", x, y + U(.1f), U(2.7f), t->ink); txt(ui(2.15f, 400), x + U(4.3f), y, w, t->ink, b); }
			y += U(2.15f) * 1.35f + U(.8f);
			for (int i = 0; i < S.nN && i < 2; i++) {
				Notif *n = &S.notifs[i]; float rh = U(.9f) * 2 + U(2) * 1.35f + U(1.9f) * 1.35f * 1.2f;
				if (draw) {
					char av[16]; initials(ST.priv == 2 ? n->app : n->from, av);
					avatar(x, y + U(.9f), U(4.4f), U(1.2f), app_color(n->app), av, NULL, NULL, 1.8f);
					const char *ti = ST.priv == 2 ? "Thông báo mới" : n->from;
					float tx = x + U(4.4f) + U(1.4f), tw2 = txt(ui(2, 600), tx, y + U(.9f), w * .45f, t->ink, ti);
					uint32_t m = (uint32_t)((time(NULL) - n->t) / 60); char ag[32]; if (!n->t) snprintf(ag, 32, "Đã có sẵn"); else if (m < 1) snprintf(ag, 32, "vừa xong"); else if (m < 60) snprintf(ag, 32, "%u phút", m); else { struct tm q; localtime_r(&n->t, &q); snprintf(ag, 32, "%02d:%02d", q.tm_hour, q.tm_min); }
					snprintf(b, sizeof b, "%s · %s · %s", n->app, src_os(n->src), ag); txt(ui(1.85f, 400), tx + tw2 + U(.8f), y + U(1.05f), w - (tx - x) - tw2, t->mut, b);
					const char *bd = ST.priv == 0 ? n->text : ST.priv == 1 ? "Tin nhắn mới" : n->text;
					txt(ui(1.9f, 400), tx, y + U(.9f) + U(2) * 1.35f, w - (tx - x), with_a(t->ink, .88f), bd);
					g_fill(S.cv, x, y + rh - 1, w, 1, t->bd);
				}
				y += rh;
			}
			y += U(1);
			Row r[8]; int n = quick_rows(r);
			for (int i = 0; i < n; i++) y += qi(x, y, w, draw, r[i].l, r[i].v, i == sh->i, NULL);
			const char *k[][2] = {{"↑↓", "Chọn"}, {"A", "Đổi"}, {"←→", "Chỉnh"}, {"B", "Đóng"}};
			y += foot(x, y, draw, k, 4, NULL); break;
		}
		case SH_SET: {
			H3("Cài đặt");
			int st = sh->i - 4; if (st < 0) st = 0; if (st > SET_N - 9) st = SET_N - 9;
			for (int i = st; i < st + 9; i++) { Row r; set_row(i, &r); y += qi(x, y, w, draw, r.l, r.v, i == sh->i, NULL); }
			snprintf(b, sizeof b, "Đã ghép đôi: %s · %s", S.pc.name[0] ? S.pc.name : "chưa có PC", S.ph[0].name[0] ? S.ph[0].name : "chưa có Android");
			if (draw) txt(ui(1.85f, 400), x, y + U(.8f), w, t->mut, b);
			y += U(.8f) + U(1.85f) * 1.35f; break;
		}
		case SH_CAL: {
			H3("Đồng bộ Google Calendar");
			for (int i = 0; i < CAL_N; i++) {
				float h = U(2.15f) * 1.35f + U(1.85f) * 1.35f + U(1.6f);
				if (draw) {
					if (lg()) { g_glass(S.cv, bga, x, y, w, h, U(1.4f), t->gl, t->gl2, 1, 1); g_rrect_rim(S.cv, x, y, w, h, U(1.4f), 1, t->rim1, t->rim2); } else g_rrect(S.cv, x, y, w, h, U(1.4f), t->chip);
					if (i == sh->i) focus(x, y, w, h, U(1.4f));
					txt(ui(2.15f, 600), x + U(1.6f), y + U(.8f), w * .7f, t->ink, CALR[i][0]);
					txt(ui(1.85f, 400), x + U(1.6f), y + U(.8f) + U(2.15f) * 1.35f, w * .7f, t->mut, dv(CALR[i][1]));
					bool on = !strcmp(CALR[i][2], "Đang bật"); TStyle tg = ui(1.7f, 500); float tw = text_w(tg, CALR[i][2]) + U(2);
					float tx = x + w - U(1.6f) - tw, ty = y + h / 2 - U(1.5f);
					g_rrect_stroke(S.cv, tx, ty, tw, U(3), U(.7f), 1, on ? t->ac : t->warn); txt(tg, tx + U(1), ty + U(.45f), 0, on ? t->ac : t->warn, CALR[i][2]);
				}
				y += h + U(.6f);
			}
			if (draw) text_wrap(S.cv, ui(1.85f, 400), x, y + U(.6f), w, 2, t->mut, "Desk → Đồng hồ → X để xem Google Calendar. Bản lưu vẫn đọc được khi điện thoại ngắt kết nối.");
			y += U(.6f) + U(1.85f) * 1.35f * 2;
			const char *k[][2] = {{"↑↓", "Xem"}, {"B", "Quay lại Cài đặt"}};
			y += foot(x, y, draw, k, 2, NULL); break;
		}
		case SH_REMIND: y += notes_remind_body(x, y, w, draw); break;
		case SH_REPLIES: y += replies_body(x, y, w, draw); break;
		case SH_CALLSMS: y += callsms_body(x, y, w, draw); break;
		case SH_CITY: y += world_city_body(x, y, w, draw); break;
		case SH_CONFIRM: {
			H3(sh->title);
			if (draw) text_wrap(S.cv, ui(2.3f, 400), x, y, w, 3, with_a(t->ink, .85f), sh->text);
			y += U(2.3f) * 1.35f * (text_w(ui(2.3f, 400), sh->text) > w ? 2 : 1) + U(2);
			if (draw) {
				TStyle as = ui(1.9f, 400); float ax = x;
				for (int i = 0; i < 2; i++) {
					const char *k = i ? "B" : "A", *l = i ? "Hủy" : sh->ok; float aw = U(3.3f) + U(.7f) + text_w(as, l) + U(2.8f);
					g_rrect(S.cv, ax, y, aw, U(4.7f), U(1.2f), i == 0 && sh->danger ? rgba(255, 90, 90, .25f) : t->chip);
					float kw; keycap(ax + U(1.4f), y + U(.8f), k, &kw); txt(as, ax + U(1.4f) + kw + U(.7f), y + U(1.05f), 0, t->ink, l); ax += aw + U(1.4f);
				}
			}
			y += U(4.7f); break;
		}
		case SH_SUM: {
			snprintf(b, sizeof b, "Tổng kết phiên chơi · %s", S.pc.last_game); H3(b);
			snprintf(b, sizeof b, "%d phút", S.pc.last_dur); if (draw) txt(ui(1.85f, 400), x, y - U(1), w, t->mut, b); y += U(1.85f) * 1.35f + U(.6f);
			float cw = (w - U(1.3f) * 3) / 4, ch = U(1.85f) * 1.35f + U(5) * 1.05f + U(2.6f);
			const char *L[4] = {"FPS trung bình", "1% low", "CPU cao nhất", "GPU cao nhất"}; char V[4][16]; const char *Un[4] = {"", "", "°C", "°C"};
			snprintf(V[0], 16, "%.0f", S.pc.last_avg); snprintf(V[1], 16, "%.0f", S.pc.fps_min); snprintf(V[2], 16, "%.0f", S.pc.max_c); snprintf(V[3], 16, "%.0f", S.pc.max_g);
			for (int i = 0; i < 4 && draw; i++) {
				float cx = x + i * (cw + U(1.3f)); card(cx, y, cw, ch); txt(ui(1.85f, 400), cx + U(1.7f), y + U(1.3f), cw, t->mut, L[i]);
				TStyle ns = num(5); float nw = text_w(ns, V[i]); bignum(ns, cx + U(1.7f), y + U(1.3f) + U(1.85f) * 1.35f, t->ink, V[i]);
				if (Un[i][0]) txt(ui(2.5f, 400), cx + U(1.7f) + nw + U(.6f), y + U(1.3f) + U(1.85f) * 1.35f + U(2.1f), 0, t->mut, Un[i]);
			}
			y += ch + U(1.6f);
			snprintf(b, sizeof b, "RAM cao nhất %.1f GB · VRAM cao nhất %.1f GB · %d lần tụt FPS", S.pc.max_r, S.pc.max_v, S.pc.drops);
			if (draw) txt(ui(1.85f, 400), x, y, w, t->mut, b); y += U(1.85f) * 1.35f + U(1.2f);
			const char *k[][2] = {{"A", "Xong · về Desk"}};
			y += foot(x, y, draw, k, 1, NULL); break;
		}
		case SH_REPLY: {
			Notif *n = reply_target();if(!n){H3("Thông báo đã được xóa");break;}
			snprintf(b, sizeof b, "%s %s qua %s", n->kind == 0 ? "Trả lời" : "Nhắn lại", n->from, n->kind == 0 ? n->app : "SMS"); H3(b);
			int first=(sh->i/6)*6;
            for (int i=first;i<first+6&&i<quick_reply_n();i++) y+=qi(x,y,w,draw,quick_reply(i),NULL,i==sh->i,i<custom_reply_n()?"star":"reply");
            if(draw){snprintf(b,sizeof b,"↑↓ chọn · L1/R1 đổi trang · %d/%d",sh->i+1,quick_reply_n());txt(ui(1.7f,400),x,y,w,t->mut,b);}y+=U(2.7f);
			const char *k[][2] = {{"A", "Gửi"}, {"B", "Hủy"}};
			y += foot(x, y, draw, k, 2, NULL); break;
		}
		case SH_EXIT: {
			H3("Thoát NXT Retro Desk?");
			for (int i = 0; i < 2; i++) {
				float h = U(2.15f) * 1.35f + U(1.85f) * 1.35f + U(.3f) + U(1.9f);
				if (draw) {
					if (lg()) { g_glass(S.cv, bga, x, y, w, h, U(1.4f), t->gl, t->gl2, 1, 1); g_rrect_rim(S.cv, x, y, w, h, U(1.4f), 1, t->rim1, t->rim2); } else g_rrect(S.cv, x, y, w, h, U(1.4f), t->chip);
					if (i == sh->i) focus(x, y, w, h, U(1.4f));
					txt(ui(2.15f, 700), x + U(1.6f), y + U(.95f), w, t->ink, EXITS[i][0]);
					txt(ui(1.85f, 400), x + U(1.6f), y + U(.95f) + U(2.15f) * 1.35f + U(.3f), w - U(3.2f), t->mut, EXITS[i][1]);
				}
				y += h + U(.6f);
			}
			const char *k[][2] = {{"A", "Chọn"}, {"B", "Ở lại · đổi mặc định trong Cài đặt → Khi thoát app"}};
			y += foot(x, y, draw, k, 2, NULL); break;
		}
		case SH_PAIR: {
			H3("Kết nối thiết bị");
			/* Android, iPhone and PC in one list: no separate page per device. */
			char v[3][96];
			snprintf(v[0], sizeof v[0], "%s", S.ph[SRC_AND].on ? "Đã kết nối" : "Wi-Fi · ghép bằng mã");
			int lk = bt_ancs_link();
			snprintf(v[1], sizeof v[1], "%s", bt_ancs_prompting() ? "Đang chờ xác nhận mã" : bt_ancs_pairing() ? "Đang ghép…" : lk == 1 ? "Đã kết nối · BLE" : lk == 2 ? "Bluetooth thường · cần ghép lại" : bt_ancs_paired() ? (ST.bt_ancs ? "Đã lưu · chờ iPhone" : "Đã lưu · đang tắt") : "Bluetooth LE · chưa ghép");
			snprintf(v[2], sizeof v[2], "%s", S.pc.link == 2 ? "Đã kết nối" : S.pc.link == 1 ? "Mất kết nối · chờ PC" : "Wi-Fi · ghép bằng mã");
			const char *L[3] = {"Android", "iPhone / iPad", "PC"}, *IC[3] = {"phone", "phone", "pc"};
			for (int i = 0; i < 3; i++) {
				char l[96];
				if (i == 0 && S.ph[SRC_AND].on && S.ph[SRC_AND].name[0]) snprintf(l, sizeof l, "Android · %s", S.ph[SRC_AND].name);
				else if (i == 2 && S.pc.link == 2 && S.pc.name[0]) snprintf(l, sizeof l, "PC · %s", S.pc.name);
				else snprintf(l, sizeof l, "%s", L[i]);
				y += qi(x, y, w, draw, l, v[i], sh->i == i, IC[i]);
			}
			if (draw) text_wrap(S.cv, ui(1.8f, 400), x, y + U(.4f), w, 2, t->mut, dv("Android và PC: cùng mạng Wi-Fi với Brick, nhập mã ghép. iPhone: Bluetooth LE, ghép một lần bằng app nRF Connect, sau đó iPhone tự nối lại."));
			y += U(1.8f) * 1.35f * 2 + U(1);
			const char *k[][2] = {{"↑↓", "Chọn"}, {"A", "Mở"}, {"B", "Đóng"}};
			y += foot(x, y, draw, k, 3, NULL); break;
		}
		case SH_WIFI: {
			H3(sh->i == 1 ? "Ghép PC · Wi-Fi" : "Ghép Android · Wi-Fi");
			float bw = U(2.4f) * 2 + text_w(sty(T()->fn, 5.6f, T()->fnw), "000 000") * 1.08f, bh = U(1.6f) * 2 + U(1.85f) * 1.35f + U(5.6f) * 1.2f;
			if (draw) {
				card(x, y, bw, bh); txt_c(ui(1.85f, 400), x + bw / 2, y + U(1.6f), t->mut, "Mã ghép đôi");
				char code[12]; snprintf(code, sizeof code, "%.3s %.3s", S.pair_code, S.pair_code + 3);
				TStyle ns = num(5.6f); ns.track = .08f; ns.flags |= T_CENTER; bignum(ns, x + bw / 2, y + U(1.6f) + U(1.85f) * 1.35f + U(.4f), t->ink, code);
				float tx = x + bw + U(2.4f), tw = w - bw - U(2.4f), ty = y + U(.4f); TStyle bs = ui(2, 700), ns2 = ui(2, 400);
				const char *L[2][2] = {{"Android:", " app NXT Desk → Ghép đôi → nhập mã"}, {"PC:", " khay hệ thống → NXT Desk → nhập mã"}};
				for (int i = 0; i < 2; i++) { float bw2 = txt(bs, tx, ty, 0, t->ink, L[i][0]); ty += text_wrap(S.cv, ns2, tx + bw2, ty, tw - bw2, 2, t->ink, L[i][1]) + U(.3f); }
				snprintf(b, sizeof b, dv("Brick: %s · cùng mạng Wi-Fi"), link_ip()[0] ? link_ip() : "chưa có Wi-Fi");
				txt(ui(1.85f, 400), tx, ty + U(.4f), tw, t->mut, b);
			}
			y += bh;
			const char *k[][2]={{"A","Đổi mã Wi-Fi"},{"B","Quay lại"}};
			if(draw)txt(ui(1.8f,400),x,y,w,t->mut,dv("PC và Android cùng mạng Wi-Fi với Brick"));y+=U(3.5f);
			y+=foot(x,y,draw,k,2,NULL);break;
		}
		case SH_IPHONE: {
			H3("iPhone · Bluetooth LE");
			int lk = bt_ancs_link(); bool asking = bt_ancs_prompting(), pairing_now = bt_ancs_pairing(), saved = bt_ancs_paired();
			if (asking) {
				float bw = U(2.4f) * 2 + text_w(sty(T()->fn, 5.6f, T()->fnw), "000000") * 1.1f, bh = U(1.6f) * 2 + U(1.85f) * 1.35f + U(5.6f) * 1.2f;
				if (draw) {
					card(x, y, bw, bh); txt_c(ui(1.85f, 400), x + bw / 2, y + U(1.6f), t->mut, "Mã ghép đôi");
					TStyle ns = num(5.6f); ns.track = .08f; ns.flags |= T_CENTER; bignum(ns, x + bw / 2, y + U(1.6f) + U(1.85f) * 1.35f + U(.4f), t->ink, bt_ancs_code()[0] ? bt_ancs_code() : "—");
					text_wrap(S.cv, ui(2.1f, 400), x + bw + U(2.4f), y + U(.6f), w - bw - U(2.4f), 4, t->ink, dv("Kiểm tra mã này giống mã trên iPhone. Bấm A trên Brick và Ghép đôi trên iPhone. Nếu iPhone hỏi chia sẻ thông báo, chọn Cho phép."));
				}
				y += bh + U(1.2f);
			} else {
				if (draw) text_wrap(S.cv, ui(2.15f, 600), x, y, w, 2, lk == 2 ? t->warn : t->ink, bt_ancs_status());
				y += U(2.15f) * 1.35f * 2 + U(.6f);
				const char *msg = lk == 2 ? dv("iPhone đang nối qua Bluetooth thường, iOS chỉ gửi danh sách thông báo cũ. Trên iPhone: Cài đặt › Bluetooth › (i) cạnh tên Brick › Quên thiết bị này, rồi bấm A để ghép lại qua BLE.")
					: lk == 1 ? "Đã kết nối qua Bluetooth LE: nhận thông báo, cuộc gọi và điều khiển nhạc. Tay cầm và tai nghe Bluetooth vẫn dùng bình thường."
					: pairing_now ? dv("Đang ghép (tối đa 3 phút). Bluetooth thường của Brick tạm tắt, tay cầm/tai nghe sẽ nối lại sau khi ghép xong.")
					: saved ? "iPhone đã lưu sẽ tự nối lại khi ở gần và mở khóa. Không cần mở app nào trên iPhone."
					: dv("Ghép một lần: iPhone không hiện Brick trong Cài đặt khi chỉ dùng BLE, nên lần đầu cần app nRF Connect (App Store, miễn phí).");
				if (draw) text_wrap(S.cv, ui(1.95f, 400), x, y, w, 3, with_a(t->ink, .85f), msg);
				y += U(1.95f) * 1.35f * 3 + U(.8f);
				if (pairing_now || (!saved && lk != 1) || lk == 2) {
					const char *steps[4] = {dv("Trên iPhone: Cài đặt › Bluetooth › quên mọi tên Brick / TrimUI / NXT cũ (nếu có)."),
						dv("Bấm A trên Brick để mở ghép đôi."),
						"Mở app nRF Connect › SCAN › chọn “NXT Desk” › CONNECT.",
						dv("Đối chiếu mã: A trên Brick, Ghép đôi trên iPhone, rồi Cho phép chia sẻ thông báo.")};
					for (int i = 0; i < 4; i++) {
						if (draw) { snprintf(b, sizeof b, "%d", i + 1); g_circle(S.cv, x + U(1.3f), y + U(1.35f), U(1.3f), i == 2 && pairing_now ? t->ac : t->chip); txt_c(ui(1.6f, 700), x + U(1.3f), y + U(.35f), i == 2 && pairing_now ? t->acink : t->ink, b); }
						if (draw) txt(ui(1.95f, 400), x + U(3.6f), y + U(.15f), w - U(3.6f), t->ink, steps[i]);
						y += U(1.95f) * 1.35f + U(.7f);
					}
				}
				if (draw && lk) { bt_ancs_counts(b, sizeof b); txt(ui(1.75f, 400), x, y + U(.3f), w, t->mut, b); }
				y += U(1.75f) * 1.35f + U(.6f);
			}
			const char *k[4][2]; int kn = 0;
			if (asking) { k[kn][0] = "A"; k[kn++][1] = "Đồng ý"; k[kn][0] = "Y"; k[kn++][1] = "Từ chối"; }
			else if (pairing_now) { k[kn][0] = "Y"; k[kn++][1] = "Dừng ghép"; }
			else {
				k[kn][0] = "A"; k[kn++][1] = saved ? "Ghép lại" : "Ghép iPhone";
				if (saved) { k[kn][0] = "Y"; k[kn++][1] = ST.bt_ancs ? "Tắt iPhone" : "Bật iPhone"; k[kn][0] = "X"; k[kn++][1] = "Quên iPhone"; }
			}
			k[kn][0] = "B"; k[kn++][1] = "Quay lại";
			y += foot(x, y, draw, k, kn, NULL); break;
		}

        case SH_TOPICS: {
			if (draw) { float tw = txt(h3, x, y, 0, t->ink, "Chủ đề ảnh Wallhaven "); snprintf(b, sizeof b, "· %d chủ đề", WH_N); txt(ui(1.85f, 400), x + tw, y + U(.9f), 0, t->mut, b); }
			y += U(3) * 1.35f + U(1.4f);
			float cw = (w - U(.8f) * 4) / 5, ch = U(1.95f) * 1.35f + U(1.4f);
			int rows = (WH_N + 4) / 5;
			for (int i = 0; i < WH_N && draw; i++) {
				float cx = x + (i % 5) * (cw + U(.8f)), cy = y + (i / 5) * (ch + U(.8f)); bool on = i == sh->i, cur = i == ST.wh_topic;
				if (on) { g_rrect(S.cv, cx - U(.3f), cy - U(.3f), cw + U(.6f), ch + U(.6f), ch / 2 + U(.3f), with_a(t->ac, .4f)); g_rrect(S.cv, cx, cy, cw, ch, ch / 2, t->ac); }
				else { if (lg()) { g_glass(S.cv, bga, cx, cy, cw, ch, ch / 2, t->gl, t->gl2, 1, 1); g_rrect_rim(S.cv, cx, cy, cw, ch, ch / 2, 1, t->rim1, t->rim2); } else g_rrect(S.cv, cx, cy, cw, ch, ch / 2, t->chip); g_rrect_stroke(S.cv, cx, cy, cw, ch, ch / 2, 1, cur ? t->ac : t->bd); }
				TStyle cs = ui(1.95f, on ? 600 : 400); float tw = fminf(text_w(cs, WH_TOPICS[i]), cw - U(1.2f));
				txt(cs, cx + cw / 2 - tw / 2, cy + U(.7f), cw - U(1.2f), on ? t->acink : cur ? t->ac : t->ink, WH_TOPICS[i]);
			}
			y += rows * (ch + U(.8f)) - U(.8f) + U(.6f);
			const char *k[][2] = {{"↑↓←→", "Chọn"}, {"A", "Chọn chủ đề"}, {"B", "Đóng · chỉ lấy ảnh an toàn (SFW)"}};
			y += foot(x, y, draw, k, 3, NULL); break;
		}
		case SH_AGENDA: case SH_ENTRY:{float height=0;agenda_sheet_draw(x,y,w,draw,&height);y+=height;break;}
		default: break;
	}
#undef H3
	return y - y0;
}

void scr_sheet(void) {
	if (!S.sh.type) return;
	const Theme *t = T(); Canvas *c = S.cv;
	/* the compositor already froze a blurred, dimmed copy of the screen behind */
	float w = U(84), px = U(3), py = U(2.2f), cw = w - px * 2;
	float h = sheet_body(0, 0, cw, false) + py * 2; if (h > U(70)) h = U(70);
	float x = W_ / 2 - w / 2, y = H_ / 2 - h / 2, r = U(t->r + .8f);
	if (lg()) panel(x, y, w, h, r, .35f, 0);
	else { uint32_t bg = paper() ? rgba(255, 255, 255, .94f) : mixc(0xff05080a, t->card | 0xff000000u, .35f * A_(t->card) / 255.f); g_rrect(c, x, y, w, h, r, bg); g_rrect_stroke(c, x, y, w, h, r, 1, t->bd); }
	g_clip((int)x, (int)y, (int)w, (int)h);
	sheet_body(x + px, y + py, cw, true);
	g_noclip();
}

void key_sheet(Key k) {
 if(S.sh.type==SH_REMIND){notes_remind_key(k);return;}
 if(S.sh.type==SH_REPLIES){replies_key(k);return;}
 if(S.sh.type==SH_CALLSMS){callsms_key(k);return;}
 if(S.sh.type==SH_CITY){world_city_key(k);return;}
 if((S.sh.type==SH_AGENDA||S.sh.type==SH_ENTRY)&&agenda_sheet_key(k))return;
 if(S.sh.type==SH_WALL){if(k==K_B){sheet_open(SH_SET);S.sh.i=1;bg_for_screen();}else key_wall(k);return;}
	Sheet *sh = &S.sh; SheetType ty = sh->type;
	if (k == K_B || (k == K_MENU && ty == SH_QUICK) || (k == K_X && ty == SH_SET)) {
		if (ty == SH_CAL || ty==SH_ABOUT || ty==SH_OTA) { sheet_open(SH_SET); S.sh.i = ty==SH_ABOUT?16:ty==SH_OTA?15:12; return; }
		if (ty == SH_WIFI || ty == SH_IPHONE) { int back = ty == SH_IPHONE ? 1 : sh->i == 1 ? 2 : 0; if (ty == SH_IPHONE && bt_ancs_prompting()) bt_ancs_answer(false); sheet_open(SH_PAIR); S.sh.i = back; return; }
		if(ty==SH_TOPICS&&topics_wall){sheet_open(SH_WALL);return;}sheet_close(); if (ty == SH_SUM) go(prev_sec_get(), prev_tab_get()); return;
	}
	if(ty==SH_OTA){ota_sheet_key(k);return;}if(ty==SH_ABOUT){if(k==K_A){sh->i=!sh->i;dirty();}return;}
	int n = ty == SH_QUICK ? quick_rows((Row[8]){0}) : ty == SH_SET ? SET_N : ty == SH_REPLY ? quick_reply_n() : ty == SH_EXIT ? 2 : ty == SH_CAL ? CAL_N : ty == SH_PAIR ? 3 : 0;
	if(ty==SH_REPLY&&(k==K_L1||k==K_R1)){int N=quick_reply_n();sh->i=(sh->i+(k==K_R1?6:N-6)+N)%N;dirty();return;}
	if (n && (k == K_UP || k == K_DOWN)) { sh->i = (sh->i + (k == K_DOWN ? 1 : n - 1)) % n; dirty(); return; }
	switch (ty) {
		case SH_QUICK: {
			Row r[8]; quick_rows(r); const char *l = r[sh->i].l; int d = k == K_RIGHT ? 1 : k == K_LEFT ? -1 : 0;
			if (!strcmp(l, "Kết nối thiết bị")) { if (k == K_A) sheet_open(SH_PAIR); }
			else if (!strcmp(l, "Thông báo khi chơi game")) { if (k == K_A) { ST.gnot = !ST.gnot; settings_save(); } }
			else if (!strcmp(l, "Không làm phiền")) { if (k == K_A) S.dnd = !S.dnd; }
			else if (!strncmp(l, "Nhạc", 4)) { if (k == K_A) music_cmd(7, 0); else if (d) music_cmd(d > 0 ? 8 : 9, 0); }
			else if (!strcmp(l, "Âm lượng PC")) { if (S.pc.link != 2) toast("PC chưa kết nối"); else if (k == K_A) link_pc_cmd("mute", !S.pc.mute); else if (d) link_pc_cmd("vol", S.pc.vol + d * 5); }
			else if (!strcmp(l, "Giao diện")) { if (k == K_A || d) { ST.th = (ST.th + (d ? d : 1) + THEME_N) % THEME_N; settings_save(); theme_apply(); bg_for_screen(); toast("Giao diện: %s", THEME_NAMES[ST.th]); } }
			else if (!strcmp(l, "Thoát app")) { if (k == K_A) { sheet_close(); exit_app(); } }
			break;
		}
		case SH_CAL: if(k==K_A){sheet_open(SH_AGENDA);}if(k==K_Y){link_send(SRC_AND,"{\"t\":\"cal_request\"}");toast("Đã yêu cầu Android đồng bộ");}break;
		case SH_SET: if(k==K_Y && S.sh.i==14){extern void osd_test(void);osd_test();} if (k == K_A || k == K_LEFT || k == K_RIGHT) set_change(sh->i, k == K_LEFT ? -1 : 1); break;
		case SH_CONFIRM: if (k == K_A) { void (*fn)(void) = sh->fn; sheet_close(); if (fn) fn(); } break;
		case SH_TOPICS: {
			int N = WH_N, C = 5;
			if (k == K_LEFT) sh->i = (sh->i + N - 1) % N; if (k == K_RIGHT) sh->i = (sh->i + 1) % N;
			if (k == K_UP) sh->i = (sh->i - C + N) % N; if (k == K_DOWN) sh->i = (sh->i + C) % N;
			if (k == K_A) { int tp = sh->i;if(topics_wall){ST.wh_topic=tp;ST.wsrc=2;sheet_open(SH_WALL);}else{ST.gallery_topic=tp;sheet_close();}settings_save();wallhaven_topic(tp); }
			break;
		}
		case SH_EXIT: if (k == K_A) { int i = sh->i; sheet_close(); exit_now(i == 0); } break;
        case SH_PAIR: if (k == K_A) { int i = sh->i; if (i == 1) sheet_open(SH_IPHONE); else { sheet_open(SH_WIFI); S.sh.i = i == 2; } } break;
        case SH_WIFI: if (k == K_A) { link_new_code(); toast("Đã tạo mã ghép đôi mới"); } break;
        case SH_IPHONE:
            if (bt_ancs_prompting()) { if (k == K_A) bt_ancs_answer(true); if (k == K_Y) bt_ancs_answer(false); break; }
            if (bt_ancs_pairing()) { if (k == K_Y) { bt_ancs_cancel_pair(); toast("Đã dừng ghép · Bluetooth thường đã bật lại"); } break; }
            if (k == K_A) { bt_ancs_pair_watch(); toast("Mở ghép đôi · Bluetooth thường tạm tắt tối đa 3 phút"); }
            else if (k == K_Y && bt_ancs_paired()) { if (ST.bt_ancs) { bt_ancs_stop(); ST.bt_ancs = 0; toast("Đã tắt nhận thông báo iPhone"); } else { ST.bt_ancs = 1; bt_ancs_start(); toast("Đã bật lại iPhone"); } settings_save(); }
            else if (k == K_X && bt_ancs_paired()) { extern void sheet_confirm(const char *, const char *, const char *, int, void (*)(void)); sheet_confirm("Quên iPhone?", dv("Brick xóa ghép đôi với iPhone. Trên iPhone cũng vào Cài đặt › Bluetooth › Quên thiết bị này."), "Quên iPhone", 1, bt_ancs_forget); }
            break;
		case SH_SUM: if (k == K_A) { sheet_close(); go(prev_sec_get(), prev_tab_get()); } break;
		case SH_REPLY: if (k == K_A) {
			Notif *n = reply_target();if(!n){sheet_close();toast("Thông báo không còn · chưa gửi câu trả lời");return;} char j[1400], esc[400]; int e = 0;
			const char *qr = quick_reply(sh->i);
			for (const char *p = qr; *p && e < 390; p++) { if (*p == '"' || *p == '\\') esc[e++] = '\\'; esc[e++] = *p; } esc[e] = 0;
			snprintf(j, sizeof j, "{\"t\":\"reply\",\"id\":\"%s\",\"text\":\"%s\",\"sms\":%d}", n->id, esc, n->kind != 0);
			link_notif_action(n->src,"reply",n->id,qr,n->kind!=0); snprintf(n->replied, sizeof n->replied, "%s", qr); n->read = true; n->reply_pending=true;n->reply_at=now_ms();
			toast("Đang gửi qua %s: “%s”", n->kind == 0 ? n->app : "SMS", qr); sheet_close();
		} break;
		default: break;
	}
	dirty();
}


