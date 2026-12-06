/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk — PNG/JPEG loading and icon masks. Copyright (C) 2026 Nguyễn Xuân Thông (Spring Thông). */
#include "img.h"
#include <png.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef HAVE_JPEG
#include <jpeglib.h>
#include <setjmp.h>
#endif

static Canvas *load_png(FILE *f) {
	png_structp p = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = p ? png_create_info_struct(p) : NULL;
	if (!info) { if (p) png_destroy_read_struct(&p, NULL, NULL); return NULL; }
	Canvas *c = NULL; png_bytep *rows = NULL;
	if (setjmp(png_jmpbuf(p))) { png_destroy_read_struct(&p, &info, NULL); free(rows); cv_free(c); return NULL; }
	png_init_io(p, f); png_read_info(p, info);
	int w = png_get_image_width(p, info), h = png_get_image_height(p, info), ct = png_get_color_type(p, info), bd = png_get_bit_depth(p, info);
	if (w < 1 || h < 1 || w > 8192 || h > 8192 || (size_t)w*h > 24000000) longjmp(png_jmpbuf(p),1);
	if (bd == 16) png_set_strip_16(p);
	if (ct == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(p);
	if (ct == PNG_COLOR_TYPE_GRAY && bd < 8) png_set_expand_gray_1_2_4_to_8(p);
	if (png_get_valid(p, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(p);
	if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(p);
	if (!(ct & PNG_COLOR_MASK_ALPHA) && !png_get_valid(p, info, PNG_INFO_tRNS)) png_set_filler(p, 0xff, PNG_FILLER_AFTER);
	png_set_bgr(p);   /* BGRA bytes == little-endian ARGB words */
	png_read_update_info(p, info);
	c = cv_new(w, h); rows = malloc(sizeof(png_bytep) * h);
	if (!c || !rows) longjmp(png_jmpbuf(p), 1);
	for (int y = 0; y < h; y++) rows[y] = (png_bytep)&c->p[y * w];
	png_read_image(p, rows);
	png_destroy_read_struct(&p, &info, NULL); free(rows);
	return c;
}

#ifdef HAVE_JPEG
struct jerr { struct jpeg_error_mgr pub; jmp_buf jb; };
static void jexit(j_common_ptr ci) { longjmp(((struct jerr *)ci->err)->jb, 1); }
static Canvas *load_jpg(FILE *f, int maxw) {
	struct jpeg_decompress_struct ci; struct jerr je; Canvas *c = NULL; unsigned char *row = NULL;
	ci.err = jpeg_std_error(&je.pub); je.pub.error_exit = jexit;
	if (setjmp(je.jb)) { jpeg_destroy_decompress(&ci); free(row); cv_free(c); return NULL; }
	jpeg_create_decompress(&ci); jpeg_stdio_src(&ci, f); jpeg_read_header(&ci, TRUE);
	if (ci.image_width>8192 || ci.image_height>8192 || (size_t)ci.image_width*ci.image_height>24000000) longjmp(je.jb,1);
	ci.out_color_space = JCS_RGB;
	/* decode big Wallhaven images at a reduced scale straight away */
	while (maxw > 0 && ci.scale_denom < 8 && (int)(ci.image_width / (ci.scale_denom * 2)) >= maxw) ci.scale_denom *= 2;
	jpeg_start_decompress(&ci);
	c = cv_new(ci.output_width, ci.output_height); row = malloc(ci.output_width * 3);
	if (!c || !row) longjmp(je.jb, 1);
	while (ci.output_scanline < ci.output_height) {
		int y = ci.output_scanline; JSAMPROW r = row; jpeg_read_scanlines(&ci, &r, 1);
		for (unsigned x = 0; x < ci.output_width; x++) c->p[y * c->w + x] = argb(255, row[x * 3], row[x * 3 + 1], row[x * 3 + 2]);
	}
	jpeg_finish_decompress(&ci); jpeg_destroy_decompress(&ci); free(row);
	return c;
}
#endif

Canvas *img_load(const char *path, int maxw) {
	FILE *f = fopen(path, "rb"); if (!f) return NULL;
	unsigned char sig[4] = {0}; size_t n = fread(sig, 1, 4, f); rewind(f);
	Canvas *c = NULL;
	if (n == 4 && sig[0] == 0x89 && sig[1] == 'P') c = load_png(f);
#ifdef HAVE_JPEG
	else if (n >= 2 && sig[0] == 0xff && sig[1] == 0xd8) c = load_jpg(f, maxw);
#endif
	fclose(f);
	(void)maxw;
	return c;
}

/* 2.1: JPEG for downloaded wallpapers (a tenth of the PNG size); PNG where libjpeg is missing */
int img_save_jpg(const Canvas *c, const char *path, int quality) {
#ifdef HAVE_JPEG
	FILE *f = fopen(path, "wb"); if (!f) return -1;
	struct jpeg_compress_struct ci; struct jerr je; unsigned char *row = malloc((size_t)c->w * 3);
	if (!row) { fclose(f); return -1; }
	ci.err = jpeg_std_error(&je.pub); je.pub.error_exit = jexit;
	if (setjmp(je.jb)) { jpeg_destroy_compress(&ci); free(row); fclose(f); return -1; }
	jpeg_create_compress(&ci); jpeg_stdio_dest(&ci, f);
	ci.image_width = c->w; ci.image_height = c->h; ci.input_components = 3; ci.in_color_space = JCS_RGB;
	jpeg_set_defaults(&ci); jpeg_set_quality(&ci, quality, TRUE); jpeg_start_compress(&ci, TRUE);
	while (ci.next_scanline < ci.image_height) {
		const uint32_t *px = &c->p[ci.next_scanline * c->w];
		for (int x = 0; x < c->w; x++) { row[x * 3] = (px[x] >> 16) & 255; row[x * 3 + 1] = (px[x] >> 8) & 255; row[x * 3 + 2] = px[x] & 255; }
		JSAMPROW r = row; jpeg_write_scanlines(&ci, &r, 1);
	}
	jpeg_finish_compress(&ci); jpeg_destroy_compress(&ci); free(row);
	return fclose(f) == 0 ? 0 : -1;
#else
	(void)quality; return img_save_png(c, path);
#endif
}
int img_save_png(const Canvas *c, const char *path) {
	FILE *f = fopen(path, "wb"); if (!f) return -1;
	png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	png_infop info = png_create_info_struct(p);
	if (setjmp(png_jmpbuf(p))) { png_destroy_write_struct(&p, &info); fclose(f); return -1; }
	png_init_io(p, f);
	png_set_IHDR(p, info, c->w, c->h, 8, PNG_COLOR_TYPE_RGB_ALPHA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_set_bgr(p); png_write_info(p, info);
	for (int y = 0; y < c->h; y++) png_write_row(p, (png_bytep)&c->p[y * c->w]);
	png_write_end(p, NULL); png_destroy_write_struct(&p, &info); fclose(f);
	return 0;
}

/* Scale an image to fit inside maxw×maxh (area average), used for thumbnails/caches */
/* cover-crop + area-average downscale (bilinear only when enlarging): no aliasing, no “broken pixels” */
Canvas *img_fit_hq(const Canvas *s, int w, int h, float zoom) {
	if (!s || w < 1 || h < 1) return NULL;
	float sc = fmaxf((float)w / s->w, (float)h / s->h) * (zoom > 0 ? zoom : 1);
	if (sc >= .999f) { Canvas *d = cv_new(w, h); if (d) g_image_cover(d, s, zoom > 0 ? zoom : 1, 0, 0); return d; }
	Canvas *d = cv_new(w, h); if (!d) return NULL;
	float fw = w / sc, fh = h / sc, ox = (s->w - fw) / 2, oy = (s->h - fh) / 2, step = 1 / sc;
	for (int j = 0; j < h; j++) {
		float y0 = oy + j * step, y1 = y0 + step; int iy0 = (int)y0, iy1 = (int)ceilf(y1); if (iy0 < 0) iy0 = 0; if (iy1 > s->h) iy1 = s->h;
		for (int i = 0; i < w; i++) {
			float x0 = ox + i * step, x1 = x0 + step; int ix0 = (int)x0, ix1 = (int)ceilf(x1); if (ix0 < 0) ix0 = 0; if (ix1 > s->w) ix1 = s->w;
			float acc[4] = {0}, tw = 0;
			for (int y = iy0; y < iy1; y++) {
				float wy = fminf(y + 1, y1) - fmaxf(y, y0); if (wy <= 0) continue;
				const uint32_t *row = &s->p[y * s->w];
				for (int x = ix0; x < ix1; x++) {
					float wx = fminf(x + 1, x1) - fmaxf(x, x0); if (wx <= 0) continue; float wt = wx * wy; uint32_t p = row[x];
					acc[0] += (p >> 24) * wt; acc[1] += ((p >> 16) & 255) * wt; acc[2] += ((p >> 8) & 255) * wt; acc[3] += (p & 255) * wt; tw += wt;
				}
			}
			if (tw > 0) d->p[j * w + i] = argb((int)(acc[0] / tw + .5f), (int)(acc[1] / tw + .5f), (int)(acc[2] / tw + .5f), (int)(acc[3] / tw + .5f));
		}
	}
	return d;
}
Canvas *img_fit(const Canvas *s, int w, int h) {
	Canvas *d = cv_new(w, h); if (!d) return NULL;
	g_image(d, s, 0, 0, w, h, 0, 1);
	return d;
}

/* ---- icon masks: 96 px grey+alpha PNG → cached 8-bit masks per size ---- */
typedef struct Icon { struct Icon *next; char name[24]; int size; uint8_t *m; } Icon;
static Icon *icons;
static char icon_dir[400];
void icon_init(const char *dir) { snprintf(icon_dir, sizeof icon_dir, "%s", dir); }
const uint8_t *icon_mask(const char *name, int size) {
	for (Icon *i = icons; i; i = i->next) if (i->size == size && !strcmp(i->name, name)) return i->m;
	char path[512]; snprintf(path, sizeof path, "%s/%s.png", icon_dir, name);
	Canvas *src = img_load(path, 0); if (!src || size < 1) { cv_free(src); return NULL; }
	Icon *ic = calloc(1, sizeof *ic); ic->m = calloc((size_t)size * size, 1); ic->size = size; snprintf(ic->name, sizeof ic->name, "%s", name);
	float k = (float)src->w / size;
	for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
		float sx0 = x * k, sy0 = y * k; int acc = 0, n = 0;
		for (int yy = (int)sy0; yy < (int)(sy0 + k + .999f) && yy < src->h; yy++) for (int xx = (int)sx0; xx < (int)(sx0 + k + .999f) && xx < src->w; xx++) { acc += A_(src->p[yy * src->w + xx]); n++; }
		ic->m[y * size + x] = n ? acc / n : 0;
	}
	cv_free(src);
	ic->next = icons; icons = ic;
	return ic->m;
}
void icon_draw(Canvas *c, const char *name, float x, float y, float size, uint32_t col) {
	int s = (int)(size + .5f); const uint8_t *m = icon_mask(name, s); if (m) g_blit_mask(c, m, s, s, (int)(x + .5f), (int)(y + .5f), col);
}
