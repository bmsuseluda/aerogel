/*
 * m4a.c -- AP-side probe for MP4 / M4A audio (ALAC and AAC).
 *
 * The AP never decodes these: Core B runs the ALAC or AAC overlay
 * (firmware/ovl/). This codec_t gives the player what it needs before the
 * hand-off: format, duration and the iTunes tags, all from
 * player/mp4_lite.c, and which overlay ipc_b_target must load
 * (codec_format_t.b_codec). The overlay applies the edit list (gapless).
 */
#include <string.h>

#include "codec.h"
#include "codec_io.h"
#include "mp4_lite.h"
#include "ovl_abi.h"

typedef struct
{
    codec_io_t  *io;
    mp4_t        m;
    codec_meta_t meta;
} m4a_state_t;

_Static_assert(sizeof(m4a_state_t) <= PLAYER_CODEC_STATE_MAX, "m4a state too big");

static int m4a_open(void *vst, const char *path)
{
    m4a_state_t *st = (m4a_state_t *)vst;
    int rc;

    memset(st, 0, sizeof *st);
    st->io = cio_open(path);
    if (st->io == 0)
        return CODEC_ERR_IO;
    rc = mp4_open(&st->m, st->io, &st->meta);
    if (rc == CODEC_OK && st->m.codec == MP4_MP4A &&
        (st->m.cfg_len < 2 || (st->m.cfg[0] >> 3) != 2)) {
        rc = CODEC_ERR_UNSUPPORTED;      /* AAC-LC only (object type 2) */
    }
    cio_close(st->io);                   /* everything needed is parsed */
    st->io = 0;
    return rc;
}

static int m4a_decode(void *vst, int32_t *pcm, int max_frames)
{
    (void)vst; (void)pcm; (void)max_frames;
    return CODEC_ERR_STATE;              /* Core B decodes */
}

static int m4a_seek(void *vst, long ms)
{
    (void)vst; (void)ms;
    return CODEC_OK;
}

/* Presented length in samples: the edit list's, else mdhd. */
static uint32_t presented(const m4a_state_t *st)
{
    uint32_t total = mp4_total(&st->m);

    if (st->m.edit_len && st->m.edit_len + st->m.edit_skip <= total)
        return st->m.edit_len;
    return total > st->m.edit_skip ? total - st->m.edit_skip : total;
}

static long m4a_duration_ms(void *vst)
{
    m4a_state_t *st = (m4a_state_t *)vst;

    if (st->m.timescale == 0)
        return -1;
    return (long)((uint64_t)presented(st) * 1000u / st->m.timescale);
}

static void m4a_close(void *vst)
{
    m4a_state_t *st = (m4a_state_t *)vst;

    cio_close(st->io);
    st->io = 0;
}

static int m4a_format(void *vst, codec_format_t *out)
{
    m4a_state_t *st = (m4a_state_t *)vst;

    memset(out, 0, sizeof *out);
    out->sample_rate = (int)st->m.rate;
    out->channels = st->m.channels;
    if (st->m.codec == MP4_ALAC) {
        out->bits = st->m.bits == 20 ? 24 : st->m.bits;
        out->b_codec = (int)OVL_ID_ALAC;
    } else {
        out->bits = 16;
        out->b_codec = (int)OVL_ID_AAC;
        /* HE-AAC signalled implicitly still decodes as LC at this rate. */
    }
    /* The overlay applies the edit list itself: no trim from the AP. */
    out->total_samples = 0;
    return CODEC_OK;
}

static int m4a_meta(void *vst, codec_meta_t *out)
{
    *out = ((m4a_state_t *)vst)->meta;
    return CODEC_OK;
}

const codec_t codec_m4a = {
    "m4a", "m4a",
    m4a_open, m4a_decode, m4a_seek, m4a_duration_ms, m4a_close,
    (int)sizeof(m4a_state_t),
    m4a_format, 0, 0, m4a_meta, 0, 0
};
