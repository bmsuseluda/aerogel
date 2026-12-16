/*
 * x_pl.h -- playlists (aerogel.apx; see startup/apx.h).
 *
 * A playlist is an M3U / M3U8 file in /SD/Playlists. Any playlist copied
 * there from a PC is listed and plays; one opened in Files plays too. The
 * player makes new ones ("Playlist 1.m3u8", ...) and edits them in place:
 * add a track, remove one, move one up or down, clear the list. Entries the
 * player writes are relative ("../Music/Album/01.flac"), so the files work
 * in PC players as well.
 *
 * Playback reuses the Files browser's tagged play list (BROWSER_FOLDER_TAG):
 * while g_pl_queue is set, a tagged index is an entry number of the playing
 * playlist and x_pl_resolve() turns it into a path.
 */
#ifndef AEROGEL_X_PL_H
#define AEROGEL_X_PL_H

#include <stdint.h>

#include "ui/ui.h"
#include "ui/screens/screens.h"

#define PL_DIR "/SD/Playlists"

extern unsigned char g_pl_queue;        /* main image: tagged list = playlist */

/* Playlist entry `idx & 0x7FFF` of the playing playlist -> device path. */
int x_pl_resolve(uint16_t idx, char *path, int cap);

/* Play the playlist file `path` from entry `start`. PLAYER_OK or < 0. */
int x_pl_play_file(const char *path, int start);

/* 1 when `name` ends in .m3u or .m3u8 (inline: the main image uses it
 * before it knows aerogel.apx is loaded). */
static inline int x_pl_is_name(const char *name)
{
    const char *d = 0;

    for (; *name; name++)
        if (*name == '.')
            d = name;
    if (d == 0 || (d[1] | 32) != 'm' || d[2] != '3' || (d[3] | 32) != 'u')
        return 0;
    return d[4] == '\0' || (d[4] == '8' && d[5] == '\0');
}
#define x_pl_is_playlist x_pl_is_name

extern const ui_screen_t x_pls_screen;  /* Library > Playlists */
extern const ui_screen_t x_plt_screen;  /* one playlist's tracks */
extern const ui_screen_t x_kb_screen;   /* on-screen keyboard (raw D-pad) */

/* Quick settings (MENU): call x_quick_enter() when it opens, then
 * x_quick_items() fills the context items (up to 6) for the screen
 * underneath and x_quick_tail() the closing "Track" row (0 or 1). */
void x_quick_enter(void);
int  x_quick_items(menu_item_t *it);
int  x_quick_tail(menu_item_t *it);

/* Library > Playlists. */
void x_pls_open(void);

/* Bookmarks (Library > Bookmarks, Settings > Playback > Bookmarks). */
void x_bm_open(void);
int  x_bm_on(void);
const char *x_bm_value(void);
void x_bm_toggle(void);

#endif
