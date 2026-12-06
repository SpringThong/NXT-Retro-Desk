/* 2.1 on-screen keyboard: Vietnamese Telex rules. */
#include "../../brick/src/telex.h"
#include <stdio.h>
#include <string.h>
static int fails;
static void t(const char *keys, const char *want) {
	Telex x; memset(&x, 0, sizeof x); x.on = 1; x.w_at = -1;
	for (const char *k = keys; *k; k++) telex_type(&x, (unsigned char)*k);
	char got[512]; telex_get(&x, got, sizeof got);
	if (strcmp(got, want)) { printf("FAIL %-14s → %s (want %s)\n", keys, got, want); fails++; }
}
int main(void) {
	t("vieetj", "việt"); t("Vieejt Nam", "Việt Nam"); t("tieengs", "tiếng"); t("hoaf", "hòa"); t("hoafn", "hoàn");
	t("dduwowcj", "được"); t("nguwowif", "người"); t("quas", "quá"); t("gif", "gì"); t("giaf", "già");
	t("thuyr", "thủy"); t("khoer", "khỏe"); t("class", "clas"); t("w", "ư"); t("ww", "w"); t("aaa", "aa");
	t("Ddaaf", "Đầ"); t("muoons", "muốn"); t("tooi", "tôi"); t("chaof", "chào"); t("banj", "bạn"); t("bajz", "ba");
	t("hojp nhoms", "họp nhóm"); t("Mif ddang baanj", "Mì đang bận"); t("trw", "trư"); t("tuaans", "tuấn"); t("ddi chowi", "đi chơi");
	t("nhacs", "nhác"); t("uoongs", "uống"); t("hoir", "hỏi"); t("tuowi", "tươi"); t("12:30", "12:30");
	Telex x; memset(&x, 0, sizeof x); x.on = 1; telex_set(&x, "Họp"); telex_backspace(&x); telex_type(&x, 'c');
	char got[64]; telex_get(&x, got, sizeof got); if (strcmp(got, "Học")) { printf("FAIL edit → %s\n", got); fails++; }
	if (fails) return 1;
	puts("Telex: 33 cases passed"); return 0;
}
