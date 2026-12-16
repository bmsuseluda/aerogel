/*
 * font12.c -- see font12.h. File layout: ap30/tools/font12_build.py.
 */
#include <string.h>

#include "font12.h"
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

int font12_advance(uint32_t cp)
{
    return glyph(cp)->adv;
}

/* U+26A1 (charging mark): built in, the font file has no symbols. */
static const f12_ent_t k_bolt = {
    0x26A1u, 6u, 1u,
    { 0x0000, 0x1800, 0x3000, 0x6000, 0xC000, 0xF800,
      0x3000, 0x6000, 0xC000, 0x8000, 0x0000, 0x0000 }
};

void font12_draw_text(const font_surface_t *dst, int x, int y,
                      const char *s, uint16_t fg, uint16_t bg)
{
    int pen = x;

    if (dst == 0 || dst->fb == 0 || s == 0)
        return;
    while (*s != '\0') {
        uint32_t cp = font_utf8_next(&s);
        const f12_ent_t *g;
        int r, c;

        if (cp == 0xFFFFFFFFu)
            continue;                    /* broken sequence: nothing   */
        g = cp == 0x26A1u ? &k_bolt : glyph(cp);
        if (g->adv == 0)
            g = glyph('?');
        if (g->adv == 0)
            break;                       /* font unreadable            */
        if (pen < dst->w && pen + g->adv > 0) {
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
        pen += g->adv;
        if (pen >= dst->w)
            break;
    }
}
