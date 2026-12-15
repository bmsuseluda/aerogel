/*
 * theme_skin_none.c -- AP30: no skin interpreter (frees ~16 KiB of code).
 *
 * Every entry point of theme_skin.h answers "no skin": theme_skin_load()
 * fails, so theme_ui_load() reports inactive and every screen draws its
 * compiled view; a theme package that asks for a skin home is rejected and
 * the built-in theme stays.
 */
#include <stddef.h>

#include "theme_skin.h"

void theme_skin_set_list(const theme_skin_list_source_t *src) { (void)src; }
void theme_skin_set_art(const theme_skin_art_t *art) { (void)art; }
void theme_skin_set_dynamic_only(int on) { (void)on; }

int theme_skin_dyn_rect(int idx, int *x0, int *y0, int *x1, int *y1)
{
    (void)idx; (void)x0; (void)y0; (void)x1; (void)y1;
    return -1;
}

int theme_skin_dyn_every(int idx) { (void)idx; return 1; }
int theme_skin_idle_refresh_ms(void) { return 0; }
int theme_skin_nav(int key) { (void)key; return THEME_SKIN_NONE; }

int theme_skin_load(const char *root, const char *id, const char *path)
{
    (void)root; (void)id; (void)path;
    return -1;
}

void theme_skin_reset(void) { }
const char *theme_skin_text(void) { return NULL; }

void theme_skin_render(unsigned now, unsigned idle, int sel, int top,
                       const theme_skin_state_t *st)
{
    (void)now; (void)idle; (void)sel; (void)top; (void)st;
}

int theme_skin_key(int key, int *sel) { (void)key; (void)sel; return THEME_SKIN_NONE; }
int theme_skin_item_count(void) { return 0; }
int theme_skin_selected_default(void) { return 0; }
int theme_skin_list_rows(void) { return 0; }
int theme_skin_list_rows_hint(void) { return 0; }
int theme_skin_list_bounds(int *y, int *h) { (void)y; (void)h; return -1; }
int theme_skin_animated(void) { return 0; }
int theme_skin_refresh_ms(void) { return 0; }
int theme_skin_refresh_h(void) { return 0; }
