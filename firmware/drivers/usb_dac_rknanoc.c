/*
 * usb_dac_rknanoc.c -- polled USB Audio Class 2.0 playback device on the
 * RKNanoC DWC2 OTG core at 0x60080000.
 *
 * The MSC session's bring-up/enumeration facts (PHY/GRF, core init, FIFO
 * allocation, EP0 poller) are reused here; the differences are the UAC2
 * descriptor set (IAD, clock source, feature unit), the class requests and
 * EP1 as an adaptive isochronous OUT endpoint fed straight into the I2S ring.
 *
 * High speed (the AP runs from the 200 MHz APLL now; the old full-speed
 * limit was the boot clock): one packet per 125 us microframe, up to
 * 24-bit/192 kHz = 150 bytes. Rates 44.1..192 kHz, 16- or 24-bit (alt 1/2);
 * the PC picks the rate with SET_CUR on the clock source and the DAC relocks.
 * If high speed does not come up, the session re-enumerates at full speed
 * (1 ms packets, rates up to 96 kHz). No interrupts; the loop polls GRXSTSP.
 */
#include "vol_range.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "rknanoc.h"
#include "bt_hw.h"                /* wired/BT audio route               */
#include "usb_dac.h"
#include "usb_msc.h"              /* USB_EXIT_*                          */
#include "cs43131.h"              /* dac_volume_async_poll               */
#include "../services/scratch.h"
#include "../services/usb_dac_sink.h"
#include "../audio/audio_output.h"
#include "../services/log.h"

#define OTG(off)    (*(volatile uint32_t *)(0x60080000u + (off)))
#define DIEPCTL(n)  OTG(0x900u + (n) * 0x20u)
#define DIEPINT(n)  OTG(0x908u + (n) * 0x20u)
#define DIEPTSIZ(n) OTG(0x910u + (n) * 0x20u)
#define DTXFSTS(n)  OTG(0x918u + (n) * 0x20u)
#define DOEPCTL(n)  OTG(0xB00u + (n) * 0x20u)
#define DOEPINT(n)  OTG(0xB08u + (n) * 0x20u)
#define DOEPTSIZ(n) OTG(0xB10u + (n) * 0x20u)
#define EPFIFO(n)   (*(volatile uint32_t *)(0x60081000u + (n) * 0x1000u))

enum {
    GOTGINT = 0x04, GAHBCFG = 0x08, GRSTCTL = 0x10, GINTSTS = 0x14,
    GINTMSK = 0x18, GRXSTSP = 0x20, GRXFSIZ = 0x24, GNPTXFSIZ = 0x28,
    GNPTXSTS = 0x2C, GHWCFG3 = 0x4C, GHWCFG4 = 0x50, DIEPTXF1 = 0x104,
    DCFG = 0x800, DCTL = 0x804, DSTS = 0x808, DIEPMSK = 0x810,
    DOEPMSK = 0x814, DAINT = 0x818, DAINTMSK = 0x81C, PCGCCTL = 0xE00,
};

#define EP_ENA_CNAK 0x84000000u
#define EP_STALL    0x00200000u
#define EP_EPDIS    0x40000000u
#define EP_ISO      0x00040000u   /* EPTYPE = 01 (isochronous)            */
#define EP_ACTIVE   0x00008000u   /* USBACTEP: the endpoint is active     */
#define EP_SETEVEN  0x10000000u   /* SetD0PID / SetEvenFr (ISO)           */
#define EP_SETODD   0x20000000u   /* SetD1PID / SetOddFr  (ISO)           */
#define INT_INCOMP_ISO_OUT 0x00200000u   /* GINTSTS.incomplP              */
#define INT_RXFLVL  0x00000010u
#define INT_SUSP    0x00000800u
#define INT_RESET   0x00001000u
#define INT_ENUM    0x00002000u

#define USB_DAC_RATE 48000u      /* until the host sets the clock       */
#define UAC_CLK_ID   0x10u
#define UAC_IT_ID    0x01u
#define UAC_FU_ID    0x02u
#define UAC_OT_ID    0x03u

static const uint32_t k_rates[6] = {
    44100u, 48000u, 88200u, 96000u, 176400u, 192000u,
};

/* Shared GPIO helper (firmware/drivers/rknano_i2s.c). Declared here instead
 * of including rknano_i2s.h, whose cru_gate() prototype conflicts with the
 * static inline in rknanoc.h used by this driver. */
void dac_gpio_out(int port, int pin, int level);

static struct {
    uint32_t setup[2];
    uint8_t ctrl_out[64];
    uint32_t ctrl_got;
    uint8_t iso_pkt[600] __attribute__((aligned(4)));
    uint32_t mps, max_xfer;
    uint32_t rate, rate_new;  /* current clock; pending SET_CUR (0 = none) */
    uint32_t pkt;             /* EP1 max packet for the current alt       */
    uint8_t sub;              /* subslot bytes for the current alt        */
    uint8_t hs;               /* enumerated at high speed                 */
    int setup_pending, configured, exit, alt, streaming, dedicated;
    int16_t volume;
    uint8_t mute;
    int (*user_exit)(void);
    ringbuf_t ring;
    usb_dac_sink_t sink;
} s;

/* Device: class EF/02/01 (IAD). Own bcdDevice 0x0203 + serial: Windows
 * caches drivers per VID/PID/rev/serial; the UAC1 build was 0x0201/...02. */
#ifdef BOARD_AP30
static const uint8_t k_dev[18] = {
    0x12, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40,
    0x1B, 0x07, 0x03, 0x32, 0x03, 0x02, 0x01, 0x02, 0x03, 0x01,
};
static const char *const k_str[4] = { 0, "Aerogel", "Aerogel USB DAC",
                                      "000000000003" };
#else
static const uint8_t k_dev[18] = {
    0x12, 0x01, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40,
    0x1B, 0x07, 0x03, 0x32, 0x00, 0x03, 0x01, 0x02, 0x03, 0x01,
};
static const char *const k_str[4] = { 0, "ReChord", "ReChord USB DAC",
                                      "000000000001" };
#endif
static const uint8_t k_qual[10] = { 10, 6, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40, 1, 0 };
static const uint8_t k_str0[4] = { 4, 3, 0x09, 0x04 };

/* Fixed head: configuration (length patched), IAD, AC interface and the
 * class-specific AC block (header, clock source, input terminal, feature
 * unit with master mute + volume, headphone output terminal). */
static const uint8_t k_cfg_head[90] = {
    9, 2, 0, 0, 2, 1, 0, 0x80, 50,                     /* configuration */
    8, 0x0B, 0, 2, 1, 0, 0x20, 0,                      /* IAD */
    9, 4, 0, 0, 0, 1, 1, 0x20, 0,                      /* AC interface */
    9, 0x24, 1, 0x00, 0x02, 0x01, 64, 0, 0,            /* AC header 2.0 */
    8, 0x24, 0x0A, UAC_CLK_ID, 0x03, 0x07, 0, 0,       /* clock source */
    17, 0x24, 0x02, UAC_IT_ID, 0x01, 0x01, 0, UAC_CLK_ID, 2,
    0x03, 0, 0, 0, 0, 0x00, 0x00, 0,                   /* input terminal */
    18, 0x24, 0x06, UAC_FU_ID, UAC_IT_ID, 0x0F, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0,                         /* feature unit */
    12, 0x24, 0x03, UAC_OT_ID, 0x02, 0x03, 0, UAC_FU_ID, UAC_CLK_ID,
    0x00, 0x00, 0,                                     /* output terminal */
};
_Static_assert(sizeof k_cfg_head == 9 + 8 + 9 + 64, "UAC2 AC block");

static uint32_t max_rate(int hs)
{
    return hs ? 192000u : 96000u;
}

/* Bytes per packet at the top rate, plus one frame of drift slack. */
static uint32_t pkt_bytes(int hs, unsigned sub)
{
    uint32_t frames = max_rate(hs) / (hs ? 8000u : 1000u) + 1u;

    return frames * 2u * sub;
}

/* Configuration for one speed (other-speed config = type 7). */
static uint32_t build_cfg(uint8_t *b, int hs, uint8_t type)
{
    static const uint8_t as0[9] = { 9, 4, 1, 0, 0, 1, 2, 0x20, 0 };
    uint32_t n = sizeof k_cfg_head;

    memcpy(b, k_cfg_head, n);
    b[1] = type;
    memcpy(b + n, as0, 9);
    n += 9;
    for (unsigned alt = 1; alt <= 2; alt++) {
        unsigned sub = alt == 1 ? 2u : 3u;
        uint32_t mps = pkt_bytes(hs, sub);
        const uint8_t d[46] = {
            9, 4, 1, (uint8_t)alt, 1, 1, 2, 0x20, 0,       /* AS alt */
            16, 0x24, 1, UAC_IT_ID, 0, 1, 1, 0, 0, 0, 2,
            0x03, 0, 0, 0, 0,                              /* AS general */
            6, 0x24, 2, 1, (uint8_t)sub, (uint8_t)(sub * 8u), /* type I */
            7, 5, 0x01, 0x09, (uint8_t)mps, (uint8_t)(mps >> 8), 1,
            8, 0x25, 1, 0, 0, 0, 0, 0,                     /* CS endpoint */
        };

        memcpy(b + n, d, sizeof d);
        n += sizeof d;
    }
    b[2] = (uint8_t)n;
    b[3] = (uint8_t)(n >> 8);
    return n;
}

static void wait_clear(unsigned off, uint32_t mask)
{
    for (int i = 10001; i && (OTG(off) & mask); i--)
        rk_delay_us(1);
}

static void fifo_read(uint8_t *dst, uint32_t keep, uint32_t cnt)
{
    uint32_t i = 0;

    if (dst && keep == cnt && !((uintptr_t)dst & 3u))
        for (; i + 4u <= cnt; i += 4u)
            *(uint32_t *)(dst + i) = EPFIFO(0);
    for (; i < cnt; i += 4u) {
        uint32_t v = EPFIFO(0);
        for (uint32_t b = 0; b < 4u && i + b < keep; b++)
            dst[i + b] = (uint8_t)(v >> (8u * b));
    }
}

static void fifo_write(unsigned ep, const uint8_t *src, uint32_t n)
{
    uint32_t i = 0;

    if (!((uintptr_t)src & 3u))
        for (; i + 4u <= n; i += 4u)
            EPFIFO(ep) = *(const uint32_t *)(src + i);
    for (; i < n; i += 4u) {
        uint32_t v = 0;
        for (uint32_t b = 0; b < 4u && i + b < n; b++)
            v |= (uint32_t)src[i + b] << (8u * b);
        EPFIFO(ep) = v;
    }
}

static void arm_ep0_out(void)
{
    DOEPTSIZ(0) = 0x60080040u;
    DOEPCTL(0) |= EP_ENA_CNAK;
}

/* Isochronous endpoints only take a packet in frames whose parity matches
 * DOEPCTL.EO_FrNum (set with SetEvenFr / SetOddFr). Never setting it left EP1
 * on one parity: the core dropped every other frame's packet (field log:
 * ~480 packets/s instead of 1000, every packet "repeated", buzzing audio).
 * Arm for the NEXT frame: the packet of the current one has just landed. */
static uint32_t iso_next_parity(void)
{
    return (OTG(DSTS) & (1u << 8)) ? EP_SETEVEN : EP_SETODD;
}

static void arm_iso_out(void)
{
    DOEPINT(1) = 0xFFu;
    DOEPTSIZ(1) = s.pkt | (1u << 19);
    /* Set USBACTEP with every arm: this register is assigned, not OR-ed, and
     * the MSC/CDC drivers mark their data endpoints the same way
     * (0x1808_8000). It is the core's "endpoint is active" bit; omitting it
     * left EP1 armed but not recognized as an active OUT endpoint. */
    DOEPCTL(1) = s.pkt | EP_ISO | EP_ACTIVE | iso_next_parity() |
                 EP_ENA_CNAK;
    OTG(DAINTMSK) |= 0x20000u;
}

static void disarm_iso_out(void)
{
    if (DOEPCTL(1) & 0x80000000u) {
        DOEPCTL(1) |= EP_EPDIS;
        for (int i = 1000; i && (DOEPCTL(1) & 0x80000000u); i--)
            rk_delay_us(1);
        DOEPCTL(1) &= ~EP_EPDIS;
    }
    OTG(DAINTMSK) &= ~0x20000u;
}

static void rx_drain(void);

/* SET_CUR carries its value in the control OUT data stage; the setup packet
 * is handled as soon as it lands, so give the data a few microseconds to
 * arrive in the RX FIFO before reading it. */
static void wait_ctrl(uint32_t bytes)
{
    for (int i = 10000; i && s.ctrl_got < bytes; i--) {
        rx_drain();
        rk_delay_us(1);
    }
}

/* Outside `s` (memset per session): set by the app before the session. */
static int s_user_db = -30;
static int s_running;
static int s_force_fs;       /* high speed never configured: retry at FS */

/* Enumeration trace for the log (field report v26: Windows "does not
 * recognise" the UAC2 device): link speed per bus reset, the first setup
 * packets and every stalled request, written out when the session ends. */
static uint32_t s_fifo_depth;
static uint8_t  s_tr_enum[8];        /* DSTS enum speed per reset (0 = HS) */
static unsigned s_tr_nenum;
static uint32_t s_tr_su[16][2];
static unsigned s_tr_nsu;
static uint32_t s_tr_st[8][2];
static unsigned s_tr_nst;
int usb_dac_sleep = 1;       /* 1 = sleep between polls (hiss A/B test) */

/* Sleeping between packets: the OTG core raises its interrupt line (GAHBCFG
 * GlblIntrMsk) but IRQ 5 stays disabled in the NVIC; with SCR.SEVONPEND the
 * pending line still wakes WFE. No handler, the loop stays polled. A CPU
 * spinning flat out loads the supply the analog stage shares: audible hiss
 * that the stock firmware (idle in WFI) does not have. */
#define SCB_SCR        (*(volatile uint32_t *)0xE000ED10u)
#define SCR_SEVONPEND  0x10u
#define NVIC_ICPR0     (*(volatile uint32_t *)0xE000E280u)
#define USBC_IRQ_BIT   (1u << 5)          /* INT_ID_USBC = exception 21 */
static int s_vol_db;         /* ramp target (dB)                        */
static int s_vol_pending;    /* ramp not there yet                      */
static uint32_t s_vol_frame; /* last bus frame a ramp step ran in       */

/* Auto-mute: after AUTOMUTE_MS of silent packets (or no stream at all) the
 * DAC fades to mute so the amp's noise floor is not heard between tracks or
 * with nothing playing; the first audible packet jumps straight back (one
 * register write, smoothed by the chip's soft ramp). */
#define AUTOMUTE_MS 300u
static int s_automuted;
static int s_vol_step = 2;          /* codes per ramp step (unmute: one jump) */
static unsigned long s_last_loud;

static void uac_apply_volume(void);

/* Any sample above about -90 dBFS? Looks at the top 16 bits only. */
static int pkt_loud(const uint8_t *p, uint32_t n, unsigned sub)
{
    for (uint32_t i = 0; i + sub <= n; i += sub) {
        int16_t hi = (int16_t)(p[i + sub - 2u] | p[i + sub - 1u] << 8);

        if ((uint16_t)(hi + 1) > 2u)
            return 1;
    }
    return 0;
}

static void automute_feed(const uint8_t *p, uint32_t n)
{
    if (!pkt_loud(p, n, s.sub ? s.sub : 2u))
        return;
    s_last_loud = log_now_ms();
    if (s_automuted) {
        s_automuted = 0;
        s_vol_step = 255;
        uac_apply_volume();
    }
}

static void automute_poll(void)
{
    if (!s_automuted && log_now_ms() - s_last_loud > AUTOMUTE_MS) {
        s_automuted = 1;
        s_vol_step = 2;                  /* fade out gently */
        uac_apply_volume();
    }
}

static void uac_apply_volume(void)
{
#ifdef BOARD_AP30
    /* Host level is relative to the wheel level (never above it). */
    int db = (s.mute || s_automuted || s_user_db <= VOL_OFF_DB)
                 ? -127 : s_user_db + (int)s.volume / 256;
#else
    int db = (s.mute || s_automuted) ? -127 : (int)s.volume / 256;
#endif

    if (db < -127)
        db = -127;
    if (db > 0)
        db = 0;
    /* No blocking ramp here (it would stall the poll loop): one 1 dB step
     * now, the rest one per bus frame from poll(). */
    s_vol_db = db;
    s_vol_pending = audio_output_volume_step(db, s_vol_step);
    if (!s_vol_pending)
        s_vol_step = 2;
}

static void vol_ramp_poll(void)
{
    uint32_t fn;

#ifdef BOARD_AP30
    if (dac_volume_async_poll())         /* advance the in-flight I2C write */
        return;
#endif
    automute_poll();
    if (!s_vol_pending)
        return;
    fn = (OTG(DSTS) >> 8) & 0x3FFFu;
    if (s.hs)
        fn >>= 3;                        /* high speed: microframes -> frames */
    if (fn == s_vol_frame && s_vol_step == 2)
        return;
    s_vol_frame = fn;
    s_vol_pending = audio_output_volume_step(s_vol_db, s_vol_step);
    if (!s_vol_pending)
        s_vol_step = 2;
}

uint32_t usb_dac_rate(void) { return s_running ? s.rate : 0u; }
int usb_dac_bits(void)        { return s.alt == 2 ? 24 : 16; }
int usb_dac_high_speed(void)  { return s.hs; }

void usb_dac_set_user_db(int db)
{
    if (db < VOL_OFF_DB)
        db = VOL_OFF_DB;
    if (db > 0)
        db = 0;
    s_user_db = db;
    if (s_running)
        uac_apply_volume();
}

static void rx_drain(void)
{
    while (OTG(GINTSTS) & INT_RXFLVL) {
        uint32_t st = OTG(GRXSTSP);
        uint32_t sts = (st >> 17) & 15u, ep = st & 15u, cnt = (st >> 4) & 0x7FFu;

        if (sts == 6u) {                             /* SETUP packet */
            s.ctrl_got = 0;
            fifo_read((uint8_t *)s.setup, cnt < 8u ? cnt : 8u, cnt);
        } else if (sts == 2u || sts == 3u) {         /* OUT data/complete */
            if (ep == 0u) {
                uint32_t room = sizeof s.ctrl_out - s.ctrl_got;
                uint32_t take = cnt < room ? cnt : room;

                fifo_read(s.ctrl_out + s.ctrl_got, take, cnt);
                s.ctrl_got += take;
            } else if (ep == 1u) {
                if (sts == 2u) {              /* data packet, not the
                                               * non-ISO "complete" status */
                    uint32_t keep = cnt < sizeof s.iso_pkt ? cnt : sizeof s.iso_pkt;

                    fifo_read(s.iso_pkt, keep, cnt);
                    if (s.streaming && keep)
                        automute_feed(s.iso_pkt, keep);
                    if (s.streaming && keep &&
                        usb_dac_sink_write(&s.sink, s.iso_pkt, keep) != 0)
                        /* The I2S ISR masks its source when the ring runs dry;
                         * the producer must re-arm it after every push (the
                         * player path does the same in ipc_b_ring_fill). */
                        audio_output_kick();
                    if (s.streaming)
                        arm_iso_out();
                } else {
                    fifo_read(0, 0, cnt);
                }
            } else {
                fifo_read(0, 0, cnt);
            }
        } else if (sts == 4u) {
            s.setup_pending = 1;
        }
    }
    if (DOEPINT(1) & 1u)
        DOEPINT(1) = 1u;
    if (DOEPINT(0) & 9u) {
        if (DOEPINT(0) & 8u)
            s.setup_pending = 1;
        DOEPINT(0) = 9u;
        arm_ep0_out();
    }
}

static int ep_in(unsigned ep, const void *buf, uint32_t len)
{
    const uint8_t *p = buf;
    uint32_t mps = ep ? s.mps : 64u, tries = 2000000u;

    DIEPINT(ep) = 0xFFu;
    DIEPTSIZ(ep) = len | (len ? (len + mps - 1u) / mps : 1u) << 19;
    DIEPCTL(ep) |= EP_ENA_CNAK;
    for (;;) {
        if (len) {
            uint32_t n = len < mps ? len : mps, space;

            if (s.dedicated)
                space = DTXFSTS(ep) & 0xFFFFu;
            else
                space = (OTG(GNPTXSTS) & 0xFF0000u) ? OTG(GNPTXSTS) & 0xFFFFu : 0u;
            if (space >= (n + 3u) >> 2) {
                fifo_write(ep, p, n);
                p += n;
                len -= n;
                continue;
            }
        } else if (DIEPINT(ep) & 1u) {
            DIEPINT(ep) = 1u;
            return 0;
        }
        rx_drain();
        if ((OTG(GINTSTS) & INT_RESET) || !usb_cable() || --tries == 0u)
            return -1;
        rk_delay_us(1);
    }
}

static void flush_fifos(void)
{
    OTG(GRSTCTL) = 0x420u;
    wait_clear(GRSTCTL, 0x20u);
    OTG(GRSTCTL) = 0x10u;
    wait_clear(GRSTCTL, 0x10u);
}

static void bus_reset(void)
{
    OTG(DCFG) &= ~0x7F0u;
    DIEPINT(0) = 0xFFu;
    DOEPINT(0) = 0xFFu;
    for (unsigned n = 1; n < 4u; n++) {
        DIEPINT(n) = 0xFFu;
        DOEPINT(n) = 0xFFu;
        DIEPCTL(n) = (DIEPCTL(n) & 0x80000000u) ? 0x48000000u : 0u;
        DOEPCTL(n) = (DOEPCTL(n) & 0x80000000u) ? 0x48000000u : 0u;
    }
    flush_fifos();
    OTG(DAINTMSK) = 0x10001u;
    arm_ep0_out();
    s.configured = 0;
    s.alt = 0;
    s.streaming = 0;
}

static void handle_setup(void)
{
    static uint32_t ep0w[56];          /* configuration descriptor: 191 B */
    const uint8_t *r = (const uint8_t *)s.setup;
    uint8_t *b = (uint8_t *)ep0w;
    uint8_t type = r[0], req = r[1];
    uint16_t val = (uint16_t)(r[2] | r[3] << 8);
    uint16_t idx = (uint16_t)(r[4] | r[5] << 8);
    uint16_t wlen = (uint16_t)(r[6] | r[7] << 8);
    const void *data = b;
    uint32_t n = 0;

    if (s_tr_nsu < 16u) {
        s_tr_su[s_tr_nsu][0] = s.setup[0];
        s_tr_su[s_tr_nsu][1] = s.setup[1];
        s_tr_nsu++;
    }

    if ((type & 0x60u) == 0x20u) {                   /* UAC2 class requests */
        uint8_t ent = (uint8_t)(idx >> 8), cs = (uint8_t)(val >> 8);
        int in = (type & 0x80u) != 0;

        if ((type & 0x1Fu) != 1u || (idx & 0xFFu) != 0u || (val & 0xFFu) != 0u)
            goto stall;
        if (ent == UAC_CLK_ID && cs == 1u) {         /* sampling frequency */
            if (req == 1u && in) {
                memcpy(b, &s.rate, 4);
                n = 4;
                goto send;
            }
            if (req == 2u && in) {                   /* RANGE: discrete */
                unsigned cnt = 0;

                for (unsigned i = 0; i < 6u; i++) {
                    uint32_t z = 0;

                    if (k_rates[i] > max_rate(s.hs))
                        continue;
                    memcpy(b + 2 + cnt * 12u, &k_rates[i], 4);
                    memcpy(b + 6 + cnt * 12u, &k_rates[i], 4);
                    memcpy(b + 10 + cnt * 12u, &z, 4);
                    cnt++;
                }
                b[0] = (uint8_t)cnt;
                b[1] = 0;
                n = 2u + cnt * 12u;
                goto send;
            }
            if (req == 1u && !in) {
                uint32_t r = 0;

                wait_ctrl(4);
                if (s.ctrl_got >= 4u)
                    memcpy(&r, s.ctrl_out, 4);
                for (unsigned i = 0; i < 6u; i++)
                    if (k_rates[i] == r && r <= max_rate(s.hs) && r != s.rate)
                        s.rate_new = r;          /* relock after the status */
                goto status;
            }
        }
        if (ent == UAC_CLK_ID && cs == 2u && req == 1u && in) {
            b[0] = 1;                                /* clock valid */
            n = 1;
            goto send;
        }
        if (ent == UAC_FU_ID && cs == 1u && req == 1u) {   /* mute */
            if (in) {
                b[0] = s.mute;
                n = 1;
                goto send;
            }
            wait_ctrl(1);
            if (s.ctrl_got)
                s.mute = s.ctrl_out[0] & 1u;
            uac_apply_volume();
            goto status;
        }
        if (ent == UAC_FU_ID && cs == 2u) {          /* volume, 1/256 dB */
            if (req == 1u && in) {
                b[0] = (uint8_t)s.volume;
                b[1] = (uint8_t)(s.volume >> 8);
                n = 2;
                goto send;
            }
            if (req == 2u && in) {                   /* -64..0 dB, 0.5 dB */
                static const uint8_t k_vr[8] = { 1, 0, 0x00, 0xC0, 0, 0, 0x80, 0 };

                data = k_vr;
                n = sizeof k_vr;
                goto send;
            }
            if (req == 1u && !in) {
                wait_ctrl(2);
                if (s.ctrl_got >= 2u)
                    s.volume = (int16_t)(s.ctrl_out[0] | s.ctrl_out[1] << 8);
                uac_apply_volume();
                goto status;
            }
        }
        goto stall;
    }
    if (type & 0x60u)
        goto stall;
    switch (req) {
    case 0:                                          /* GET_STATUS */
        b[0] = b[1] = 0;
        n = 2;
        goto send;
    case 1:                                          /* CLEAR_FEATURE */
    case 3:                                          /* SET_FEATURE */
        goto status;                                 /* no halts on EP0/EP1 ISO */
    case 5:                                          /* SET_ADDRESS */
        OTG(DCFG) = (OTG(DCFG) & ~0x7F0u) | (val & 0x7Fu) << 4;
        goto status;
    case 6:                                          /* GET_DESCRIPTOR */
        switch (val >> 8) {
        case 1:
            data = k_dev;
            n = sizeof k_dev;
            goto send;
        case 2:
        case 7:                                      /* other-speed config */
            n = build_cfg(b, (val >> 8) == 2u ? s.hs : !s.hs, (uint8_t)(val >> 8));
            goto send;
        case 3:
            if ((val & 0xFFu) == 0u) {
                data = k_str0;
                n = sizeof k_str0;
            } else if ((val & 0xFFu) < 4u) {
                const char *str = k_str[val & 0xFFu];

                while (str[n] && n < 30u) {
                    b[2 + 2 * n] = (uint8_t)str[n];
                    b[3 + 2 * n] = 0;
                    n++;
                }
                n = 2 * n + 2;
                b[0] = (uint8_t)n;
                b[1] = 3;
            } else {
                goto stall;
            }
            goto send;
        case 6:
            data = k_qual;
            n = sizeof k_qual;
            goto send;
        default:
            goto stall;
        }
    case 8:                                          /* GET_CONFIGURATION */
        b[0] = (uint8_t)s.configured;
        n = 1;
        goto send;
    case 9:                                          /* SET_CONFIGURATION */
        s.configured = val == 1u;
        s.alt = 0;
        s.streaming = 0;
        if (s.configured)
            OTG(DAINTMSK) |= 0x20000u;
        else
            disarm_iso_out();
        goto status;
    case 10:                                         /* GET_INTERFACE */
        b[0] = (uint8_t)((idx & 0xFFu) == 1u ? s.alt : 0);
        n = 1;
        goto send;
    case 11:                                         /* SET_INTERFACE */
        if ((idx & 0xFFu) == 1u) {
            if (val == 1u || val == 2u) {
                s.alt = (int)val;
                s.sub = val == 1u ? 2u : 3u;
                s.pkt = pkt_bytes(s.hs, s.sub);
                usb_dac_sink_start(&s.sink, s.rate, s.sub);
                s.streaming = 1;
                arm_iso_out();
            } else if (val == 0u) {
                s.alt = 0;
                s.streaming = 0;
                disarm_iso_out();
            } else {
                goto stall;
            }
            goto status;
        }
        if ((idx & 0xFFu) == 0u && val == 0u)
            goto status;
        goto stall;
    default:
        goto stall;
    }
send: {
        /* EP0 DIEPTSIZ XferSize is 7 bits: one packet per transfer, plus a
         * ZLP when a short reply ends on a packet boundary. */
        const uint8_t *p = data;
        uint32_t left = n < wlen ? n : wlen, end_zlp = left < wlen && !(left & 63u);

        do {
            uint32_t c = left < 64u ? left : 64u;

            if (ep_in(0, p, c) < 0)
                return;
            p += c;
            left -= c;
        } while (left);
        if (end_zlp && n)
            ep_in(0, 0, 0);
    }
    return;
status:
    ep_in(0, 0, 0);
    return;
stall:
    if (s_tr_nst < 8u) {
        s_tr_st[s_tr_nst][0] = s.setup[0];
        s_tr_st[s_tr_nst][1] = s.setup[1];
        s_tr_nst++;
    }
    DIEPCTL(0) |= EP_STALL;
    DOEPCTL(0) |= EP_STALL;
}

/* The host picked a new rate: relock the DAC (full bring-up, ~0.2 s; the
 * host only streams after SET_INTERFACE, so nothing is lost) and restart
 * the ring from a fresh cushion. */
static void relock(uint32_t rate)
{
    audio_format_t fmt = { rate, 24, 2 };

    s.rate_new = 0;
    s.rate = rate;
    audio_output_detach();
    audio_output_stop();
    if (audio_output_configure(&fmt) != DAC_OK) {
        s.exit = USB_EXIT_IO;
        return;
    }
    rb_reset(&s.ring);
    usb_dac_sink_start(&s.sink, rate, s.sub ? s.sub : 2u);
    audio_output_start(&s.ring);
    usb_dac_sink_prefill(&s.sink);
    uac_apply_volume();
    audio_output_fade_in();
    audio_output_kick();
    log_printf("usb-dac: %lu Hz %s", (unsigned long)rate, s.hs ? "HS" : "FS");
}

static void poll(void)
{
    uint32_t gi = OTG(GINTSTS);

    rx_drain();
    vol_ramp_poll();
    if (gi & INT_INCOMP_ISO_OUT) {
        /* A frame passed with EP1 armed for the other parity (a missed or
         * late packet): retarget the waiting arm at the next frame. */
        OTG(GINTSTS) = INT_INCOMP_ISO_OUT;
        if (s.streaming && (DOEPCTL(1) & 0x80000000u))
            DOEPCTL(1) |= iso_next_parity();
    }
    if (gi & INT_RESET) {
        OTG(GINTSTS) = INT_RESET;
        bus_reset();
    }
    if (gi & INT_ENUM) {
        uint32_t h3 = OTG(GHWCFG3), pk, xf, m;

        OTG(GINTSTS) = INT_ENUM;
        s.hs = (OTG(DSTS) & 6u) == 0u;
        if (s_tr_nenum < 8u)
            s_tr_enum[s_tr_nenum++] = (uint8_t)((OTG(DSTS) >> 1) & 3u);
        s.mps = s.hs ? 512u : 64u;
        pk = (1u << (((h3 & 0x7Fu) >> 4) + 4u)) - 1u;
        xf = (1u << ((h3 & 15u) + 11u)) - 1u;
        m = s.mps * pk;
        if (m > xf)
            m = xf;
        s.max_xfer = s.mps * (m / s.mps);
        DIEPCTL(0) &= ~3u;
        arm_ep0_out();
    }
    if (gi & 0x400u)                     /* early suspend: just clear */
        OTG(GINTSTS) = 0x400u;
    if (gi & 0xC0000000u)                /* conn-id change / wakeup */
        OTG(GINTSTS) = gi & 0xC0000000u;
    if (gi & INT_SUSP) {
        OTG(GINTSTS) = INT_SUSP;
        if (s.configured)
            s.exit = USB_EXIT_SUSPEND;
    }
    if (s.setup_pending) {
        s.setup_pending = 0;
        handle_setup();
    }
    if (s.rate_new)
        relock(s.rate_new);
    if (!usb_cable())
        s.exit = USB_EXIT_UNPLUG;
    if (!s.exit && s.user_exit && s.user_exit())
        s.exit = USB_EXIT_USER;
}

static void gpio_out(unsigned port, unsigned pin, int on)
{
    static const uint32_t base[3] = { 0x40160000u, 0x40170000u, 0x50030000u };
    volatile uint32_t *g = (volatile uint32_t *)base[port];

#ifdef BOARD_AP30
    /* Callers drive Echo Mini audio pins (amp GPIO1.4, mute GPIO2.0,
     * GPIO2.2); on the AP30 GPIO2.0 is the volume wheel. Ignore. */
    (void)g; (void)on;
    return;
#endif
    RK_GRF[port * 8u + (pin >> 3)] = 0x30000u << ((pin & 7u) * 2u);
    if (on)
        g[0] |= 1u << pin;
    else
        g[0] &= ~(1u << pin);
    g[1] |= 1u << pin;
}

static void hw_on(void)
{
    cru_gate(7, 1);
    cru_gate(0x6A, 1);
    cru_reset(1, 0);
    cru_reset(2, 0);
    cru_reset(0, 0);
    rk_delay_us(5);
    RK_GRF[0xB8 / 4] = 0x00010000u;
    RK_GRF[0xB4 / 4] = 0x000E0002u;
    RK_GRF[0x98 / 4] = 0x00040004u;
    RK_GRF[0xB4 / 4] = 0x00010000u;
    rk_delay_us(10200);
    RK_GRF[0x88 / 4] = 0x0C000C00u;
    RK_GRF[0x84 / 4] = 0x1FE00003u;
    RK_GRF[0x8C / 4] = 0x001C0014u;
    RK_GRF[0x80 / 4] = 0x00070004u;
    gpio_out(1, 4, 0);
    gpio_out(2, 0, 1);
    gpio_out(2, 2, 0);
}

static void hw_off(void)
{
    OTG(DCTL) |= 2u;
    RK_GRF[0xB4 / 4] = 0x00010001u;
    RK_GRF[0xB4 / 4] = 0x000E0004u;
    RK_GRF[0xB8 / 4] = 0x00010001u;
    RK_GRF[0x98 / 4] = 0x00040000u;
    cru_reset(1, 1);
    cru_reset(2, 1);
    cru_reset(0, 1);
    cru_gate(7, 0);
    cru_gate(0x6A, 0);
}

static void core_init(void)
{
    uint32_t depth;

    OTG(DCTL) |= 2u;
    for (int i = 10000; i && !(OTG(GRSTCTL) & 0x80000000u); i--)
        rk_delay_us(1);
    OTG(GRSTCTL) |= 1u;
    wait_clear(GRSTCTL, 1u);
    OTG(PCGCCTL) = 0xFu;
    rk_delay_us(10000);
    OTG(PCGCCTL) = 0;
    OTG(GAHBCFG) |= 0x81u;               /* + GlblIntrMsk: line drives WFE wake */
    /* DevSpd 0 = high speed (falls back to full speed on an FS port);
     * 1 = full speed only, the fallback when high speed never configures. */
    OTG(DCFG) = (OTG(DCFG) & ~0x7F3u) | (s_force_fs ? 1u : 0u);

    /* The UAC1/MSC FIFO split (known good): 1152-byte RX FIFO = 7
     * high-speed packets or one full-speed 24-bit/96 kHz packet. */
    s.dedicated = (int)((OTG(GHWCFG4) >> 25) & 1u);
    depth = OTG(GHWCFG3) >> 16;
    s_fifo_depth = depth;
    if (!s.dedicated && depth >= 0x220u) {
        OTG(GRXFSIZ) = 0x120u;
        OTG(GNPTXFSIZ) = 0x01000120u;
    } else if (s.dedicated && depth >= 0x240u) {
        OTG(GRXFSIZ) = 0x120u;
        OTG(GNPTXFSIZ) = 0x00200120u;
        OTG(DIEPTXF1) = 0x01000140u;
    }
    flush_fifos();
    OTG(GRSTCTL) = 8u;
    rk_delay_us(1);
    DIEPCTL(0) = 0x48000000u;
    DOEPCTL(0) = 0x48000000u;
    DIEPTSIZ(0) = 0;
    DOEPTSIZ(0) = 0;
    DIEPINT(0) = 0xFFu;
    DOEPINT(0) = 0xFFu;
    OTG(DIEPMSK) = 0x2Fu;
    OTG(DOEPMSK) = 0xFu;
    OTG(DAINT) = 0xFFFFFFFFu;
    OTG(DAINTMSK) = 0x10001u;
    OTG(GINTSTS) = 0xFFFFFFFFu;
    OTG(GOTGINT) = 0xFFFFFFFFu;
    OTG(GINTMSK) = 0xC00C3C10u;
    OTG(DCTL) |= 2u;
    rk_delay_us(150000);
    OTG(DCTL) &= ~2u;
    bus_reset();
}

int usb_dac_run(int (*user_exit)(void), usb_dac_diag_t *diag)
{
    audio_format_t fmt = { USB_DAC_RATE, 16, 2 };
    void *mem;
    int ret;

    if (diag)
        memset(diag, 0, sizeof *diag);
    mem = scratch_claim(SCRATCH_OWNER_USB);
    if (mem == 0)
        return USB_EXIT_BUSY;

    memset(&s, 0, sizeof s);
    s.mps = s.max_xfer = 64;
    s.volume = 0;
    s.rate = USB_DAC_RATE;
    s.user_exit = user_exit;
    s_force_fs = 0;
    s_tr_nenum = s_tr_nsu = s_tr_nst = 0;
    s_automuted = 0;
    s_vol_step = 2;
    s_last_loud = log_now_ms();

    if (rb_init(&s.ring, mem, SCRATCH_BYTES) != 0) {
        scratch_release(SCRATCH_OWNER_USB);
        return USB_EXIT_BUSY;
    }
    usb_dac_sink_init(&s.sink, &s.ring);
    usb_dac_sink_start(&s.sink, USB_DAC_RATE, 2);

    hw_on();
    core_init();
    /* MSC bring-up mutes the wired output (GPIO2.0 high) and disables the
     * amp; a DAC must undo that and drop any Bluetooth route so the local
     * DAC is audible. Do it even when configure() short-circuits on an
     * already-open 48 kHz stream (the paused player). */
#ifndef BOARD_AP30
    bt_hw_route(0);
    dac_gpio_out(2, 14, 1);            /* wired output selected */
    dac_gpio_out(2, 0, 0);             /* hardware mute off     */
    dac_gpio_out(1, 4, 1);             /* amp enable            */
#else
    /* AP30: GPIO2.0 is the volume wheel. The CS43198 bring-up in
     * audio_output_configure() drives the AP30 power/mute pins itself;
     * power the DAC down first so it always runs (a paused 48 kHz player
     * stream would otherwise short-circuit it with the I2S held). */
    audio_output_detach();
    audio_output_stop();
    audio_output_power_off();
#endif
    if (audio_output_configure(&fmt) != DAC_OK) {
        ret = USB_EXIT_IO;
        goto out;
    }
    s_running = 1;
    audio_output_start(&s.ring);
    usb_dac_sink_prefill(&s.sink);
    /* player_pause() faded the DAC out (PCM volume at mute), and configure()
     * itself starts silent when a fade is configured — it expects the caller
     * to fade in, which the player does in ipc_b_start(). Without this the
     * USB packets land in a muted DAC and the session is silent even though
     * the host enumerates and streams (field report: Android sees the card,
     * no sound). Apply the host-visible level, then unmute. */
    uac_apply_volume();
    audio_output_fade_in();
    /* The feeder arm in audio_output_start() can mask itself on the still
     * empty ring before the prefill lands; re-arm it for the cushion. */
    audio_output_kick();
    for (int i = 0; !(OTG(GINTSTS) & INT_RESET); i++) {
        if (!usb_cable()) {
            ret = USB_EXIT_UNPLUG;
            goto out;
        }
        if (i == 3000) {
            ret = USB_EXIT_NO_HOST;
            goto out;
        }
        if (user_exit && user_exit()) {
            ret = USB_EXIT_USER;
            goto out;
        }
        rk_delay_us(1000);
    }
    /* Sleep mode: WFI between polls. SysTick (1 ms) and the I2S TX
     * refill IRQ wake it well inside a bus frame; the busy loop hammers
     * the OTG registers non-stop (hiss suspect, field report v23). */
    {
        unsigned long t0 = log_now_ms();

        SCB_SCR |= SCR_SEVONPEND;
        while (!s.exit) {
            poll();
            /* High speed that never gets configured (PHY/clock trouble):
             * reconnect once at full speed. */
            if (!s.configured && !s_force_fs &&
                log_now_ms() - t0 > 5000ul) {
                log_printf("usb-dac: no configuration at high speed, retry FS");
                s_force_fs = 1;
                core_init();
                t0 = log_now_ms();
            }
            /* Sleep until the OTG line (packet, setup, reset), SysTick or
             * the I2S refill IRQ. Clear the stale pending bit first, then
             * re-check the status: an event after the check still pends
             * and makes WFE return at once. */
            if (usb_dac_sleep && !s.setup_pending && !s.rate_new) {
                NVIC_ICPR0 = USBC_IRQ_BIT;
                if (!(OTG(GINTSTS) & OTG(GINTMSK)))
                    __asm__ volatile ("wfe");
            }
        }
        SCB_SCR &= ~SCR_SEVONPEND;
        OTG(GAHBCFG) &= ~1u;
        NVIC_ICPR0 = USBC_IRQ_BIT;
    }
    ret = s.exit;

out:
    s_running = 0;
    /* Setup packets as "bmRequestType bRequest wValue wIndex wLength". */
    log_printf("usb-dac: fifo %lx enums %u [%u %u %u %u] setups %u stalls %u",
               (unsigned long)s_fifo_depth, s_tr_nenum, s_tr_enum[0],
               s_tr_enum[1], s_tr_enum[2], s_tr_enum[3], s_tr_nsu, s_tr_nst);
    for (unsigned i = 0; i < s_tr_nsu; i += 4u) {
        char ln[96];
        int k = 0;

        for (unsigned j = i; j < s_tr_nsu && j < i + 4u; j++)
            k += snprintf(ln + k, sizeof ln - (size_t)k, " %08lx%08lx",
                          (unsigned long)s_tr_su[j][0], (unsigned long)s_tr_su[j][1]);
        log_printf("usb-dac: su%s", ln);
    }
    for (unsigned i = 0; i < s_tr_nst; i++)
        log_printf("usb-dac: stall %08lx%08lx", (unsigned long)s_tr_st[i][0],
                   (unsigned long)s_tr_st[i][1]);
    /* The feeder pulls from the scratch ring: detach it BEFORE the region is
     * released, or a later TX-empty IRQ would read a freed/reused ring (the
     * player path does this in ipc_b_stop). */
    audio_output_detach();
    audio_output_stop();
    audio_output_power_off();
    OTG(DCTL) |= 2u;
    rk_delay_us(150000);
    flush_fifos();
    hw_off();
    scratch_release(SCRATCH_OWNER_USB);

    if (diag) {
        diag->packets = s.sink.packets;
        diag->frames = s.sink.frames;
        diag->dropped = s.sink.dropped;
        diag->repeated = s.sink.repeated;
        diag->alt = (uint8_t)s.alt;
        diag->configured = (uint8_t)s.configured;
        diag->exit = ret;
    }
    return ret;
}
