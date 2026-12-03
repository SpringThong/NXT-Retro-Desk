/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — sample data for host screenshots and UI tests only (not linked into the device build).
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void demo_load(void) {
	S.ph[0].on = true; snprintf(S.ph[0].name, 48, "Galaxy S24"); S.ph[0].bat = 76;
	S.ph[1].on = false;
	PcState *p = &S.pc; p->link = 2; p->last_ms = now_ms() + 3600000; snprintf(p->name, 48, "PC-THONG"); snprintf(p->mac, 20, "A8:5E:45:12:34:56");
	snprintf(p->cpu_name, 64, "AMD Ryzen 7 7800X3D"); snprintf(p->cpu_desc, 64, "8 nhân · 16 luồng · 96 MB L3");
	snprintf(p->gpu_name, 64, "NVIDIA GeForce RTX 4070 SUPER"); snprintf(p->gpu_desc, 64, "12 GB GDDR6X");
	p->gaming = true; snprintf(p->game, 64, "Cyberpunk 2077"); p->fps = 118; p->fps_target = 120;
	for (int i = 0; i < 120; i++) p->fpsH[i] = 112 + 8 * sinf(i * .3f) + (i % 17 == 0 ? -25 : 0); p->fpsN = 120;
	p->cpu_load = 38; p->cpu_temp = 64; p->cpu_clk = 4.8f; p->cpu_pw = 71; p->thN = 16; for (int i = 0; i < 16; i++) p->th[i] = 20 + 60 * fabsf(sinf(i * 1.3f));
	p->gpu_load = 97; p->gpu_temp = 71; p->gpu_hot = 83; p->gpu_clk = 2.7f; p->gpu_pw = 214; p->gpu_fan = 58; p->gpu_rpm = 1640; p->vram = 9.4f; p->vram_t = 12;
	p->ram = 14.2f; p->ram_t = 32; p->ssd_rd = 412; p->ssd_wr = 38; p->ping = 18; p->dn = 86.4f; p->vol = 42; p->playing = true;
	const struct { Src s; const char *app, *from, *text; int reply; } N[] = {
		{SRC_AND, "Zalo", "Minh Anh", "Ê mai rảnh không, đi cà phê Thảo Điền nha", 1}, {SRC_AND, "Messenger", "Hoàng Long", "Tối nay leo rank không ông?", 0},
		{SRC_PC, "Discord", "Squad #NXT", "Khang: vào voice đi mọi người", 0}, {SRC_AND, "Shopee", "Shopee", "Đơn hàng đang được giao tới bạn", 0}, {SRC_AND, "SMS", "Mẹ", "Cuối tuần về ăn cơm nha con", 1}};
	S.nN = 0; for (int i = 4; i >= 0; i--) { notif_push(N[i].s, N[i].app, N[i].from, N[i].text, "demo", N[i].reply); S.notifs[0].t = time(NULL) - (i * 7 + 2) * 60; S.notifs[0].read = i > 1; }
	S.banN = 0;S.toast[0]=0;ov_kick();
	Weather *w = &S.wx[ST.city]; memset(w, 0, sizeof *w); w->ok = true; w->t = 31; w->feel = 36; w->h = 68; w->w = 14; w->wd = 225; w->g = 27; w->code = 2; w->day = 1; w->hi = 33; w->lo = 26; w->aq = 62; snprintf(w->src, 16, "live"); w->at = time(NULL);
	for (int i = 0; i < 8; i++) { snprintf(w->hours[i].t, 8, "%02dh", (15 + i) % 24); w->hours[i].v = 31 - i * .7f; w->hours[i].c = i == 3 ? 80 : 2; w->hours[i].p = i * 9; w->hours[i].day = i < 4; }
	const char *D[5] = {"Nay", "T5", "T6", "T7", "CN"}; for (int i = 0; i < 5; i++) { snprintf(w->days[i].d, 8, "%s", D[i]); w->days[i].c = i == 2 ? 63 : 2; w->days[i].lo = 25 + i % 2; w->days[i].hi = 32 + (i % 3); }
	extern int music_src; music_src = 1;
	MusicSnap *m = &S.mu; m->ok = true; m->state = 1; snprintf(m->title, 160, "Ngày Chưa Giông Bão"); snprintf(m->artist, 160, "Bùi Lan Hương"); snprintf(m->album, 160, "Người Bất Tử OST"); m->pos = 83000; m->dur = 268000; m->vol = 70; m->at = now_ms();
	CalEvent e[2] = {{time(NULL) + 3 * 3600, "Họp dự án NXT", "Google Meet", "Công việc", 0}, {time(NULL) + 26 * 3600, "Sinh nhật Minh Anh", "Quán The Deck", "Gia đình", 1}};
	CalNote no[2] = {{"Mua quà sinh nhật", "Mai", "Google Tasks", 0, 0}, {"Gửi báo cáo tuần", "Hôm nay", "Google Tasks", 0, 1}};
	snprintf(no[0].body,sizeof no[0].body,"Mua quà và chuẩn bị lời chúc.\nNhớ kiểm tra lịch hẹn trước khi đi.");cal_store(e, 2, no, 2, "OnePlus 11");
	bg_for_screen(); dirty();chrome_kick();
}
