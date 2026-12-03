/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — Vietnamese lunar calendar (Hồ Ngọc Đức's algorithm, UTC+7), holidays and agenda store.
 * Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

const char *DOW[] = {"Chủ Nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy"};
const char *DOWS[] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};
const char *LM[] = {"Giêng", "Hai", "Ba", "Tư", "Năm", "Sáu", "Bảy", "Tám", "Chín", "Mười", "Mười một", "Chạp"};
static const char *CAN[] = {"Giáp", "Ất", "Bính", "Đinh", "Mậu", "Kỷ", "Canh", "Tân", "Nhâm", "Quý"};
static const char *CHI[] = {"Tý", "Sửu", "Dần", "Mão", "Thìn", "Tỵ", "Ngọ", "Mùi", "Thân", "Dậu", "Tuất", "Hợi"};

static long INTF(double x) { return (long)floor(x); }
static long jdn(int d, int m, int y) {
	long a = INTF((14 - m) / 12.0), yy = y + 4800 - a, mm = m + 12 * a - 3;
	long j = d + INTF((153 * mm + 2) / 5.0) + 365 * yy + INTF(yy / 4.0) - INTF(yy / 100.0) + INTF(yy / 400.0) - 32045;
	if (j < 2299161) j = d + INTF((153 * mm + 2) / 5.0) + 365 * yy + INTF(yy / 4.0) - 32083;
	return j;
}
static double new_moon(long k) {
	double T = k / 1236.85, T2 = T * T, T3 = T2 * T, dr = M_PI / 180;
	double J = 2415020.75933 + 29.53058868 * k + 0.0001178 * T2 - 0.000000155 * T3;
	J += 0.00033 * sin((166.56 + 132.87 * T - 0.009173 * T2) * dr);
	double M = 359.2242 + 29.10535608 * k - 0.0000333 * T2 - 0.00000347 * T3, Mp = 306.0253 + 385.81691806 * k + 0.0107306 * T2 + 0.00001236 * T3, F = 21.2964 + 390.67050646 * k - 0.0016528 * T2 - 0.00000239 * T3;
	double C = (0.1734 - 0.000393 * T) * sin(M * dr) + 0.0021 * sin(2 * dr * M);
	C = C - 0.4068 * sin(Mp * dr) + 0.0161 * sin(dr * 2 * Mp) - 0.0004 * sin(dr * 3 * Mp);
	C = C + 0.0104 * sin(dr * 2 * F) - 0.0051 * sin(dr * (M + Mp)) - 0.0074 * sin(dr * (M - Mp)) + 0.0004 * sin(dr * (2 * F + M)) - 0.0004 * sin(dr * (2 * F - M)) - 0.0006 * sin(dr * (2 * F + Mp)) + 0.0010 * sin(dr * (2 * F - Mp)) + 0.0005 * sin(dr * (2 * Mp + M));
	double dt = T < -11 ? 0.001 + 0.000839 * T + 0.0002261 * T2 - 0.00000845 * T3 - 0.000000081 * T * T3 : -0.000278 + 0.000265 * T + 0.000262 * T2;
	return J + C - dt;
}
static long nm_day(long k) { return INTF(new_moon(k) + 0.5 + 7 / 24.0); }
static double sun_long(double j) {
	double T = (j - 2451545) / 36525, T2 = T * T, dr = M_PI / 180, M = 357.5291 + 35999.0503 * T - 0.0001559 * T2 - 0.00000048 * T * T2, L0 = 280.46645 + 36000.76983 * T + 0.0003032 * T2;
	double DL = (1.9146 - 0.004817 * T - 0.000014 * T2) * sin(dr * M) + (0.019993 - 0.000101 * T) * sin(dr * 2 * M) + 0.00029 * sin(dr * 3 * M);
	double L = (L0 + DL) * dr; return L - M_PI * 2 * INTF(L / (M_PI * 2));
}
static long sun_l(long d) { return INTF(sun_long(d - 0.5 - 7 / 24.0) / M_PI * 6); }
static long m11(int y) { long k = INTF((jdn(31, 12, y) - 2415021) / 29.530588853); long n = nm_day(k); if (sun_l(n) >= 9) n = nm_day(k - 1); return n; }
static int leap_off(long a) { long k = INTF((a - 2415021.076998695) / 29.530588853 + 0.5); long last, arc = sun_l(nm_day(k + 1)); int i = 1; do { last = arc; i++; arc = sun_l(nm_day(k + i)); } while (arc != last && i < 14); return i - 1; }
Lunar lunar(int d, int m, int y) {
	long dn = jdn(d, m, y), k = INTF((dn - 2415021.076998695) / 29.530588853);
	long ms = nm_day(k + 1); if (ms > dn) ms = nm_day(k);
	long a = m11(y), b = a; int ly;
	if (a >= ms) { ly = y; a = m11(y - 1); } else { ly = y + 1; b = m11(y + 1); }
	int ld = (int)(dn - ms + 1), diff = (int)INTF((ms - a) / 29.0), leap = 0, lm = diff + 11;
	if (b - a > 365) { int lo = leap_off(a); if (diff >= lo) { lm = diff + 10; if (diff == lo) leap = 1; } }
	if (lm > 12) lm -= 12; if (lm >= 11 && diff < 4) ly -= 1;
	return (Lunar){ld, lm, ly, leap};
}
const char *year_name(int y, char *b) { snprintf(b, 32, "%s %s", CAN[(y + 6) % 10], CHI[(y + 8) % 12]); return b; }
const char *day_name(int d, int m, int y, char *b) { long j = jdn(d, m, y); snprintf(b, 32, "%s %s", CAN[(j + 9) % 10], CHI[(j + 1) % 12]); return b; }

/* ---------- holidays: solar + lunar, official days off marked (incl. Ngày Văn hóa Việt Nam 24/11 from 2026) ---------- */
static const struct { int d, m; const char *n; int off; } HSOL[] = {{1, 1, "Tết Dương lịch", 1}, {3, 2, "Thành lập Đảng CSVN", 0}, {14, 2, "Lễ Tình nhân", 0}, {8, 3, "Quốc tế Phụ nữ", 0}, {30, 4, "Ngày Chiến thắng", 1}, {1, 5, "Quốc tế Lao động", 1}, {1, 6, "Quốc tế Thiếu nhi", 0}, {2, 9, "Quốc khánh", 1}, {20, 10, "Phụ nữ Việt Nam", 0}, {20, 11, "Nhà giáo Việt Nam", 0}, {24, 11, "Ngày Văn hóa Việt Nam", 1}, {25, 12, "Giáng sinh", 0}};
static const struct { int d, m; const char *n; int off; } HLUN[] = {{1, 1, "Tết Nguyên Đán", 1}, {2, 1, "Mùng 2 Tết", 1}, {3, 1, "Mùng 3 Tết", 1}, {15, 1, "Rằm tháng Giêng", 0}, {10, 3, "Giỗ Tổ Hùng Vương", 1}, {15, 4, "Lễ Phật đản", 0}, {5, 5, "Tết Đoan Ngọ", 0}, {15, 7, "Lễ Vu Lan", 0}, {15, 8, "Tết Trung thu", 0}, {23, 12, "Ông Công Ông Táo", 0}};
int holidays_on(int d, int m, int y, Holiday *out, int max) {
	int n = 0;
	for (unsigned i = 0; i < sizeof HSOL / sizeof *HSOL && n < max; i++) if (HSOL[i].d == d && HSOL[i].m == m && !(HSOL[i].d == 24 && HSOL[i].m == 11 && y < 2026)) { snprintf(out[n].n, 48, "%s", HSOL[i].n); out[n].off = HSOL[i].off; out[n].lu = 0; n++; }
	Lunar L = lunar(d, m, y);
	if (!L.leap) for (unsigned i = 0; i < sizeof HLUN / sizeof *HLUN && n < max; i++) if (HLUN[i].d == L.d && HLUN[i].m == L.m) { snprintf(out[n].n, 48, "%s", HLUN[i].n); out[n].off = HLUN[i].off; out[n].lu = 1; n++; }
	struct tm t = {0}; t.tm_mday = d + 1; t.tm_mon = m - 1; t.tm_year = y - 1900; t.tm_hour = 12; mktime(&t);
	Lunar Ln = lunar(t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
	if (Ln.d == 1 && Ln.m == 1 && !Ln.leap && n < max) { snprintf(out[n].n, 48, "Giao thừa"); out[n].off = 1; out[n].lu = 1; n++; }
	return n;
}
static int up_day = -1; static Holiday up_list[8]; static int up_n;
int holidays_upcoming(Holiday *out, int n) {
	time_t now = time(NULL); struct tm lt; localtime_r(&now, &lt);
	if (up_day != lt.tm_yday) {
		up_day = lt.tm_yday; up_n = 0;
		struct tm d = lt; d.tm_hour = 12; d.tm_min = d.tm_sec = 0;
		for (int i = 0; i < 400 && up_n < 8; i++) {
			struct tm q = d; q.tm_mday += i; time_t tt = mktime(&q);
			Holiday h[4]; int k = holidays_on(q.tm_mday, q.tm_mon + 1, q.tm_year + 1900, h, 4);
			for (int j = 0; j < k && up_n < 8; j++) { if (!strcmp(h[j].n, "Mùng 2 Tết") || !strcmp(h[j].n, "Mùng 3 Tết")) continue; up_list[up_n] = h[j]; up_list[up_n].when = tt; up_list[up_n].in = i; up_n++; }
		}
	}
	if (n > up_n) n = up_n; memcpy(out, up_list, sizeof *out * n); return n;
}
const char *dshort(time_t t, char *b) {
	time_t now = time(NULL); struct tm a, c; localtime_r(&now, &a); localtime_r(&t, &c);
	a.tm_hour = c.tm_hour = 12; a.tm_min = c.tm_min = a.tm_sec = c.tm_sec = 0;
	long df = lround(difftime(mktime(&c), mktime(&a)) / 86400.0);
	if (df == 0) snprintf(b, 32, "Hôm nay"); else if (df == 1) snprintf(b, 32, "Mai"); else if (df > 1 && df < 7) snprintf(b, 32, "%s", DOW[c.tm_wday]); else snprintf(b, 32, "%d/%d", c.tm_mday, c.tm_mon + 1);
	return b;
}

