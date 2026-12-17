/*
 * x_clock.h -- software clock and the scrobble log (aerogel.apx; see
 * startup/apx.h).
 *
 * The AP30 has no battery-backed real-time clock, so the time is kept in
 * software: set by hand (Settings > System > Date & time) or by a PC helper
 * that writes the Unix time into /.rechord/clock.txt, and counted forward
 * with the millisecond tick. Powering off stores the last time; the next
 * boot continues from it, so after a power-off the clock is behind by however
 * long the player was off until it is set or synced again.
 *
 * The scrobble log is /.scrobbler.log in the Audioscrobbler 1.1 format that
 * Rockbox writes (one tab-separated line per played track; L = listened to
 * half the track or 4 minutes, S = skipped), so existing scrobbler tools can
 * submit it.
 */
#ifndef AEROGEL_X_CLOCK_H
#define AEROGEL_X_CLOCK_H

#include <stdint.h>

#include "ui/ui.h"

/* Main loop, every pass: count the clock forward, read clock.txt after a
 * mount, follow playback for the scrobble log. */
void x_clock_tick(unsigned now_ms);

/* The card was remounted (USB storage ended): read clock.txt again. */
void x_clock_resync(void);

/* Powering off: log the playing track, remember the time. */
void x_clock_power_off(void);

/* "12:34" into out (6 bytes), returns 5; 0 when the clock is not set. */
int x_clock_hhmm(char *out);

extern const ui_screen_t datetime_screen;   /* Settings > System > Date & time */

#endif
