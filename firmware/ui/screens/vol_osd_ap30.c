/*
 * vol_osd_ap30.c — volume overlay for the Hidizs AP30.
 *
 * The wheel changes the volume on every screen, but only Home and Now
 * Playing show the level. Any volume change shows a small panel near the
 * bottom (2x "-30 dB" + a bar from the player's floor to 0 dB) for
 * VOL_OSD_MS, drawn over whatever screen is on top by ui_render()'s
 * overlay hook. It lives in the framebuffer only: each render draws it
 * again after the screen, and when it expires a full repaint removes it.
 */
#include <stdio.h>

#include "screens.h"
#include "vol_osd_ap30.h"
#include "../theme.h"
#include "../internal/hal.h"
#include "drivers/font.h"
#include "vol_range.h"

#define VOL_OSD_MS     1500u
#define VOL_OSD_W      200
#define VOL_OSD_H      48
#define VOL_OSD_FLOOR  VOL_OFF_DB  /* player minimum (-inf)               */

static int      s_on;
static int      s_db;
static unsigned s_until;

static void text2x(int x, int y, const char *s, uint16_t fg, uint16_t bg)
{
    while (*s) {
        uint8_t g[8];
        int r, c;

        if (!font_glyph_next(&s, g))
            continue;

        if (x + 15 >= DISPLAY_W)
            break;
        display_fill_rect(x, y, x + 15, y + 15, bg);
        for (r = 0; r < 8; r++)
            for (c = 0; c < 8; c++)
                if (g[r] & (0x80u >> c))
                    display_fill_rect(x + 2 * c, y + 2 * r,
                                      x + 2 * c + 1, y + 2 * r + 1, fg);
        x += 16;
    }
}

void vol_osd_show(int db, unsigned now_ms)
{
    s_db = db;
    s_until = now_ms + VOL_OSD_MS;
    s_on = 1;
    ui_invalidate_all();
}

void vol_osd_tick(unsigned now_ms)
{
    if (s_on && (int)(now_ms - s_until) >= 0) {
        s_on = 0;
        ui_invalidate_all();          /* repaint without the panel */
    }
}

void vol_osd_draw(void)
{
    char b[16];
    int x0 = (DISPLAY_W - VOL_OSD_W) / 2;
    int y0 = DISPLAY_H - VOL_OSD_H - 16;
    int x1 = x0 + VOL_OSD_W - 1, y1 = y0 + VOL_OSD_H - 1;
    int bx0 = x0 + 10, bx1 = x1 - 10, by0 = y0 + 30, by1 = y0 + 37;
    int fill, len;

    if (!s_on)
        return;
    display_fill_rect(x0, y0, x1, y1, THEME_COLOR_ACCENT);          /* border */
    display_fill_rect(x0 + 2, y0 + 2, x1 - 2, y1 - 2, THEME_COLOR_TITLE_BG);

    vol_text(b, sizeof b, s_db);
    len = font_cells(b);
    text2x(x0 + (VOL_OSD_W - len * 16) / 2, y0 + 8, b,
           THEME_COLOR_FG, THEME_COLOR_TITLE_BG);

    fill = s_db <= VOL_OSD_FLOOR ? 0
         : s_db >= 0 ? (bx1 - bx0 + 1)
         : (s_db - VOL_OSD_FLOOR) * (bx1 - bx0 + 1) / -VOL_OSD_FLOOR;
    display_fill_rect(bx0, by0, bx1, by1, THEME_COLOR_BAR_BG);
    if (fill > 0)
        display_fill_rect(bx0, by0, bx0 + fill - 1, by1, THEME_COLOR_BAR_FG);
}
