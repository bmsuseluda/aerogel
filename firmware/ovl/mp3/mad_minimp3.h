/*
 * mad_minimp3.h -- the slice of the minimp3 API that codecs/mp3.c uses,
 * implemented over libmad (fixed point). Built into the MP3 overlay only.
 *
 * WHY: Core B is a Cortex-M3 with no FPU. minimp3 is a float decoder, and
 * with soft-float it decodes 44.1 kHz stereo at only ~75 % of real time
 * (device telemetry, v37: ~40 ms per 1024 frames against a 23 ms budget), so
 * playback stutters. libmad is integer-only (smull/smlal) and fast enough.
 * Keeping minimp3's API lets mp3.c (open, Xing/LAME, seek, feed window) stay
 * the same code for the resident and the overlay decoder.
 *
 * Contract of mp3dec_decode_frame(dec, buf, len, pcm, info), as mp3.c reads it:
 *   > 0  samples per channel decoded into pcm (s16, interleaved), or with
 *        pcm == NULL the frame's sample count (header probe, no decode);
 *        info->frame_bytes = bytes consumed from buf (junk + frame).
 *   0    no samples. info->frame_bytes > 0: skip that many bytes (junk, or a
 *        frame that cannot decode yet -- empty bit reservoir after a seek).
 *        info->frame_bytes == 0: the next frame is not complete in buf.
 *
 * The caller must leave MAD_BUFFER_GUARD (8) writable bytes after buf + len:
 * they are zeroed so libmad can finish the last frame of the file.
 */
#ifndef AEROGEL_MAD_MINIMP3_H
#define AEROGEL_MAD_MINIMP3_H

#include <stdint.h>
#include <string.h>

#include "libmad/config.h"
#include "libmad/global.h"
#include "libmad/fixed.h"
#include "libmad/bit.h"
#include "libmad/timer.h"
#include "libmad/stream.h"
#include "libmad/frame.h"
#include "libmad/synth.h"

#ifdef OVL_HOST
#include <stdlib.h>
#define mad_shim_alloc(n) calloc(1, (n))
#else
#include "ovl_rt.h"
#define mad_shim_alloc(n) ovl_calloc(1, (n))
#endif

typedef struct
{
    int frame_bytes, channels, hz, layer, bitrate_kbps;
} mp3dec_frame_info_t;

typedef struct
{
    struct mad_stream *stream;          /* heap: allocated on first init */
    struct mad_frame  *frame;
    struct mad_synth  *synth;
    unsigned           hz;              /* rate of the last good frame, 0 = any */
    unsigned           ch;              /* its channel count                    */
} mp3dec_t;

/* Fresh decoder state (start of stream, or after a seek). The structs come
 * from the overlay heap once per track; ovl_entry() resets the heap at each
 * OPEN, and the codec state is zeroed then too, so the pointers start NULL. */
static void mp3dec_init(mp3dec_t *d)
{
    if (d->stream == 0) {
        d->stream = (struct mad_stream *)mad_shim_alloc(sizeof *d->stream);
        d->frame = (struct mad_frame *)mad_shim_alloc(sizeof *d->frame);
        d->synth = (struct mad_synth *)mad_shim_alloc(sizeof *d->synth);
        if (d->stream == 0 || d->frame == 0 || d->synth == 0) {
            d->stream = 0;
            return;
        }
        mad_stream_init(d->stream);
        mad_frame_init(d->frame);
    } else {
        /* keep the main_data / overlap buffers, clear everything else */
        unsigned char (*md)[MAD_BUFFER_MDLEN] = d->stream->main_data;
        mad_fixed_t (*ov)[2][32][18] = d->frame->overlap;

        mad_stream_init(d->stream);
        d->stream->main_data = md;
        mad_frame_init(d->frame);
        d->frame->overlap = ov;
        if (ov)
            memset(ov, 0, sizeof *ov);
    }
    mad_synth_init(d->synth);
    d->hz = d->ch = 0;
}

static inline int16_t mad_shim_s16(mad_fixed_t x)
{
    x += (mad_fixed_t)1 << (MAD_F_FRACBITS - 16);           /* round */
    if (x >= MAD_F_ONE)
        x = MAD_F_ONE - 1;
    else if (x < -MAD_F_ONE)
        x = -MAD_F_ONE;
    return (int16_t)(x >> (MAD_F_FRACBITS + 1 - 16));
}

static int mp3dec_decode_frame(mp3dec_t *d, const uint8_t *buf, int len,
                               int16_t *pcm, mp3dec_frame_info_t *info)
{
    struct mad_stream *s = d->stream;
    struct mad_header *h;
    const uint8_t *p = buf, *end = buf + len;
    int n, ch, i;

    info->frame_bytes = 0;
    if (s == 0 || len <= 0)
        return 0;
    h = &d->frame->header;
    memset((uint8_t *)buf + len, 0, MAD_BUFFER_GUARD);

    /* Find a header libmad accepts at a sync word. */
    for (;;) {
        while (p + 4 <= end && !(p[0] == 0xFF && (p[1] & 0xE0) == 0xE0))
            p++;
        if (p + 4 > end) {
            /* no sync: drop the junk, keep the last bytes (a header may
             * straddle the window edge) */
            info->frame_bytes = (int)(p - buf);
            return 0;
        }
        mad_stream_buffer(s, p, (unsigned long)(end - p) + MAD_BUFFER_GUARD);
        if (mad_header_decode(h, s) == 0 && h->layer == MAD_LAYER_III &&
            (d->hz == 0 || (h->samplerate == d->hz &&
                            (unsigned)MAD_NCHANNELS(h) == d->ch)))
            break;
        if (s->error == MAD_ERROR_BUFLEN) {
            /* a real frame that is not complete yet: wait for more data */
            info->frame_bytes = (int)(p - buf);
            return 0;
        }
        p++;                             /* false sync: keep scanning */
    }

    /* libmad wants N + guard bytes; with the zeroed guard counted above, a
     * BUFLEN never comes back for a frame that is really complete. */
    n = 32 * (int)MAD_NSBSAMPLES(h);
    info->hz = (int)h->samplerate;
    info->channels = MAD_NCHANNELS(h);
    info->layer = 3;
    info->bitrate_kbps = (int)(h->bitrate / 1000);
    info->frame_bytes = (int)(s->next_frame - buf);
    if (s->next_frame > end) {           /* frame runs into the guard */
        info->frame_bytes = (int)(p - buf);
        return 0;
    }
    if (pcm == 0)
        return n;

    if (mad_frame_decode(d->frame, s) != 0) {
        /* recoverable (e.g. bit reservoir not filled yet after a seek): the
         * frame's bytes are consumed, no samples */
        info->frame_bytes = (int)(s->next_frame - buf);
        if (info->frame_bytes <= 0)
            info->frame_bytes = (int)(p - buf) + 1;
        return 0;
    }
    d->hz = h->samplerate;
    d->ch = (unsigned)MAD_NCHANNELS(h);
    mad_synth_frame(d->synth, d->frame);

    n = d->synth->pcm.length;
    ch = d->synth->pcm.channels;
    if (ch == 2) {
        const mad_fixed_t *l = d->synth->pcm.samples[0];
        const mad_fixed_t *r = d->synth->pcm.samples[1];

        for (i = 0; i < n; i++) {
            pcm[2 * i] = mad_shim_s16(l[i]);
            pcm[2 * i + 1] = mad_shim_s16(r[i]);
        }
    } else {
        const mad_fixed_t *m = d->synth->pcm.samples[0];

        for (i = 0; i < n; i++)
            pcm[i] = mad_shim_s16(m[i]);
    }
    return n;
}

#endif /* AEROGEL_MAD_MINIMP3_H */
