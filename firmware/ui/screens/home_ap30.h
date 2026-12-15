#ifndef RECHORD_UI_HOME_AP30_H
#define RECHORD_UI_HOME_AP30_H

#include "../ui.h"

typedef struct {
    void (*now_playing)(void);
    void (*library)(void);
    void (*files)(void);
    void (*settings)(void);
    void (*games)(void);
    const char *(*status)(void);   /* right side of the status strip */
} home_ap30_actions_t;

extern const ui_screen_t home_ap30_screen;

void home_ap30_set_actions(const home_ap30_actions_t *a);

#endif
