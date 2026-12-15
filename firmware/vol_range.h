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

/* "-12 dB" or "-<infinity> dB" (UTF-8 U+221E; font.c draws it). */
static inline void vol_text(char *b, size_t n, int db)
{
    if (db <= VOL_OFF_DB)
        snprintf(b, n, "-\xE2\x88\x9E dB");
    else
        snprintf(b, n, "%d dB", db);
}

#endif
