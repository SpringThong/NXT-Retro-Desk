/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — handheld hardware: LED notification flash, rumble, system volume (libmsettings).
 * Brick / Brick Pro (tg5040) and, since 2.1.1, Smart Pro S (tg5050): paths follow NX Redux's platform.c.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void *ms; static int (*get_vol)(void); static void (*set_vol)(int);
static int wr(const char *p, const char *v) { FILE *f = fopen(p, "w"); if (!f) return -1; fputs(v, f); fclose(f); return 0; }
static int rd(const char *p, char *b, size_t n) { FILE *f = fopen(p, "r"); if (!f) return -1; if (!fgets(b, (int)n, f)) b[0] = 0; fclose(f); b[strcspn(b, "\n")] = 0; return 0; }

void hw_init(void) {
	const char *lib = getenv("NXT_NXREDUX_SETTINGS_LIB");
	ms = dlopen(lib ? lib : "libmsettings.so", RTLD_NOW | RTLD_LOCAL);
	if (ms) {
		void (*init)(void) = (void (*)(void))dlsym(ms, "InitSettings"); if (init) init();
		get_vol = (int (*)(void))dlsym(ms, "GetVolume"); set_vol = (void (*)(int))dlsym(ms, "SetVolume");
	}
}
int hw_volume(int d) {
	static int fallback = 10;
	int v = get_vol ? get_vol() : fallback; v += d; if (v < 0) v = 0; if (v > 20) v = 20;
	if (d) { if (set_vol) set_vol(v); fallback = v; }
	return v;
}
void hw_backlight(bool on) { (void)on; }
/* 2.1.1: UI text names the handheld it runs on ("Brick" in the source strings). Only Desk's
   own strings go through this, never notification text from phones. */
const char *dv(const char *s) {
	if (!s || strcmp(dev_model(), "smartpros") || !strstr(s, "Brick")) return s;
	static __thread char ring[8][720]; static __thread int ri; char *o = ring[ri++ & 7]; size_t n = 0;
	for (const char *p = s; *p && n + 12 < sizeof ring[0];) {
		if (!strncmp(p, "Brick", 5)) { memcpy(o + n, "Smart Pro S", 11); n += 11; p += 5; } else o[n++] = *p++;
	}
	o[n] = 0; return o;
}
const char *dev_model(void) {
	static const char *m;
	if (!m) { const char *p = getenv("PLATFORM"), *d = getenv("DEVICE"); m = (p && !strcmp(p, "tg5050")) || (d && !strcmp(d, "smartpros")) ? "smartpros" : "brick"; }
	return m;
}

/* ---------- LED: save the user's lighting, flash, restore ---------- */
#define LED "/sys/class/led_anim/"
/* Brick: lr (sides), f1, f2, m (logo). Smart Pro S: l, r (stick rings), m (logo). Only zones present are touched. */
#define NZ 6
static const char *ZONES[NZ] = {"lr", "f1", "f2", "m", "l", "r"};
static bool zone_ok(int z) { char p[96]; snprintf(p, sizeof p, LED "effect_%s", ZONES[z]); return access(p, W_OK) == 0; }
static bool led_any(void) { for (int z = 0; z < NZ; z++) if (zone_ok(z)) return true; return false; }
static const char *KEYS[] = {"effect_", "effect_rgb_hex_", "effect_cycles_", "effect_duration_"};
static char saved[NZ][4][32]; static bool have_saved; static pthread_mutex_t led_lock = PTHREAD_MUTEX_INITIALIZER; static uint32_t led_until; static bool led_thread_on;
static void led_save(void) {
	if (have_saved) return;
	for (int z = 0; z < NZ; z++) for (int k = 0; k < 4; k++) { char p[96]; snprintf(p, sizeof p, LED "%s%s", KEYS[k], ZONES[z]); if (rd(p, saved[z][k], 32)) saved[z][k][0] = 0; }
	have_saved = true;
}
static void led_restore(void) {
	if (!have_saved) return;
	for (int z = 0; z < NZ; z++) { for (int k = 1; k < 4; k++) if (saved[z][k][0]) { char p[96]; snprintf(p, sizeof p, LED "%s%s", KEYS[k], ZONES[z]); wr(p, saved[z][k]); } if (saved[z][0][0]) { char p[96]; snprintf(p, sizeof p, LED "effect_%s", ZONES[z]); wr(p, saved[z][0]); } }
	have_saved = false;
}
static void *led_watch(void *a) {
	(void)a;
	for (;;) { usleep(200000); pthread_mutex_lock(&led_lock); if ((int32_t)(now_ms() - led_until) >= 0 && (!S.call.active || !session_hidden())) { led_restore(); led_thread_on = false; pthread_mutex_unlock(&led_lock); break; } pthread_mutex_unlock(&led_lock); }
	return NULL;
}
static void rumble(int ms_on, int times) {
	/* Smart Pro S: PWM motor, strength in /sys/class/motor/level, switched by gpio236 */
	if (!access("/sys/class/motor/level", W_OK) && !access("/sys/class/gpio/gpio236/value", W_OK)) {
		for (int i = 0; i < times; i++) {
			wr("/sys/class/motor/level", "49152"); wr("/sys/class/gpio/gpio236/value", "1"); usleep(ms_on * 1000);
			wr("/sys/class/gpio/gpio236/value", "0"); wr("/sys/class/motor/level", "0"); usleep(160000);
		}
		return;
	}
	if (access("/sys/class/gpio/gpio227/value", W_OK)) return;
	wr("/sys/class/motor/voltage", "3000000");
	for (int i = 0; i < times; i++) { wr("/sys/class/gpio/gpio227/value", "1"); usleep(ms_on * 1000); wr("/sys/class/gpio/gpio227/value", "0"); usleep(160000); }
}
/* 2.1 reminders: amber blink for 20 s and three long buzzes */
static void *remind_rumble(void *a) { (void)a; rumble(320, 3); return NULL; }
void hw_remind(void) {
	if (led_any()) {
		pthread_mutex_lock(&led_lock); led_save();
		for (int z = 0; z < NZ; z++) {
			char p[96]; if (!zone_ok(z)) continue;
			snprintf(p, sizeof p, LED "effect_rgb_hex_%s", ZONES[z]); wr(p, "FF9F0A");
			snprintf(p, sizeof p, LED "effect_cycles_%s", ZONES[z]); wr(p, "-1");
			snprintf(p, sizeof p, LED "effect_duration_%s", ZONES[z]); wr(p, "700");
			snprintf(p, sizeof p, LED "effect_%s", ZONES[z]); wr(p, "5");
		}
		led_until = now_ms() + 20000;
		if (!led_thread_on) { pthread_t th; led_thread_on = !pthread_create(&th, NULL, led_watch, NULL); if (led_thread_on) pthread_detach(th); }
		pthread_mutex_unlock(&led_lock);
	}
	pthread_t th; if (!pthread_create(&th, NULL, remind_rumble, NULL)) pthread_detach(th);
}
typedef struct { int call; } RArg;
static void *rumble_thread(void *a) { int call = (int)(intptr_t)a; rumble(call ? 260 : 120, call ? 3 : 2); return NULL; }
void hw_notify(Src src, int call) {
	if (led_any()) {
		static const char *COL[3] = {"3DDC84", "F5F5F7", "4F8CFF"};   /* Android green, iPhone white, PC blue */
		pthread_mutex_lock(&led_lock); led_save();
		for (int z = 0; z < NZ; z++) {
			char p[96]; if (!zone_ok(z)) continue;
			snprintf(p, sizeof p, LED "effect_rgb_hex_%s", ZONES[z]); wr(p, COL[src]);
			snprintf(p, sizeof p, LED "effect_cycles_%s", ZONES[z]); wr(p, call ? "-1" : "3");
			snprintf(p, sizeof p, LED "effect_duration_%s", ZONES[z]); wr(p, call ? "500" : "1200");
			snprintf(p, sizeof p, LED "effect_%s", ZONES[z]); wr(p, call ? "5" : "2");   /* 5 blink, 2 breathe */
		}
		led_until = now_ms() + (call ? 45000 : 6000);
		if (!led_thread_on) { pthread_t th; led_thread_on = !pthread_create(&th, NULL, led_watch, NULL); if (led_thread_on) pthread_detach(th); }
		pthread_mutex_unlock(&led_lock);
	}
	pthread_t th; if (!pthread_create(&th, NULL, rumble_thread, (void *)(intptr_t)call)) pthread_detach(th);
}
