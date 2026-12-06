/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — settings, notifications, weather (Open-Meteo), wallpapers (built-in, SD card, Wallhaven)
 * and music (NX Redux music service / PC / phone). Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include "spectrum.h"
#include "third_party/cJSON.h"
#include "third_party/nx_music_protocol.h"
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

extern int music_src;
static char *slurp(const char *p, size_t *n) {
	FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
	char *b = malloc(l + 1); if (b && fread(b, 1, l, f) == (size_t)l) b[l] = 0; else { free(b); b = NULL; }
	fclose(f); if (n) *n = l; return b;
}
static void spit(const char *p, const char *s) { char t[600]; snprintf(t, sizeof t, "%s.tmp", p); FILE *f = fopen(t, "wb"); if (!f) return; fputs(s, f); fclose(f); rename(t, p); }
static void path(char *o, size_t n, const char *name) { snprintf(o, n, "%s/%s", S.data, name); }
static int jint(cJSON *o, const char *k, int def) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsNumber(v) ? v->valueint : def; }
static double jnum(cJSON *o, const char *k, double def) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsNumber(v) ? v->valuedouble : def; }
static const char *jstr(cJSON *o, const char *k, const char *def) { cJSON *v = cJSON_GetObjectItem(o, k); return cJSON_IsString(v) ? v->valuestring : def; }

/* ======================= settings ======================= */
void settings_load(void) {
	Settings d = {.th = 0, .glass = 1, .auto_pc = 1, .gnot = 0, .priv = 0, .alerts = 1, .dim = 1, .night = 0, .face = 0, .city = 0, .exit_mode = 0, .start = 0, .auto_wall = 0, .blur = 0, .wsrc = 0, .wh_topic = 3, .gallery_topic=3, .gallery_interval=3, .desk_idle=10, .wc = {0, 1, 2}, .telex = 1, .tsync = 1, .wall_every = 1};
	snprintf(d.wall_id, sizeof d.wall_id, "b:karst"); ST = d;
	char p[520]; path(p, sizeof p, "settings.json"); char *s = slurp(p, NULL); if (!s) return;
	cJSON *j = cJSON_Parse(s); free(s); if (!j) return;
#define I(k) ST.k = jint(j, #k, ST.k)
	I(overlay); I(perf); I(th); I(glass); I(auto_pc); I(gnot); I(priv); I(alerts); I(dim); I(night); I(face); I(city); I(exit_mode); I(start); I(auto_wall); I(blur); I(wsrc); I(wh_topic); I(gallery_interval); I(gallery_topic); I(desk_idle); I(telex); I(tsync); I(wall_every);
#undef I
	ST.telex = !!ST.telex; ST.tsync = !!ST.tsync; if (ST.wall_every < 0 || ST.wall_every > 3) ST.wall_every = 1;
	for (int i = 0; i < 3; i++) { char k[8]; snprintf(k, sizeof k, "wc%d", i); ST.wc[i] = jint(j, k, ST.wc[i]); if (ST.wc[i] < 0 || ST.wc[i] > 63) ST.wc[i] = i; }
	if(ST.bt_ancs!=0&&ST.bt_ancs!=1)ST.bt_ancs=0;
 if(ST.desk_idle!=0&&ST.desk_idle!=5&&ST.desk_idle!=10&&ST.desk_idle!=15&&ST.desk_idle!=30&&ST.desk_idle!=60)ST.desk_idle=10;
	if (jint(j, "loc_v", 0) < 2) ST.city = 0;
	if(ST.gallery_topic<0||ST.gallery_topic>=WH_N)ST.gallery_topic=3;
	if(ST.gallery_interval<0||ST.gallery_interval>4)ST.gallery_interval=3;
	if (ST.perf < 0 || ST.perf > 2) ST.perf = 0;
	snprintf(ST.wall_id, sizeof ST.wall_id, "%s", jstr(j, "wall_id", ST.wall_id));
	snprintf(ST.ical_url, sizeof ST.ical_url, "%s", jstr(j, "ical_url", ""));
	snprintf(ST.gcal_url, sizeof ST.gcal_url, "%s", jstr(j, "gcal_url", ""));
	cJSON_Delete(j);
	if (ST.th < 0 || ST.th >= THEME_N) ST.th = 0; if (ST.face < 0 || ST.face >= FACE_N) ST.face = 0; if (ST.city < 0 || ST.city >= CITY_N) ST.city = 0; if (ST.wh_topic < 0 || ST.wh_topic >= WH_N) ST.wh_topic = 3;
}
void settings_save(void) {
	cJSON *j = cJSON_CreateObject();
#define I(k) cJSON_AddNumberToObject(j, #k, ST.k)
	I(overlay); I(perf); I(th); I(glass); I(auto_pc); I(gnot); I(priv); I(alerts); I(dim); I(night); I(face); I(city); I(exit_mode); I(start); I(auto_wall); I(blur); I(wsrc); I(wh_topic); I(gallery_interval); I(gallery_topic); I(desk_idle); I(telex); I(tsync); I(wall_every);
#undef I
	for (int i = 0; i < 3; i++) { char k[8]; snprintf(k, sizeof k, "wc%d", i); cJSON_AddNumberToObject(j, k, ST.wc[i]); }
	cJSON_AddNumberToObject(j, "loc_v", 2); cJSON_AddStringToObject(j, "wall_id", ST.wall_id); cJSON_AddStringToObject(j, "ical_url", ST.ical_url); cJSON_AddStringToObject(j, "gcal_url", ST.gcal_url);
	char *s = cJSON_Print(j); char p[520]; path(p, sizeof p, "settings.json"); if (s) spit(p, s); free(s); cJSON_Delete(j);
}

/* ======================= notifications ======================= */
void notifs_save(void) {
	cJSON *a = cJSON_CreateArray();
	for (int i = 0; i < S.nN; i++) {
		Notif *n = &S.notifs[i]; cJSON *o = cJSON_CreateObject();
		cJSON_AddStringToObject(o, "id", n->id); cJSON_AddStringToObject(o, "app", n->app);cJSON_AddNumberToObject(o,"via",n->via); cJSON_AddStringToObject(o, "from", n->from); cJSON_AddStringToObject(o, "text", n->text); cJSON_AddStringToObject(o, "replied", n->replied); cJSON_AddStringToObject(o,"icon",n->icon_key);
		cJSON_AddNumberToObject(o, "src", n->src); cJSON_AddNumberToObject(o, "t", (double)n->t); cJSON_AddNumberToObject(o, "read", n->read); cJSON_AddNumberToObject(o, "kind", n->kind); cJSON_AddNumberToObject(o, "reply", n->can_reply);
		cJSON_AddItemToArray(a, o);
	}
	char *s = cJSON_PrintUnformatted(a); char p[520]; path(p, sizeof p, "notifications.json"); if (s) spit(p, s); free(s); cJSON_Delete(a);
}
void notifs_load(void) {
	extern void cal_load(void); cal_load();
	char p[520]; path(p, sizeof p, "notifications.json"); char *s = slurp(p, NULL); if (!s) return;
	cJSON *a = cJSON_Parse(s); free(s); if (!cJSON_IsArray(a)) { cJSON_Delete(a); return; }
	cJSON *o; S.nN = 0;
	cJSON_ArrayForEach(o, a) {
		if (S.nN >= NOTIF_MAX) break; Notif *n = &S.notifs[S.nN++]; memset(n, 0, sizeof *n);
		snprintf(n->id, sizeof n->id, "%s", jstr(o, "id", "")); snprintf(n->app, sizeof n->app, "%s", jstr(o, "app", "")); snprintf(n->from, sizeof n->from, "%s", jstr(o, "from", ""));
		snprintf(n->text, sizeof n->text, "%s", jstr(o, "text", "")); snprintf(n->replied, sizeof n->replied, "%s", jstr(o, "replied", ""));
		snprintf(n->icon_key,sizeof n->icon_key,"%s",jstr(o,"icon",""));
		n->src = (Src)(jint(o, "src", 0) % 3);n->via=(LinkPath)jint(o,"via",n->src==SRC_IOS?VIA_PHONE_LINK:VIA_WIFI); n->t = (time_t)jnum(o, "t", 0); n->read = jint(o, "read", 1); n->kind = jint(o, "kind", 0); n->can_reply = jint(o, "reply", 0);
        if(n->via==VIA_ANCS){
            if(strchr(n->app,'.') && !strchr(n->app,' ')){
                bool duplicate=!strcmp(n->from,n->app);
                const char *label=(strstr(n->app,"zalo")||strstr(n->app,"zingalo"))?"Zalo":"Ứng dụng";
                snprintf(n->app,sizeof n->app,"%s",label);if(duplicate)snprintf(n->from,sizeof n->from,"%s",label);
            }
            if(!*n->icon_key)snprintf(n->icon_key,sizeof n->icon_key,"%s",asset_app_icon(SRC_IOS,n->app));
        }
	}
	cJSON_Delete(a);
}
static bool hidden(void) { extern bool session_hidden(void); return session_hidden(); }
void notif_push(Src src,const char *app,const char *from,const char *text,const char *id,bool reply){notif_push_via(src,app,from,text,id,reply,src==SRC_IOS?VIA_PHONE_LINK:VIA_WIFI);}
static Notif *insert_notif(int at, Src src, const char *app, const char *from,
        const char *text, const char *id, bool can_reply, LinkPath via) {
    if (at >= NOTIF_MAX) return NULL;
    if (S.nN >= NOTIF_MAX) S.nN = NOTIF_MAX - 1;
    memmove(&S.notifs[at+1], &S.notifs[at], (S.nN-at) * sizeof S.notifs[0]);
    S.nN++;
    Notif *n = &S.notifs[at];
    memset(n, 0, sizeof *n);
	snprintf(n->id, sizeof n->id, "%s", id && *id ? id : "x"); snprintf(n->app, sizeof n->app, "%s", app); snprintf(n->from, sizeof n->from, "%s", from); snprintf(n->text, sizeof n->text, "%s", text);
	snprintf(n->icon_key, sizeof n->icon_key, "%s", asset_app_icon(src, app));
	n->src=src;n->via=via;n->t=time(NULL); n->can_reply = can_reply && src != SRC_IOS;
    return n;
}
bool notif_import_ios(const char *app, const char *from, const char *text,
        const char *id, time_t when, int category) {
    for (int i=0; i<S.nN; ++i)
        if (S.notifs[i].via==VIA_ANCS && !strcmp(S.notifs[i].id,id)) return false;
    int at=0;
    while (at<S.nN && S.notifs[at].t>=when) ++at;
    Notif *n=insert_notif(at,SRC_IOS,app,from,text,id,false,VIA_ANCS);
    if (!n) return false;
    n->read=true;
    n->kind=category==1 ? 1 : category==2 ? 2 : 0;
    n->t=when;
    return true;
}
void notif_push_via(Src src,const char *app,const char *from,const char *text,const char *id,bool can_reply,LinkPath via){
    Notif *n=insert_notif(0,src,app,from,text,id,can_reply,via);
	notifs_save();
	extern bool focus_blocking(void);
	if (S.dnd || focus_blocking()) { S.held++; dirty(); chrome_kick(); return; }
	if (hidden()) { if (!ST.gnot) { hw_notify(src, 0); osd_publish(n); } else S.held++; return; }
	S.last_input = now_ms(); S.dim = false;
	ban_push_via(app,from,text,app_color(app),src,0,via);
}
static unsigned call_pre_flags;static char call_pre_id[384];
void call_preset(const char *id,unsigned flags){call_pre_flags=flags;snprintf(call_pre_id,sizeof call_pre_id,"%s",id);}
void call_incoming(Src src,const char *app,const char *from,const char *num){call_incoming_via(src,app,from,num,src==SRC_IOS?VIA_PHONE_LINK:VIA_WIFI);}
void call_incoming_via(Src src,const char *app,const char *from,const char *num,LinkPath via){
	if (S.call.active){if(S.call.src==src&&(!strcmp(S.call.app,app)||!strcmp(S.call.from,"Số ẩn")||!strcmp(S.call.from,"Chưa xác định người gọi")||!strcmp(S.call.from,"Không rõ"))){bool renamed=strcmp(S.call.from,from)!=0;S.call.via=via;snprintf(S.call.from,sizeof S.call.from,"%s",from);snprintf(S.call.app,sizeof S.call.app,"%s",app);snprintf(S.call.num,sizeof S.call.num,"%s",num);if(renamed&&hidden()){Notif n={.src=src,.kind=1,.via=via};snprintf(n.app,sizeof n.app,"%s",app);snprintf(n.from,sizeof n.from,"%s",from);snprintf(n.text,sizeof n.text,"Cuộc gọi đến · mở Desk để xem");snprintf(n.icon_key,sizeof n.icon_key,"%s",asset_app_icon(src,app));osd_publish(&n);}dirty();ov_kick();}return;}
	memset(&S.call, 0, sizeof S.call); S.call.active = true; S.call.src = src;S.call.via=via; S.call.t0 = now_ms();
	S.call.flags=call_pre_flags;snprintf(S.call.id,sizeof S.call.id,"%s",call_pre_id);call_pre_flags=0;call_pre_id[0]=0;
	snprintf(S.call.app, sizeof S.call.app, "%s", app); snprintf(S.call.from, sizeof S.call.from, "%s", from); snprintf(S.call.num, sizeof S.call.num, "%s", num);
	if (hidden()) { hw_notify(src, 1); Notif n={.src=src,.kind=1,.via=via};snprintf(n.app,sizeof n.app,"%s",app);snprintf(n.from,sizeof n.from,"%s",from);snprintf(n.text,sizeof n.text,"Cuộc gọi đến · mở Desk để xem");snprintf(n.icon_key,sizeof n.icon_key,"%s",asset_app_icon(src,app));osd_publish(&n); } else { S.dim = false; S.last_input = now_ms(); }
	call_show();
}
void call_end(int how) {   /* 0 ended/answered elsewhere, 1 rejected, 2 missed */
	if (!S.call.active) return; Call c = S.call; S.call.active = false;
	char t[120]; snprintf(t, sizeof t, how == 2 ? "Cuộc gọi nhỡ · %s" : how == 1 ? "Đã từ chối cuộc gọi" : "Cuộc gọi đã kết thúc", c.num);
	notif_push_via(c.src,c.app,c.from,t,"call",c.src==SRC_AND,c.via);
	S.notifs[0].kind = how == 2 ? 2 : 1; S.notifs[0].read = how != 2; S.banN = S.banN > 0 ? S.banN - 1 : 0;   /* no banner for the log entry */
	if (how == 2) { S.missed++; toast("Cuộc gọi nhỡ từ %s", c.from); }
	if (how == 0) toast("Cuộc gọi đã kết thúc");
	notifs_save(); dirty();
}

/* ======================= weather ======================= */
static char loc_name[192] = "Vị trí hiện tại";
City CITIES[] = {{loc_name, 10.82f, 106.63f}, {"TP.HCM", 10.82f, 106.63f}, {"Hà Nội", 21.03f, 105.85f}, {"Đà Nẵng", 16.05f, 108.2f}, {"Đà Lạt", 11.94f, 108.44f}, {"Cần Thơ", 10.03f, 105.79f}, {"Sa Pa", 22.34f, 103.84f}};
const int CITY_N = 7;
/* current location: the paired phone's GPS (district name from its geocoder) beats IP geolocation */
static int loc_src; static volatile int loc_dirty;
static float loc_accuracy = -1; static time_t loc_at; static bool loc_known;
int loc_source(void) { return loc_src; }
const char *loc_detail(char *buf, size_t n) {
    long age = loc_at ? (long)(time(NULL) - loc_at) : -1;
    if (loc_src == 2) snprintf(buf, n, "Vị trí điện thoại · ±%.0f m%s", loc_accuracy, age > 300 ? " · vị trí cũ" : "");
    else snprintf(buf, n, "%s", loc_src == 1 ? "Vị trí mạng · ước lượng" : "Đang chờ GPS điện thoại");
    return buf;
}
void loc_update(float la, float lo, const char *name, int src, float accuracy, time_t stamp) {
    if (!isfinite(la) || !isfinite(lo) || la < -90 || la > 90 || lo < -180 || lo > 180 || (!la && !lo)) return;
    if (src < loc_src && (src != 1 || time(NULL) - loc_at < 1800)) return;
    if (src == 2 && loc_src == 2 && stamp < loc_at) return;
    if (src == 2 && (accuracy < 0 || accuracy > 5000 || stamp > time(NULL) + 120 || time(NULL) - stamp > 600)) return;
    float dl = fabsf(la - CITIES[0].la) + fabsf(lo - CITIES[0].lo);
    bool first = src == 2 && loc_src != 2;
    loc_known=true; CITIES[0].la = la; CITIES[0].lo = lo; loc_src = src; loc_accuracy = accuracy; loc_at = stamp;
    if (name && *name) snprintf(loc_name, sizeof loc_name, "%s", name);
    else snprintf(loc_name, sizeof loc_name, "%.5f, %.5f", la, lo);
    if (dl > .002f || !S.wx[0].ok || first) loc_dirty = 1;
    cJSON *j = cJSON_CreateObject(); cJSON_AddNumberToObject(j,"la",la); cJSON_AddNumberToObject(j,"lo",lo);
    cJSON_AddNumberToObject(j,"src",src); cJSON_AddNumberToObject(j,"at",stamp); cJSON_AddNumberToObject(j,"accuracy",accuracy); cJSON_AddStringToObject(j,"n",loc_name);
    char p[520]; path(p,sizeof p,"location.json"); char *txt=cJSON_PrintUnformatted(j); if(txt) spit(p,txt); free(txt); cJSON_Delete(j);
    if (ST.city == 0) dirty();
}
void loc_set(float la, float lo, const char *name, int src) { loc_update(la,lo,name,src,src==2?100: -1,time(NULL)); }
void location_refresh(void) { ST.city=0; settings_save(); link_send(SRC_AND,"{\"t\":\"loc_request\"}"); loc_dirty=1; toast("Đang xin vị trí mới từ điện thoại…"); }
static void *ip_loc_thread(void *a) {
	(void)a; char *b = NULL; size_t n;
	if (http_get("https://ipwho.is/?fields=success,latitude,longitude,city,region", &b, &n, 10) == 200) {
		cJSON *j = cJSON_Parse(b);
		if (j && cJSON_IsTrue(cJSON_GetObjectItem(j, "success"))) { char nm[64]; snprintf(nm, sizeof nm, "%s", jstr(j, "city", "Vị trí hiện tại")); app_lock(); loc_set((float)jnum(j, "latitude", 10.82), (float)jnum(j, "longitude", 106.63), nm, 1); app_unlock(); }
		cJSON_Delete(j);
	}
	free(b); return NULL;
}
const char *WX_PV[] = {NULL, "Mưa dông", "Mưa và gió mạnh", "Nắng nóng", "Sương và lạnh", "Nhiều mây", "Đêm trời quang"};
static const char *PVK[] = {NULL, "storm", "rain", "hot", "fog", "cloud", "night"}; static const int PVC[] = {0, 95, 63, 0, 45, 3, 0};
const char *wx_cond(int c) { return c == 0 ? "Trời quang" : c == 1 ? "Ít mây" : c == 2 ? "Có mây" : c == 3 ? "U ám" : c == 45 || c == 48 ? "Sương mù" : c >= 51 && c <= 57 ? "Mưa phùn" : c == 61 || c == 80 ? "Mưa nhẹ" : c == 63 || c == 81 ? "Mưa vừa" : c == 65 || c == 82 ? "Mưa to" : c >= 66 && c <= 67 ? "Mưa lạnh" : c >= 71 && c <= 77 ? "Tuyết" : c >= 95 ? "Dông" : "Có mây"; }
const char *wx_icon(int c, int day) { return c <= 1 ? (day ? "sun" : "nmoon") : c == 2 ? "pcloud" : c == 3 ? "cloud" : c == 45 || c == 48 ? "fog" : c >= 95 ? "storm" : c >= 51 ? "rain" : "cloud"; }
static char pk_buf[12];
const char *wx_kind(const Weather *d) {
	if (S.wx_pv && d == NULL) return "cloud";
	int c = d->code;
	if (S.wx_pv) { snprintf(pk_buf, sizeof pk_buf, "%s", PVK[S.wx_pv]); return pk_buf; }
	if (c >= 95) return "storm"; if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return "rain"; if (c >= 71 && c <= 77) return "cold"; if (c == 45 || c == 48) return "fog";
	if (!d->day && c <= 2) return "night"; if (c == 3) return "cloud"; if (d->t >= 33) return "hot"; if (d->t <= 15) return "cold"; return "sun";
}
const char *wx_scene(const char *k) { return !strcmp(k, "sun") ? "day" : !strcmp(k, "hot") ? "hot" : !strcmp(k, "cloud") ? "cloud" : !strcmp(k, "rain") ? "rain" : !strcmp(k, "storm") ? "storm" : !strcmp(k, "fog") ? "pines" : !strcmp(k, "cold") ? "cold" : !strcmp(k, "night") ? "night" : "cloud"; }
const Weather *wx_view(int i, Weather *tmp) {
	if (i < 0 || i >= CITY_N || !S.wx[i].ok) return NULL;
	if (!S.wx_pv) return &S.wx[i];
	*tmp = S.wx[i]; const char *k = PVK[S.wx_pv]; float t = !strcmp(k, "hot") ? 37 : !strcmp(k, "fog") ? 11 : !strcmp(k, "storm") || !strcmp(k, "rain") ? 24 : !strcmp(k, "night") ? 22 : 27;
	tmp->code = PVC[S.wx_pv]; tmp->t = t; tmp->feel = t + (!strcmp(k, "hot") ? 4 : -1); tmp->day = strcmp(k, "night") != 0;
	if (!strcmp(k, "rain") || !strcmp(k, "storm")) { tmp->w = 38; tmp->g = 62; }
	return tmp;
}
static int wx_busy[8]; static volatile int wx_changed; static uint32_t wx_next;
static int parse_weather(int i, const char *body, const char *aqbody, Weather *o) {
	cJSON *j = cJSON_Parse(body); if (!j) return -1;
	cJSON *cu = cJSON_GetObjectItem(j, "current"), *hr = cJSON_GetObjectItem(j, "hourly"), *dl = cJSON_GetObjectItem(j, "daily");
	if (!cu || !hr || !dl) { cJSON_Delete(j); return -1; }
	memset(o, 0, sizeof *o);
	o->t = jnum(cu, "temperature_2m", 0); o->feel = jnum(cu, "apparent_temperature", o->t); o->h = jnum(cu, "relative_humidity_2m", 0); o->w = jnum(cu, "wind_speed_10m", 0); o->wd = jnum(cu, "wind_direction_10m", 0); o->g = jnum(cu, "wind_gusts_10m", 0); o->code = jint(cu, "weather_code", 2); o->day = jint(cu, "is_day", 1);
	const char *ct = jstr(cu, "time", ""); char key[16]; snprintf(key, sizeof key, "%.13s", ct);
	cJSON *ht = cJSON_GetObjectItem(hr, "time"), *hv = cJSON_GetObjectItem(hr, "temperature_2m"), *hc = cJSON_GetObjectItem(hr, "weather_code"), *hp = cJSON_GetObjectItem(hr, "precipitation_probability"), *hd = cJSON_GetObjectItem(hr, "is_day");
	int k0 = 0, n = cJSON_GetArraySize(ht); for (int k = 0; k < n; k++) { cJSON *s = cJSON_GetArrayItem(ht, k); if (cJSON_IsString(s) && !strncmp(s->valuestring, key, 13)) { k0 = k; break; } }
	for (int k = 0; k < 8 && k0 + k + 1 < n; k++) {
		int x = k0 + k + 1; cJSON *s = cJSON_GetArrayItem(ht, x);
		snprintf(o->hours[k].t, 8, "%.2sh", s->valuestring + 11); o->hours[k].v = cJSON_GetArrayItem(hv, x)->valuedouble; o->hours[k].c = cJSON_GetArrayItem(hc, x)->valueint;
		cJSON *pp = cJSON_GetArrayItem(hp, x); o->hours[k].p = cJSON_IsNumber(pp) ? pp->valueint : 0; o->hours[k].day = cJSON_GetArrayItem(hd, x)->valueint;
	}
	cJSON *dt = cJSON_GetObjectItem(dl, "time"), *dc = cJSON_GetObjectItem(dl, "weather_code"), *dx = cJSON_GetObjectItem(dl, "temperature_2m_max"), *dn = cJSON_GetObjectItem(dl, "temperature_2m_min");
	for (int k = 0; k < 5 && k < cJSON_GetArraySize(dt); k++) {
		const char *ds = cJSON_GetArrayItem(dt, k)->valuestring; struct tm q = {0}; sscanf(ds, "%d-%d-%d", &q.tm_year, &q.tm_mon, &q.tm_mday); q.tm_year -= 1900; q.tm_mon -= 1; q.tm_hour = 12; mktime(&q);
		snprintf(o->days[k].d, 8, "%s", k ? DOWS[q.tm_wday] : "Nay"); o->days[k].c = cJSON_GetArrayItem(dc, k)->valueint; o->days[k].hi = cJSON_GetArrayItem(dx, k)->valuedouble; o->days[k].lo = cJSON_GetArrayItem(dn, k)->valuedouble;
	}
	o->hi = o->days[0].hi; o->lo = o->days[0].lo; o->aq = 0; o->aq_live = false;
	cJSON_Delete(j);
	if (aqbody) { cJSON *a = cJSON_Parse(aqbody); cJSON *c = a ? cJSON_GetObjectItem(a, "current") : NULL; if (c && cJSON_IsNumber(cJSON_GetObjectItem(c, "us_aqi"))) { o->aq = jnum(c, "us_aqi", 0); o->aq_live = true; } cJSON_Delete(a); }
	(void)i; o->ok = true; return 0;
}
static void *wx_thread(void *arg) {
    int i=(int)(intptr_t)arg;float req_la=CITIES[i].la,req_lo=CITIES[i].lo;char url[900],q[160];char *body=NULL,*aq=NULL;size_t n;
    snprintf(q,sizeof q,"latitude=%.5f&longitude=%.5f&timezone=Asia%%2FBangkok",req_la,req_lo);
    snprintf(url,sizeof url,"https://api.open-meteo.com/v1/forecast?%s&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_direction_10m,wind_gusts_10m,is_day&hourly=temperature_2m,weather_code,precipitation_probability,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min&forecast_days=6",q);
    if(http_get(url,&body,&n,10)==200){Weather w;if(!parse_weather(i,body,NULL,&w)){
        snprintf(w.src,sizeof w.src,"live");w.at=time(NULL);app_lock();bool same=fabsf(req_la-CITIES[i].la)+fabsf(req_lo-CITIES[i].lo)<.002f;if(same){S.wx[i]=w;wx_changed=1;}else loc_dirty=1;app_unlock();
        snprintf(url,sizeof url,"https://air-quality-api.open-meteo.com/v1/air-quality?%s&current=us_aqi",q);
        if(http_get(url,&aq,&n,6)==200){Weather with_aq;if(!parse_weather(i,body,aq,&with_aq)){with_aq.at=w.at;snprintf(with_aq.src,sizeof with_aq.src,"live");app_lock();if(fabsf(req_la-CITIES[i].la)+fabsf(req_lo-CITIES[i].lo)<.002f){S.wx[i]=with_aq;wx_changed=1;}app_unlock();}}
        char p[520],nm[40];snprintf(nm,sizeof nm,"weather_%d.json",i);path(p,sizeof p,nm);cJSON *c=cJSON_CreateObject();cJSON_AddStringToObject(c,"f",body);if(aq)cJSON_AddStringToObject(c,"a",aq);cJSON_AddNumberToObject(c,"at",(double)w.at);char *txt=cJSON_PrintUnformatted(c);if(txt)spit(p,txt);free(txt);cJSON_Delete(c);
    }}free(body);free(aq);app_lock();wx_busy[i]=0;app_unlock();return NULL;
}
void weather_request(int i) {
	if (i < 0 || i >= CITY_N || (i==0 && !loc_known)) return; if(wx_busy[i]){if(i==0)loc_dirty=1;return;} wx_busy[i] = 1;   /* index 0 is the current location */
	pthread_t th; if (pthread_create(&th, NULL, wx_thread, (void *)(intptr_t)i)) wx_busy[i] = 0; else pthread_detach(th);
}
void weather_init(void) {
	{ char p[520]; snprintf(p, sizeof p, "%s/location.json", S.data); char *t = slurp(p, NULL); cJSON *j = t ? cJSON_Parse(t) : NULL; free(t);
	  if (j) { CITIES[0].la = (float)jnum(j, "la", 10.82); CITIES[0].lo = (float)jnum(j, "lo", 106.63); snprintf(loc_name, sizeof loc_name, "%s", jstr(j, "n", "Vị trí hiện tại")); loc_src = 0; loc_known=true;loc_at=(time_t)jnum(j,"at",0); cJSON_Delete(j); } }
	{ pthread_t th; if (!pthread_create(&th, NULL, ip_loc_thread, NULL)) pthread_detach(th); }
	for (int i = 0; i < CITY_N; i++) {
        if(i==0&&!loc_known)continue;
		char p[520], nm[40]; snprintf(nm, sizeof nm, "weather_%d.json", i); path(p, sizeof p, nm); char *s = slurp(p, NULL); if (!s) continue;
		cJSON *c = cJSON_Parse(s); free(s); if (!c) continue;
		Weather w; if (!parse_weather(i, jstr(c, "f", ""), jstr(c, "a", NULL), &w)) { snprintf(w.src, sizeof w.src, "cache"); w.at = (time_t)jnum(c, "at", 0); S.wx[i] = w; }
		cJSON_Delete(c);
	}
	weather_request(ST.city); wx_next = now_ms() + 10 * 60000;
}

/* ======================= weather photos ======================= */
static int imgext(const char *n);
/* Real photographs that match the current sky (condition + time of day), fetched from Wallhaven (SFW, top-rated),
 * five per condition, kept in weather_bg/<condition>/ and rotated every hour. Built-in scenes are the offline fallback. */
static const struct {const char *k,*q,*n;} WXQ[]={
 {"clear-day","clear blue sky daylight landscape photography","trời quang"},{"dawn","sunrise landscape photography","bình minh"},{"dusk","sunset landscape photography","hoàng hôn"},
 {"night","night sky landscape photography","đêm quang"},{"cloud-day","cloudy sky daylight photography","có mây"},{"overcast-day","overcast sky daytime photography","u ám"},
 {"rain-day","rain wet street daylight photography","mưa ban ngày"},{"rain-night","rain wet city street night photography","mưa ban đêm"},
 {"drizzle-day","drizzle rainy window daylight photography","mưa phùn"},{"drizzle-night","rainy window city night photography","mưa phùn đêm"},
 {"storm-day","thunderstorm dark clouds daylight photography","dông"},{"storm-night","thunderstorm lightning night photography","dông đêm"},
 {"fog-day","foggy forest daylight photography","sương"},{"fog-night","fog city night photography","sương đêm"},
 {"snow-day","snow landscape daylight photography","tuyết"},{"snow-night","snow city night photography","tuyết đêm"},
 {"cold-day","winter mist mountains photography","lạnh"},{"hot-day","tropical sunshine daylight photography","nắng nóng"},
 {"nightcloud","cloudy night sky photography","đêm có mây"},{"nightovercast","overcast night city photography","đêm u ám"}
};
#define WXQ_N (int)(sizeof WXQ / sizeof *WXQ)
const char *wx_photo_key(const Weather *d){if(!d)return NULL;int c=d->code;bool night=!d->day;
 if(c>=95)return night?"storm-night":"storm-day";
 if(c>=51&&c<=57)return night?"drizzle-night":"drizzle-day";
 if((c>=61&&c<=67)||(c>=80&&c<=82))return night?"rain-night":"rain-day";
 if(c==45||c==48)return night?"fog-night":"fog-day";
 if((c>=71&&c<=77)||c==85||c==86)return night?"snow-night":"snow-day";
 if(night)return c==3?"nightovercast":c==2?"nightcloud":"night";
 if(c==3)return "overcast-day";if(c==2)return "cloud-day";
 time_t now=time(NULL);struct tm local;localtime_r(&now,&local);if(local.tm_hour>=5&&local.tm_hour<7)return "dawn";if(local.tm_hour>=17&&local.tm_hour<19)return "dusk";
 return d->t>=33?"hot-day":d->t<=15?"cold-day":"clear-day";
}
static volatile int wxp_busy, wxp_changed; static char wxp_cond[16];
static void *wxp_thread(void *arg) {
	(void)arg; char cond[16]; snprintf(cond, sizeof cond, "%s", wxp_cond); const char *q = NULL;
	for (int i = 0; i < WXQ_N; i++) if (!strcmp(WXQ[i].k, cond)) q = WXQ[i].q;
	if (q) {
		char qq[120]; int k = 0; for (const char *p = q; *p && k < 110; p++) { if (*p == ' ') { qq[k++] = '%'; qq[k++] = '2'; qq[k++] = '0'; } else qq[k++] = *p; } qq[k] = 0;
		char url[600], dir[520]; snprintf(url, sizeof url, "https://wallhaven.cc/api/v1/search?q=%s%%20photography&categories=100&purity=100&atleast=1280x720&ratios=16x9,16x10,4x3,3x2&sorting=toplist&topRange=1y", qq);
		snprintf(dir, sizeof dir, "%s/weather_bg", S.data); mkdir(dir, 0755); snprintf(dir, sizeof dir, "%s/weather_bg/%s", S.data, cond); mkdir(dir, 0755);
		char *body = NULL; size_t n;
		if (http_get(url, &body, &n, 12) == 200) {
			cJSON *j = cJSON_Parse(body), *it, *arr = j ? cJSON_GetObjectItem(j, "data") : NULL; int got = 0;
			cJSON_ArrayForEach(it, arr) {
				if (got >= 2) break;
				const char *id = jstr(it, "id", ""), *p = jstr(cJSON_GetObjectItem(it,"thumbs"), "original", jstr(it, "path", "")); if (!*id || !*p) continue;
				const char *e = strrchr(p, '.'); char dst[700]; snprintf(dst, sizeof dst, "%s/%s%s", dir, id, e ? e : ".jpg");
				if (!access(dst, F_OK) || http_download(p, dst, 60) == 200) { got++; wxp_changed = 1; }
			}
			cJSON_Delete(j);
		}
		free(body);
	}
	wxp_busy = 0; wxp_changed=1; return NULL;
}
/* path of the photo to use now, or NULL (then the built-in scene is used and the photos are fetched) */
const char *wx_photo(const char *cond) {
	static char out[700]; if (!cond) return NULL;
	char dir[520]; snprintf(dir, sizeof dir, "%s/weather_bg/%s", S.data, cond);
	char names[16][64]; int n = 0; DIR *d = opendir(dir); struct dirent *e;
	if (d) { while ((e = readdir(d)) && n < 16) if (e->d_name[0] != '.' && imgext(e->d_name)) snprintf(names[n++], 64, "%.60s", e->d_name); closedir(d); }
	if (n < 2 && !wxp_busy) { static uint32_t tried[WXQ_N]; int qi = 0; for (int i = 0; i < WXQ_N; i++) if (!strcmp(WXQ[i].k, cond)) qi = i;
		if (!tried[qi] || now_ms() - tried[qi] > 10 * 60000) { tried[qi] = now_ms() | 1; snprintf(wxp_cond, sizeof wxp_cond, "%s", cond); wxp_busy = 1; pthread_t th; if (pthread_create(&th, NULL, wxp_thread, NULL)) wxp_busy = 0; else pthread_detach(th); } }
	if (!n) return NULL;
	qsort(names, n, 64, (int (*)(const void *, const void *))strcmp);
	time_t t = time(NULL); struct tm q; localtime_r(&t, &q);
	snprintf(out, sizeof out, "%s/%s", dir, names[(q.tm_yday * 24 + q.tm_hour) % n]); return out;
}
const char *wx_photo_query(const char *cond) { for (int i = 0; i < WXQ_N; i++) if (cond && !strcmp(WXQ[i].k, cond)) return WXQ[i].q; return NULL; }
const char *wx_photo_name(const char *cond) { for (int i = 0; i < WXQ_N; i++) if (cond && !strcmp(WXQ[i].k, cond)) return WXQ[i].n; return ""; }

/* ======================= wallpapers ======================= */
static const char *SCN[][2] = {{"dawn", "Hồ núi bình minh"}, {"pines", "Đồi thông trong sương"}, {"karst", "Vịnh đá vôi buổi sớm"}, {"terr", "Ruộng bậc thang mùa lúa chín"}, {"lant", "Phố đèn lồng ven sông"}, {"sea", "Biển đêm dưới trăng"}};
static const struct { const char *k; uint32_t a, b; } SCOL[] = {{"dawn", 0x1f3147, 0xe8b287}, {"pines", 0x9fb4ba, 0x33474f}, {"karst", 0xe7c9a0, 0x3a5d5e}, {"terr", 0xf2d39a, 0x739b45}, {"lant", 0x3b1d12, 0xff8a3c}, {"sea", 0x0f2038, 0x2a4a6e}, {"day", 0x3a7aa8, 0xdcebe6}, {"hot", 0xd47f36, 0xffe0a2}, {"cloud", 0x45535d, 0xa8b2b5}, {"rain", 0x1b252c, 0x55626a}, {"storm", 0x11161c, 0x3a444d}, {"night", 0x050b17, 0x223e58}, {"cold", 0x8ba4b6, 0xe0e9ea}};
const char *WH_TOPICS[] = {"Ngẫu nhiên", "Top tháng", "Đang hot", "Phong cảnh", "Núi non", "Biển", "Rừng", "Hồ nước", "Hoàng hôn", "Bầu trời và mây", "Mùa thu", "Tuyết", "Mưa", "Hoa", "Động vật", "Thành phố đêm", "Cyberpunk", "Kiến trúc", "Việt Nam", "Nhật Bản", "Không gian", "Tối giản", "Trừu tượng", "Màn hình tối", "Pixel art", "Lofi", "Anime phong cảnh", "Game", "Xe"};
static const char *WH_Q[] = {"", "", "", "landscape", "mountains", "ocean", "forest", "lake", "sunset", "clouds", "autumn", "snow", "rain", "flowers", "animals", "city night", "cyberpunk", "architecture", "vietnam", "japan", "space", "minimalism", "abstract", "dark", "pixel art", "lofi", "landscape", "video games", "cars"};
const int WH_N = 29;
static uint32_t scol(const char *k, int which) { for (unsigned i = 0; i < sizeof SCOL / sizeof *SCOL; i++) if (!strcmp(SCOL[i].k, k)) return 0xff000000u | (which ? SCOL[i].b : SCOL[i].a); return 0xff333333; }
static Wall *wadd(int kind, const char *id, const char *name, const char *src, const char *p, uint32_t c0, uint32_t c1) {
	if (S.wN >= WALL_MAX) return NULL; Wall *w = &S.walls[S.wN++]; memset(w, 0, sizeof *w); w->kind = kind;w->topic=-1;
	snprintf(w->id, sizeof w->id, "%s", id); snprintf(w->name, sizeof w->name, "%s", name); snprintf(w->src, sizeof w->src, "%s", src); snprintf(w->path, sizeof w->path, "%s", p); w->c0 = c0; w->c1 = c1; return w;
}
static int imgext(const char *n) { const char *e = strrchr(n, '.'); return e && (!strcasecmp(e, ".jpg") || !strcasecmp(e, ".jpeg") || !strcasecmp(e, ".png")); }
static int namecmp(const void *a, const void *b) { return strcmp(((const Wall *)a)->name, ((const Wall *)b)->name); }
void walls_scan(void) {
	char cur[200]; snprintf(cur, sizeof cur, "%s", S.wall_i >= 0 && S.wall_i < S.wN ? S.walls[S.wall_i].id : "");
	S.wN = 0; char p[700];
	for (int i = 0; i < 6; i++) { char id[32]; snprintf(id, sizeof id, "b:%s", SCN[i][0]); snprintf(p, sizeof p, "%s/scenes/%s.png", S.res, SCN[i][0]); wadd(0, id, SCN[i][1], "Bộ có sẵn · NXT Retro Desk", p, scol(SCN[i][0], 0), scol(SCN[i][0], 1)); }
	DIR *d = opendir(S.pics); struct dirent *e; int u0 = S.wN;
	if (d) { while ((e = readdir(d))) { if (e->d_name[0] == '.' || !imgext(e->d_name)) continue; char id[200], nm[96]; snprintf(id, sizeof id, "u:%.190s", e->d_name); snprintf(nm, sizeof nm, "%.90s", e->d_name); char *x = strrchr(nm, '.'); if (x) *x = 0; snprintf(p, sizeof p, "%s/%s", S.pics, e->d_name); wadd(1, id, nm, "Ảnh của bạn · thẻ nhớ", p, 0xff333333, 0xff111111); } closedir(d); }
	qsort(&S.walls[u0], S.wN - u0, sizeof(Wall), namecmp);
	/* Wallhaven: every result of the current topic (thumbnails first, the original is fetched when picked),
	 * then originals downloaded earlier for other topics */
	extern void wh_list_walls(void); wh_list_walls();
	/* hidden scenes used by the smart “Theo giờ và thời tiết” mode */
	{ snprintf(p, sizeof p, "%s/scenes/rain.png", S.res); wadd(9, "b:rain", "Hồ núi trong mưa", "Tự chọn theo giờ và thời tiết", p, scol("rain", 0), scol("rain", 1)); snprintf(p, sizeof p, "%s/scenes/hot.png", S.res); wadd(9, "b:hot", "Núi ngày nắng gắt", "Tự chọn theo giờ và thời tiết", p, scol("hot", 0), scol("hot", 1)); }
	S.wall_i = wall_find(cur[0] ? cur : ST.wall_id); if (S.wall_i < 0) S.wall_i = 2;
}
int wall_find(const char *id) { for (int i = 0; i < S.wN; i++) if (!strcmp(S.walls[i].id, id)) return i; return -1; }
const Wall *wall_current(void) {
	int a = ST.auto_wall, vis = 0; for (int i = 0; i < S.wN; i++) vis += S.walls[i].kind != 9;
	time_t t = time(NULL); struct tm q; localtime_r(&t, &q);
	if (a == 3) {
		Weather tmp; const Weather *d = wx_view(ST.city, &tmp); const char *k = d ? wx_kind(d) : "sun", *pick;
		int h = q.tm_hour;
		if (h >= 19 || h < 5) pick = "b:sea"; else if (h < 8) pick = "b:dawn"; else if (!strcmp(k, "rain") || !strcmp(k, "storm")) pick = "b:rain"; else if (!strcmp(k, "fog") || !strcmp(k, "cold")) pick = "b:pines"; else if (!strcmp(k, "hot")) pick = "b:hot"; else pick = q.tm_mday % 2 ? "b:karst" : "b:terr";
		int i = wall_find(pick); return i >= 0 ? &S.walls[i] : NULL;
	}
	if(a==4){const char *id=q.tm_hour<5||q.tm_hour>=19?"b:sea":q.tm_hour<10?"b:dawn":q.tm_hour<16?"b:karst":"b:lant";int i=wall_find(id);return i>=0?&S.walls[i]:NULL;}
	if ((a == 1 || a == 2) && vis) { int k = (a == 1 ? q.tm_hour : q.tm_mday) % vis, c = 0; for (int i = 0; i < S.wN; i++) if (S.walls[i].kind != 9 && c++ == k) return &S.walls[i]; }
	int i = wall_find(ST.wall_id); if (i < 0) i = wall_find("b:karst"); return i >= 0 ? &S.walls[i] : NULL;
}
/* image caches: two full-screen images, 48 thumbnails */
void wall_cache_drop(const char *id);
static struct { char id[200]; Canvas *c; uint32_t used; } FULL[3], THUMB[48];

typedef struct ThumbJob {Wall wall;struct ThumbJob *next;} ThumbJob;
static ThumbJob *thumb_head,*thumb_tail;static unsigned thumb_count;static pthread_mutex_t thumb_lock=PTHREAD_MUTEX_INITIALIZER;static pthread_cond_t thumb_wake=PTHREAD_COND_INITIALIZER;
static void *ui_thumb_worker(void *unused){(void)unused;for(;;){pthread_mutex_lock(&thumb_lock);while(!thumb_head)pthread_cond_wait(&thumb_wake,&thumb_lock);ThumbJob *j=thumb_head;thumb_head=j->next;if(!thumb_head)thumb_tail=NULL;thumb_count--;pthread_mutex_unlock(&thumb_lock);
 Canvas *src=img_load(j->wall.path,192),*im=src?img_fit_hq(src,132,99,1):NULL;cv_free(src);
 if(im){app_lock();if(!session_hidden()){int slot=0;for(int i=0;i<48;i++){if(!strcmp(THUMB[i].id,j->wall.id)){slot=i;break;}if(!THUMB[i].c||THUMB[i].used<THUMB[slot].used)slot=i;}cv_free(THUMB[slot].c);THUMB[slot].c=im;snprintf(THUMB[slot].id,sizeof THUMB[slot].id,"%s",j->wall.id);THUMB[slot].used=now_ms();im=NULL;if(S.sh.type==SH_WALL)dirty();}app_unlock();cv_free(im);}free(j);
 }return NULL;}
static void thumb_request(const Wall *w){if(session_hidden())return;static bool started;if(!started){pthread_t th;if(pthread_create(&th,NULL,ui_thumb_worker,NULL))return;pthread_detach(th);started=true;}pthread_mutex_lock(&thumb_lock);for(ThumbJob *j=thumb_head;j;j=j->next)if(!strcmp(j->wall.id,w->id)){pthread_mutex_unlock(&thumb_lock);return;}if(thumb_count<12){ThumbJob *j=calloc(1,sizeof *j);if(j){j->wall=*w;if(thumb_tail)thumb_tail->next=j;else thumb_head=j;thumb_tail=j;thumb_count++;pthread_cond_signal(&thumb_wake);}}pthread_mutex_unlock(&thumb_lock);}
void wall_cache_drop(const char *id) { for (int i = 0; i < 3; i++) if (!strcmp(FULL[i].id, id)) FULL[i].id[0] = 0; for (int i = 0; i < 48; i++) if (!strcmp(THUMB[i].id, id)) THUMB[i].id[0] = 0; extern void music_cover_reset(void); music_cover_reset(); }
Canvas *wall_image(const Wall *w, int thumb) {
	if (!w) return NULL;
	int n = thumb ? 48 : 3; typeof(FULL[0]) *C = thumb ? THUMB : FULL; uint32_t now = now_ms();
	for (int i = 0; i < n; i++) if (C[i].c && !strcmp(C[i].id, w->id)) { C[i].used = now; return C[i].c; }
	if(thumb){thumb_request(w);return NULL;}
	int slot = 0; for (int i = 1; i < n; i++) if (!C[i].c || C[i].used < C[slot].used) { slot = i; if (!C[i].c) break; }
	Canvas *full = NULL; for (int i = 0; i < 3 && thumb; i++) if (FULL[i].c && !strcmp(FULL[i].id, w->id)) full = FULL[i].c;
	int tw = (int)(U(12.4f) * 1.06f), th = tw * 3 / 4;
	Canvas *im = full ? img_fit_hq(full, tw, th, 1) : NULL;
	if (!im) {
		Canvas *src = img_load(w->path, thumb ? 192 : 1280); if (!src) return NULL;
		if (thumb) { im = img_fit_hq(src, tw, th, 1); cv_free(src); }
		else im = src;   /* full image kept at source size (≤ 2048): set_bg area-filters it to the screen */
	}
	if (!im) return NULL;
	cv_free(C[slot].c); C[slot].c = im; C[slot].used = now; snprintf(C[slot].id, sizeof C[slot].id, "%s", w->id);
	if (w->kind != 2 && w->c0 == 0xff333333 && !thumb) {   /* derive colours for “Màu từ hình nền” */
		Wall *ww = (Wall *)w; uint32_t a = im->p[(im->h / 6) * im->w + im->w / 4], b = im->p[(im->h * 5 / 6) * im->w + im->w * 3 / 4]; ww->c0 = a | 0xff000000u; ww->c1 = b | 0xff000000u;
	}
	return im;
}
/* Wallhaven topic list: up to 10 pages × 24 results, thumbnails in wallhaven/thumbs, originals in wallhaven/ */
typedef struct { char id[16], url[300], th[300], res[24]; unsigned c0, c1; } WhItem;
#define WH_MAX 240
static WhItem wh[WH_MAX]; static int whN, wh_page, wh_last = 1, wh_topic_cur = -1; static char wh_seed[8];
static volatile int wh_busy, wh_done, wh_got, wh_thumbs; static volatile int full_busy; static char full_want[16], full_done[16];
static pthread_mutex_t wh_lock = PTHREAD_MUTEX_INITIALIZER;
bool wallhaven_busy(void) { return wh_busy; }
int wallhaven_count(void) { return whN; }
bool wallhaven_has_more(void) { return wh_page < wh_last && whN < WH_MAX; }
static const char *ext_of(const char *u) { const char *e = strrchr(u, '.'); return e && (!strcasecmp(e, ".png") || !strcasecmp(e, ".jpg")) ? e : ".jpg"; }
static void wh_save(void) {
	cJSON *j = cJSON_CreateObject(), *a = cJSON_CreateArray();
	cJSON_AddNumberToObject(j, "topic", wh_topic_cur); cJSON_AddNumberToObject(j, "page", wh_page); cJSON_AddNumberToObject(j, "last", wh_last); cJSON_AddStringToObject(j, "seed", wh_seed);
	for (int i = 0; i < whN; i++) { cJSON *o = cJSON_CreateObject(); cJSON_AddStringToObject(o, "id", wh[i].id); cJSON_AddStringToObject(o, "url", wh[i].url); cJSON_AddStringToObject(o, "th", wh[i].th); cJSON_AddStringToObject(o, "res", wh[i].res); cJSON_AddNumberToObject(o, "c0", wh[i].c0); cJSON_AddNumberToObject(o, "c1", wh[i].c1); cJSON_AddItemToArray(a, o); }
	cJSON_AddItemToObject(j, "items", a);
	char *t = cJSON_PrintUnformatted(j), p[520]; snprintf(p, sizeof p, "%s/wallhaven/list.json", S.data); if (t) spit(p, t); free(t); cJSON_Delete(j);
}
static void wh_load(void) {
	static int done; if (done) return; done = 1;
	char p[520]; snprintf(p, sizeof p, "%s/wallhaven/list.json", S.data); char *t = slurp(p, NULL); if (!t) return;
	cJSON *j = cJSON_Parse(t); free(t); if (!j) return;
	wh_topic_cur = jint(j, "topic", -1); wh_page = jint(j, "page", 0); wh_last = jint(j, "last", 1); snprintf(wh_seed, sizeof wh_seed, "%s", jstr(j, "seed", "abc123"));
	cJSON *o; whN = 0;
	cJSON_ArrayForEach(o, cJSON_GetObjectItem(j, "items")) { if (whN >= WH_MAX) break; WhItem *w = &wh[whN++]; snprintf(w->id, 16, "%s", jstr(o, "id", "")); snprintf(w->url, 300, "%s", jstr(o, "url", "")); snprintf(w->th, 300, "%s", jstr(o, "th", "")); snprintf(w->res, 24, "%s", jstr(o, "res", "")); w->c0 = (unsigned)jnum(o, "c0", 0x333333); w->c1 = (unsigned)jnum(o, "c1", 0x111111); }
	cJSON_Delete(j);
}
void wh_list_walls(void) {
	wh_load(); char p[700], id[200], nm[96], src[96];
	pthread_mutex_lock(&wh_lock);
	for (int i = 0; i < whN; i++) {
		WhItem *w = &wh[i]; snprintf(p, sizeof p, "%s/wallhaven/%s%s", S.data, w->id, ext_of(w->url)); bool full = !access(p, F_OK);
		if (!full) { snprintf(p, sizeof p, "%s/wallhaven/thumbs/%s.jpg", S.data, w->id); if (access(p, F_OK)) continue; }
		snprintf(id, sizeof id, "w:%s", w->id); snprintf(nm, sizeof nm, "#%s · %s", w->id, w->res); snprintf(src, sizeof src, "Wallhaven · %s", wh_topic_cur >= 0 && wh_topic_cur < WH_N ? WH_TOPICS[wh_topic_cur] : "");
		Wall *x = wadd(2, id, nm, src, p, 0xff000000u | w->c0, 0xff000000u | w->c1); if (x){x->full = full;x->topic=wh_topic_cur;}
	}
	pthread_mutex_unlock(&wh_lock);
	/* originals saved for earlier topics stay available */
	char wd[520]; snprintf(wd, sizeof wd, "%s/wallhaven", S.data); DIR *d = opendir(wd); struct dirent *e;
	if (d) {
		while ((e = readdir(d))) {
			if (e->d_name[0] == '.' || !imgext(e->d_name)) continue;
			char base[128]; snprintf(base, sizeof base, "%.120s", e->d_name); char *x = strrchr(base, '.'); if (x) *x = 0;
			snprintf(id, sizeof id, "w:%s", base); if (wall_find(id) >= 0) continue;
			snprintf(p, sizeof p, "%s/%s", wd, e->d_name); snprintf(nm, sizeof nm, "#%s", base);
			Wall *w = wadd(2, id, nm, "Wallhaven · đã tải", p, 0xff333333, 0xff111111); if (w) w->full = true;
		}
		closedir(d);
	}
}
typedef struct {WhItem *items;int count,next,got;char dir[520];pthread_mutex_t lock;} ThumbBatch;
static void *thumb_worker(void *arg){ThumbBatch *b=arg;for(;;){pthread_mutex_lock(&b->lock);int i=b->next++;pthread_mutex_unlock(&b->lock);if(i>=b->count)break;
    char dst[700];snprintf(dst,sizeof dst,"%s/%s.jpg",b->dir,b->items[i].id);bool ok=!access(dst,F_OK)||(b->items[i].th[0]&&http_download(b->items[i].th,dst,12)==200);
    if(ok){pthread_mutex_lock(&b->lock);b->got++;wh_thumbs=1;pthread_mutex_unlock(&b->lock);}
}return NULL;}
static void *wh_thread(void *arg) {
	int ti = (int)(intptr_t)arg >> 8, page = (int)(intptr_t)arg & 255; char url[700]; char *body = NULL; size_t n;
	const char *so = ti == 1 ? "toplist" : ti == 2 ? "hot" : "random";
	char q[120] = ""; if (WH_Q[ti][0]) { int k = 0; for (const char *p = WH_Q[ti]; *p && k < 100; p++) { if (*p == ' ') { q[k++] = '%'; q[k++] = '2'; q[k++] = '0'; } else q[k++] = *p; } q[k] = 0; }
	snprintf(url, sizeof url, "https://wallhaven.cc/api/v1/search?%s%s%scategories=%s&purity=100&atleast=1024x768&sorting=%s%s%s%s&page=%d",
		q[0] ? "q=" : "", q, q[0] ? "&" : "", ti == 26 ? "010" : "100", so, !strcmp(so, "toplist") ? "&topRange=1M" : "", !strcmp(so, "random") ? "&seed=" : "", !strcmp(so, "random") ? wh_seed : "", page);
	int got = 0;
	if (http_get(url, &body, &n, 12) == 200) {
		cJSON *j = cJSON_Parse(body), *data = j ? cJSON_GetObjectItem(j, "data") : NULL, *it, *meta = j ? cJSON_GetObjectItem(j, "meta") : NULL;
		int last = meta ? jint(meta, "last_page", page) : page; WhItem batch[32]; int bn = 0;
		cJSON_ArrayForEach(it, data) {
			if (bn >= 32) break; const char *id = jstr(it, "id", ""), *p = jstr(it, "path", ""); cJSON *th = cJSON_GetObjectItem(it, "thumbs"); if (!*id || !*p) continue;
			WhItem *w = &batch[bn++]; memset(w, 0, sizeof *w); snprintf(w->id, 16, "%s", id); snprintf(w->url, 300, "%s", p); snprintf(w->th, 300, "%s", jstr(th, "large", jstr(th, "small", ""))); snprintf(w->res, 24, "%s", jstr(it, "resolution", ""));
			cJSON *cols = cJSON_GetObjectItem(it, "colors"); int cn = cJSON_GetArraySize(cols); w->c0 = 0x333333; w->c1 = 0x111111;
			if (cn > 0) sscanf(cJSON_GetArrayItem(cols, 0)->valuestring + 1, "%x", &w->c0); if (cn > 1) sscanf(cJSON_GetArrayItem(cols, cn - 1)->valuestring + 1, "%x", &w->c1);
		}
		cJSON_Delete(j);
		pthread_mutex_lock(&wh_lock); wh_last = last; wh_page = page;
		for (int i = 0; i < bn && whN < WH_MAX; i++) { bool dup = false; for (int k = 0; k < whN; k++) dup |= !strcmp(wh[k].id, batch[i].id); if (!dup) wh[whN++] = batch[i]; }
		pthread_mutex_unlock(&wh_lock);
		/* thumbnails (about 30 KB each), shown as they arrive */
		char dir[520]; snprintf(dir, sizeof dir, "%s/wallhaven/thumbs", S.data); mkdir(dir, 0755);
        ThumbBatch jobs={.items=batch,.count=bn,.lock=PTHREAD_MUTEX_INITIALIZER};snprintf(jobs.dir,sizeof jobs.dir,"%s",dir);
        pthread_t workers[2];int started=0;for(int k=0;k<2;k++)if(!pthread_create(&workers[started],NULL,thumb_worker,&jobs))started++;
        thumb_worker(&jobs);for(int k=0;k<started;k++)pthread_join(workers[k],NULL);got=jobs.got;pthread_mutex_destroy(&jobs.lock);
		wh_save();
	}
	free(body); wh_got = got; wh_done = 1; wh_busy = 0; return NULL;
}
static void wh_start(int page) {
	if (wh_busy) return; wh_busy = 1; wh_done = 0;
	pthread_t th; if (pthread_create(&th, NULL, wh_thread, (void *)(intptr_t)((wh_topic_cur << 8) | page))) wh_busy = 0; else pthread_detach(th);
}
static int wh_queued_topic=-1;
void wallhaven_topic(int topic) {
	if (wh_busy) {wh_queued_topic=topic;toast("Đã chọn chủ đề · đang chờ lượt tải");return;}
	wh_load();
	pthread_mutex_lock(&wh_lock); whN = 0; wh_page = 0; wh_last = 1; wh_topic_cur = topic;
	for (int i = 0; i < 6; i++) wh_seed[i] = "abcdefghijklmnopqrstuvwxyz0123456789"[rand() % 36]; wh_seed[6] = 0;
	pthread_mutex_unlock(&wh_lock);
	toast("Đang tải ảnh “%s” từ Wallhaven…", WH_TOPICS[topic]); wh_start(1);
}
void wallhaven_more(void) {
	wh_load();
	int topic=(S.sh.type!=SH_WALL&&S.sec==SEC_DESK&&S.tab[SEC_DESK]==5)?ST.gallery_topic:ST.wh_topic;
	if (wh_topic_cur != topic || !whN) { wallhaven_topic(topic); return; }
	if (!wallhaven_has_more()) { toast("Đã tải hết ảnh của chủ đề này"); return; }
	if (!wh_busy) { toast("Đang tải thêm ảnh…"); wh_start(wh_page + 1); }
}
/* original image for one picture: fetched when it is selected or set; the newest request wins */
static void *full_thread(void *arg) {
	(void)arg;
	for (;;) {
		char id[16]; pthread_mutex_lock(&wh_lock); snprintf(id, sizeof id, "%s", full_want); full_want[0] = 0;
		char url[300] = ""; for (int i = 0; i < whN; i++) if (!strcmp(wh[i].id, id)) snprintf(url, sizeof url, "%s", wh[i].url);
		pthread_mutex_unlock(&wh_lock);
		if (session_hidden() || !id[0] || !url[0]) break;
		char dst[700]; snprintf(dst, sizeof dst, "%s/wallhaven/%s%s", S.data, id, ext_of(url));
		if (!access(dst, F_OK) || http_download(url, dst, 90) == 200) { pthread_mutex_lock(&wh_lock); snprintf(full_done, sizeof full_done, "%s", id); pthread_mutex_unlock(&wh_lock); }
	}
	full_busy = 0; return NULL;
}
void wallhaven_full(const Wall *w) {
	if (!w || w->kind != 2 || w->full) return;
	pthread_mutex_lock(&wh_lock); snprintf(full_want, sizeof full_want, "%s", w->id + 2); pthread_mutex_unlock(&wh_lock);
	if (!full_busy) { full_busy = 1; pthread_t th; if (pthread_create(&th, NULL, full_thread, NULL)) full_busy = 0; else pthread_detach(th); }
}
static void wh_tick(void) {
	static uint32_t last; uint32_t n = now_ms();
	if (wh_thumbs && n - last > 700) { wh_thumbs = 0; last = n; walls_scan(); dirty(); }
	if (wh_done) {
		wh_done = 0; walls_scan();
		toast(wh_got ? "Wallhaven · %s: %d ảnh" : "Không tải được ảnh · kiểm tra Wi-Fi", WH_TOPICS[wh_topic_cur], wallhaven_count()); dirty();if(wh_queued_topic>=0){int topic=wh_queued_topic;wh_queued_topic=-1;if(topic!=wh_topic_cur)wallhaven_topic(topic);}
	}
	char done[16]; pthread_mutex_lock(&wh_lock); snprintf(done, sizeof done, "%s", full_done); full_done[0] = 0; pthread_mutex_unlock(&wh_lock);
	if (done[0]) {
		char key[40]; snprintf(key, sizeof key, "w:%s", done);
		extern void wall_cache_drop(const char *id); wall_cache_drop(key); bg_cache_purge(key);
		walls_scan(); bg_for_screen(); dirty();
	}
}

/* ======================= music ======================= */
static pthread_mutex_t spectrum_m=PTHREAD_MUTEX_INITIALIZER;
static struct{float target[28],smooth[28];uint32_t at;} spectra[4];
static void spectrum_set(int source,const float *values,int n){if(source<0||source>3||n!=28)return;pthread_mutex_lock(&spectrum_m);for(int i=0;i<28;i++)spectra[source].target[i]=isfinite(values[i])?fmaxf(0,fminf(1,values[i])):0;spectra[source].at=now_ms();pthread_mutex_unlock(&spectrum_m);}
void music_spectrum(Src src,const float *bands,int n){spectrum_set(src==SRC_PC?1:2,bands,n);}
static int16_t vis[MUSIC_VIS_SAMPLE_COUNT]; static bool vis_ok; static uint32_t req_id;
static int nx_request(uint16_t cmd, const void *payload, uint32_t plen, MusicResponseWire *r) {
	const char *sp = getenv(MUSIC_SERVICE_SOCKET_ENV); if (!sp) sp = MUSIC_SERVICE_DEFAULT_SOCKET;
	int fd = socket(AF_UNIX, SOCK_STREAM, 0); if (fd < 0) return MUSIC_SERVICE_TRANSPORT_ERROR;
	struct sockaddr_un a = {.sun_family = AF_UNIX}; snprintf(a.sun_path, sizeof a.sun_path, "%s", sp);
	struct timeval tv = {0, 150000}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) { close(fd); return MUSIC_SERVICE_TRANSPORT_ERROR; }
	MusicFrameHeader h = {MUSIC_SERVICE_MAGIC, MUSIC_SERVICE_PROTOCOL_VERSION, cmd, ++req_id, plen};
	if (send(fd, &h, sizeof h, MSG_NOSIGNAL) != (ssize_t)sizeof h || (plen && send(fd, payload, plen, MSG_NOSIGNAL) != (ssize_t)plen)) { close(fd); return MUSIC_SERVICE_TRANSPORT_ERROR; }
	MusicFrameHeader rh; size_t got = 0; char *dst = (char *)&rh;
	while (got < sizeof rh) { ssize_t k = recv(fd, dst + got, sizeof rh - got, 0); if (k <= 0) { close(fd); return MUSIC_SERVICE_TRANSPORT_ERROR; } got += k; }
	if (rh.magic != MUSIC_SERVICE_MAGIC || rh.payload_length < sizeof *r - sizeof r->snapshot) { close(fd); return MUSIC_SERVICE_TRANSPORT_ERROR; }
	size_t want = rh.payload_length < sizeof *r ? rh.payload_length : sizeof *r; got = 0; dst = (char *)r; memset(r, 0, sizeof *r);
	while (got < want) { ssize_t k = recv(fd, dst + got, want - got, 0); if (k <= 0) break; got += k; }
	close(fd); return got == want ? r->status : MUSIC_SERVICE_TRANSPORT_ERROR;
}
void music_cover_reset(void);
static void set_cover(const char *p) {
	if (!strcmp(p, S.mu.cover_path)) return;
	snprintf(S.mu.cover_path, sizeof S.mu.cover_path, "%s", p); cv_free(S.mu.cover); S.mu.cover = NULL;
	if (p[0]) S.mu.cover = img_load(p, 512);
	music_cover_reset();
	if (S.sec == SEC_DESK && S.tab[SEC_DESK] == 2) bg_for_screen();
}
static pthread_mutex_t music_lock=PTHREAD_MUTEX_INITIALIZER;
static unsigned brick_caps;
/* 0 nothing, 1 NX music service (full control), 2 NXT Retro Music status only */
static int music_link, music_link_latest;
int music_session_snapshot(MusicResponseWire *r);
int music_brick_link(void){return music_link;}
bool phone_charging(Src s){return s!=SRC_PC&&S.ph[s].on&&S.ph[s].chg==1;}
/* Android: the phone's own call log (unseen missed calls); iPhone: ANCS "missed call" notifications not yet read */
int missed_calls(Src s,char *who,size_t n,time_t *at){
	if(s==SRC_PC||!S.ph[s].on)return -1;
	if(who&&n)who[0]=0;if(at)*at=0;
	if(s==SRC_AND&&S.ph[s].missed>=0){if(who&&n)snprintf(who,n,"%s",S.ph[s].missed_from);if(at)*at=S.ph[s].missed_at;return S.ph[s].missed;}
	int c=0;for(int i=0;i<S.nN;i++){const Notif *x=&S.notifs[i];if(x->src!=s||x->kind!=2||x->read)continue;if(!c){if(who&&n)snprintf(who,n,"%s",x->from);if(at)*at=x->t;}c++;}
	return c;
}
time_t phone_next_alarm(void){time_t a=S.ph[SRC_AND].on?S.ph[SRC_AND].alarm:0;return a>time(NULL)?a:0;}
static MusicResponseWire music_latest;
static int music_status=-1, music_pending;
static void *music_worker(void *unused) { (void)unused;for(;;){
    if(music_src==0&&!session_hidden()){MusicResponseWire r={0};int st=nx_request(MUSIC_CMD_SNAPSHOT,NULL,0,&r),link=1;
     /* Music 2.5 on Stock / NextUI has no control socket: show what it plays. */
     if(st==MUSIC_SERVICE_TRANSPORT_ERROR){link=music_session_snapshot(&r)==0?2:0;st=link?r.status:-1;}
     pthread_mutex_lock(&music_lock);music_latest=r;music_status=st;music_link_latest=link;music_pending=1;pthread_mutex_unlock(&music_lock);}
    usleep(session_hidden()?5000000:500000);
}return NULL;}
void music_worker_start(void) { pthread_t th;if(!pthread_create(&th,NULL,music_worker,NULL))pthread_detach(th); }
static void music_poll_apply(void) {
	if (music_src != 0) return;   /* PC / phone snapshots arrive over the link */
	MusicResponseWire r;
	pthread_mutex_lock(&music_lock); r=music_latest; int status=music_status; music_link=music_link_latest; music_pending=0; pthread_mutex_unlock(&music_lock);
	if (status != 0 || !r.snapshot.loaded) { if (S.mu.ok) { S.mu.ok = false; S.mu.state = 0; dirty(); } vis_ok = false; return; }
	MusicSnapshotWire *s = &r.snapshot; MusicSnap *m = &S.mu; brick_caps = s->capabilities;
	bool ch = !m->ok || m->state != s->state || strcmp(m->title, s->title);
	m->ok = true; m->state = s->state; m->pos = s->position_ms; m->dur = s->duration_ms; m->vol = (int)lroundf(s->volume * 100); m->at = now_ms();
	snprintf(m->title, sizeof m->title, "%s", s->title[0] ? s->title : strrchr(s->current_file, '/') ? strrchr(s->current_file, '/') + 1 : s->current_file);
	snprintf(m->artist, sizeof m->artist, "%s", s->artist[0] ? s->artist : "Không rõ nghệ sĩ"); snprintf(m->album, sizeof m->album, "%s", s->album);
	if(music_link==1){memcpy(vis,s->visualization_samples,sizeof vis);vis_ok=s->state==1;float bins[28];pcm_bands(vis,s->output_sample_rate,bins);spectrum_set(0,bins,28);}else vis_ok=false;
	set_cover(s->artwork_path);
	if (ch) dirty();
}
void music_poll(void) { if(music_pending) music_poll_apply(); }
void music_publish(void) { music_poll(); }
/* cover (or the wallpaper when the track has none) area-filtered to the exact on-screen size */
static Canvas *mc_cache; static const void *mc_src; static int mc_size;
void music_cover_reset(void) { mc_src = NULL; }
Canvas *music_cover_at(int size) {
#define cache mc_cache
#define src_key mc_src
#define size_key mc_size
	const Canvas *src = S.mu.cover; if (!src) { const Wall *w = wall_current(); src = S.bg ? S.bg : w ? wall_image(w, 1) : NULL; }
	if (!src) return NULL;
	if (cache && src_key == src && size_key == size) return cache;
	cv_free(cache); cache = img_fit_hq(src, size, size, 1); src_key = src; size_key = size; return cache;
#undef cache
#undef src_key
#undef size_key
}
/* iPhone audio never reaches the Brick, so its bars are a calm animation that
 * follows play/pause only: a slow random walk per band with a soft beat. */
static void iphone_bands(float *target){
 static uint32_t seed=0x9e3779b9u,next;static float level[28];uint32_t n=now_ms();
 if((int32_t)(n-next)>=0){next=n+90;
  float beat=.55f+.45f*powf(fabsf(sinf((float)(n%60000)*3.14159265f/500.f)),6.f);
  for(int i=0;i<28;i++){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;float r=(seed&1023)/1023.f;
   float shape=1.f-.45f*(float)i/27.f;level[i]=level[i]*.5f+.5f*(.35f+.65f*r)*shape*(i<8?beat:.7f+.3f*beat);}
 }
 memcpy(target,level,sizeof level);
}
void music_bands(float *out,int n){
 int index=music_src<0||music_src>3?0:music_src;
 /* No audio reaches Desk from the iPhone or from Music without its control socket. */
 if(index==3||(index==0&&music_link==2)){float t[28];bool playing=S.mu.ok&&S.mu.state==1;if(playing)iphone_bands(t);else memset(t,0,sizeof t);spectrum_set(index,t,28);}
 pthread_mutex_lock(&spectrum_m);
 bool valid=S.mu.state==1&&(uint32_t)(now_ms()-spectra[index].at)<1500;
 float dt=S.dt>0?fminf(S.dt,.1f):.016f;
 for(int i=0;i<n;i++){int k=i*28/n;float target=valid?spectra[index].target[k]:0,old=spectra[index].smooth[k];float alpha=1-expf(-dt/(target>old?.035f:.18f));out[i]=spectra[index].smooth[k]=old+(target-old)*alpha;}
 pthread_mutex_unlock(&spectrum_m);
}
static bool remote_seek[4];
static int source_for(Src src){return src==SRC_PC?1:src==SRC_AND?2:3;}
void music_remote_seek(Src src,bool can){remote_seek[source_for(src)]=can;}
static MusicSnap remote_music[4];
bool music_peek(Src src,char *title,size_t n,char *artist,size_t m,int *state){const MusicSnap *s=&remote_music[source_for(src)];if(!s->ok||!s->title[0])return false;snprintf(title,n,"%s",s->title);snprintf(artist,m,"%s",s->artist);if(state)*state=s->state;return true;}
static unsigned long long media_id(void){static unsigned command_id;return (unsigned long long)time(NULL)*1000000ull+(now_ms()%1000)*1000ull+(++command_id%1000);}
void music_cmd(int cmd, int value) {
	if (music_src == 0) {
		MusicResponseWire r;
		if (cmd == 25) {
			/* The music service takes the ROM's 0..20 volume steps. */
			int step = value > 0 ? 1 : -1, target = (S.mu.vol + 2) / 5 + step; if (target < 0) target = 0; if (target > 20) target = 20;
			MusicIntRequest v = {target};
			if (music_link != 1 || nx_request(MUSIC_CMD_SET_VOLUME, &v, sizeof v, &r) != 0) target = hw_volume(step);
			S.mu.vol = target * 5; music_poll(); return;
		}
		if (nx_request((uint16_t)cmd, NULL, 0, &r) != 0) { toast(music_link == 2 && S.mu.ok ? "NXT Retro Music bản này chưa nhận lệnh từ Desk · cần bản Music mới" : "Chưa có nhạc trên Brick · mở NXT Retro Music để phát"); return; }
		music_poll(); return;
	}
	if(music_src==3){
		int button=cmd==7?2:cmd==8?3:cmd==9?4:cmd==25?(value>0?5:6):-1;
		if(!iphone_music_send(button))toast(iphone_music_ready()?"iPhone chưa nhận lệnh nhạc":"iPhone chưa sẵn sàng điều khiển nhạc");
		return;
	}
	const char *op = cmd == 7 ? "toggle" : cmd == 8 ? "next" : cmd == 9 ? "prev" : "vol";
	unsigned long long id=media_id();int step=cmd==25?value:0,absolute=cmd==25?S.mu.vol+value:value;
	char j[180]; snprintf(j, sizeof j, "{\"t\":\"media\",\"op\":\"%s\",\"v\":%d,\"step\":%d,\"id\":%llu}", op, absolute,step,id);
	if (music_src == 1) { if (S.pc.link != 2) { toast("PC chưa kết nối"); return; } link_send(SRC_PC, j); }
	else { if (!S.ph[SRC_AND].on) { toast("Android chưa kết nối"); return; } link_send(SRC_AND, j); }
}
/* Seek: Brick player and 2.0 Android/PC apps (1.9 too) take a position; iPhone players
 * take AMS "skip forward/backward" with a step chosen by the iPhone app. */
bool music_can_seek(void){
	switch(music_src){
	case 0: return S.mu.ok&&(brick_caps&MUSIC_CAP_SEEK);
	case 1: case 2: return S.mu.ok&&remote_seek[music_src];
	case 3: return iphone_music_can(9)||iphone_music_can(10);
	}
	return false;
}
static int music_position(void){int p=S.mu.pos+(S.mu.state==1&&S.mu.at?(int)(now_ms()-S.mu.at):0);if(S.mu.dur>0&&p>S.mu.dur)p=S.mu.dur;return p<0?0:p;}
void music_seek(int seconds){
	if(!seconds)return;
	if(music_src==3){
		int button=seconds>0?9:10;
		if(!iphone_music_can(button)){toast("Trình phát trên iPhone không hỗ trợ tua");return;}
		if(!iphone_music_send(button))toast("iPhone chưa nhận lệnh tua");else toast(seconds>0?"Tua tới (bước do app iPhone quy định)":"Tua lùi (bước do app iPhone quy định)");
		return;
	}
	if(!music_can_seek()){
		if(music_src==1||music_src==2)toast(S.mu.ok?"Cập nhật app %s lên 2.0 để tua, hoặc trình phát chưa hỗ trợ":"Chưa có nhạc để tua",music_src==1?"PC":"Android");
		else toast(music_src==0&&music_link==2&&S.mu.ok?"NXT Retro Music bản này chưa nhận lệnh tua từ Desk":"Trình phát chưa hỗ trợ tua");
		return;
	}
	int target=music_position()+seconds*1000;if(target<0)target=0;if(S.mu.dur>0&&target>S.mu.dur-1000)target=S.mu.dur-1000;if(target<0)target=0;
	if(music_src==0){MusicResponseWire r;MusicIntRequest v={target};if(nx_request(MUSIC_CMD_SEEK,&v,sizeof v,&r)!=0){toast("Không tua được trên NXT Retro Music");return;}}
	else{
		char j[200];snprintf(j,sizeof j,"{\"t\":\"media\",\"op\":\"seek\",\"v\":%d,\"step\":%d,\"id\":%llu}",target,seconds*1000,media_id());
		Src to=music_src==1?SRC_PC:SRC_AND;if(to==SRC_PC?S.pc.link!=2:!S.ph[SRC_AND].on){toast("%s chưa kết nối",music_src==1?"PC":"Android");return;}
		link_send(to,j);
	}
	S.mu.pos=target;S.mu.at=now_ms();
	toast(seconds>0?"Tua tới %d giây":"Tua lùi %d giây",seconds>0?seconds:-seconds);
	if(!session_hidden())dirty();
}
static char cover_keys[4][72];
static char remote_cover[72];
void music_select(int source){
	if(source<0||source>3)return;
	cv_free(S.mu.cover);memset(&S.mu,0,sizeof S.mu);music_cover_reset();music_src=source;
	snprintf(remote_cover,sizeof remote_cover,"%s",cover_keys[source]);
	if(source){S.mu=remote_music[source];S.mu.cover=NULL;S.mu.cover_path[0]=0;if(remote_cover[0])music_asset_ready(remote_cover);}
	else music_poll();
	if(!session_hidden())dirty();
}
void music_offline(Src src){
	int source=source_for(src);
	memset(&remote_music[source],0,sizeof remote_music[source]);cover_keys[source][0]=0;remote_seek[source]=false;
	if(music_src==source)music_select(source);
}
bool music_asset_is_cover(const char *key){if(!key||!*key)return false;if(remote_cover[0]&&!strcmp(key,remote_cover))return true;for(int i=1;i<4;i++)if(cover_keys[i][0]&&!strcmp(key,cover_keys[i]))return true;return false;}
void music_remote_art(Src src,const char *id) {
	int source=source_for(src);
	char key[72];asset_key(src,id,key,sizeof key);if(!key[0])return;snprintf(cover_keys[source],72,"%s",key);
	if(music_src!=source)return;
	if(strcmp(remote_cover,key)) { snprintf(remote_cover,sizeof remote_cover,"%s",key); cv_free(S.mu.cover); S.mu.cover=NULL;S.mu.cover_path[0]=0;music_cover_reset(); }
	music_asset_ready(key);
}
void music_asset_ready(const char *key) {
	if(session_hidden()||!key||!key[0]||strcmp(key,remote_cover)||music_src==0)return;
	char want=music_src==1?'0'+SRC_PC:music_src==2?'0'+SRC_AND:'0'+SRC_IOS;if(key[0]!=want)return;
	Canvas *im=asset_image(key);if(!im||!strcmp(key,S.mu.cover_path))return;
	Canvas *copy=cv_dup(im);if(!copy)return;
	cv_free(S.mu.cover);S.mu.cover=copy;snprintf(S.mu.cover_path,sizeof S.mu.cover_path,"%s",key);music_cover_reset();
	if(!session_hidden()&&S.sec==SEC_DESK&&S.tab[SEC_DESK]==2){bg_cache_purge("music:");bg_for_screen();dirty();}
}
void music_remote(Src from, const char *title, const char *artist, const char *album, int state, int pos, int dur, int vol) {
	int want=source_for(from);
	MusicSnap *m=&remote_music[want]; bool changed=strcmp(m->title,title?title:"")||strcmp(m->artist,artist?artist:"")||strcmp(m->album,album?album:"")||m->state!=state||(vol>=0&&m->vol!=vol);
	m->ok = title && *title; snprintf(m->title, sizeof m->title, "%s", title ? title : ""); snprintf(m->artist, sizeof m->artist, "%s", artist ? artist : ""); snprintf(m->album, sizeof m->album, "%s", album ? album : "");
	m->state = state; m->pos = pos; m->dur = dur; if (vol >= 0) m->vol = vol; m->at = now_ms();
	if(music_src==want){
		Canvas *cover=S.mu.cover;char cover_path[sizeof S.mu.cover_path];snprintf(cover_path,sizeof cover_path,"%s",S.mu.cover_path);
		S.mu=*m;S.mu.cover=cover;snprintf(S.mu.cover_path,sizeof S.mu.cover_path,"%s",cover_path);
		if(changed && !session_hidden())dirty();
	}
}

/* ======================= tick ======================= */
void data_tick(void) {
	perf_tick();
	uint32_t n = now_ms();
    extern void bt_ancs_poll(void),osd_tick(void);bt_ancs_poll();osd_tick();
    notes_tick();
    if(session_hidden()){extern void bgact_tick(void);bgact_tick();if(S.call.active&&S.call.via!=VIA_ANCS&&n-S.call.t0>45000)call_end(2);focus_tick();return;}
    music_key_tick();
    for(int i=0;i<S.nN;i++)if(S.notifs[i].reply_pending&&n-S.notifs[i].reply_at>8000){S.notifs[i].reply_pending=false;S.notifs[i].replied[0]=0;toast("Chưa nhận được xác nhận trả lời · kiểm tra điện thoại");dirty();}
	if (wx_changed) { wx_changed = 0; bg_for_screen(); dirty(); }
	if (wxp_changed) { wxp_changed = 0; bg_for_screen(); }
	if (loc_dirty) { loc_dirty = 0; weather_request(0); }
	if ((int32_t)(n - wx_next) > 0) { wx_next = n + 10 * 60000; weather_request(ST.city); }
	if (!S.wx[ST.city].ok) { static uint32_t retry; if (n - retry > 20000) { retry = n; weather_request(ST.city); } }
	static uint32_t mp; if (n - mp > 500) { mp = n; music_poll(); }
	wh_tick();
	if (S.call.active && S.call.via!=VIA_ANCS && n - S.call.t0 > 45000) call_end(2);
	focus_tick();
}

void data_hidden_free(void){
 pthread_mutex_lock(&thumb_lock);while(thumb_head){ThumbJob *j=thumb_head;thumb_head=j->next;free(j);}thumb_tail=NULL;thumb_count=0;pthread_mutex_unlock(&thumb_lock);
 for(int i=0;i<3;i++){cv_free(FULL[i].c);FULL[i].c=NULL;FULL[i].id[0]=0;}
 for(int i=0;i<48;i++){cv_free(THUMB[i].c);THUMB[i].c=NULL;THUMB[i].id[0]=0;}
 cv_free(S.mu.cover);S.mu.cover=NULL;S.mu.cover_path[0]=0;music_cover_reset();
}
