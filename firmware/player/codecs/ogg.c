/*
 * ogg.c -- AP-side probe for Ogg Vorbis (.ogg/.oga) and Ogg Opus (.opus).
 *
 * Core B decodes these with the Vorbis / Opus overlays (firmware/ovl/). Here:
 * identification header (rate, channels, Opus pre-skip), the comment header
 * (Vorbis comments, through tags_read_vorbis), and the length from the
 * granule position of the last page. Written from RFC 3533 (Ogg), the
 * Vorbis I specification and RFC 7845 (Ogg Opus). No third-party code.
 */
#include <string.h>

#include "codec.h"
#include "codec_io.h"
#include "tags.h"
#include "ovl_abi.h"

typedef struct
{
    codec_io_t        *io;
    uint32_t           kind;        /* OVL_ID_VORBIS / OVL_ID_OPUS */
    uint32_t           rate;        /* output rate (Opus: 48000)   */
    int                channels;
    uint32_t           preskip;     /* Opus                        */
    uint32_t           last_gran;
    codec_meta_t       meta;
    codec_replaygain_t rg;
} ogg_state_t;

_Static_assert(sizeof(ogg_state_t) <= PLAYER_CODEC_STATE_MAX, "ogg state too big");

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static int rd_at(codec_io_t *io, long off, void *buf, long n)
{
    if (cio_seek(io, off) != off)
        return -1;
    return cio_read(io, buf, n) == n ? 0 : -1;
}

/* Page at `off`: fills the lacing table, returns the data offset and the
 * page's total size, or -1. */
static long page_at(codec_io_t *io, long off, uint8_t *hdr, uint8_t *lace, long *page_len)
{
    long data = 0;

    if (rd_at(io, off, hdr, 27) != 0 || memcmp(hdr, "OggS", 4) != 0 || hdr[4] != 0)
        return -1;
    if (rd_at(io, off + 27, lace, hdr[26]) != 0)
        return -1;
    for (int i = 0; i < hdr[26]; i++)
        data += lace[i];
    *page_len = 27 + hdr[26] + data;
    return off + 27 + hdr[26];
}

/* Length of the first packet on a page (whole page if it continues). */
static long first_packet_len(const uint8_t *hdr, const uint8_t *lace)
{
    long n = 0;

    for (int i = 0; i < hdr[26]; i++) {
        n += lace[i];
        if (lace[i] < 255)
            break;
    }
    return n;
}

/* Granule of the last page: scan the file tail backwards for "OggS". */
static uint32_t last_granule(codec_io_t *io, long size)
{
    static uint8_t buf[1024];
    long end = size, lim = size - 65536;

    if (lim < 0)
        lim = 0;
    while (end > lim) {
        long start = end - (long)sizeof buf;
        long n;

        if (start < lim)
            start = lim;
        n = end - start;
        if (rd_at(io, start, buf, n) != 0)
            return 0;
        for (long i = n - 27; i >= 0; i--) {
            if (buf[i] == 'O' && memcmp(buf + i, "OggS", 4) == 0 && buf[i + 4] == 0) {
                uint32_t lo = le32(buf + i + 6), hi = le32(buf + i + 10);

                if (!(lo == 0xFFFFFFFFu && hi == 0xFFFFFFFFu) && hi == 0)
                    return lo;
            }
        }
        if (start == lim)
            break;
        end = start + 27;                 /* overlap a header split at the edge */
    }
    return 0;
}

static int ogg_open(void *vst, const char *path)
{
    ogg_state_t *st = (ogg_state_t *)vst;
    uint8_t hdr[27], lace[255], id[20];
    long data, plen, off, n;

    memset(st, 0, sizeof *st);
    st->io = cio_open(path);
    if (st->io == 0)
        return CODEC_ERR_IO;
    data = page_at(st->io, 0, hdr, lace, &plen);
    if (data < 0 || !(hdr[5] & 2) || first_packet_len(hdr, lace) < 19 ||
        rd_at(st->io, data, id, 19) != 0)
        goto bad;
    if (memcmp(id, "\x01vorbis", 7) == 0) {
        st->kind = OVL_ID_VORBIS;
        st->channels = id[11];
        st->rate = le32(id + 12);
    } else if (memcmp(id, "OpusHead", 8) == 0) {
        st->kind = OVL_ID_OPUS;
        st->channels = id[9];
        st->preskip = (uint32_t)(id[10] | id[11] << 8);
        st->rate = 48000;
        if (id[18] != 0)
            goto unsupported;                    /* only mapping family 0 */
    } else {
        goto unsupported;                        /* Ogg FLAC, Speex, ... */
    }
    if (st->channels < 1 || st->channels > 2 || st->rate == 0)
        goto unsupported;

    /* Comment header: first packet of the second page. */
    off = plen;
    data = page_at(st->io, off, hdr, lace, &plen);
    if (data >= 0) {
        long skip = st->kind == OVL_ID_OPUS ? 8 : 7;

        n = first_packet_len(hdr, lace);
        if (n > skip)
            (void)tags_read_vorbis(st->io, data + skip, n - skip, &st->meta, &st->rg);
    }
    st->last_gran = last_granule(st->io, cio_size(st->io));
    cio_close(st->io);
    st->io = 0;
    return CODEC_OK;
unsupported:
    cio_close(st->io);
    st->io = 0;
    return CODEC_ERR_UNSUPPORTED;
bad:
    cio_close(st->io);
    st->io = 0;
    return CODEC_ERR_FORMAT;
}

static int ogg_decode(void *vst, int32_t *pcm, int max_frames)
{
    (void)vst; (void)pcm; (void)max_frames;
    return CODEC_ERR_STATE;                      /* Core B decodes */
}

static int ogg_seek(void *vst, long ms)
{
    (void)vst; (void)ms;
    return CODEC_OK;
}

static uint32_t audible(const ogg_state_t *st)
{
    return st->last_gran > st->preskip ? st->last_gran - st->preskip : 0;
}

static long ogg_duration_ms(void *vst)
{
    ogg_state_t *st = (ogg_state_t *)vst;

    if (st->last_gran == 0)
        return -1;
    return (long)((uint64_t)audible(st) * 1000u / st->rate);
}

static void ogg_close(void *vst)
{
    ogg_state_t *st = (ogg_state_t *)vst;

    cio_close(st->io);
    st->io = 0;
}

static int ogg_format(void *vst, codec_format_t *out)
{
    ogg_state_t *st = (ogg_state_t *)vst;

    memset(out, 0, sizeof *out);
    out->sample_rate = (int)st->rate;
    out->channels = st->channels;
    out->bits = 16;
    out->b_codec = (int)st->kind;
    /* The overlays trim themselves (Opus pre-skip and end granule; Vorbis
     * end granule), so seeks stay exact: no trim from the AP. */
    out->total_samples = 0;
    return CODEC_OK;
}

static int ogg_tags(void *vst, codec_replaygain_t *out)
{
    *out = ((ogg_state_t *)vst)->rg;
    return CODEC_OK;
}

static int ogg_meta(void *vst, codec_meta_t *out)
{
    *out = ((ogg_state_t *)vst)->meta;
    return CODEC_OK;
}

const codec_t codec_ogg = {
    "ogg", "ogg",
    ogg_open, ogg_decode, ogg_seek, ogg_duration_ms, ogg_close,
    (int)sizeof(ogg_state_t),
    ogg_format, 0, ogg_tags, ogg_meta, 0, 0
};

const codec_t codec_oga = {
    "ogg", "oga",
    ogg_open, ogg_decode, ogg_seek, ogg_duration_ms, ogg_close,
    (int)sizeof(ogg_state_t),
    ogg_format, 0, ogg_tags, ogg_meta, 0, 0
};

const codec_t codec_opus = {
    "opus", "opus",
    ogg_open, ogg_decode, ogg_seek, ogg_duration_ms, ogg_close,
    (int)sizeof(ogg_state_t),
    ogg_format, 0, ogg_tags, ogg_meta, 0, 0
};
