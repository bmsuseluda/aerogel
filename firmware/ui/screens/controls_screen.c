/*
 * controls_screen.c — Settings > Interface > Controls (BRNOMT-107).
 *
 * Two persisted choices:
 *   VOL keys : Normal / Swapped  (menu navigation only; Now Playing keeps
 *               VOL+ = louder)
 *   Hold VOL : Skip track / Seek (long-press VOL+ / VOL- on Now Playing)
 *
 * The values live in rechord_settings_t outside the schema table; the setters
 * save immediately, so a power-off from this screen cannot lose the choice.
 */
#include <stdio.h>

#include "screens.h"
#include "../internal/hal.h"
#include "vol_range.h"

static menu_view_t s_view;

#ifdef BOARD_AP30
/* AP30 (GitHub issue #2): the wheel sets the volume, so the VOL-key rows do
 * not apply (Hold VOL was never read here; VOL keys only swapped the D-pad
 * in lists). Instead: how the level is shown, and the dB per wheel / key
 * step. */
static const char *value_vol(void)
{
    return vol_show_pct ? "%" : "dB";
}

/* The step is in the unit shown: 5 dB, or 5 % in percent mode. */
static const char *value_hold(void)
{
    static char b[8];

    snprintf(b, sizeof b, vol_show_pct ? "%d%%" : "%d dB", vol_step_db);
    return b;
}

static void on_select_vol(void)
{
    settings_screen_set_vol_show(!vol_show_pct);
    ui_invalidate_all();
}

static void on_select_hold(void)
{
    settings_screen_set_vol_step(vol_step_db == 1 ? 5 : vol_step_db == 5 ? 10 : 1);
    ui_invalidate_all();
}

#define ROW_VOL  "Volume shown"
#define ROW_HOLD "Volume step"
#define TITLE    "Volume knob"     /* Settings > Playback > Volume knob */
#else
#define TITLE    "Controls"
#define ROW_VOL  "VOL keys"
#define ROW_HOLD "Hold VOL"

static const char *value_vol(void)
{
    return settings_screen_get()->vol_orient == VOL_ORIENT_SWAPPED
               ? "Swapped" : "Normal";
}

static const char *value_hold(void)
{
    return settings_screen_get()->hold_vol == HOLD_VOL_SEEK
               ? "Seek" : "Skip track";
}

static void on_select_vol(void)
{
    int swapped = settings_screen_get()->vol_orient == VOL_ORIENT_SWAPPED;

    settings_screen_set_vol_orient(!swapped);
    ui_invalidate_all();
}

static void on_select_hold(void)
{
    int seek = settings_screen_get()->hold_vol == HOLD_VOL_SEEK;

    settings_screen_set_hold_vol(!seek);
    ui_invalidate_all();
}
#endif

static void controls_on_enter(void)
{
    s_view.cursor = 0;
    s_view.top = 0;
    ui_invalidate_all();
}

static void controls_draw(void)
{
    menu_item_t items[2] = {
        { ROW_VOL, value_vol, on_select_vol },
        { ROW_HOLD, value_hold, on_select_hold },
    };
    menu_model_t model = { TITLE, items, 2, NULL };

    menu_draw(&model, &s_view);
}

static void controls_handle_event(const input_event_t *ev)
{
    if (ev->kind == INPUT_LONG || ev->kind == INPUT_RELEASE)
        return;

    switch (ev->type) {
    case KEY_UP:
        menu_view_move(&s_view, -1, 2, menu_page_size());
        ui_invalidate_all();
        break;
    case KEY_DOWN:
        menu_view_move(&s_view, +1, 2, menu_page_size());
        ui_invalidate_all();
        break;
    case KEY_SELECT:
        if (s_view.cursor == 0)
            on_select_vol();
        else
            on_select_hold();
        break;
    case KEY_BACK:
        ui_pop_screen();
        break;
    default:
        break;
    }
}

const ui_screen_t controls_screen = {
    "controls",
    controls_on_enter,
    NULL,
    controls_draw,
    controls_handle_event,
    0,
};
