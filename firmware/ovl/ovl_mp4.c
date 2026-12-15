/*
 * ovl_mp4.c -- codec_t for the MP4 overlays (see ovl_mp4.h).
 *
 * One decoded packet (up to max_frames) is kept in s_out and handed out in
 * the slices the caller asks for. Seeks go to the packet holding the target
 * sample, then drop the leading frames of that packet so the position is
 * sample-accurate.
 *
 * Gapless: the edit list (elst) is applied here -- media_time samples are
 * dropped at the start and output stops after the edit's duration -- so the
 * AP reports no trim and a seek stays exact.
 */
#include "ovl_mp4.h"
#include "ovl_rt.h"

#include <string.h>

#define TAB_CAP 512u

typedef struct
{
    codec_io_t *io;
    mp4_t       m;
    uint8_t    *pkt;
    uint32_t    max_packet, max_frames;
    int32_t    *out;
    uint32_t    out_n, out_rd;   /* frames in s_out / handed out */
    uint32_t    skip;            /* frames to drop (seek / edit) */
    uint32_t    media_next;      /* media sample of the next frame produced */
    uint32_t    end;             /* last media sample + 1 to play           */
    int         channels, rate, bits;
    int         eof;
} st_t;

static st_t S;

static void mp4c_close(void *st)
{
    (void)st;
    if (S.io)
        ovl_io_close(S.io);
    S.io = 0;
}

static int mp4c_open(void *st, const char *path)
{
    uint32_t *tabs;
    int rc;

    (void)st;
    (void)path;
    memset(&S, 0, sizeof S);
    ovl_heap_reset();
    S.io = ovl_io_open();
    if (S.io == 0)
        return CODEC_ERR_IO;
    tabs = (uint32_t *)ovl_malloc(4u * TAB_CAP * sizeof(uint32_t));
    if (tabs == 0)
        goto nomem;
    mp4_set_caches(&S.m, tabs, tabs + TAB_CAP, tabs + 2 * TAB_CAP, tabs + 3 * TAB_CAP, TAB_CAP);
    rc = mp4_open(&S.m, S.io, 0);
    if (rc != CODEC_OK)
        goto fail;
    if (S.m.codec != ovl_pktdec.codec) {
        rc = CODEC_ERR_UNSUPPORTED;
        goto fail;
    }
    rc = ovl_pktdec.init(&S.m, &S.max_frames, &S.max_packet, &S.bits, &S.rate, &S.channels);
    if (rc != 0)
        goto fail;
    S.skip = S.m.edit_skip;
    S.end = mp4_total(&S.m);
    if (S.m.edit_len && S.m.edit_skip + S.m.edit_len < S.end)
        S.end = S.m.edit_skip + S.m.edit_len;
    S.pkt = (uint8_t *)ovl_malloc(S.max_packet);
    S.out = (int32_t *)ovl_malloc(S.max_frames * (uint32_t)S.channels * sizeof(int32_t));
    if (S.pkt == 0 || S.out == 0)
        goto nomem;
    return CODEC_OK;
nomem:
    rc = CODEC_ERR_UNSUPPORTED;
fail:
    mp4c_close(0);
    return rc < 0 ? rc : CODEC_ERR_FORMAT;
}

/* Decode the next packet into s_out. 0 = ok, 1 = end, < 0 = error. */
static int refill(void)
{
    long off;
    uint32_t size;
    int r, n;

    for (;;) {
        r = mp4_next(&S.m, &off, &size);
        if (r != 0)
            return r < 0 ? CODEC_ERR_FORMAT : 1;
        if (size == 0)
            continue;
        if (size > S.max_packet)
            return CODEC_ERR_FORMAT;
        if (S.io->tell(S.io->ctx) != off && S.io->seek(S.io->ctx, off) != off)
            return CODEC_ERR_IO;
        if (ovl_read_exact(S.io, S.pkt, (long)size) != 0)
            return 1;                    /* truncated file: treat as end */
        n = ovl_pktdec.decode(S.pkt, size, S.out);
        if (n < 0)
            return CODEC_ERR_FORMAT;
        if ((uint32_t)n > S.max_frames)
            n = (int)S.max_frames;
        S.out_n = (uint32_t)n;
        S.out_rd = 0;
        if (S.skip) {
            uint32_t k = S.skip < S.out_n ? S.skip : S.out_n;

            S.out_rd = k;
            S.skip -= k;
            S.media_next += k;
        }
        if (S.out_rd < S.out_n)
            return 0;
    }
}

static int mp4c_decode(void *st, int32_t *pcm, int max_frames)
{
    int done = 0;

    (void)st;
    while (done < max_frames) {
        uint32_t k;

        if (S.out_rd >= S.out_n) {
            int r;

            if (S.eof)
                break;
            r = refill();
            if (r < 0)
                return done ? done : r;
            if (r > 0) {
                S.eof = 1;
                break;
            }
        }
        k = S.out_n - S.out_rd;
        if (k > (uint32_t)(max_frames - done))
            k = (uint32_t)(max_frames - done);
        if (S.end && S.media_next + k >= S.end) {   /* edit end / track end */
            k = S.media_next < S.end ? S.end - S.media_next : 0;
            S.eof = 1;
        }
        memcpy(pcm + (long)done * S.channels, S.out + S.out_rd * (uint32_t)S.channels,
               k * (uint32_t)S.channels * sizeof(int32_t));
        S.out_rd += k;
        S.media_next += k;
        done += (int)k;
        if (S.eof)
            S.out_rd = S.out_n;
    }
    return done;
}

/* Media units are samples (timescale == sample rate, as every ALAC/AAC
 * muxer writes); `ms` is presented time, after the edit's leading skip. */
static int mp4c_seek(void *st, long ms)
{
    uint32_t t, from;
    long got;

    (void)st;
    if (ms < 0)
        ms = 0;
    t = (uint32_t)((uint64_t)(uint32_t)ms * S.m.timescale / 1000u) + S.m.edit_skip;
    from = t > ovl_pktdec.preroll ? t - ovl_pktdec.preroll : 0;
    got = mp4_seek_time(&S.m, from);
    if (got < 0)
        return CODEC_ERR_IO;
    S.out_n = S.out_rd = 0;
    S.eof = 0;
    S.media_next = (uint32_t)got;
    S.skip = t - (uint32_t)got;
    if (ovl_pktdec.reset)
        ovl_pktdec.reset();
    return CODEC_OK;
}

static long mp4c_duration(void *st)
{
    (void)st;
    if (S.m.timescale == 0)
        return -1;
    return (long)((uint64_t)(S.end - S.m.edit_skip) * 1000u / S.m.timescale);
}

static int mp4c_format(void *st, codec_format_t *f)
{
    (void)st;
    memset(f, 0, sizeof *f);
    f->sample_rate = S.rate;
    f->channels = S.channels;
    f->bits = S.bits;
    f->total_samples = (long)(S.end - S.m.edit_skip);
    return 0;
}

const codec_t ovl_codec = {
    "mp4", "m4a",
    mp4c_open, mp4c_decode, mp4c_seek, mp4c_duration, mp4c_close,
    16,
    mp4c_format, 0, 0, 0, 0, 0
};
