/*
 * font.c -- ReChord clean-room bitmap font renderer.
 *
 * Pure integer pixel blitting into a caller-supplied RGB565 surface
 * (font_surface_t). No globals, no hardware access: the display driver
 * hands it the framebuffer, the host tests hand it plain arrays.
 */

#include <stddef.h>
#include <string.h>

#include "font.h"
#include "font12.h"

/* Glyph table, generated from our own designs (see tools/gen_font8x8.py). */
extern const uint8_t font8x8_data[FONT_GLYPH_COUNT][FONT_CELL_H];

const uint8_t *font_glyph(uint8_t ch)
{
    if (ch < FONT_FIRST_CODE || ch > FONT_LAST_CODE) {
        ch = (uint8_t)'?';   /* replacement glyph for control/8-bit codes */
    }
    return font8x8_data[ch - FONT_FIRST_CODE];
}

/* ---- UTF-8 (AP30 field report: every non-ASCII letter drew as '?') ------
 *
 * Text is UTF-8 everywhere (FAT long names via put_utf8, Vorbis comments).
 * U+00A0..U+017F (Latin-1 + Latin Extended-A: French, Spanish, German,
 * Nordic, Polish, Czech, ...) draw as the ASCII base glyph with an accent
 * drawn on top; a few typographic marks map to their ASCII look-alikes.
 * Anything else draws ONE '?' per character (not one per byte). A broken
 * sequence (e.g. a byte-truncated name) draws nothing. */

/* low byte = ASCII base, bits 8..11 = accent (1 grave, 2 acute, 3 circumflex,
 * 4 tilde, 5 diaeresis, 6 ring, 7 caron, 8 cedilla/ogonek, 9 macron,
 * 10 breve, 11 dot above). Generated from Unicode NFD decompositions. */
static const uint16_t latin_map[0x180 - 0xA0] = {
    0x0020, 0x0021, 0x0063, 0x004C, 0x006F, 0x0059, 0x007C, 0x0053,
    0x0022, 0x0063, 0x0061, 0x003C, 0x002D, 0x002D, 0x0052, 0x002D,
    0x006F, 0x002B, 0x0032, 0x0033, 0x0027, 0x0075, 0x0050, 0x002E,
    0x002C, 0x0031, 0x006F, 0x003E, 0x0034, 0x0032, 0x0034, 0x003F,
    0x0141, 0x0241, 0x0341, 0x0441, 0x0541, 0x0641, 0x0041, 0x0843,
    0x0145, 0x0245, 0x0345, 0x0545, 0x0149, 0x0249, 0x0349, 0x0549,
    0x0044, 0x044E, 0x014F, 0x024F, 0x034F, 0x044F, 0x054F, 0x0078,
    0x004F, 0x0155, 0x0255, 0x0355, 0x0555, 0x0259, 0x0050, 0x0042,
    0x0161, 0x0261, 0x0361, 0x0461, 0x0561, 0x0661, 0x0061, 0x0863,
    0x0165, 0x0265, 0x0365, 0x0565, 0x0169, 0x0269, 0x0369, 0x0569,
    0x0064, 0x046E, 0x016F, 0x026F, 0x036F, 0x046F, 0x056F, 0x002F,
    0x006F, 0x0175, 0x0275, 0x0375, 0x0575, 0x0279, 0x0070, 0x0579,
    0x0941, 0x0961, 0x0A41, 0x0A61, 0x0841, 0x0861, 0x0243, 0x0263,
    0x0343, 0x0363, 0x0B43, 0x0B63, 0x0743, 0x0763, 0x0744, 0x0764,
    0x0044, 0x0064, 0x0945, 0x0965, 0x0A45, 0x0A65, 0x0B45, 0x0B65,
    0x0845, 0x0865, 0x0745, 0x0765, 0x0347, 0x0367, 0x0A47, 0x0A67,
    0x0B47, 0x0B67, 0x0847, 0x0867, 0x0348, 0x0368, 0x0048, 0x0068,
    0x0449, 0x0469, 0x0949, 0x0969, 0x0A49, 0x0A69, 0x0849, 0x0869,
    0x0B49, 0x0069, 0x004A, 0x006A, 0x034A, 0x036A, 0x084B, 0x086B,
    0x006B, 0x024C, 0x026C, 0x084C, 0x086C, 0x074C, 0x076C, 0x004C,
    0x006C, 0x004C, 0x006C, 0x024E, 0x026E, 0x084E, 0x086E, 0x074E,
    0x076E, 0x006E, 0x004E, 0x006E, 0x094F, 0x096F, 0x0A4F, 0x0A6F,
    0x024F, 0x026F, 0x004F, 0x006F, 0x0252, 0x0272, 0x0852, 0x0872,
    0x0752, 0x0772, 0x0253, 0x0273, 0x0353, 0x0373, 0x0853, 0x0873,
    0x0753, 0x0773, 0x0854, 0x0874, 0x0754, 0x0774, 0x0054, 0x0074,
    0x0455, 0x0475, 0x0955, 0x0975, 0x0A55, 0x0A75, 0x0655, 0x0675,
    0x0255, 0x0275, 0x0855, 0x0875, 0x0357, 0x0377, 0x0359, 0x0379,
    0x0559, 0x025A, 0x027A, 0x0B5A, 0x0B7A, 0x075A, 0x077A, 0x0066,
};

/* Two rows above the letter; cedilla is the one mark below. */
static const uint8_t accent_rows[12][2] = {
    { 0x00, 0x00 }, { 0x40, 0x20 }, { 0x10, 0x20 }, { 0x20, 0x50 },
    { 0x68, 0xB0 }, { 0x50, 0x00 }, { 0x20, 0x20 }, { 0x50, 0x20 },
    { 0x00, 0x00 }, { 0x70, 0x00 }, { 0x48, 0x30 }, { 0x20, 0x00 },
};

static const uint8_t glyph_inf[8] = { 0x00, 0x00, 0x6C, 0x92, 0x92, 0x6C, 0x00, 0x00 };
/* U+26A1 high voltage: the charging mark beside the battery. */
static const uint8_t glyph_bolt[8] = { 0x18, 0x30, 0x60, 0xF8, 0x30, 0x60, 0x80, 0x00 };
/* Title-row symbols (font.h FONT_SYM_*). The speaker sits at the right of
 * its cell so the waves cell reads as one icon: <  <)  <))  <))). */
static const uint8_t glyph_spk[8]  = { 0x02, 0x06, 0x3E, 0x3E, 0x3E, 0x3E, 0x06, 0x02 };
static const uint8_t glyph_bt[8]   = { 0x10, 0x18, 0x54, 0x38, 0x38, 0x54, 0x18, 0x10 };
static const uint8_t glyph_mute[8] = { 0x00, 0x00, 0x44, 0x28, 0x10, 0x28, 0x44, 0x00 };
static const uint8_t wave_arc[3][8] = {               /* inner, middle, outer */
    { 0x00, 0x00, 0x80, 0x40, 0x40, 0x80, 0x00, 0x00 },
    { 0x00, 0x20, 0x10, 0x10, 0x10, 0x10, 0x20, 0x00 },
    { 0x08, 0x04, 0x02, 0x02, 0x02, 0x02, 0x04, 0x08 },   /* col 7 kept clear */
};

int font_sym8(uint32_t cp, uint8_t g[8])
{
    int r;

    if (cp == FONT_SYM_SPK || cp == FONT_SYM_BT || cp == FONT_SYM_MUTE) {
        memcpy(g, cp == FONT_SYM_SPK ? glyph_spk : cp == FONT_SYM_BT ? glyph_bt
                                                                    : glyph_mute, 8);
        return 1;
    }
    if (cp >= FONT_SYM_WAVE1 && cp < FONT_SYM_WAVE1 + 3u) {
        unsigned n = cp - FONT_SYM_WAVE1;              /* 0..2: arcs 1..3 */

        for (r = 0; r < 8; r++)
            g[r] = (uint8_t)(wave_arc[0][r] | (n >= 1 ? wave_arc[1][r] : 0) |
                             (n >= 2 ? wave_arc[2][r] : 0));
        return 1;
    }
    if (cp >= FONT_SYM_BATT && cp < FONT_SYM_BATT + 22u) {
        /* 16 px battery: outline cols 0..13, nub cols 14..15 (rows 3..4),
         * fill cols 2..1+level on rows 3..4. */
        unsigned level = (cp - FONT_SYM_BATT) >> 1, right = cp & 1u;
        uint16_t fill = (uint16_t)(((1u << level) - 1u) << (14u - level));

        for (r = 0; r < 8; r++) {
            uint16_t b = r == 1 || r == 6 ? 0xFFFCu
                       : r == 2 || r == 5 ? 0x8004u
                       : r == 3 || r == 4 ? (uint16_t)(0x8007u | fill) : 0u;

            g[r] = (uint8_t)(right ? b : b >> 8);
        }
        return 1;
    }
    return 0;
}

uint32_t font_utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t c = *s++;
    int n = 0;

    if (c >= 0xF0u && c < 0xF8u) { c &= 0x07u; n = 3; }
    else if (c >= 0xE0u) { c &= 0x0Fu; n = 2; }
    else if (c >= 0xC0u) { c &= 0x1Fu; n = 1; }
    else if (c >= 0x80u) { c = 0xFFFFFFFFu; }       /* stray continuation */
    while (n-- > 0) {
        if ((*s & 0xC0u) != 0x80u) {
            c = 0xFFFFFFFFu;                         /* broken sequence    */
            break;
        }
        c = (c << 6) | (*s++ & 0x3Fu);
    }
    *ps = (const char *)s;
    return c;
}

/* Cells = THEME_FONT_W units: 8x8 = one per character; 12 px font =
 * 6 px half-width units (a CJK character is 2). */
static int cp_cells(uint32_t cp)
{
    int a;

    if (cp == 0xFFFFFFFFu)
        return 0;
    if (!g_font12)
        return 1;
    if (font12_skip(cp))
        return 0;                       /* a Hebrew point: not drawn */
    a = font12_advance(cp);
    if (a == 0)
        a = font12_advance('?');
    return (a + 5) / 6;
}

int font_cells(const char *s)
{
    int n = 0;

    if (s == NULL)
        return 0;
    while (*s != '\0')
        n += cp_cells(font_utf8_next(&s));
    return n;
}

int font_fit(const char *s, int max_cells)
{
    const char *p = s;
    int n = 0;

    if (s == NULL)
        return 0;
    while (*p != '\0') {
        const char *q = p;
        int c = cp_cells(font_utf8_next(&q));

        if (n + c > max_cells)
            break;
        n += c;
        p = q;
    }
    return (int)(p - s);
}

/* Glyph for one code point into g[8]; 0 = draw nothing. */
static int glyph_cp(uint32_t c, uint8_t g[FONT_CELL_H])
{
    unsigned acc = 0;
    int r;

    if (c == 0xFFFFFFFFu)
        return 0;
    if (c == 0x221Eu) {                                  /* infinity        */
        memcpy(g, glyph_inf, FONT_CELL_H);
        return 1;
    }
    if (c == 0x26A1u) {                                  /* charging bolt   */
        memcpy(g, glyph_bolt, FONT_CELL_H);
        return 1;
    }
    if (font_sym8(c, g))                                 /* title symbols   */
        return 1;
    if (c >= 0xA0u && c < 0x180u) {
        uint16_t m = latin_map[c - 0xA0u];

        c = m & 0x7Fu;
        acc = (m >> 8) & 0x0Fu;
    } else if (c == 0x2018u || c == 0x2019u || c == 0x201Au || c == 0x2032u) {
        c = '\'';
    } else if (c == 0x201Cu || c == 0x201Du || c == 0x201Eu || c == 0x2033u) {
        c = '"';
    } else if (c >= 0x2010u && c <= 0x2015u) {
        c = '-';
    } else if (c == 0x2026u) {
        c = '.';
    } else if (c == 0x2022u) {
        c = '*';
    } else if (c >= 0x80u) {
        c = '?';
    }
    memcpy(g, font_glyph((uint8_t)c), FONT_CELL_H);
    if (acc == 0 || acc > 11)
        return 1;
    if (acc == 8) {                                     /* mark below      */
        g[7] |= 0x20;
        return 1;
    }
    if (c == 'i' || c == 'j') {
        g[0] = 0;                                       /* dotless first   */
    } else if (g[0] != 0) {                             /* tall: squash    */
        uint8_t t[7];                                   /* rows 0,1,3,4,6  */

        memcpy(t, g, 7);
        g[2] = t[0]; g[3] = t[1]; g[4] = t[3]; g[5] = t[4]; g[6] = t[6];
    }
    for (r = 0; r < 2; r++)
        g[r] = accent_rows[acc][r];
    return 1;
}

int font_glyph_next(const char **ps, uint8_t g[FONT_CELL_H])
{
    if ((unsigned char)**ps < 0x80u) {
        memcpy(g, font_glyph((uint8_t)*(*ps)++), FONT_CELL_H);
        return 1;
    }
    return glyph_cp(font_utf8_next(ps), g);
}

void font_draw_text(const font_surface_t *dst, int x, int y,
                    const char *s, uint16_t fg, uint16_t bg)
{
    int pen;   /* pen position of the current cell, in pixels */
    uint8_t gb[FONT_CELL_H];

    if (dst == NULL || dst->fb == NULL || s == NULL) {
        return;
    }
    if (g_font12) {
        font12_draw_text(dst, x, y, s, fg, bg);
        return;
    }

    for (pen = x; *s != '\0'; ) {
        const uint8_t *glyph = gb;
        int row;

        if ((unsigned char)*s < 0x80u) {
            glyph = font_glyph((uint8_t)*s++);
        } else if (!glyph_cp(font_utf8_next(&s), gb)) {
            continue;
        }

        /* Early-out: a cell fully outside the clip box writes nothing. */
        if (pen + FONT_CELL_W <= 0 || pen >= dst->w ||
            y + FONT_CELL_H <= 0 || y >= dst->h) {
            pen += FONT_CELL_W;
            continue;
        }

        for (row = 0; row < FONT_CELL_H; row++) {
            uint8_t bits = glyph[row];
            int py = y + row;
            int col;

            if (py < 0 || py >= dst->h) {
                continue;   /* row clipped: skip whole row */
            }
            for (col = 0; col < FONT_CELL_W; col++) {
                int px = pen + col;
                if (px < 0 || px >= dst->w) {
                    continue;   /* column clipped */
                }
                dst->fb[py * dst->pitch_px + px] =
                    (bits & (uint8_t)(0x80u >> col)) ? fg : bg;
            }
        }
        pen += FONT_CELL_W;
    }
}
