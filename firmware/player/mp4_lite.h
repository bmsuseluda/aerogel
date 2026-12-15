/*
 * mp4_lite.h -- minimal MP4 / M4A audio demuxer (ALAC and AAC tracks).
 *
 * Used twice:
 *   - on the AP (metadata probe, player/codecs/m4a.c): mp4_open() with no
 *     table caches -> format, duration, codec config, gapless edit and the
 *     iTunes tags (ilst);
 *   - in the ALAC / AAC Core B overlays: mp4_open() with caches, then
 *     mp4_next() for each packet and mp4_seek_sample() for seeks.
 *
 * Packets are located through the standard tables (stsc, stco/co64, stsz,
 * stts). The tables are NOT loaded whole (an hour of AAC has ~155k sizes):
 * each is read through a small window cache, refilled with one seek when the
 * cursor leaves it. Only the first audio track ('soun' handler) is used.
 * Files over 2 GiB are not supported (32-bit offsets on the target).
 */
#ifndef RECHORD_MP4_LITE_H
#define RECHORD_MP4_LITE_H

#include <stdint.h>
#include "codec.h"
#include "codec_io.h"

#define MP4_ALAC 0x616C6163u   /* 'alac' */
#define MP4_MP4A 0x6D703461u   /* 'mp4a' */

#define MP4_CFG_MAX 64

/* A table read through a window cache of `cap` entries of `words` u32. */
typedef struct
{
    long      off;        /* file offset of entry 0                  */
    uint32_t  n;          /* entries                                 */
    uint8_t   esz;        /* bytes per entry in the file (4/8/12)    */
    uint8_t   words;      /* u32 kept per entry (1 or 3)             */
    uint8_t   wide;       /* co64: 8-byte entries, keep the low word */
    uint32_t *cache;      /* cap * words u32, NULL = no cache (AP)   */
    uint32_t  cap;
    uint32_t  base, cnt;  /* cached range [base, base + cnt)         */
} mp4_tab_t;

typedef struct
{
    codec_io_t *io;
    long        file_size;

    /* track */
    uint32_t    codec;            /* MP4_ALAC / MP4_MP4A                    */
    uint32_t    timescale;        /* mdhd                                   */
    uint32_t    duration;         /* mdhd, in timescale units               */
    uint32_t    rate;             /* sample entry (Hz)                      */
    uint16_t    channels, bits;   /* sample entry                           */
    uint8_t     cfg[MP4_CFG_MAX]; /* ALAC cookie / AAC AudioSpecificConfig  */
    uint32_t    cfg_len;
    uint32_t    max_bitrate;

    /* gapless (elst): leading media samples to drop, and the presented
     * length in media units (0 = whole track) */
    uint32_t    edit_skip;
    uint32_t    edit_len;
    uint32_t    movie_timescale;  /* mvhd (elst durations use it)           */

    /* sample tables */
    mp4_tab_t   stts, stsc, stco, stsz;
    uint32_t    stsz_const;       /* nonzero = every packet this size       */
    uint32_t    nsamples;         /* packets                                */

    /* cursor */
    uint32_t    sample;           /* next packet index                      */
    uint32_t    chunk;            /* chunk of the next packet               */
    uint32_t    left;             /* packets left in that chunk             */
    uint32_t    si;               /* stsc entry of `chunk`                  */
    long        pos;              /* file offset of the next packet         */
} mp4_t;

/* Tags parsed from moov/udta/meta/ilst (AP only: pass meta != NULL). */
int mp4_open(mp4_t *m, codec_io_t *io, codec_meta_t *meta);

/* Give the overlay's caches: stts/stsc/stco/stsz, each `cap` entries.
 * `words` must be cap*1 (stts uses 2 words: pass cap*2; stsc 3 words). */
void mp4_set_caches(mp4_t *m, uint32_t *stts, uint32_t *stsc, uint32_t *stco,
                    uint32_t *stsz, uint32_t cap);

/* Next packet: its file offset and size. 0 = ok, 1 = end, < 0 = error. */
int mp4_next(mp4_t *m, long *off, uint32_t *size);

/* Position the cursor at the packet that contains media sample `t` (in
 * timescale units). Returns that packet's first media sample, < 0 on error. */
long mp4_seek_time(mp4_t *m, uint32_t t);

/* Total media length in timescale units (mdhd, or the stts sum). */
uint32_t mp4_total(const mp4_t *m);

#endif /* RECHORD_MP4_LITE_H */
