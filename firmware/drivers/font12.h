/*
 * font12.h -- 12 px UI font (Fusion Pixel 12px Mono, OFL) read from the card.
 *
 * /.rechord/FONT12.BIN (built by ap30/tools/font12_build.py) covers Latin,
 * Greek, Cyrillic, CJK and kana: 6 px half-width cells, 12 px full-width.
 * Glyphs are read straight from the file's sectors (it must be contiguous,
 * which a fresh copy is) through a small RAM cache. Without the file the UI
 * keeps the built-in 8x8 font. The fault path never reads the card: crash.c
 * calls font12_disable() first.
 */
#ifndef AEROGEL_FONT12_H
#define AEROGEL_FONT12_H

#include <stdint.h>

#include "font.h"

extern unsigned char g_font12;            /* 1 = the 12 px font is active */

int  font12_init(const char *path);      /* 0 = loaded (call after mount) */
void font12_disable(void);

/* Advance of one code point in px (0 = not in the font). */
int  font12_advance(uint32_t cp);
int  font12_skip(uint32_t cp);      /* Hebrew point the font lacks: zero width */

void font12_draw_text(const font_surface_t *dst, int x, int y,
                      const char *s, uint16_t fg, uint16_t bg);

#endif
