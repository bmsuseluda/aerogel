/*
 * vol_range.h -- the user volume range, shared by the player, the DAC
 * driver, the USB DAC and every screen that shows the level.
 *
 * 0 dB down to VOL_FLOOR_DB in 1 dB steps, then ONE more step = VOL_OFF_DB,
 * shown as "-inf" and played as the DAC's deepest attenuation (0xFE,
 * -127 dB; 0xFF stays the driver's "faded out" marker).
 */
#ifndef VOL_RANGE_H
#define VOL_RANGE_H

#include <stdio.h>

#define VOL_FLOOR_DB  (-90)
#define VOL_OFF_DB    (VOL_FLOOR_DB - 1)

/* Settings > Interface > Controls (settings_screen.c keeps them current):
 * show the level as a percentage, and the dB moved per wheel / key step. */
extern int vol_show_pct;
extern int vol_step_db;

/* Defined in ui/screens/settings_screen.c. */
/* Level as a percentage on the volume bars' scale (rounded): -inf = 0,
 * -90 dB = 1, 0 dB = 100. */
int vol_pct_of(int db);
/* "-12 dB" or "-<infinity> dB" (UTF-8 U+221E; font.c draws it), or "87%"
 * with vol_show_pct. */
void vol_text(char *b, size_t n, int db);
/* `db` moved by `steps` user steps (+ = louder) in the unit shown, snapped
 * to multiples of the step, kept in -inf..0 dB. */
int vol_add(int db, int steps);

#endif
