/*
 * ovl_alac.c -- ALAC packet decoder for the MP4 overlay shell.
 */
#include "../ovl_mp4.h"
#include "../ovl_rt.h"
#include "alac_dec.h"

static alac_t A;

static int alac_pk_init(const mp4_t *m, uint32_t *max_frames, uint32_t *max_packet,
                        int *bits, int *rate, int *channels)
{
    uint32_t n;

    if (alac_init(&A, m->cfg, m->cfg_len) != 0)
        return CODEC_ERR_UNSUPPORTED;
    n = A.frame_length;
    A.mix_u = (int32_t *)ovl_malloc(n * 4u);
    A.mix_v = (int32_t *)ovl_malloc(n * 4u);
    A.pred = (int32_t *)ovl_malloc(n * 4u);
    A.shift_buf = (uint16_t *)A.pred;       /* Apple shares these two */
    if (A.mix_u == 0 || A.mix_v == 0 || A.pred == 0)
        return CODEC_ERR_UNSUPPORTED;
    *max_frames = n;
    /* worst case: escape (uncompressed) frame + headers */
    *max_packet = n * A.channels * ((A.bit_depth + 7u) / 8u) + 64u;
    if (A.max_frame_bytes > *max_packet && A.max_frame_bytes < 2u * *max_packet)
        *max_packet = A.max_frame_bytes;
    *bits = A.bit_depth == 20 ? 24 : A.bit_depth;
    *rate = (int)A.sample_rate;
    *channels = A.channels;
    return 0;
}

static int alac_pk_decode(const uint8_t *pkt, uint32_t len, int32_t *pcm)
{
    return alac_decode(&A, pkt, len, pcm);
}

const ovl_pktdec_t ovl_pktdec = { MP4_ALAC, alac_pk_init, alac_pk_decode, 0 };
