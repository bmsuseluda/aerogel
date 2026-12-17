/*
 * font12.c -- see font12.h. File layout: ap30/tools/font12_build.py.
 */
#include <string.h>

#include "font12.h"
#include "font.h"                   /* font_sym8: title-row symbols */
#include "services/fs_target.h"

#define F12_H      12
#define F12_SLOT   32u
#define F12_PAGE   (256u * F12_SLOT)
#define F12_DATA   0x400u
#define F12_CACHE  128u                  /* direct-mapped on cp & 127 */

typedef struct {
    uint16_t cp;
    uint8_t  adv;                        /* 0 = not in the font        */
    uint8_t  valid;
    uint16_t rows[F12_H];
} f12_ent_t;

unsigned char g_font12;

static fs_block_read_t s_rd;
static uint32_t  s_lba0, s_nsec;
static uint16_t  s_page[256];
static f12_ent_t s_cache[F12_CACHE];
static uint32_t  s_sec[128];             /* one sector                 */
static uint32_t  s_sec_no = 0xFFFFFFFFu;

static const uint8_t *sector(uint32_t n)
{
    if (n >= s_nsec)
        return 0;
    if (n != s_sec_no) {
        s_sec_no = 0xFFFFFFFFu;
        if (s_rd(s_lba0 + n, 1, s_sec) != 0)
            return 0;
        s_sec_no = n;
    }
    return (const uint8_t *)s_sec;
}

int font12_init(const char *path)
{
    const uint8_t *b;
    unsigned i;

    g_font12 = 0;
    s_sec_no = 0xFFFFFFFFu;
    if (fs_target_file_extent(path, &s_lba0, &s_nsec, &s_rd) != 0 || s_nsec < 3u)
        return -1;
    b = sector(0);
    if (b == 0 || memcmp(b, "AGF1", 4) != 0 || b[4] != F12_H)
        return -2;
    /* page table: 512 bytes at 0x20, i.e. sector 0 [0x20..0x1FF] + sector 1 */
    for (i = 0; i < 256u; i++) {
        uint32_t off = 0x20u + i * 2u;

        b = sector(off >> 9);
        if (b == 0)
            return -3;
        s_page[i] = (uint16_t)(b[off & 511u] | b[(off & 511u) + 1u] << 8);
    }
    memset(s_cache, 0, sizeof s_cache);
    g_font12 = 1;
    return 0;
}

void font12_disable(void)
{
    g_font12 = 0;
}

static const f12_ent_t *glyph(uint32_t cp)
{
    f12_ent_t *e;
    const uint8_t *b;
    uint32_t off;
    unsigned r;

    if (cp > 0xFFFFu)
        cp = '?';
    e = &s_cache[cp & (F12_CACHE - 1u)];
    if (e->valid && e->cp == cp)
        return e;
    e->valid = 1;
    e->cp = (uint16_t)cp;
    e->adv = 0;
    if (s_page[cp >> 8] == 0)
        return e;
    off = F12_DATA + (uint32_t)(s_page[cp >> 8] - 1u) * F12_PAGE +
          (cp & 0xFFu) * F12_SLOT;
    b = sector(off >> 9);
    if (b == 0) {
        e->valid = 0;                    /* read error: retry next time */
        return e;
    }
    b += off & 511u;
    e->adv = b[0] > 16u ? 16u : b[0];
    for (r = 0; r < F12_H; r++)
        e->rows[r] = (uint16_t)(b[2 + r * 2] << 8 | b[3 + r * 2]);
    return e;
}

static const f12_ent_t *sym_or_glyph(uint32_t cp);

int font12_advance(uint32_t cp)
{
    return sym_or_glyph(cp)->adv;
}

/* Built in, the font file has no symbols: U+26A1 (charging mark), and the
 * title-row symbols of font.c (font_sym8), padded from 8 to 12 rows. */
static const f12_ent_t k_bolt = {
    0x26A1u, 6u, 1u,
    { 0x0000, 0x1800, 0x3000, 0x6000, 0xC000, 0xF800,
      0x3000, 0x6000, 0xC000, 0x8000, 0x0000, 0x0000 }
};
static f12_ent_t s_sym;

static const f12_ent_t *sym_or_glyph(uint32_t cp)
{
    uint8_t g[8];
    unsigned r;

    if (cp == 0x26A1u)
        return &k_bolt;
    if (!font_sym8(cp, g))
        return glyph(cp);
    s_sym.adv = 8u;
    s_sym.valid = 1u;
    for (r = 0; r < F12_H; r++)
        s_sym.rows[r] = (uint16_t)(r >= 2u && r < 10u ? g[r - 2u] << 8 : 0u);
    return &s_sym;
}

/* Hebrew vowel points / cantillation the font leaves out: drawn as nothing
 * (not '?'), and font_cells() counts them as zero width. */
int font12_skip(uint32_t cp)
{
    return cp - 0x0591u <= 0x36u && glyph(cp)->adv == 0;
}

/* Hebrew letters (and the presentation forms) run right to left. */
static int is_rtl(uint32_t cp)
{
    return (cp >= 0x05BEu && cp <= 0x05F4u) || (cp >= 0xFB1Du && cp <= 0xFB4Fu);
}

/* One glyph at pen; returns its advance, 0 = font unreadable. */
static int put(const font_surface_t *dst, int pen, int y, uint32_t cp,
               uint16_t fg, uint16_t bg)
{
    const f12_ent_t *g = sym_or_glyph(cp);
    int r, c;

    if (g->adv == 0)
        g = glyph('?');
    if (g->adv != 0 && pen < dst->w && pen + g->adv > 0) {
        for (r = 0; r < F12_H; r++) {
            int py = y + r;
            uint16_t bits = g->rows[r];
            uint16_t *row;

            if (py < 0 || py >= dst->h)
                continue;
            row = dst->fb + py * dst->pitch_px;
            for (c = 0; c < g->adv; c++) {
                int px = pen + c;

                if (px >= 0 && px < dst->w)
                    row[px] = (bits & (0x8000u >> c)) ? fg : bg;
            }
        }
    }
    return g->adv;
}

void font12_draw_text(const font_surface_t *dst, int x, int y,
                      const char *s, uint16_t fg, uint16_t bg)
{
    int pen = x;

    if (dst == 0 || dst->fb == 0 || s == 0)
        return;
    while (*s != '\0' && pen < dst->w) {
        uint32_t cp = font_utf8_next(&s);
        int a;

        if (cp == 0xFFFFFFFFu || font12_skip(cp))
            continue;                    /* broken sequence / a point  */
        if (is_rtl(cp)) {
            /* A Hebrew run (letters plus the spaces and punctuation between
             * them) is stored first-letter-first: draw it reversed. */
            uint16_t run[48];
            const char *q = s, *end = s;
            int n = 1, keep = 1;

            run[0] = (uint16_t)cp;
            while (*q != '\0' && n < 48) {
                uint32_t c = font_utf8_next(&q);

                if (font12_skip(c))
                    continue;
                if (c == 0xFFFFFFFFu || (c >= 0x80u && !is_rtl(c)) ||
                    (c < 0x80u && ((c | 32u) - 'a' < 26u || c - '0' < 10u)))
                    break;
                run[n++] = (uint16_t)c;
                if (is_rtl(c)) {
                    keep = n;
                    end = q;
                }
            }
            s = end;                     /* trailing neutrals stay LTR */
            while (keep-- > 0)
                pen += put(dst, pen, y, run[keep], fg, bg);
            continue;
        }
        a = put(dst, pen, y, cp, fg, bg);
        if (a == 0)
            break;                       /* font unreadable            */
        pen += a;
    }
}
