/*
 * ovl_rt.h -- runtime shared by every Core B codec overlay: the services the
 * resident image lends (file ring), a small heap over the rest of the
 * overlay region, and the codec registration macro.
 *
 * Host builds (tests/) compile the same codec sources with OVL_HOST defined;
 * ovl_host.c then provides these functions over stdio and the C library.
 */
#ifndef RECHORD_OVL_RT_H
#define RECHORD_OVL_RT_H

#include <stddef.h>
#include <stdint.h>
#include "codec.h"
#include "codec_io.h"
#include "ovl_abi.h"

/* File ring of the current track (resident cio over the A->B ring). */
codec_io_t *ovl_io_open(void);
void ovl_io_close(codec_io_t *io);

/* Heap: first-fit with coalescing over [end of .bss, end of region).
 * ovl_heap_reset() drops every block (call at codec open). */
void ovl_heap_reset(void);
size_t ovl_heap_free_bytes(void);
void *ovl_malloc(size_t n);
void *ovl_calloc(size_t n, size_t m);
void *ovl_realloc(void *p, size_t n);
void ovl_free(void *p);

/* Read exactly n bytes; 0 on success, -1 on short read / error. */
int ovl_read_exact(codec_io_t *io, void *buf, long n);

/* Big-endian helpers. */
static inline uint32_t ovl_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static inline uint16_t ovl_be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}
static inline uint32_t ovl_le32(const uint8_t *p)
{
    return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

/* The overlay's codec descriptor (one per overlay, defined by the codec). */
extern const codec_t ovl_codec;
#endif /* RECHORD_OVL_RT_H */
