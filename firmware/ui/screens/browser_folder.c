/*
 * browser_folder.c — the folder play list for a folder the media index does
 * not know yet (browser_play_folder in browser_screen.c holds the scratch
 * region and calls this).
 *
 * AP30: linked into sort.ovl with the Files sort (firmware_ap30.ld), so it
 * runs from the start of the scratch region and costs no flashed code.
 *
 * Working memory `work` (the scratch region behind the code):
 *   [sorted order | audio bitmap | play list | listing page]
 * The order is computed first, with all of it as working memory.
 */
#include <string.h>

#include "screens.h"
#include "../internal/hal.h"
#include "../../services/folder_sort.h"
#include "../../services/media_scan.h"     /* audio file names */
#include "../../player/playlist.h"         /* PLAYLIST_MAX     */
#ifdef BOARD_AP30
#include "../../apx/x_pl.h"                /* g_pl_queue       */
#endif

#define FOLDER_PAGE   16u
#define BITMAP_BYTES  (BROWSER_FOLDER_TAG / 8u)
#define NEED_BYTES    (FSORT_MAX * 2u + BITMAP_BYTES + PLAYLIST_MAX * 2u + \
                       FOLDER_PAGE * (uint32_t)sizeof(fs_dirent_t))

int browser_folder_queue(const char *dir, uint32_t target, uint8_t *work,
                         uint32_t bytes, char *folder_dir)
{
    uint8_t *audio;
    uint16_t *order, *list;
    fs_dirent_t *page;
    uint32_t pos = 0, got = 0, total = 0, i, sorted_n = 0;
    int n = 0, start = -1, sorted;

    if (bytes < NEED_BYTES)
        return PLAYER_ERR;
    sorted = !fsort_off && fsort_order(dir, work, bytes, &sorted_n) == 0;
    order = (uint16_t *)(void *)work;
    audio = work + FSORT_MAX * 2u;
    list = (uint16_t *)(void *)(audio + BITMAP_BYTES);
    page = (fs_dirent_t *)(void *)(list + PLAYLIST_MAX);
    memset(audio, 0, BITMAP_BYTES);

    do {
        if (fs_list_dir(dir, pos, page, FOLDER_PAGE, &got, &total) != 0)
            break;
        for (i = 0; i < got; i++) {
            uint32_t p = pos + i;

            if (!page[i].is_dir && media_scan_is_audio(page[i].name) &&
                p < BROWSER_FOLDER_TAG)
                audio[p >> 3] |= (uint8_t)(1u << (p & 7u));
        }
        pos += got;
    } while (got > 0 && pos < total);
    if (sorted && sorted_n != pos)
        sorted = 0;                     /* changed in between: listing order */

    for (i = 0; i < pos && i < BROWSER_FOLDER_TAG && n < PLAYLIST_MAX; i++) {
        uint32_t p = sorted ? order[i] : i;

        if (!(audio[p >> 3] & (1u << (p & 7u))))
            continue;
        if (p == target)
            start = n;
        list[n++] = (uint16_t)(BROWSER_FOLDER_TAG | p);
    }
    if (start < 0)
        return PLAYER_ERR;
    strcpy(folder_dir, dir);
#ifdef BOARD_AP30
    g_pl_queue = 0;                     /* the tagged list is a folder again */
#endif
    log_printf("browser: folder not indexed, playing %d files from it", n);
    player_set_queue_source(PLAYER_QUEUE_FOLDER, "", -1);
    return player_play_list(list, n, start);
}
