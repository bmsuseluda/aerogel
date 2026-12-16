/*
 * test_x_pl.c -- host test of the playlist file logic in apx/x_pl.c:
 * path resolution (relative, absolute, drive letters, file:// URLs, ".."),
 * counting, adding, removing and moving entries. UI / player calls are
 * stubbed; files go through services/fs_host.c under a temp root.
 *
 *   cc -I. -Iapx -DTEST_X_PL apx/tests/test_x_pl.c services/fs_host.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* x_pl.c pulls UI headers; the functions under test use none of them. */
#include "../x_pl.c"
#include "services/fs_host.h"

/* ---- stubs ---- */
unsigned char g_pl_queue, g_font12;
const ui_screen_t browser_screen, library_cat_screen, player_screen;
void display_clear(uint16_t c) { (void)c; }
void display_fill_rect(int a, int b, int c, int d, uint16_t e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void display_draw_text(int x, int y, const char *s, uint16_t f, uint16_t b) { (void)x; (void)y; (void)s; (void)f; (void)b; }
void display_flush_rows(int a, int b) { (void)a; (void)b; }
int font_cells(const char *s) { return (int)strlen(s); }
void panel_io_delay_ms(uint16_t ms) { (void)ms; }
void ui_invalidate_all(void) {}
bool ui_push_screen(const ui_screen_t *s) { (void)s; return true; }
static int s_pops;
bool ui_pop_screen(void) { s_pops++; return true; }
int ui_stack_depth(void) { return 0; }
const ui_screen_t *ui_stack_at(int i) { (void)i; return 0; }
int menu_page_size(void) { return 8; }
void menu_view_init(menu_view_t *v) { v->cursor = v->top = 0; }
void menu_view_move(menu_view_t *v, int d, int n, int p) { (void)v; (void)d; (void)n; (void)p; }
void menu_draw_item(int y, const char *l, const char *v, bool s) { (void)y; (void)l; (void)v; (void)s; }
static theme_layout_t s_lay;
const theme_layout_t *theme_layout(void) { return &s_lay; }
static theme_t s_th;
const theme_t *theme_get(void) { return &s_th; }
static track_info_t s_ti;
static int s_ti_ok = -1, s_seek = -1, s_folder_pos = -1;
static long s_pos_ms;
static char s_folder[160];
int player_get_track(track_info_t *t) { if (s_ti_ok == 0) *t = s_ti; return s_ti_ok; }
int player_get_state(void) { return 1; }
long player_get_position_ms(void) { return s_pos_ms; }
int player_seek(long ms) { s_seek = (int)ms; return 0; }
int browser_play_folder(const char *d, uint32_t p) { strcpy(s_folder, d); s_folder_pos = (int)p; return 0; }
int player_play_list(const uint16_t *i, int n, int s) { (void)i; (void)n; (void)s; return 0; }
void player_set_queue_source(int a, const char *b, int c) { (void)a; (void)b; (void)c; }
void player_screen_set_status(const char *m) { (void)m; }
void player_screen_set_track(const char *t, uint32_t d) { (void)t; (void)d; }
int extras_is_favorite(const char *p) { (void)p; return 0; }
int extras_toggle_favorite(const char *p) { (void)p; return 0; }
static unsigned char s_scr[32768];
void *scratch_claim(unsigned o) { (void)o; return s_scr; }
void scratch_release(unsigned o) { (void)o; }
int media_scan_is_audio(const char *n) { (void)n; return 1; }
int library_cat_selected(char *o, int c) { (void)o; (void)c; return -1; }
const browser_state_t *browser_screen_state(void) { return 0; }
int fs_target_mkdir(const char *p) { (void)p; return 0; }
void log_printf(const char *f, ...) { (void)f; }

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)

static void dev(const char *pl, const char *e, const char *want)
{
    char out[PL_PATH];
    int rc = to_dev(pl, e, out, sizeof out);

    checks++;
    if (rc != 0 || strcmp(out, want) != 0) {
        fails++;
        printf("FAIL to_dev(%s, %s) = %d '%s', want '%s'\n", pl, e, rc, out, want);
    }
}

static void put(const char *path, const char *text)
{
    (void)fs_truncate(path);
    (void)fs_ensure_file(path, 0, 0);
    (void)fs_truncate(path);
    (void)fs_append(path, text, (uint32_t)strlen(text));
}

static void slurp(const char *path, char *out, int cap)
{
    fs_file_t *f = fs_open_read(path);
    long n = f ? fs_read(f, out, (unsigned long)cap - 1) : 0;

    if (f)
        fs_close(f);
    out[n < 0 ? 0 : n] = '\0';
}

int main(int argc, char **argv)
{
    const char *P = "/SD/Playlists/Mix.m3u8";
    char t[2048], line[PL_LINE];

    fs_host_set_root(argc > 1 ? argv[1] : ".");

    dev(P, "../Music/A/01 x.flac", "/SD/Music/A/01 x.flac");
    dev(P, "..\\Music\\A\\02.mp3", "/SD/Music/A/02.mp3");
    dev(P, "E:\\Music\\B\\03.flac", "/SD/Music/B/03.flac");
    dev(P, "/Music/C/04.flac", "/SD/Music/C/04.flac");
    dev(P, "/SD/Music/C/05.flac", "/SD/Music/C/05.flac");
    dev(P, "file:///E:/Music/My%20Song.flac", "/SD/Music/My Song.flac");
    dev(P, "sub/./x/../06.flac  ", "/SD/Playlists/sub/06.flac");
    dev(P, "07.flac", "/SD/Playlists/07.flac");

    CHECK(x_pl_is_name("a.M3U") && x_pl_is_name("b.m3u8") && !x_pl_is_name("c.m3") &&
          !x_pl_is_name("d.m3u9") && !x_pl_is_name("e.flac"));

    /* a PC playlist with CRLF, a BOM, comments and EXTINF lines */
    put(P, "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:1,One\r\n../Music/1.flac\r\n\r\n"
           "#EXTINF:2,Two\r\n../Music/2.flac\r\n../Music/3.flac");
    CHECK(pl_scan(P, 0) == 3);
    CHECK(pl_entry(P, 0, 2, line) == 0 && strcmp(line, "../Music/3.flac") == 0);

    /* add: no final newline -> one is inserted; relative entry */
    CHECK(pl_add(P, "/SD/Music/Other/4.flac") == 0);
    CHECK(pl_scan(P, 0) == 4);
    CHECK(pl_entry(P, 0, 3, line) == 0 && strcmp(line, "../Music/Other/4.flac") == 0);

    /* move entry 0 down: its EXTINF travels with it */
    CHECK(pl_edit(P, OP_DOWN, 0) == 0);
    slurp(P, t, sizeof t);
    CHECK(strstr(t, "#EXTINF:2,Two\n../Music/2.flac\n#EXTINF:1,One\n../Music/1.flac\n") != 0);
    CHECK(pl_scan(P, 0) == 4);

    /* remove entry 1 (One) with its EXTINF */
    CHECK(pl_edit(P, OP_REMOVE, 1) == 0);
    slurp(P, t, sizeof t);
    CHECK(strstr(t, "One") == 0 && strstr(t, "1.flac") == 0);
    CHECK(pl_scan(P, 0) == 3);

    /* move the last entry down: unchanged count, still last */
    CHECK(pl_edit(P, OP_DOWN, 2) == 0);
    CHECK(pl_scan(P, 0) == 3);
    CHECK(pl_entry(P, 0, 2, line) == 0 && strcmp(line, "../Music/Other/4.flac") == 0);

    /* a new, empty playlist gets the #EXTM3U header on its first add */
    put("/SD/Playlists/New.m3u8", "");
    CHECK(pl_add("/SD/Playlists/New.m3u8", "/SD/Playlists/song.flac") == 0);
    slurp("/SD/Playlists/New.m3u8", t, sizeof t);
    CHECK(strcmp(t, "#EXTM3U\nsong.flac\n") == 0);

    /* resolver over the playing playlist */
    strcpy(s_qpath, P);
    CHECK(x_pl_resolve(0x8000 | 0, line, sizeof line) == 0 &&
          strcmp(line, "/SD/Music/2.flac") == 0);

    /* rename: header replaced, BOM / old header dropped, entries kept */
    strcpy(s_kb, "Road Trip");
    CHECK(pl_edit(P, OP_NAME, 0) == 0);
    slurp(P, t, sizeof t);
    CHECK(strncmp(t, "#EXTM3U\n#PLAYLIST:Road Trip\n", 28) == 0);
    CHECK(strstr(t + 1, "#EXTM3U") == 0 && strstr(t, "\xEF") == 0);
    CHECK(pl_scan(P, 0) == 3);
    {
        char nm[32];

        pl_name(P, nm, sizeof nm);
        CHECK(strcmp(nm, "Road Trip") == 0);
        strcpy(s_kb, "Again");
        CHECK(pl_edit(P, OP_NAME, 0) == 0);
        pl_name(P, nm, sizeof nm);
        CHECK(strcmp(nm, "Again") == 0);
        slurp(P, t, sizeof t);
        CHECK(strstr(t, "Road Trip") == 0);
        pl_name("/SD/Playlists/New.m3u8", nm, sizeof nm);
        CHECK(strcmp(nm, "New") == 0);
    }

    /* new by name: file named, header written; a taken name is refused */
    {
        char path[PL_PATH];

        put("/SD/Playlists/Playlist 1.m3u8", "#EXTM3U\nx.flac\n");
        pl_default();
        CHECK(strcmp(s_kb, "Playlist 2") == 0);
        strcpy(s_kb, "Chill");
        CHECK(pl_new(path) == 0 && strcmp(path, "/SD/Playlists/Chill.m3u8") == 0);
        CHECK(pl_add(path, "/SD/Music/1.flac") == 0);
        slurp(path, t, sizeof t);
        CHECK(strcmp(t, "#EXTM3U\n#PLAYLIST:Chill\n../Music/1.flac\n") == 0);
        CHECK(pl_new(path) == -2);
    }

    /* keyboard: capital first, then lower; Del deletes; B cancels */
    {
        input_event_t e = { 0 };
        int pops;

        s_kb[0] = '\0';
        kb_open("t", 0);
        e.kind = INPUT_PRESS;
        e.type = KEY_SELECT;            /* 'A' */
        kb_event(&e);
        e.type = KEY_RIGHT;
        kb_event(&e);
        e.type = KEY_SELECT;            /* 'b' */
        kb_event(&e);
        CHECK(strcmp(s_kb, "Ab") == 0);
        e.type = KEY_UP;                /* to the action row: aA */
        kb_event(&e);
        e.type = KEY_RIGHT;             /* Space */
        kb_event(&e);
        e.type = KEY_SELECT;
        kb_event(&e);
        CHECK(strcmp(s_kb, "Ab ") == 0);
        e.type = KEY_RIGHT;             /* Del */
        kb_event(&e);
        e.type = KEY_SELECT;
        kb_event(&e);
        CHECK(strcmp(s_kb, "Ab") == 0);
        pops = s_pops;
        e.type = KEY_BACK;              /* cancel: closes, done() not run */
        kb_event(&e);
        CHECK(s_pops == pops + 1 && strcmp(s_kb, "Ab") == 0);
    }

    /* bookmarks: one file per book (track's folder), time line + entry */
    {
        const char *B = "/SD/Bookmarks/Dune.m3u8";

        put("/SD/Books/Dune/01 One.mp3", "x");
        put("/SD/Books/Dune/02 Two.mp3", "x");
        s_ti_ok = 0;
        strcpy(s_ti.path, "/SD/Books/Dune/02 Two.mp3");
        s_pos_ms = 754900;
        q_bookmark();
        slurp(B, t, sizeof t);
        CHECK(strcmp(t, "#EXTM3U\n#PLAYLIST:Dune\n#EXTVLCOPT:start-time=754\n"
                        "../Books/Dune/02 Two.mp3\n") == 0);
        strcpy(s_ti.path, "/SD/Books/Dune/01 One.mp3");
        s_pos_ms = 30000;
        q_bookmark();
        strcpy(s_path, B);
        CHECK(pl_scan(s_path, s_mark) == 2);
        bm_play(1);
        CHECK(strcmp(s_folder, "/SD/Books/Dune") == 0 && s_folder_pos == 0 && s_seek == 30000);
        bm_play(0);
        CHECK(s_folder_pos == 1 && s_seek == 754000);
        /* removing a bookmark takes its time line along */
        CHECK(pl_edit(B, OP_REMOVE, 0) == 0);
        slurp(B, t, sizeof t);
        CHECK(strstr(t, "754") == 0 && strstr(t, "Two") == 0 &&
              strstr(t, "start-time=30\n../Books/Dune/01 One.mp3") != 0);
        CHECK(pl_scan(s_path, s_mark) == 1);
        s_seek = -1;
        bm_play(0);
        CHECK(s_folder_pos == 0 && s_seek == 30000);
        /* a file in the card root names its own book */
        strcpy(s_ti.path, "/SD/Lecture.mp3");
        q_bookmark();
        CHECK(pl_scan("/SD/Bookmarks/Lecture.m3u8", 0) == 1);
        /* times */
        bm_time(4000, line, sizeof line);
        CHECK(strcmp(line, "1:06:40") == 0);
        bm_time(59, line, sizeof line);
        CHECK(strcmp(line, "0:59") == 0);
        /* the setting persists in a file */
        CHECK(x_bm_on());
        x_bm_toggle();
        CHECK(!x_bm_on());
        s_bm_off = -1;
        CHECK(!x_bm_on());
        x_bm_toggle();
        s_bm_off = -1;
        CHECK(x_bm_on());
    }

    printf("%d checks, %d failures\n", checks, fails);
    return fails != 0;
}
