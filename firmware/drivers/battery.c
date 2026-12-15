/*
 * battery.c — SARADC battery gauge (BRNOMT-83).
 *
 * Reuses the keys' SARADC sequence (panel_io.c adc_read_channel) on channel 0
 * and the stock SDK's conversion constants; see battery.h. The percentage is a
 * Li-ion curve over the smoothed, charge-compensated cell voltage.
 */
#include "battery.h"
#include "panel_io.h"

/* Stock Adc.h: ADC_CHANEL_BATTERY = 0 (the keys use 1). */
#define BATTERY_CHANNEL 0

/* Stock battery.h (BATTERY_LEVEL 5). */
#define BATT_EMPTY_MV 3350
#define BATT_L0_MV    3500
#define BATT_L1_MV    3600
#define BATT_L2_MV    3800

#define BATT_CHARGE_OFFSET_MV 40   /* cell reads this much high on the cable */

static int s_mv = -1;          /* last raw reading                          */
static int s_avg = -1;         /* smoothed, charge-compensated millivolts   */
static int s_level = -1;
static int s_pct = -1;
static int s_charging;

int battery_level_from_mv(int mv)
{
    if (mv < 0)
        return -1;
    if (mv < BATT_EMPTY_MV)
        return 0;
    if (mv < BATT_L0_MV)
        return 1;
    if (mv < BATT_L1_MV)
        return 2;
    if (mv < BATT_L2_MV)
        return 3;
    return BATTERY_LEVELS - 1;
}

/* Li-ion discharge as this ADC reads it. The AP30 reads 4.30-4.42 V off the
 * cable on a charged cell (a 4.35 V cell and/or a reference that reads a few
 * percent high), so the typical 4.15 V "full" showed 100 % nearly all the
 * time (field report). The usual curve scaled up, with full at 4.25 V: a
 * charged cell settles a little under 4.33 V and should still read 100 %
 * (field report: stuck at 98 %). */
static const struct { short mv; short pct; } k_curve[] = {
    { 3420, 0 }, { 3620, 10 }, { 3790, 30 }, { 3900, 50 },
    { 4000, 70 }, { 4110, 85 }, { 4190, 95 }, { 4250, 100 }
};
#define CURVE_N ((int)(sizeof k_curve / sizeof k_curve[0]))

int battery_pct_from_mv(int mv)
{
    int i;

    if (mv < 0)
        return -1;
    if (mv <= k_curve[0].mv)
        return 0;
    if (mv >= k_curve[CURVE_N - 1].mv)
        return 100;
    for (i = 1; i < CURVE_N; i++) {
        if (mv < k_curve[i].mv) {
            int dmv = k_curve[i].mv - k_curve[i - 1].mv;
            int dpc = k_curve[i].pct - k_curve[i - 1].pct;

            return k_curve[i - 1].pct +
                   (mv - k_curve[i - 1].mv) * dpc / dmv;
        }
    }
    return 100;
}

void battery_set_charging(int on)
{
    s_charging = on ? 1 : 0;
}

void battery_feed_mv(int mv, int charging)
{
    int eff;

    if (mv < 0) {
        s_mv = s_avg = s_level = s_pct = -1;
        return;
    }
    eff = mv - (charging ? BATT_CHARGE_OFFSET_MV : 0);
    /* 3/4 old + 1/4 new: ~1 min time constant at the 15 s poll. */
    s_avg = (s_avg < 0) ? eff : (s_avg * 3 + eff + 2) / 4;
    s_mv = mv;
    s_level = battery_level_from_mv(s_avg);
    s_pct = battery_pct_from_mv(s_avg);
}

/* One conversion -> millivolts, mirroring RealBattValue(). */
static int read_mv_once(void)
{
    int adc = adc_read_channel(BATTERY_CHANNEL);

    if (adc < 0 || adc > 1023)
        return -1;
    return (int)((((unsigned)adc << 1) * 2500u) >> 10);
}

/* Eight conversions, sorted; the mean of the middle four. Single readings
 * swing by 300+ mV under load (field log: 4041 then 4392 mV 15 s apart off
 * the cable), and a plain mean let one outlier move the level. */
void battery_poll(void)
{
    int v[8];
    int n = 0;
    int i, j;

    for (i = 0; i < 8; i++) {
        int mv = read_mv_once();

        if (mv >= 0)
            v[n++] = mv;
    }
    for (i = 1; i < n; i++)
        for (j = i; j > 0 && v[j - 1] > v[j]; j--) {
            int t = v[j];

            v[j] = v[j - 1];
            v[j - 1] = t;
        }
    if (n == 8)
        battery_feed_mv((v[2] + v[3] + v[4] + v[5]) / 4, s_charging);
    else
        battery_feed_mv(n == 0 ? -1 : v[n / 2], s_charging);
}

int battery_mv(void)      { return s_mv; }
int battery_level(void)   { return s_level; }
int battery_percent(void) { return s_pct; }
