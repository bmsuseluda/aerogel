/*
 * ogg_slim.h -- present an Ogg Vorbis file to Tremor with its comment
 * header replaced by an empty one.
 *
 * Embedded cover art makes the comment packet tens or hundreds of KiB, and
 * Tremor must hold a whole header packet in memory; the overlay heap cannot.
 * Core B does not need the tags (the AP reads them), so the pages that carry
 * the comment are rewritten -- same sequence numbers, new CRCs, the setup
 * header kept -- and every later byte is passed through at a fixed offset
 * shift. Files whose comment is small, or whose layout is unusual, are
 * passed through untouched.
 */
#ifndef RECHORD_OGG_SLIM_H
#define RECHORD_OGG_SLIM_H

#include <stdint.h>
#include "codec_io.h"

#define SLIM_MAX_PAGES   8192        /* comment pages handled (sanity)    */
#define SLIM_MAX_REGIONS 8
#define SLIM_MEM_BYTES   (2 * 284 + 16)

#define SLIM_FILE  0
#define SLIM_MEM   1
#define SLIM_EMPTY 2                 /* run of empty pages, from seq src  */

typedef struct
{
    long    voff, len;
    long    src;                     /* file offset / mem[] offset / seq  */
    uint8_t kind;                    /* SLIM_FILE, SLIM_MEM, SLIM_EMPTY   */
} slim_region_t;

typedef struct
{
    codec_io_t   *io;
    long          size;              /* virtual size                      */
    long          pos;               /* virtual position                  */
    int           nreg;
    uint8_t       serial[4];         /* for the empty pages               */
    slim_region_t reg[SLIM_MAX_REGIONS];
    uint32_t      mem_used;
    uint8_t       mem[SLIM_MEM_BYTES];
} slim_t;

/* Scan the headers and build the map. 0 = ok (rewritten or pass-through),
 * < 0 = I/O error. *slimmed is set to the comment bytes removed. */
int  slim_init(slim_t *s, codec_io_t *io, long *slimmed);
long slim_read(slim_t *s, void *buf, long n);
int  slim_seek(slim_t *s, long off);       /* 0 = ok */
long slim_tell(const slim_t *s);
long slim_size(const slim_t *s);

#endif /* RECHORD_OGG_SLIM_H */
