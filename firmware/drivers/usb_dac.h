/*
 * usb_dac.h — USB Audio Class 2.0 playback device (44.1..192 kHz, 16/24-bit).
 *
 * The session enumerates a UAC2 audio function instead of mass storage,
 * receives isochronous OUT packets on EP1 and feeds them to the I2S/DAC
 * through services/usb_dac_sink.c. Polled, like the MSC session: no USB
 * interrupts are enabled.
 */
#ifndef RECHORD_DRIVERS_USB_DAC_H
#define RECHORD_DRIVERS_USB_DAC_H

#include <stdint.h>

typedef struct
{
    uint32_t packets;
    uint32_t frames;
    uint32_t dropped;
    uint32_t repeated;
    uint8_t  alt;
    uint8_t  configured;
    int      exit;
} usb_dac_diag_t;

/* Runs until USB_EXIT_* (usb_msc.h). `user_exit` may be NULL. */
int usb_dac_run(int (*user_exit)(void), usb_dac_diag_t *diag);

/* AP30: the device's own volume (dB, -60..0, the wheel). The host's UAC
 * volume only attenuates below it, so a host at 0 dB plays at this level,
 * never at full scale. Callable before and during usb_dac_run(). */
void usb_dac_set_user_db(int db);

/* Live stream format for the screen: rate (0 = not running), bits of the
 * selected alt setting, and whether the link came up at high speed. */
uint32_t usb_dac_rate(void);
int      usb_dac_bits(void);
int      usb_dac_high_speed(void);

#endif /* RECHORD_DRIVERS_USB_DAC_H */
