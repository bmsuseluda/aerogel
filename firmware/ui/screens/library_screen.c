/*
 * library_screen.c — the Library menu (BRNOMT-78).
 *
 * The Rockbox-style entry point: pick a category, then a value, then a song.
 * All Songs opens the flat list (no name step); every other row opens the
 * category screen, which builds its name list on entry (services/media_query).
 */
#include <stdio.h>
#include <string.h>

#include "screens.h"
#include "theme_ui.h"
#include "../theme.h"
#include "../internal/hal.h"

#include "../../services/media_query.h"

static menu_view_t s_view;
static int         s_use_skin;

static void open_cat(int cat)
{
    library_cat_open(cat);
    ui_push_screen(&library_cat_screen);
}

static void open_all(void)          { open_cat(MQ_ALL); }
static void open_album(void)        { open_cat(MQ_ALBUM); }
static void open_artist(void)       { open_cat(MQ_ARTIST); }
static void open_genre(void)        { open_cat(MQ_GENRE); }
static void open_year(void)         { open_cat(MQ_YEAR); }
static void open_label(void)        { open_cat(MQ_LABEL); }
static void open_album_artist(void) { open_cat(MQ_ALBUM_ARTIST); }
static void open_composer(void)     { open_cat(MQ_COMPOSER); }
static void open_favorites(void)    { open_cat(MQ_FAVORITES); }
static void open_recent(void)       { open_cat(MQ_RECENT); }
static void open_most_played(void)  { open_cat(MQ_MOST_PLAYED); }

#ifdef BOARD_AP30
#include "../../apx/x_pl.h"
#undef MQ_LIBRARY_ITEMS
#define MQ_LIBRARY_ITEMS (MQ_COUNT + 5)   /* + Playlists, Bookmarks */
#endif

static const menu_item_t k_items[MQ_LIBRARY_ITEMS] = {
    { "All Songs",    NULL, open_all },
#ifdef BOARD_AP30
    { "Playlists",    NULL, x_pls_open },
    { "Bookmarks",    NULL, x_bm_open },   /* row LIB_BM, hidden when off */
#endif
    { "Album",        NULL, open_album },
    { "Artist",       NULL, open_artist },
    { "Genre",        NULL, open_genre },
    { "Year",         NULL, open_year },
    { "Label",        NULL, open_label },
    { "Album Artist", NULL, open_album_artist },
    { "Composer",     NULL, open_composer },
    { "Favorites",       NULL, open_favorites },
    { "Recently played", NULL, open_recent },
    { "Most played",     NULL, open_most_played },
};

#ifdef BOARD_AP30
/* Settings > Playback > Bookmarks off drops the Bookmarks row: the rows are
 * copied into s_items without it (lib_on_enter). */
#define LIB_BM 2
static menu_item_t s_items[MQ_LIBRARY_ITEMS];
static menu_model_t k_model = { "Library", s_items, MQ_LIBRARY_ITEMS };
#define LIB_ITEMS ((int)k_model.item_count)
#define LIB_ITEM  s_items

static void lib_rows(void)
{
    int i, n = 0, on = x_bm_on();

    for (i = 0; i < MQ_LIBRARY_ITEMS; i++)
        if (i != LIB_BM || on)
            s_items[n++] = k_items[i];
    k_model.item_count = n;
}
#else
static const menu_model_t k_model = { "Library", k_items, MQ_LIBRARY_ITEMS };
#define LIB_ITEMS MQ_LIBRARY_ITEMS
#define LIB_ITEM  k_items
#endif

static const char *lib_label(int index, char *buf, int cap)
{
    if (index < 0 || index >= LIB_ITEMS)
        return "";
    snprintf(buf, (size_t)cap, "%s", LIB_ITEM[index].label);
    return buf;
}

static theme_skin_list_source_t k_source = {
    MQ_LIBRARY_ITEMS, lib_label, 0
};

static void lib_on_enter(void)
{
#ifdef BOARD_AP30
    lib_rows();
    k_source.count = LIB_ITEMS;
    if (s_view.cursor >= LIB_ITEMS)
        menu_view_init(&s_view);
#endif
    s_use_skin = theme_ui_load(THEME_UI_LIBRARY);
    if (s_use_skin)
        theme_ui_list(&k_source);
    /* Preserve the category cursor when returning from a category or the
     * player screen (BRNOMT-93); library_cat_open() resets on a new entry. */
    ui_invalidate_all();
}

static void lib_draw(void)
{
    if (s_use_skin) {
        theme_skin_state_t st;

        theme_ui_list(&k_source);
        theme_ui_fill_state(&st, "Library");
        theme_ui_draw(&st, s_view.cursor, s_view.top);
        return;
    }
    menu_draw(&k_model, &s_view);
}

static void lib_handle_event(const input_event_t *ev)
{
    int nav;
    int rows;

    if (ev->kind == INPUT_LONG || ev->kind == INPUT_RELEASE)
        return;                       /* listings act on PRESS/REPEAT only */

    if (s_use_skin) {
        theme_ui_note_input();
        theme_ui_list(&k_source);
        rows = theme_ui_rows();
        if (rows <= 0)
            rows = menu_page_size();
        nav = theme_ui_nav(ev->type);
        if (nav == THEME_SKIN_PREV || nav == THEME_SKIN_NEXT) {
            menu_view_move(&s_view, nav == THEME_SKIN_PREV ? -1 : +1,
                           LIB_ITEMS, rows);
            ui_invalidate_all();
        } else if (nav == THEME_SKIN_SELECT) {
            if (s_view.cursor >= 0 && s_view.cursor < LIB_ITEMS)
                LIB_ITEM[s_view.cursor].on_select();
        } else if (nav == THEME_SKIN_BACK) {
            ui_pop_screen();
        }
        return;
    }

    switch (ev->type) {
    case KEY_UP:
        menu_view_move(&s_view, -1, LIB_ITEMS, menu_page_size());
        ui_invalidate_all();
        break;
    case KEY_DOWN:
        menu_view_move(&s_view, +1, LIB_ITEMS, menu_page_size());
        ui_invalidate_all();
        break;
    case KEY_SELECT:
        if (s_view.cursor >= 0 && s_view.cursor < LIB_ITEMS)
            LIB_ITEM[s_view.cursor].on_select();
        break;
    case KEY_BACK:
        ui_pop_screen();
        break;
    default:
        break;
    }
}

const ui_screen_t library_screen = {
    "library",
    lib_on_enter,
    NULL,
    lib_draw,
    lib_handle_event,
    1,
};
