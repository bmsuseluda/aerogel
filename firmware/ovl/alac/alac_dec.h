/*
 * alac_dec.h -- ALAC packet decoder (see alac_dec.c). Mono / stereo,
 * 16/20/24/32-bit, output interleaved int32 left-justified.
 */
#ifndef RECHORD_ALAC_DEC_H
#define RECHORD_ALAC_DEC_H

#include <stdint.h>

#define ALAC_MAX_FRAME 16384u

typedef struct
{
    uint32_t frame_length, max_frame_bytes, sample_rate;
    uint8_t  bit_depth, pb, mb, kb, channels;
    uint16_t max_run;
    /* work buffers, frame_length entries each (caller allocates) */
    int32_t  *mix_u, *mix_v, *pred;
    uint16_t *shift_buf;           /* 2 * frame_length */
} alac_t;

/* Parse the magic cookie (ALACSpecificConfig). 0 = ok. */
int alac_init(alac_t *a, const uint8_t *cookie, uint32_t len);

/* Decode one packet into pcm (frame_length * channels int32).
 * Returns frames decoded (> 0) or -1. */
int alac_decode(alac_t *a, const uint8_t *pkt, uint32_t len, int32_t *pcm);

#endif /* RECHORD_ALAC_DEC_H */
