/*
 * codec_wav.c — WAV/RIFF PCM decoder, written by ReChord (reference codec).
 *
 * This is the codec that proves the whole pipeline from .c source: file ->
 * codec_io -> codec_t -> int16 PCM -> ring buffer -> B core. It is a full
 * implementation of the RIFF/WAVE subset we support, not a stub.
 *
 * Supported subset (deliberately strict — anything else is rejected so the
 * user gets a clean "unsupported" instead of garbage audio):
 *   - container : RIFF/WAVE, little-endian fields (both target cores are
 *                 little-endian, so raw PCM copies are byte-exact)
 *   - format    : WAVE_FORMAT_PCM (1) and WAVE_FORMAT_EXTENSIBLE (0xFFFE)
 *                 whose sub-format is PCM; no float (3)
 *   - sample fmt: 8 (unsigned), 16, 24 and 32 bits per sample, left-justified
 *                 to the int32 pipeline format
 *   - channels  : 1 (mono) or 2 (stereo), interleaved
 *   - any sample rate (reported via format(); the player forwards it to
 *     the sink — "sample-rate reporting")
 *   - chunks    : "fmt " and "data" are consumed, everything else is
 *     skipped with correct even-size padding (JUNK/LIST/... safe)
 *
 * Not handled (open item, see docs/rewrite/player.md): streamed WAVs with
 * data size 0xFFFFFFFF (clamped to file size instead), float PCM,
 * RIFF big-endian (RIFX).
 */
#include <stdint.h>

#include "codec.h"
#include "codec_io.h"

/* Stack staging for one decode chunk (frames); the s16 source is widened to
 * the int32 pipeline format in place, so no source-width static buffer. */
#define WAV_STAGE_FRAMES 64

typedef struct
{
    codec_io_t *io;
    long        data_off;      /* absolute file offset of PCM data        */
    long        data_size;     /* PCM payload bytes (clamped to file)     */
    long        frame;         /* next frame index within the data chunk  */
    long        total_frames;
    long        sample_rate;
    int         channels;
    int         bits;          /* container bits: 8/16/24/32              */
    int         bytes;         /* bits / 8                                */
    int         block_align;   /* bytes per frame = channels * bytes      */
    int         big;           /* AIFF: big-endian samples (8-bit signed)  */
} wav_state_t;

static uint32_t rd_u32le(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static uint16_t rd_u16le(const uint8_t *b)
{
    return (uint16_t)((uint32_t)b[0] | ((uint32_t)b[1] << 8));
}

static int tag_eq(const uint8_t *b, const char *s)
{
    return b[0] == (uint8_t)s[0] && b[1] == (uint8_t)s[1] &&
           b[2] == (uint8_t)s[2] && b[3] == (uint8_t)s[3];
}

/* Read exactly `len` bytes unless EOF/error. Returns bytes read (>= 0) or
 * -1 on I/O error. A short result means end of file. */
static long read_fully(codec_io_t *io, uint8_t *buf, long len)
{
    long got = 0;

    while (got < len) {
        long n = cio_read(io, buf + got, len - got);
        if (n < 0)
            return -1;
        if (n == 0)
            break;
        got += n;
    }
    return got;
}

static uint32_t rd_u32be(const uint8_t *b)
{
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8) | (uint32_t)b[3];
}

/* AIFF / AIFC (uncompressed "NONE" big-endian, or "sowt" little-endian):
 * FORM <size> AIFF|AIFC, then COMM (channels u16, frames u32, bits u16,
 * rate as an 80-bit IEEE extended) and SSND (offset u32, block u32, data). */
static int aiff_open(wav_state_t *st, int aifc, long file_size)
{
    uint8_t ch[8], comm[24];
    int have_comm = 0, have_data = 0;
    long i;

    for (i = 0; i < 1024 && !(have_comm && have_data); i++) {
        uint32_t csize;
        long body;

        if (read_fully(st->io, ch, 8) != 8)
            break;
        csize = rd_u32be(ch + 4);
        body = cio_tell(st->io);
        if (body < 0 || csize > 0x7FFFFFFFu)
            return CODEC_ERR_FORMAT;
        if (tag_eq(ch, "COMM")) {
            long want = csize < sizeof comm ? (long)csize : (long)sizeof comm;
            unsigned channels, bits, e;
            uint32_t hi, lo;
            int shift;

            if (csize < 18 || read_fully(st->io, comm, want) != want)
                return CODEC_ERR_FORMAT;
            channels = (unsigned)comm[0] << 8 | comm[1];
            bits = (unsigned)comm[6] << 8 | comm[7];
            e = ((unsigned)comm[8] << 8 | comm[9]) & 0x7FFFu;
            hi = rd_u32be(comm + 10);
            lo = rd_u32be(comm + 14);
            shift = 16383 + 31 - (int)e;          /* integer part of mantissa */
            st->sample_rate = (shift < 0 || shift > 31) ? 0 : (long)(hi >> shift);
            (void)lo;
            st->big = 1;
            if (aifc) {
                if (csize < 22)
                    return CODEC_ERR_FORMAT;
                if (tag_eq(comm + 18, "sowt"))
                    st->big = 0;
                else if (!tag_eq(comm + 18, "NONE"))
                    return CODEC_ERR_UNSUPPORTED;  /* compressed/float AIFC */
            }
            if (bits != 8 && bits != 16 && bits != 24 && bits != 32)
                return CODEC_ERR_UNSUPPORTED;
            if (channels != 1 && channels != 2)
                return CODEC_ERR_UNSUPPORTED;
            if (st->sample_rate <= 0 || st->sample_rate > 192000)
                return CODEC_ERR_UNSUPPORTED;
            st->channels = (int)channels;
            st->bits = (int)bits;
            st->bytes = (int)bits / 8;
            st->block_align = (int)channels * st->bytes;
            have_comm = 1;
        } else if (tag_eq(ch, "SSND")) {
            uint8_t ss[8];
            long dsz;

            if (csize < 8 || read_fully(st->io, ss, 8) != 8)
                return CODEC_ERR_FORMAT;
            st->data_off = body + 8 + (long)rd_u32be(ss);
            dsz = (long)csize - 8 - (long)rd_u32be(ss);
            if (file_size >= 0 && dsz > file_size - st->data_off)
                dsz = file_size - st->data_off;
            st->data_size = dsz < 0 ? 0 : dsz;
            have_data = 1;
        }
        if (cio_seek(st->io, body + (long)csize + (long)(csize & 1u)) < 0)
            break;
    }
    if (!have_comm || !have_data)
        return CODEC_ERR_FORMAT;
    st->total_frames = st->data_size / st->block_align;
    st->frame = 0;
    if (cio_seek(st->io, st->data_off) < 0)
        return CODEC_ERR_IO;
    return CODEC_OK;
}

static int wav_open(void *vst, const char *path)
{
    wav_state_t *st = (wav_state_t *)vst;
    uint8_t hdr[12] = { 0 };
    uint8_t chdr[8];
    uint8_t fmt[40];
    int have_fmt = 0, have_data = 0;
    long file_size;
    long i;

    if (st == 0 || path == 0)
        return CODEC_ERR_STATE;

    st->io = cio_open(path);
    if (st->io == 0)
        return CODEC_ERR_IO;

    file_size = cio_size(st->io);

    if (read_fully(st->io, hdr, 12) == 12 && tag_eq(hdr, "FORM") &&
        (tag_eq(hdr + 8, "AIFF") || tag_eq(hdr + 8, "AIFC"))) {
        int rc = aiff_open(st, tag_eq(hdr + 8, "AIFC"), file_size);

        if (rc != CODEC_OK) {
            cio_close(st->io);
            st->io = 0;
        }
        return rc;
    }
    /* RIFF header: "RIFF" <size u32> "WAVE" */
    if (!tag_eq(hdr, "RIFF") ||
        !tag_eq(hdr, "RIFF") || !tag_eq(hdr + 8, "WAVE")) {
        cio_close(st->io);
        st->io = 0;
        return CODEC_ERR_FORMAT;
    }

    /* Walk the chunk list. fmt may legally come after data, so keep going
     * until both are seen or the file ends. */
    for (i = 0; i < 1024; i++) {   /* sanity bound on chunk count */
        uint32_t csize;
        long next;

        if (read_fully(st->io, chdr, 8) != 8)
            break;
        csize = rd_u32le(chdr + 4);

        if (tag_eq(chdr, "fmt ")) {
            long want = (csize > (uint32_t)sizeof(fmt))
                        ? (long)sizeof(fmt) : (long)csize;
            if (csize < 16 || read_fully(st->io, fmt, want) != want)
                goto bad_format;
            /* Skip any remainder of the chunk (cbSize etc.) + pad. */
            next = (long)csize;
            if (next < want)
                goto bad_format;
            if (cio_seek(st->io, cio_tell(st->io) + (next - want) +
                         (next & 1)) < 0)
                goto io_error;
            {
                uint16_t audio_format = rd_u16le(fmt + 0);
                uint16_t channels     = rd_u16le(fmt + 2);
                uint32_t rate         = rd_u32le(fmt + 4);
                uint16_t block_align  = rd_u16le(fmt + 12);
                uint16_t bits         = rd_u16le(fmt + 14);

                /* WAVE_FORMAT_EXTENSIBLE: the real format is the first two
                 * bytes of the sub-format GUID (offset 24); everything else
                 * is the same PCM layout with wBitsPerSample as the container
                 * size (samples stay left-justified). */
                if (audio_format == 0xFFFE) {
                    if (csize < 40)
                        goto bad_format;
                    audio_format = rd_u16le(fmt + 24);
                }
                if (audio_format != 1)          /* PCM only; float rejected */
                    goto unsupported;
                if (bits != 8 && bits != 16 && bits != 24 && bits != 32)
                    goto unsupported;
                if (channels != 1 && channels != 2)
                    goto unsupported;
                if (rate == 0 || rate > 192000)
                    goto unsupported;
                if (block_align != 0 &&
                    block_align != (uint16_t)(channels * (bits / 8)))
                    goto bad_format;

                st->sample_rate = (long)rate;
                st->channels    = (int)channels;
                st->bits        = (int)bits;
                st->bytes       = (int)bits / 8;
                st->block_align = (int)channels * st->bytes;
            }
            have_fmt = 1;
        } else if (tag_eq(chdr, "data")) {
            long off = cio_tell(st->io);
            long dsz;
            if (off < 0)
                goto io_error;
            /* Streamed WAVs write 0xFFFFFFFF as size; clamp to what the
             * file actually holds (documented leniency). */
            dsz = (csize > 0x7FFFFFFFu) ? -1 : (long)csize;
            if (file_size >= 0 && (dsz < 0 || dsz > file_size - off))
                dsz = file_size - off;
            if (dsz < 0)
                dsz = 0;
            st->data_off = off;
            st->data_size = dsz;
            have_data = 1;
            if (have_fmt)
                break;   /* headers complete; wav_open seeks back below */
            /* fmt still pending: skip the payload (even-size pad). */
            {
                long skip = (csize > 0x7FFFFFFFu) ? dsz : (long)csize;
                if (cio_seek(st->io, off + skip + (skip & 1)) < 0)
                    goto io_error;
            }
        } else {
            /* Unknown chunk: skip with even-size padding. */
            next = (long)csize;
            if (cio_seek(st->io, cio_tell(st->io) + next + (next & 1)) < 0)
                goto io_error;
        }

        if (have_fmt && have_data)
            break;
    }

    if (!have_fmt || !have_data)
        goto bad_format;

    st->total_frames = st->data_size / st->block_align;
    st->frame = 0;
    if (cio_seek(st->io, st->data_off) < 0)
        goto io_error;
    return CODEC_OK;

unsupported:
    cio_close(st->io);
    st->io = 0;
    return CODEC_ERR_UNSUPPORTED;

bad_format:
    cio_close(st->io);
    st->io = 0;
    return CODEC_ERR_FORMAT;

io_error:
    cio_close(st->io);
    st->io = 0;
    return CODEC_ERR_IO;
}

/* One PCM frame sample (LE container) -> int32 left-justified pipeline. */
static int32_t wav_sample(const uint8_t *p, int bytes)
{
    switch (bytes) {
    case 1:                       /* 8-bit PCM is unsigned, 128 = zero    */
        return ((int32_t)p[0] - 128) << 24;
    case 2:
        return (int32_t)(int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8))
               << 16;
    case 3: {
        uint32_t u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                     ((uint32_t)p[2] << 16);
        if (u & 0x800000u)
            u |= 0xFF000000u;     /* sign-extend 24 -> 32                */
        return (int32_t)(u << 8);
    }
    default:
        return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
    }
}

static int wav_decode(void *vst, int32_t *pcm, int max_frames)
{
    wav_state_t *st = (wav_state_t *)vst;
    uint8_t stage[WAV_STAGE_FRAMES * 2 * 4];  /* stack staging (bss-neutral) */
    long remaining, want, produced = 0;

    if (st == 0 || st->io == 0 || pcm == 0)
        return CODEC_ERR_STATE;
    if (max_frames <= 0)
        return 0;

    remaining = st->total_frames - st->frame;
    if (remaining <= 0)
        return 0;                       /* end of stream */
    want = (max_frames < remaining) ? max_frames : remaining;

    while (produced < want) {
        long chunk = want - produced;
        long got_samples, frames_read, i;

        if (chunk > WAV_STAGE_FRAMES)
            chunk = WAV_STAGE_FRAMES;
        got_samples = read_fully(st->io, stage,
                                 chunk * (long)st->block_align);
        if (got_samples < 0)
            return CODEC_ERR_IO;
        frames_read = got_samples / st->block_align;   /* whole frames only */
        if (st->big) {                  /* AIFF: to the LE layout, 8-bit signed */
            long nb = frames_read * st->block_align, k;

            for (k = 0; k < nb; k += st->bytes) {
                uint8_t *q = stage + k, t;

                if (st->bytes == 1) {
                    q[0] ^= 0x80u;
                } else if (st->bytes == 2) {
                    t = q[0]; q[0] = q[1]; q[1] = t;
                } else if (st->bytes == 3) {
                    t = q[0]; q[0] = q[2]; q[2] = t;
                } else {
                    t = q[0]; q[0] = q[3]; q[3] = t;
                    t = q[1]; q[1] = q[2]; q[2] = t;
                }
            }
        }
        for (i = 0; i < frames_read * st->channels; i++)
            pcm[(produced * st->channels) + i] =
                wav_sample(stage + (long)i * st->bytes, st->bytes);
        produced += frames_read;
        st->frame += frames_read;
        if (frames_read < chunk)
            break;                      /* short read == end of file */
    }
    return (int)produced;
}

static int wav_seek(void *vst, long ms)
{
    wav_state_t *st = (wav_state_t *)vst;
    int64_t frame;

    if (st == 0 || st->io == 0)
        return CODEC_ERR_STATE;
    if (ms < 0)
        ms = 0;

    /* int64 math: ms * rate overflows 32-bit `long` on the target. */
    frame = ((int64_t)ms * (int64_t)st->sample_rate) / 1000;
    if (frame > (int64_t)st->total_frames)
        frame = (int64_t)st->total_frames;

    if (cio_seek(st->io, st->data_off + (long)frame * st->block_align) < 0)
        return CODEC_ERR_IO;

    st->frame = (long)frame;
    return CODEC_OK;
}

static long wav_duration_ms(void *vst)
{
    wav_state_t *st = (wav_state_t *)vst;

    if (st == 0 || st->sample_rate <= 0)
        return -1;
    return (long)(((int64_t)st->total_frames * 1000) /
                  (int64_t)st->sample_rate);
}

static void wav_close(void *vst)
{
    wav_state_t *st = (wav_state_t *)vst;

    if (st == 0 || st->io == 0)
        return;
    cio_close(st->io);
    st->io = 0;
}

static int wav_format(void *vst, codec_format_t *out)
{
    wav_state_t *st = (wav_state_t *)vst;

    if (st == 0 || out == 0)
        return CODEC_ERR_STATE;
    out->sample_rate = (int)st->sample_rate;
    out->channels    = st->channels;
    out->bits        = st->bits;
    out->total_samples = st->total_frames;
    return CODEC_OK;
}

/* AIFF shares every callback: wav_open sniffs FORM/RIFF. */
const codec_t codec_aiff =
{
    "aiff", "aiff",
    wav_open, wav_decode, wav_seek, wav_duration_ms, wav_close,
    (int)sizeof(wav_state_t),
    wav_format
};

const codec_t codec_aif =
{
    "aiff", "aif",
    wav_open, wav_decode, wav_seek, wav_duration_ms, wav_close,
    (int)sizeof(wav_state_t),
    wav_format
};

const codec_t codec_wav =
{
    "wav",
    "wav",
    wav_open,
    wav_decode,
    wav_seek,
    wav_duration_ms,
    wav_close,
    (int)sizeof(wav_state_t),
    wav_format
    /* No gapless/tags: plain WAV has no encoder-delay model and no
     * standard ReplayGain source (RG lives in Vorbis comments for
     * FLAC/Opus and ID3v2 TXXX for MP3 — see tags.c). NULL tags = the
     * player treats the track as untagged = neutral gain. */
};
