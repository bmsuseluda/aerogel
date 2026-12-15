/*
 * ovl_aac.c -- AAC-LC packet decoder (FAAD2, fixed point) for the MP4
 * overlay shell.
 *
 * Alignment: FAAD returns no samples for the first frame after open or a
 * reset (it is only half an MDCT overlap). That frame is emitted here as
 * silence instead, so output frame n is media sample n -- the same timeline
 * the edit list (elst) and ffmpeg use -- and the shell's trimming stays exact.
 * A seek decodes one packet early (preroll) so the overlap is rebuilt before
 * the target.
 */
#include "../ovl_mp4.h"
#include "../ovl_rt.h"
#include "neaacdec.h"

#include <string.h>

static NeAACDecHandle H;
static int s_channels;
static uint32_t s_frame_len;

static int aac_pk_init(const mp4_t *m, uint32_t *max_frames, uint32_t *max_packet,
                       int *bits, int *rate, int *channels)
{
    NeAACDecConfigurationPtr cfg;
    unsigned long sr = 0;
    unsigned char ch = 0;

    if (m->cfg_len < 2)
        return CODEC_ERR_FORMAT;
    if ((m->cfg[0] >> 3) != LC)                /* AAC-LC only (no HE/SBR/PS) */
        return CODEC_ERR_UNSUPPORTED;
    H = NeAACDecOpen();
    if (H == 0)
        return CODEC_ERR_UNSUPPORTED;
    cfg = NeAACDecGetCurrentConfiguration(H);
    cfg->outputFormat = FAAD_FMT_32BIT;        /* saturated, left-justified */
    cfg->downMatrix = 0;
    cfg->dontUpSampleImplicitSBR = 1;
    NeAACDecSetConfiguration(H, cfg);
    if (NeAACDecInit2(H, (unsigned char *)m->cfg, m->cfg_len, &sr, &ch) < 0)
        return CODEC_ERR_UNSUPPORTED;
    if (ch < 1 || ch > 2 || sr == 0)
        return CODEC_ERR_UNSUPPORTED;
    s_channels = ch;
    s_frame_len = 1024;
    *max_frames = s_frame_len;
    /* ISO 14496-3: at most 6144 bits per channel per raw_data_block */
    *max_packet = 768u * ch + 64u;
    *bits = 16;
    *rate = (int)sr;
    *channels = ch;
    return 0;
}

static int aac_pk_decode(const uint8_t *pkt, uint32_t len, int32_t *pcm)
{
    NeAACDecFrameInfo fi;
    void *out = pcm;

    memset(&fi, 0, sizeof fi);
    NeAACDecDecode2(H, &fi, (unsigned char *)pkt, len, &out,
                    s_frame_len * (uint32_t)s_channels * sizeof(int32_t));
    if (fi.error != 0) {
        /* A damaged frame: play silence for it rather than stop. */
        memset(pcm, 0, s_frame_len * (uint32_t)s_channels * sizeof(int32_t));
        return (int)s_frame_len;
    }
    if (fi.samples == 0) {                     /* first frame: overlap only */
        memset(pcm, 0, s_frame_len * (uint32_t)s_channels * sizeof(int32_t));
        return (int)s_frame_len;
    }
    if (fi.channels != s_channels)
        return CODEC_ERR_FORMAT;
    return (int)(fi.samples / (unsigned long)s_channels);
}

static void aac_pk_reset(void)
{
    /* frame 0: the next frame's output is dropped (see top) and its
     * overlap rebuilds the decoder's history. */
    NeAACDecPostSeekReset(H, 0);
}

const ovl_pktdec_t ovl_pktdec = { MP4_MP4A, aac_pk_init, aac_pk_decode, aac_pk_reset, 1024 };
