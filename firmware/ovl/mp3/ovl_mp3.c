/*
 * ovl_mp3.c -- MP3 codec overlay: codecs/mp3.c built over libmad.
 *
 * The resident Core B MP3 decoder (minimp3, float) is too slow on the
 * FPU-less Cortex-M3. This overlay compiles the same codecs/mp3.c adapter
 * with MP3_USE_MAD, so its decode goes through fixed-point libmad
 * (mad_minimp3.h); open, Xing/LAME parsing, duration and seek are unchanged.
 * The AP loads it for .mp3 when /.rechord/codecs/mp3.bin exists and falls
 * back to the resident decoder otherwise.
 *
 * mp3.c expects a few resident services; they are provided here:
 *   - cio_*            over the overlay's file ring (ovl_io_open);
 *   - workbuf_*        a static feed window + residual in the overlay .bss;
 *   - tags_read_id3v2  a no-op: the AP already read the tags and sends the
 *                      ReplayGain gain with the OPEN.
 */
#include "ovl_rt.h"
#include "workbuf.h"
#include "tags.h"

#include <string.h>

/* ---- resident services mp3.c calls ---------------------------------------- */

static codec_io_t *s_io;

codec_io_t *cio_open(const char *path)
{
    (void)path;                         /* the ring already holds the track */
    s_io = ovl_io_open();
    return s_io;
}

void cio_close(codec_io_t *io)
{
    if (io != 0)
        ovl_io_close(io);
    if (io == s_io)
        s_io = 0;
}

long cio_read(codec_io_t *io, void *buf, long len)
{
    return io ? io->read(io->ctx, buf, len) : -1;
}

long cio_seek(codec_io_t *io, long offset)
{
    return io ? io->seek(io->ctx, offset) : -1;
}

long cio_tell(codec_io_t *io)
{
    return io ? io->tell(io->ctx) : -1;
}

long cio_size(codec_io_t *io)
{
    return io ? io->size(io->ctx) : -1;
}

/* window 2560 + libmad guard 8 + residual 1152 x 2 ch x int16 */
#define MP3_OVL_WB (2560 + 8 + 1152 * 2 * 2)
static uint8_t s_wb[MP3_OVL_WB] __attribute__((aligned(8)));
static unsigned s_wb_owner;

void *workbuf_claim(unsigned owner)
{
    if (s_wb_owner != WORKBUF_OWNER_NONE && s_wb_owner != owner)
        return 0;
    s_wb_owner = owner;
    return s_wb;
}

void workbuf_release(unsigned owner)
{
    if (s_wb_owner == owner)
        s_wb_owner = WORKBUF_OWNER_NONE;
}

unsigned workbuf_owner(void)
{
    return s_wb_owner;
}

void *workbuf_for(unsigned owner)
{
    return s_wb_owner == owner ? s_wb : 0;
}

int tags_read_id3v2(codec_io_t *io, codec_meta_t *meta, codec_replaygain_t *rg)
{
    (void)io;
    (void)meta;
    (void)rg;
    return 0;
}

/* ---- the adapter itself ---------------------------------------------------- */

#define MP3_USE_MAD 1
#include "codecs/mp3.c"

_Static_assert(MP3_WIN_BYTES + MP3_GUARD_BYTES + 1152 * MP3_MAX_CH * 2 <= MP3_OVL_WB,
               "mp3 overlay window too small");

/* Core B hands an overlay a state block too, but the host harness does not;
 * keep the state here (one track at a time). */
static mp3_state_t s_st;

static int ovl_mp3_open(void *st, const char *path)
{
    (void)st;
    memset(&s_st, 0, sizeof s_st);
    s_wb_owner = WORKBUF_OWNER_NONE;
    ovl_heap_reset();
    return codec_mp3.open(&s_st, path);
}

static int ovl_mp3_decode(void *st, int32_t *pcm, int max_frames)
{
    (void)st;
    return codec_mp3.decode(&s_st, pcm, max_frames);
}

static int ovl_mp3_seek(void *st, long ms)
{
    (void)st;
    return codec_mp3.seek(&s_st, ms);
}

static long ovl_mp3_duration(void *st)
{
    (void)st;
    return codec_mp3.duration_ms(&s_st);
}

static void ovl_mp3_close(void *st)
{
    (void)st;
    codec_mp3.close(&s_st);
}

static int ovl_mp3_format(void *st, codec_format_t *f)
{
    (void)st;
    return codec_mp3.format(&s_st, f);
}

static int ovl_mp3_gapless(void *st, codec_gapless_t *g)
{
    (void)st;
    return codec_mp3.gapless(&s_st, g);
}

const codec_t ovl_codec = {
    "mp3", "mp3",
    ovl_mp3_open, ovl_mp3_decode, ovl_mp3_seek, ovl_mp3_duration, ovl_mp3_close,
    16,
    ovl_mp3_format, ovl_mp3_gapless, 0, 0
};
