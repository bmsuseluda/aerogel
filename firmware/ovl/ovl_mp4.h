/*
 * ovl_mp4.h -- codec_t shell shared by the MP4-based overlays (ALAC, AAC):
 * demuxes with player/mp4_lite.c and hands each packet to a packet decoder.
 */
#ifndef RECHORD_OVL_MP4_H
#define RECHORD_OVL_MP4_H

#include <stdint.h>
#include "mp4_lite.h"

typedef struct
{
    uint32_t codec;                       /* MP4_ALAC / MP4_MP4A            */
    /* Set up from the track (m->cfg etc.). Fill *max_frames (per packet),
     * *max_packet (bytes) and *bits. 0 = ok. Allocate with ovl_malloc. */
    int (*init)(const mp4_t *m, uint32_t *max_frames, uint32_t *max_packet,
                int *bits, int *rate, int *channels);
    /* Decode one packet into pcm (max_frames * channels int32). Frames
     * produced (>= 0), < 0 on error. */
    int (*decode)(const uint8_t *pkt, uint32_t len, int32_t *pcm);
    /* After a seek (decoder history must be dropped). May be NULL. */
    void (*reset)(void);
    /* Frames decoded and dropped before a seek target, so an overlapped
     * transform (AAC's MDCT) has its history back. 0 for ALAC. */
    uint32_t preroll;
} ovl_pktdec_t;

/* The packet decoder of this overlay (alac / aac). */
extern const ovl_pktdec_t ovl_pktdec;

#endif /* RECHORD_OVL_MP4_H */
