/*
 * input.c — key event queue + ADC threshold mapping (see input.h).
 *
 * The queue and mapping are ours; the hardware hookup is the only part that
 * touches the SDK and is marked TODO below. No third-party code is used.
 */
#include "input.h"

#include <stddef.h>

static input_event_t s_queue[INPUT_QUEUE_LEN];
static unsigned s_head;      /* index of the oldest queued event */
static unsigned s_count;     /* events currently queued */

/*
 * ADC ladder bands (10-bit, SAR-ADC channel 1, idle 1023). Measured on
 * hardware: vol- 0, vol+ 121..177, play 245..299, menu 321..395,
 * back 483..549, idle >= 1001. Bands sit between those clusters; readings
 * in the gaps map to no key. Power is a separate GPIO (input_scan).
 */
typedef struct {
    int type;
    int adc_min;
    int adc_max;
} adc_band_t;

#ifdef BOARD_AP30
/* Hidizs AP30 ladder (10-bit, channel 1), measured: Right 0, Up 120,
 * Left 241, Down 365, Select 488, Start 610, B 733, A 855, idle >= 950.
 * Bands split halfway between neighbours. */
static const adc_band_t s_adc_bands[] = {
    { KEY_RIGHT,    0,   59 },   /* D-pad right */
    { KEY_UP,      60,  180 },   /* D-pad up    */
    { KEY_LEFT,   181,  302 },   /* D-pad left  */
    { KEY_DOWN,   303,  425 },   /* D-pad down  */
    { KEY_PLAYING, 426, 548 },   /* Select: Now Playing */
    { KEY_MENU,   549,  670 },   /* Start       */
    { KEY_BACK,   671,  793 },   /* B           */
    { KEY_SELECT, 794,  901 },   /* A           */
};
#else
static const adc_band_t s_adc_bands[] = {
    { KEY_DOWN,     0,   69 },   /* vol- */
    { KEY_UP,      70,  183 },   /* vol+ */
    { KEY_SELECT, 200,  319 },   /* play */
    { KEY_MENU,   320,  409 },   /* menu */
    { KEY_BACK,   450,  549 },   /* back */
};
#endif

#define ADC_IDLE 1023   /* documented idle reading: no key pressed */

/*
 * Hold-to-repeat ladder (BRNOMT-80): while a repeatable key (INPUT_REPEATS)
 * is held, one REPEAT is emitted per `interval` ms — and the interval shrinks
 * the longer the key stays down, so a long file list / a volume sweep can be
 * crossed without spam-clicking. `after` = extra ms held past INPUT_LONG_MS
 * before the entry's interval takes effect; the last entry holds for the rest
 * of the press. Constants live in input.h.
 *
 * Time comes from the injected clock (input_set_clock) when one is present
 * and ticking; otherwise the service advances a synthetic per-scan clock
 * (INPUT_FALLBACK_MS_PER_SCAN). Counting *time* rather than scans is what
 * keeps the feel independent of the UI pass rate, which is repaint-bound
 * (~50-100 ms per pass in a full-screen list, much faster while playing).
 */
typedef struct {
    unsigned after;
    unsigned interval;
} repeat_step_t;

static const repeat_step_t s_repeat_ladder[] = {
    { 0,                       INPUT_REPEAT_MS },       /* ~0.25 s/step */
    { INPUT_FAST_HOLD_MS,      INPUT_FAST_REPEAT_MS },  /* ~1 per pass  */
};

static int s_scan_last = KEY_NONE;   /* previous mapped key            */
static int s_scan_held = KEY_NONE;   /* debounced key, if any */
static int s_scan_stable;            /* consecutive samples agreeing with
                                      * s_scan_last (see input_scan)      */
static int s_scan_min = ADC_IDLE;    /* lowest ADC seen since idle — the
                                      * pressed-bottom classification the
                                      * stock scan uses (ref 0x03057eb0:
                                      * "if (v < min) min = v", classify
                                      * by min). Press/release transients
                                      * SWEEP the resistor ladder through
                                      * the Menu/Back bands; classifying
                                      * by the settled minimum makes those
                                      * sweeps unregistrable.            */
#ifdef BOARD_AP30
/* AP30: Up/Down are D-pad keys on a clean ladder, not the Echo Mini's
 * noisy vol+- pair; same debounce as every other key. */
#undef INPUT_DEBOUNCE_SCANS_VOL
#define INPUT_DEBOUNCE_SCANS_VOL INPUT_DEBOUNCE_SCANS
#define AP30_ADC_IDLE      950   /* at or above: no key (idle measured ~1023) */
#define AP30_ADC_SETTLE     12   /* max step between samples of a settled key */
#define AP30_RELEASE_SCANS   6   /* 30 ms of idle at the 5 ms scan            */
#define AP30_SWITCH_SCANS    8   /* 40 ms of another settled key: hand over   */
#endif
static int s_debounce_vol = INPUT_DEBOUNCE_SCANS_VOL;

/* Min updates require a real drop (>= this many counts): ADC noise on a
 * held key must not ratchet the minimum into a lower key band. Bands are
 * >= 50 counts wide, so 16 is safely below half a band. */
#define INPUT_ADC_MIN_STEP 16

/* Debounce constants (INPUT_DEBOUNCE_SCANS*) live in input.h; they match
 * the stock key scan (ref 0x03057eb0): 3 consecutive samples for most
 * keys, 8 for the vol+- pair (the keys that phantom-fired under playback
 * when one sample was enough to "debounce"). */

/* ---- hold timing clock ------------------------------------------------
 * input_set_clock() installs a millisecond source (target: ap_ui's DWT
 * cycle counter). A clock that stops advancing (INPUT_CLOCK_STUCK_SCANS
 * equal readings after the first) is declared dead and the synthetic
 * per-scan clock takes over, so a broken or absent clock degrades the feel
 * instead of disabling repeats.
 */
static unsigned (*s_clock_ms)(void);
static unsigned s_now_ms;             /* current time, from either clock  */
static unsigned s_clock_prev;
static int      s_clock_calls;
static int      s_clock_stuck;
static int      s_clock_live = 1;     /* the injected clock is being used */

static unsigned s_press_ms;           /* when the debounced press began   */
static unsigned s_last_repeat_ms;     /* when LONG/last REPEAT was emitted */
static int      s_long_fired;         /* LONG for this press was sent     */

void input_set_clock(unsigned (*ms)(void))
{
    s_clock_ms = ms;
    s_clock_live = (ms != 0);
    s_clock_calls = 0;
    s_clock_stuck = 0;
}

static unsigned input_now(void)
{
    if (s_clock_ms != 0 && s_clock_live) {
        unsigned raw = s_clock_ms();

        if (s_clock_calls++ == 0) {
            s_clock_prev = raw;       /* first reading: no delta yet      */
        } else if (raw != s_clock_prev) {
            s_clock_prev = raw;
            s_clock_stuck = 0;
        } else if (++s_clock_stuck >= INPUT_CLOCK_STUCK_SCANS) {
            s_clock_live = 0;         /* stuck: fall back to scan time    */
        }
        if (s_clock_live) {
            s_now_ms = raw;
            return s_now_ms;
        }
    }
    s_now_ms += INPUT_FALLBACK_MS_PER_SCAN;
    return s_now_ms;
}

int input_map_adc(int adc_value)
{
    unsigned i;

    if (adc_value < 0 || adc_value >= ADC_IDLE) {
        return KEY_NONE;
    }
    for (i = 0; i < sizeof(s_adc_bands) / sizeof(s_adc_bands[0]); i++) {
        if (adc_value >= s_adc_bands[i].adc_min &&
            adc_value <= s_adc_bands[i].adc_max) {
            return s_adc_bands[i].type;
        }
    }
    return KEY_NONE;
}

static int input_push_kind(int type, int adc_value, int kind, int long_press)
{
    input_event_t *slot;

    if (type < KEY_UP || type > KEY_PLAYING) {
        return INPUT_ERR_ARG;
    }
    if (s_count >= (unsigned)INPUT_QUEUE_LEN) {
        return INPUT_ERR_FULL;  /* dropped; the UI is not draining fast enough */
    }
    slot = &s_queue[(s_head + s_count) % (unsigned)INPUT_QUEUE_LEN];
    slot->type = type;
    slot->adc_value = adc_value;
    slot->kind = kind;
    slot->long_press = long_press;
    slot->now_ms = input_now();
    s_count++;
    return INPUT_OK;
}

int input_push(int type, int adc_value)
{
    return input_push_kind(type, adc_value, INPUT_PRESS, 0);
}

/* D-pad LEFT/RIGHT reach the consumer as themselves only while raw mode is
 * on (AP30 Now Playing, settings lists: seek / value step); otherwise RIGHT
 * is SELECT (no repeat, like A) and LEFT does nothing: only B goes back
 * (field request). */
static int s_dpad_raw;
/* A RIGHT press that went out as SELECT: the rest of that press (LONG,
 * RELEASE) is dropped if raw mode came on meanwhile, e.g. it opened a track
 * and Now Playing is on top: its RELEASE would otherwise skip the track. */
static unsigned char s_right_sel;

void input_set_dpad_raw(int raw)
{
    s_dpad_raw = raw;
}

int input_poll(input_event_t *ev)
{
    if (ev == NULL) {
        return INPUT_ERR_ARG;
    }
    for (;;) {
        if (s_count == 0) {
            return 0;
        }
        *ev = s_queue[s_head];
        s_head = (s_head + 1) % (unsigned)INPUT_QUEUE_LEN;
        s_count--;
        if (ev->type == KEY_RIGHT && s_right_sel && s_dpad_raw == 1) {
            if (ev->kind == INPUT_RELEASE)
                s_right_sel = 0;
            continue;
        }
        if (s_dpad_raw == 1 || (ev->type != KEY_LEFT && ev->type != KEY_RIGHT))
            return 1;
        if (ev->type == KEY_LEFT && s_dpad_raw == 2 &&
            (ev->kind == INPUT_PRESS || ev->kind == INPUT_LONG))
            return 1;                    /* mode 2: LEFT opens the A-Z picker */
        if (ev->kind == INPUT_REPEAT || ev->type == KEY_LEFT)
            continue;                    /* SELECT never repeats; LEFT off */
        s_right_sel = ev->kind != INPUT_RELEASE;
        ev->type = KEY_SELECT;
        return 1;
    }
}

int input_scan(int adc_value, int power)
{
    int key, needed;
    unsigned now = input_now();        /* one clock reading per sample */

#ifdef BOARD_AP30
    /* AP30 ladder: classify the sample itself, but only once the reading
     * has settled (|step| <= AP30_ADC_SETTLE). A light or bouncing contact
     * on B reads high, inside A's band, and with the pressed-bottom scheme
     * that opened an item before B landed (field report: Library flashes
     * while B is held). Unsettled samples change nothing. A held key never
     * turns into another key without a release, and the release needs
     * AP30_RELEASE_SCANS idle samples so contact bounce is absorbed. */
    {
        static int s_prev_adc = ADC_IDLE;
        int settled = (adc_value - s_prev_adc <= AP30_ADC_SETTLE &&
                       s_prev_adc - adc_value <= AP30_ADC_SETTLE);

        s_prev_adc = adc_value;
        if (power)
            key = KEY_POWER;
        else if (adc_value >= AP30_ADC_IDLE)
            key = KEY_NONE;
        else if (settled)
            key = input_map_adc(adc_value);
        else
            key = KEY_NONE - 1;        /* unsettled: no key, no release */
        if (key == KEY_NONE - 1 || (key == KEY_NONE && adc_value < AP30_ADC_IDLE)) {
            s_scan_last = KEY_NONE - 1;   /* restart any stability run */
            return 0;
        }
        if (key != KEY_NONE)
            s_scan_min = power ? -1 : adc_value;
        /* Another key while one is held: a quick Down-then-A can skip the
         * idle gap (or fall in a busy UI pass), and waiting for a release
         * there dropped the A. Hand over once the new key has read steady
         * for AP30_SWITCH_SCANS (longer than any release/landing sweep). */
        if (key > KEY_NONE && s_scan_held != KEY_NONE && key != s_scan_held)
            needed = AP30_SWITCH_SCANS;
        else
            needed = (key == KEY_NONE) ? AP30_RELEASE_SCANS : INPUT_DEBOUNCE_SCANS;
    }
#else
    if (power) {
        key = KEY_POWER;               /* GPIO power key wins            */
    } else if (adc_value >= ADC_IDLE) {
        key = KEY_NONE;                /* released (idle line)           */
    } else {
        /* Classify by the pressed-bottom ADC (stock scan, ref 0x03057eb0):
         * the minimum of the current press, not the passing sample — a
         * press/release transient sweeps through the Menu/Back bands and
         * must not register them. Noise needs INPUT_ADC_MIN_STEP counts
         * of real movement to move the bottom. */
        if (s_scan_min - adc_value >= INPUT_ADC_MIN_STEP)
            s_scan_min = adc_value;
        key = input_map_adc(s_scan_min);
    }

    needed = (key == KEY_UP || key == KEY_DOWN)
                 ? s_debounce_vol : INPUT_DEBOUNCE_SCANS;
#endif

    if (key != s_scan_last) {          /* changed: restart stability run */
        s_scan_last = key;
        s_scan_stable = 1;
        return 0;
    }
    s_scan_stable++;                   /* one more agreeing sample        */
    if (s_scan_stable < needed)        /* fires on the N-th equal sample  */
        return 0;
    if (key == KEY_NONE) {             /* debounced release/idle: re-arm */
        int rel = s_scan_held;
        int rel_adc = power ? -1 : s_scan_min;
        int rel_long = s_long_fired;

        s_scan_held = KEY_NONE;
        s_long_fired = 0;
        s_scan_min = ADC_IDLE;         /* the pressed-bottom run         */
        if (rel == KEY_NONE)
            return 0;
        return input_push_kind(rel, rel_adc,
                               INPUT_RELEASE, rel_long) == INPUT_OK;
    }
    if (key == s_scan_held) {          /* held: LONG once, then REPEATs  */
        int adc = power ? -1 : s_scan_min;

        if (!s_long_fired) {
            if (now - s_press_ms >= INPUT_LONG_MS) {
                s_long_fired = 1;
                s_last_repeat_ms = now;
                return input_push_kind(key, adc, INPUT_LONG, 1) == INPUT_OK;
            }
            return 0;
        }
        if (INPUT_REPEATS(key)) {
            /* Ladder: the interval shrinks with the hold (BRNOMT-80). */
            unsigned held = now - s_press_ms - INPUT_LONG_MS;
            unsigned interval = s_repeat_ladder[0].interval;
            unsigned i;

            for (i = 0; i < sizeof(s_repeat_ladder) / sizeof(s_repeat_ladder[0]); i++) {
                if (held >= s_repeat_ladder[i].after)
                    interval = s_repeat_ladder[i].interval;
            }
            if (now - s_last_repeat_ms >= interval) {
                s_last_repeat_ms = now;
                return input_push_kind(key, adc, INPUT_REPEAT, 1) == INPUT_OK;
            }
        }
        return 0;
    }
#ifdef BOARD_AP30
    if (s_scan_held != KEY_NONE)       /* direct hand-over: release first */
        (void)input_push_kind(s_scan_held, -1, INPUT_RELEASE, s_long_fired);
#endif
    s_scan_held = key;
    s_press_ms = now;
    s_last_repeat_ms = now;
    s_long_fired = 0;
    return input_push(key, power ? -1 : s_scan_min) == INPUT_OK;
}

void input_set_vol_debounce(int scans)
{
    if (scans < 1)
        scans = 1;
    if (scans > 16)
        scans = 16;
    s_debounce_vol = scans;
}

void input_mock_clear(void)
{
    s_head = 0;
    s_count = 0;
    s_scan_last = KEY_NONE;
    s_scan_held = KEY_NONE;
    s_scan_stable = 0;
    s_long_fired = 0;
    s_debounce_vol = INPUT_DEBOUNCE_SCANS_VOL;
}

unsigned input_pending(void)
{
    return s_count;
}
