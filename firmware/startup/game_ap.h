/* game_ap.h -- Game Boy player, AP side (game_ap.c). */
#ifndef RECHORD_GAME_AP_H
#define RECHORD_GAME_AP_H

/* Folder the home's "Games" row opens. */
#define GAME_DIR "/SD/Games"

/* Play the ROM at `rom` (a device path) until Power is pressed. Stops
 * playback first. Blocking; the caller redraws the UI afterwards. */
void game_run(const char *rom);

/* ap_ui.c: restart the screen-off / standby windows after a blocking screen. */
void ap_ui_activity(void);

#endif
