/*
 * ogg_slim.c -- see ogg_slim.h.
 *
 * Layout handled (what libvorbis / ffmpeg / every common muxer write):
 *   page 0      BOS, the identification header alone;
 *   pages 1..k  the comment packet, starting on page 1 and ending in
 *               segment e of page k; the rest of page k (maybe nothing)
 *               starts the setup header.
 * Rewritten as:
 *   page 1      a 16-byte empty comment packet (+ page k's rest if k == 1);
 *   pages 2..k-1  empty pages (no segments, made up as they are read), so
 *               sequence numbers still run;
 *   page k      page k's rest (the setup header's start), not "continued".
 * All pages keep their serial, sequence number and granule; CRCs are new.
 */
#include "ogg_slim.h"

#include <string.h>

#define SLIM_MIN_COMMENT 4096        /* smaller comments pass through */

/* An empty Vorbis comment header: type 3, "vorbis", vendor "", 0 comments,
 * framing bit. */
static const uint8_t k_empty_comment[16] = {
    3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1
};

static uint32_t ogg_crc(uint32_t crc, const uint8_t *p, long n)
{
    while (n-- > 0) {
        int i;

        crc ^= (uint32_t)*p++ << 24;
        for (i = 0; i < 8; i++)
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
    }
    return crc;
}

static int io_at(codec_io_t *io, long off)
{
    if (io->tell(io->ctx) == off)
        return 0;
    return io->seek(io->ctx, off) == off ? 0 : -1;
}

static int io_get(codec_io_t *io, long off, void *buf, long n)
{
    uint8_t *d = (uint8_t *)buf;

    if (io_at(io, off) != 0)
        return -1;
    while (n > 0) {
        long r = io->read(io->ctx, d, n);

        if (r <= 0)
            return -1;
        d += r;
        n -= r;
    }
    return 0;
}

/* CRC of n file bytes at off, continuing crc. */
static int crc_file(codec_io_t *io, long off, long n, uint32_t *crc)
{
    uint8_t b[256];

    while (n > 0) {
        long k = n < (long)sizeof b ? n : (long)sizeof b;

        if (io_get(io, off, b, k) != 0)
            return -1;
        *crc = ogg_crc(*crc, b, k);
        off += k;
        n -= k;
    }
    return 0;
}

typedef struct
{
    uint8_t  h[27];
    uint8_t  lace[255];
    long     off, body, end;         /* page start, body start, page end */
} rpage_t;

static int read_page(codec_io_t *io, long off, long size, rpage_t *p)
{
    long n = 0;
    int i;

    if (off + 27 > size || io_get(io, off, p->h, 27) != 0)
        return -1;
    if (memcmp(p->h, "OggS", 4) != 0 || p->h[4] != 0)
        return -1;
    if (io_get(io, off + 27, p->lace, p->h[26]) != 0)
        return -1;
    for (i = 0; i < p->h[26]; i++)
        n += p->lace[i];
    p->off = off;
    p->body = off + 27 + p->h[26];
    p->end = p->body + n;
    return p->end <= size ? 0 : -1;
}

static void add_region(slim_t *s, long len, long src, int kind)
{
    slim_region_t *r = &s->reg[s->nreg];
    long voff = s->nreg ? s->reg[s->nreg - 1].voff + s->reg[s->nreg - 1].len : 0;

    if (len <= 0)
        return;
    r->voff = voff;
    r->len = len;
    r->src = src;
    r->kind = (uint8_t)kind;
    s->nreg++;
}

/* Build a page header in mem[] for page `orig` with the given flags and
 * lacing, and its CRC over the body: `pre` (mem bytes, may be 0) then
 * `rest_len` file bytes at rest_off. Returns the header's mem offset. */
static long synth_page(slim_t *s, const rpage_t *orig, uint8_t flags,
                       const uint8_t *lace, int nseg,
                       const uint8_t *pre, long pre_len, long rest_off, long rest_len,
                       int *err)
{
    uint8_t *h = s->mem + s->mem_used;
    uint32_t crc;
    long at = (long)s->mem_used;

    memcpy(h, orig->h, 27);
    h[5] = flags;
    h[22] = h[23] = h[24] = h[25] = 0;
    h[26] = (uint8_t)nseg;
    memcpy(h + 27, lace, (size_t)nseg);
    s->mem_used += 27u + (uint32_t)nseg;
    crc = ogg_crc(0, h, 27 + nseg);
    if (pre_len)
        crc = ogg_crc(crc, pre, pre_len);
    if (rest_len && crc_file(s->io, rest_off, rest_len, &crc) != 0)
        *err = 1;
    h[22] = (uint8_t)crc;
    h[23] = (uint8_t)(crc >> 8);
    h[24] = (uint8_t)(crc >> 16);
    h[25] = (uint8_t)(crc >> 24);
    return at;
}

static void pass_through(slim_t *s, long size)
{
    s->nreg = 0;
    s->mem_used = 0;
    add_region(s, size, 0, SLIM_FILE);
    s->size = size;
}

int slim_init(slim_t *s, codec_io_t *io, long *slimmed)
{
    rpage_t p0, pk;
    long size, comment = 0, rest_off = 0, rest_len = 0;
    long o1, off;
    uint32_t serial;
    int k = 0, e = -1, i, err = 0, rest_nseg = 0;
    uint8_t rest_lace[255];

    memset(s, 0, sizeof *s);
    s->io = io;
    size = io->size(io->ctx);
    if (size < 0)
        return -1;
    *slimmed = 0;
    pass_through(s, size);

    /* page 0: BOS, exactly the identification header */
    if (read_page(io, 0, size, &p0) != 0 || !(p0.h[5] & 2) || p0.h[26] != 1 ||
        p0.lace[0] == 255)
        return 0;
    serial = (uint32_t)p0.h[14] | (uint32_t)p0.h[15] << 8 |
             (uint32_t)p0.h[16] << 16 | (uint32_t)p0.h[17] << 24;
    o1 = p0.end;

    /* pages 1..k: find where the comment packet ends */
    for (off = o1; e < 0; off = pk.end) {
        uint32_t ser;

        if (++k > SLIM_MAX_PAGES || read_page(io, off, size, &pk) != 0)
            return 0;
        ser = (uint32_t)pk.h[14] | (uint32_t)pk.h[15] << 8 |
              (uint32_t)pk.h[16] << 16 | (uint32_t)pk.h[17] << 24;
        if (ser != serial || ((pk.h[5] & 1) != 0) != (k > 1))
            return 0;                  /* interleaved / odd: leave it */
        for (i = 0; i < pk.h[26]; i++) {
            comment += pk.lace[i];
            if (pk.lace[i] < 255) {
                e = i;
                break;
            }
        }
    }
    if (comment < SLIM_MIN_COMMENT)
        return 0;

    /* rest of page k */
    rest_off = pk.body;
    for (i = 0; i <= e; i++)
        rest_off += pk.lace[i];
    for (i = e + 1; i < pk.h[26]; i++) {
        rest_lace[rest_nseg++] = pk.lace[i];
        rest_len += pk.lace[i];
    }

    /* map: page 0 as is, synthesized pages 1..k, the rest shifted */
    s->nreg = 0;
    memcpy(s->serial, p0.h + 14, 4);
    add_region(s, o1, 0, SLIM_FILE);
    {
        rpage_t p1;
        uint8_t lace[256];
        long body_mem, hdr;
        int n = 0;

        if (read_page(io, o1, size, &p1) != 0)
            return 0;
        body_mem = (long)s->mem_used;
        memcpy(s->mem + s->mem_used, k_empty_comment, sizeof k_empty_comment);
        s->mem_used += sizeof k_empty_comment;

        /* page 1: the empty comment (+ the setup's start if k == 1) */
        lace[n++] = (uint8_t)sizeof k_empty_comment;
        if (k == 1) {
            memcpy(lace + n, rest_lace, (size_t)rest_nseg);
            n += rest_nseg;
        }
        memset(p1.h + 6, 0, 8);                 /* a header ends here: 0 */
        hdr = synth_page(s, &p1, (uint8_t)(p1.h[5] & ~1u), lace, n,
                         k_empty_comment, (long)sizeof k_empty_comment,
                         rest_off, k == 1 ? rest_len : 0, &err);
        if (err)
            return -1;
        add_region(s, 27 + n, hdr, SLIM_MEM);
        add_region(s, (long)sizeof k_empty_comment, body_mem, SLIM_MEM);
        if (k == 1) {
            add_region(s, rest_len, rest_off, SLIM_FILE);
        } else {
            uint32_t seq1 = (uint32_t)p1.h[18] | (uint32_t)p1.h[19] << 8 |
                            (uint32_t)p1.h[20] << 16 | (uint32_t)p1.h[21] << 24;

            /* pages 2..k-1 */
            add_region(s, 27L * (k - 2), (long)(seq1 + 1u), SLIM_EMPTY);
            /* page k: the setup's start */
            hdr = synth_page(s, &pk, (uint8_t)(pk.h[5] & ~1u), rest_lace, rest_nseg,
                             0, 0, rest_off, rest_len, &err);
            if (err)
                return -1;
            add_region(s, 27 + rest_nseg, hdr, SLIM_MEM);
            add_region(s, rest_len, rest_off, SLIM_FILE);
        }
    }
    add_region(s, size - pk.end, pk.end, SLIM_FILE);
    s->size = s->reg[s->nreg - 1].voff + s->reg[s->nreg - 1].len;
    *slimmed = comment;
    return 0;
}

long slim_read(slim_t *s, void *buf, long n)
{
    uint8_t *d = (uint8_t *)buf;
    long done = 0;
    int i = 0;

    while (n > 0 && s->pos < s->size) {
        const slim_region_t *r;
        long in, k;

        while (i < s->nreg && s->pos >= s->reg[i].voff + s->reg[i].len)
            i++;
        if (i >= s->nreg)
            break;
        r = &s->reg[i];
        in = s->pos - r->voff;
        k = r->len - in;
        if (k > n)
            k = n;
        if (r->kind == SLIM_MEM) {
            memcpy(d, s->mem + r->src + in, (size_t)k);
        } else if (r->kind == SLIM_EMPTY) {
            uint8_t h[27];
            uint32_t seq = (uint32_t)r->src + (uint32_t)(in / 27), crc;
            long b = in % 27;

            memcpy(h, "OggS", 4);
            h[4] = 0;
            h[5] = 0;                           /* fresh, no packet ends */
            memset(h + 6, 0xFF, 8);             /* granule -1            */
            memcpy(h + 14, s->serial, 4);
            h[18] = (uint8_t)seq;
            h[19] = (uint8_t)(seq >> 8);
            h[20] = (uint8_t)(seq >> 16);
            h[21] = (uint8_t)(seq >> 24);
            memset(h + 22, 0, 5);               /* crc, 0 segments       */
            crc = ogg_crc(0, h, 27);
            h[22] = (uint8_t)crc;
            h[23] = (uint8_t)(crc >> 8);
            h[24] = (uint8_t)(crc >> 16);
            h[25] = (uint8_t)(crc >> 24);
            if (k > 27 - b)
                k = 27 - b;
            memcpy(d, h + b, (size_t)k);
        } else {
            long got;

            if (io_at(s->io, r->src + in) != 0)
                return done ? done : -1;
            got = s->io->read(s->io->ctx, d, k);
            if (got <= 0)
                return done ? done : got;
            k = got;
        }
        d += k;
        done += k;
        n -= k;
        s->pos += k;
    }
    return done;
}

int slim_seek(slim_t *s, long off)
{
    if (off < 0 || off > s->size)
        return -1;
    s->pos = off;
    return 0;
}

long slim_tell(const slim_t *s)
{
    return s->pos;
}

long slim_size(const slim_t *s)
{
    return s->size;
}
