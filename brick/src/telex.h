/* SPDX-License-Identifier: GPL-3.0-only
 * NXT Retro Desk 2.1 — Vietnamese Telex input on code points. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#define TELEX_MAX 400
typedef struct { uint32_t c[TELEX_MAX]; int n, cur, on, w_at; } Telex;
void telex_type(Telex *x, uint32_t key);     /* one key at the cursor; Telex rules when x->on */
void telex_backspace(Telex *x);
void telex_set(Telex *x, const char *utf8);
void telex_get(const Telex *x, char *out, size_t cap);
int utf8_dec(const char *s, uint32_t *cp);
int utf8_enc(uint32_t c, char *o);
int cps_from_utf8(const char *s, uint32_t *out, int max);
void cps_to_utf8(const uint32_t *c, int n, char *out, size_t cap);
