/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — headless host harness: runs a key script on a virtual clock and writes PNG screenshots.
 * NXT_SCRIPT="R:1500 S:/tmp/home.png K:right K:a R:400 S:/tmp/pc.png D:demo T:3"
 *   R:ms run, K:key press, S:file screenshot, D:demo load sample devices/data, T:n set theme, F:n clock face, Q quit.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include "third_party/cJSON.h"

extern void host_advance(uint32_t ms);
extern void demo_load(void);
extern void host_bench_ui(int n);
extern int music_src;
static Canvas *fb; static Key pend[8]; static int pn; static char *script, *cur; static int run_left;
/* 2.1.1: NXT_HOST_SCREEN=1280x720 renders at the Smart Pro S panel size */
static int PW = 1024, PH = 768;
int plat_init(int *w, int *h) { const char *hs = getenv("NXT_HOST_SCREEN"); if (hs && sscanf(hs, "%dx%d", &PW, &PH) != 2) { PW = 1024; PH = 768; } *w = PW; *h = PH; script = strdup(getenv("NXT_SCRIPT") ? getenv("NXT_SCRIPT") : "R:2000 S:/tmp/desk.png"); cur = script; return 0; }
struct PTex { Canvas *c; };
PTex *tex_new(int w, int h) { PTex *t = calloc(1, sizeof *t); t->c = cv_new(w, h); return t; }
void tex_free(PTex *t) { if (t) { cv_free(t->c); free(t); } }
int tex_w(const PTex *t) { return t ? t->c->w : 0; } int tex_h(const PTex *t) { return t ? t->c->h : 0; }
void tex_upload(PTex *t, const Canvas *c, int x, int y) { if (!t || !c) return; for (int j = 0; j < t->c->h; j++) memcpy(&t->c->p[j * t->c->w], &c->p[(y + j) * c->w + x], t->c->w * 4); }
void plat_begin(void) { if (!fb) fb = cv_new(PW, PH); for (int i = 0; i < fb->w * fb->h; i++) fb->p[i] = 0xff000000u; }
static inline float ch(uint32_t v, int s) { return (v >> s) & 255; }
void plat_draw(PTex *t, float dx, float dy, float dw, float dh, float alpha, float angle, uint32_t mod) {
	if (!t || alpha <= 0) return; if (alpha > 1) alpha = 1;
	Canvas *s = t->c; float cx = dx + dw / 2, cy = dy + dh / 2, an = -angle * 3.14159265f / 180, ca = cosf(an), sa = sinf(an), sx = s->w / dw, sy = s->h / dh;
	float rad = sqrtf(dw * dw + dh * dh) / 2; int x0 = (int)fmaxf(0, cx - rad), x1 = (int)fminf(fb->w, cx + rad + 1), y0 = (int)fmaxf(0, cy - rad), y1 = (int)fminf(fb->h, cy + rad + 1);
	float mr = R_(mod) / 255.f, mg = G_(mod) / 255.f, mb = B_(mod) / 255.f;
	for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
		float px = i + .5f - cx, py = j + .5f - cy, u = (px * ca - py * sa + dw / 2) * sx - .5f, v = (px * sa + py * ca + dh / 2) * sy - .5f;
		if (u < -1 || v < -1 || u > s->w || v > s->h) continue;
		int ix = (int)floorf(u), iy = (int)floorf(v); float fx = u - ix, fy = v - iy, acc[4] = {0};
		for (int k = 0; k < 4; k++) { int xx = ix + (k & 1), yy = iy + (k >> 1); if (xx < 0 || yy < 0 || xx >= s->w || yy >= s->h) continue; float w = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy); uint32_t p = s->p[yy * s->w + xx]; acc[0] += ch(p, 24) * w; acc[1] += ch(p, 16) * w; acc[2] += ch(p, 8) * w; acc[3] += ch(p, 0) * w; }
		float a = acc[0] * alpha / 255; if (a <= 0) continue;
		uint32_t *d = &fb->p[j * fb->w + i];
		int R = (int)(acc[1] * alpha * mr + ch(*d, 16) * (1 - a)), G = (int)(acc[2] * alpha * mg + ch(*d, 8) * (1 - a)), B = (int)(acc[3] * alpha * mb + ch(*d, 0) * (1 - a));
		*d = argb(255, R > 255 ? 255 : R, G > 255 ? 255 : G, B > 255 ? 255 : B);
	}
}
void plat_fill(float x, float y, float w, float h, uint32_t col) { if (fb) g_fill(fb, x, y, w, h, col); }
void plat_end(void) {}
Key plat_poll(bool *down) { *down = true; if (!pn) return K_NONE; Key k = pend[0]; pn--; memmove(pend, pend + 1, sizeof(Key) * pn); return k; }
void plat_release(void) {}
int plat_reclaim(void) { return 0; }
void plat_quit(void) {}
static Key name2key(const char *s) {
	static const char *N[] = {"", "up", "down", "left", "right", "a", "b", "x", "y", "l1", "r1", "select", "start", "menu", "home", "volup", "voldn", "power"};
	for (int i = 1; i < (int)(sizeof N / sizeof *N); i++) if (!strcmp(N[i], s)) return (Key)i;
	return K_NONE;
}
int host_script_step(void) {
	if (run_left > 0) { run_left -= 33; host_advance(33); return 1; }
	host_advance(33);
	while (*cur == ' ') cur++;
	if (!*cur) return 0;
	char tok[512]; int n = 0; while (*cur && *cur != ' ' && n < 511) tok[n++] = *cur++; tok[n] = 0;
	char *arg = tok + 2;
	switch (tok[0]) {
		case 'R': run_left = atoi(arg); break;
        case 'J': host_advance((unsigned)atoi(arg));break;
        case 'V': {int sec=0,tab=0;sscanf(arg,"%d,%d",&sec,&tab);if(sec>=0&&sec<=3){app_lock();go((Sec)sec,tab);app_unlock();}break;}
		case 'K': if (pn < 8) pend[pn++] = name2key(arg); break;
		case 'S': if (fb) { if (img_save_png(fb, arg)) fprintf(stderr, "host: cannot write %s\n", arg); else fprintf(stderr, "host: wrote %s\n", arg); } break;
		case 'D': demo_load(); break;
		case 'T': ST.th = atoi(arg); theme_apply(); bg_for_screen(); break;
		case 'F': ST.face = atoi(arg); bg_for_screen(); break;
		case 'G': ST.glass = atoi(arg); theme_apply(); bg_for_screen(); break;
		case 'N': notif_push(SRC_AND, "Zalo", "Minh Anh", "Tối nay 8h ở quán cũ nha, nhớ mang tay cầm theo", "n1", true); break;
		case 'C': call_incoming(SRC_AND, "Điện thoại", "Mẹ", "0903 123 456"); break;
		case 'W': usleep((unsigned)atoi(arg)*1000); break;
        case 'M': music_src=atoi(arg);break;
        case 'X': {int an=0,io=0,ib=-1;sscanf(arg,"%d,%d,%d",&an,&io,&ib);app_lock();S.ph[SRC_AND].on=an;S.ph[SRC_IOS].on=io;S.ph[SRC_IOS].bat=ib;if(io)snprintf(S.ph[SRC_IOS].name,sizeof S.ph[SRC_IOS].name,"iPhone của Thông");dirty();app_unlock();break;}
        case 'E': { app_lock();cJSON *j=cJSON_CreateObject();cJSON_AddStringToObject(j,"pair_code",S.pair_code);cJSON_AddNumberToObject(j,"sec",S.sec);cJSON_AddNumberToObject(j,"tab",S.tab[S.sec]);cJSON_AddNumberToObject(j,"sheet",S.sh.type);cJSON_AddBoolToObject(j,"show",S.show);cJSON_AddBoolToObject(j,"ambient",S.amb);cJSON_AddNumberToObject(j,"desk_idle",ST.desk_idle);cJSON_AddBoolToObject(j,"multi",notif_multi_active());cJSON_AddBoolToObject(j,"gpu_viz",desk_gpu_viz_active());cJSON_AddBoolToObject(j,"ios_on",S.ph[SRC_IOS].on);cJSON_AddNumberToObject(j,"pc_link",S.pc.link);cJSON_AddStringToObject(j,"ios_name",S.ph[SRC_IOS].name);cJSON_AddBoolToObject(j,"bt_connected",bt_ancs_connected());cJSON_AddNumberToObject(j,"gallery_topic",ST.gallery_topic);cJSON_AddNumberToObject(j,"wall_topic",ST.wh_topic);cJSON_AddNumberToObject(j,"wall_source",ST.wsrc);cJSON_AddNumberToObject(j,"gallery_interval",ST.gallery_interval);cJSON_AddBoolToObject(j,"call_active",S.call.active);cJSON_AddStringToObject(j,"call_from",S.call.from);cJSON_AddStringToObject(j,"call_app",S.call.app);cJSON_AddStringToObject(j,"call_id",S.call.id);cJSON_AddNumberToObject(j,"call_flags",S.call.flags);cJSON_AddStringToObject(j,"bg_key",S.bg_key);cJSON_AddNumberToObject(j,"ios_bat",S.ph[SRC_IOS].bat);cJSON_AddNumberToObject(j,"call_via",S.call.via);cJSON_AddStringToObject(j,"wall_id",ST.wall_id);cJSON_AddNumberToObject(j,"city",ST.city);cJSON_AddNumberToObject(j,"lat",CITIES[0].la);cJSON_AddNumberToObject(j,"lon",CITIES[0].lo);cJSON_AddStringToObject(j,"location",CITIES[0].n);cJSON_AddNumberToObject(j,"loc_source",loc_source());cJSON_AddStringToObject(j,"title",S.mu.title);cJSON_AddNumberToObject(j,"media_state",S.mu.state);cJSON_AddNumberToObject(j,"volume",S.mu.vol);cJSON_AddBoolToObject(j,"cover",S.mu.cover!=NULL);cJSON_AddStringToObject(j,"cover_key",S.mu.cover_path);cJSON *ns=cJSON_AddArrayToObject(j,"notifs");for(int i=0;i<S.nN;i++){cJSON *o=cJSON_CreateObject();cJSON_AddStringToObject(o,"id",S.notifs[i].id);cJSON_AddNumberToObject(o,"src",S.notifs[i].src);cJSON_AddNumberToObject(o,"via",S.notifs[i].via);cJSON_AddStringToObject(o,"origin",src_via_name(S.notifs[i].src,S.notifs[i].via));cJSON_AddBoolToObject(o,"selected",S.notifs[i].selected);cJSON_AddStringToObject(o,"text",S.notifs[i].text);cJSON_AddStringToObject(o,"icon",S.notifs[i].icon_key);cJSON_AddStringToObject(o,"replied",S.notifs[i].replied);cJSON_AddNumberToObject(o,"kind",S.notifs[i].kind);cJSON_AddBoolToObject(o,"has_icon",asset_image(S.notifs[i].icon_key)!=NULL);cJSON_AddItemToArray(ns,o);}char *out=cJSON_Print(j);FILE *f=fopen(arg,"w");if(f){fputs(out,f);fclose(f);}free(out);cJSON_Delete(j);app_unlock();break;}
        case 'Z': {extern Canvas *bg_kb;Canvas *bg=S.bg_mode==2&&bg_kb?bg_kb:S.bg;if(bg)img_save_png(bg,arg);break;}
        case 'I': {compose_frame();desk_gpu_stage_begin();compose_frame();if(fb)img_save_png(fb,arg);fprintf(stderr,"GPU_STAGE_GAP active=%d\n",desk_gpu_viz_active());break;}
        case 'O': {app_lock();extern void osd_test(void);osd_test();app_unlock();break;}
        case 'P': host_bench_ui(atoi(arg));break;
        case 'A': {app_lock();extern void bt_ancs_feed(const char *);char line[160];snprintf(line,sizeof line,"{\"t\":\"music_art\",\"hash\":\"%s\"}",arg);bt_ancs_feed(line);app_unlock();break;}
        case 'H': {app_lock();sheet_open((SheetType)atoi(arg));app_unlock();break;}
        case 'Y': {app_lock();extern void bt_ancs_feed(const char *);int n=atoi(arg);
            static const char *L[]={"",
              "{\"t\":\"state\",\"text\":\"Đã kết nối qua Bluetooth LE · chờ thông báo mới\",\"on\":true,\"raw\":12,\"complete\":9}",
              "{\"t\":\"classic\",\"text\":\"iPhone đang nối qua Bluetooth thường · vào Kết nối › iPhone để ghép lại qua BLE\"}",
              "{\"t\":\"prompt\",\"code\":\"482915\",\"token\":3}",
              "{\"t\":\"pair_window\",\"on\":true}",
              "{\"t\":\"music_ready\",\"session\":\"abc\"}",
              "{\"t\":\"music\",\"title\":\"Lạc Trôi\",\"artist\":\"Sơn Tùng M-TP\",\"album\":\"m-tp M-TP\",\"state\":1,\"pos\":42000,\"dur\":233000,\"vol\":60}",
              "{\"t\":\"music_cmds\",\"list\":[0,1,2,3,4,5,6,9,10]}",
              "{\"t\":\"detail\",\"id\":\"ios-1\",\"category\":4,\"flags\":0,\"kind\":0,\"app\":\"Messenger\",\"from\":\"Thu Hà\",\"body\":\"Tối nay đi ăn lẩu không? 🍲\"}",
              "{\"t\":\"state\",\"text\":\"Đang chờ iPhone · mở nRF Connect › SCAN › NXT Desk › CONNECT\",\"on\":false}",
              "{\"t\":\"detail\",\"id\":\"7-00000033\",\"category\":1,\"flags\":24,\"kind\":0,\"app\":\"Điện thoại\",\"from\":\"Mẹ\",\"body\":\"\"}",
              "{\"t\":\"battery\",\"v\":64}",
              "{\"t\":\"detail\",\"id\":\"7-00000034\",\"category\":2,\"flags\":0,\"kind\":0,\"app\":\"Điện thoại\",\"from\":\"Mẹ\",\"body\":\"Cuộc gọi nhỡ\"}"};
            if(n>0&&n<(int)(sizeof L/sizeof *L))bt_ancs_feed(L[n]);app_unlock();break;}
        case 'B': {   /* 2.1 in-game actions: snap:<png> msg call open up down a b */
            app_lock();extern void osd_publish(const Notif *);extern void bgact_open_for_test(void);extern void bgact_key(Key);
            ST.overlay=1;
            if(!strncmp(arg,"snap:",5))setenv("NXT_DESK_OSD_SNAPSHOT",arg+5,1);
            else if(!strcmp(arg,"msg")&&S.nN)osd_publish(&S.notifs[0]);
            else if(!strcmp(arg,"call")&&S.call.active){Notif n={.src=S.call.src,.kind=1,.via=S.call.via};snprintf(n.app,sizeof n.app,"%s",S.call.app);snprintf(n.from,sizeof n.from,"%s",S.call.from);snprintf(n.text,sizeof n.text,"Cuộc gọi đến · mở Desk để xem");snprintf(n.icon_key,sizeof n.icon_key,"%s",asset_app_icon(n.src,n.app));osd_publish(&n);}
            else if(!strcmp(arg,"open"))bgact_open_for_test();
            else bgact_key(!strcmp(arg,"up")?K_UP:!strcmp(arg,"down")?K_DOWN:!strcmp(arg,"a")?K_A:K_B);
            app_unlock();break;}
        case 'L': {app_lock();extern void notes_host(const char*);notes_host(arg);app_unlock();break;}
        case 'U': {   /* U:app|from|text — a notification with any text (spaces as _) */
            char b[600];snprintf(b,sizeof b,"%s",arg);for(char *q=b;*q;q++)if(*q=='_')*q=' ';
            char *f=strchr(b,'|'),*t=f?strchr(f+1,'|'):NULL;if(f&&t){*f++=0;*t++=0;static int u;char id[16];snprintf(id,sizeof id,"u%d",++u);app_lock();notif_push(SRC_AND,b,f,t,id,true);app_unlock();}
            break;}
        case 'Q': return 0;
	}
	return 1;
}
