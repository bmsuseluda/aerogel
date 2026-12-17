/*
 * alpha_screen.c -- A-Z picker over a sorted list (GitHub issue #11).
 *
 * A 7-column grid of '#', A..Z and '...'. The D-pad moves, A (or Select)
 * jumps the list underneath to the first entry with that letter ('#' = the
 * start: digits and symbols sort first; '...' = the first name that does not
 * start with ASCII, e.g. Chinese or Cyrillic, which sort last), B goes back.
 */
#include "screens.h"
#include "../theme.h"
#include "../internal/hal.h"
#include "../../drivers/display.h"

#define COLS 7
#define CELL 36

static void (*s_jump)(int c);
static int s_sel;                       /* 0 = '#', 1..26 = A..Z, 27 = other */
#define CELLS 28
static unsigned char s_held;            /* the Left that opened us is down */

void alpha_open(void (*jump)(int c))
{
    s_jump = jump;
    s_held = 1;
    ui_push_screen(&alpha_screen);
}

static void alpha_draw(void)
{
    int x0 = (DISPLAY_W - COLS * CELL) / 2, i;

    display_clear(THEME_COLOR_BG);
    display_draw_text(x0, 14, "Jump to", THEME_COLOR_FG, THEME_COLOR_BG);
    for (i = 0; i < CELLS; i++) {
        int x = x0 + (i % COLS) * CELL, y = 44 + (i / COLS) * CELL;
        int on = i == s_sel;
        char t[4] = { (char)(i ? 'A' + i - 1 : '#'), 0, 0, 0 };

        if (i == CELLS - 1) {           /* U+2026: names past Z */
            t[0] = (char)0xE2;
            t[1] = (char)0x80;
            t[2] = (char)0xA6;
        }

        if (on)
            display_fill_rect(x + 2, y + 2, x + CELL - 3, y + CELL - 3,
                              THEME_COLOR_ACCENT);
        display_draw_text(x + CELL / 2 - 4, y + CELL / 2 - 6, t,
                          on ? THEME_COLOR_BG : THEME_COLOR_FG,
                          on ? THEME_COLOR_ACCENT : THEME_COLOR_BG);
    }
}

static void alpha_event(const input_event_t *ev)
{
    int d = 0;

    /* Holding Left opened the grid: its repeats must not move the cursor.
     * Any release ends that (a quick tap's release may never reach us). */
    if (ev->kind == INPUT_RELEASE) {
        s_held = 0;
        return;
    }
    if (s_held && ev->type == KEY_LEFT)
        return;
    if (ev->kind == INPUT_LONG)
        return;
    switch (ev->type) {
    case KEY_LEFT:  d = -1;    break;
    case KEY_RIGHT: d = 1;     break;
    case KEY_UP:    d = -COLS; break;
    case KEY_DOWN:  d = COLS;  break;
    case KEY_SELECT:
        ui_pop_screen();
        if (s_jump)
            s_jump(s_sel == CELLS - 1 ? 0x80 : s_sel ? 'a' + s_sel - 1 : '#');
        return;
    case KEY_BACK:
        ui_pop_screen();
        return;
    default:
        return;
    }
    s_sel = (s_sel + d + CELLS) % CELLS;
    ui_invalidate_all();
}

const ui_screen_t alpha_screen = {
    "alpha",
    NULL,
    NULL,
    alpha_draw,
    alpha_event,
    0,
};
