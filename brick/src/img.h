/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NXT_IMG_H
#define NXT_IMG_H
#include "gfx.h"
Canvas *img_load(const char *path, int maxw);
int img_save_png(const Canvas *c, const char *path);
int img_save_jpg(const Canvas *c, const char *path, int quality);   /* PNG when built without libjpeg */
Canvas *img_fit_hq(const Canvas *s, int w, int h, float zoom);
Canvas *img_fit(const Canvas *s, int w, int h);
void icon_init(const char *dir);
const uint8_t *icon_mask(const char *name, int size);
void icon_draw(Canvas *c, const char *name, float x, float y, float size, uint32_t col);
#endif
