/* probe_host.c -- run the AP probe codecs (m4a.c, ogg.c) on the host.
 * usage: probe_host FILE...   (build: see ovl/tests/README or the test script) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "codec.h"
#include "codec_io.h"

typedef struct { codec_io_t io; FILE *f; } hio_t;
static long r_(void *c, void *b, long n) { return (long)fread(b, 1, (size_t)n, ((hio_t *)c)->f); }
static long s_(void *c, long o) { return fseek(((hio_t *)c)->f, o, SEEK_SET) == 0 ? o : -1; }
static long t_(void *c) { return ftell(((hio_t *)c)->f); }
static long z_(void *c) { FILE *f = ((hio_t *)c)->f; long p = ftell(f), n; fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, p, SEEK_SET); return n; }
static void c_(void *c) { fclose(((hio_t *)c)->f); free(c); }
codec_io_t *cio_open(const char *p)
{
    hio_t *h = calloc(1, sizeof *h);
    h->f = fopen(p, "rb");
    if (!h->f) { free(h); return 0; }
    h->io = (codec_io_t){ h, r_, s_, t_, z_, c_ };
    return &h->io;
}
void cio_close(codec_io_t *io) { if (io) io->close(io->ctx); }
long cio_read(codec_io_t *io, void *b, long n) { return io ? io->read(io->ctx, b, n) : -1; }
long cio_seek(codec_io_t *io, long o) { return io ? io->seek(io->ctx, o) : -1; }
long cio_tell(codec_io_t *io) { return io ? io->tell(io->ctx) : -1; }
long cio_size(codec_io_t *io) { return io ? io->size(io->ctx) : -1; }

extern const codec_t codec_m4a, codec_ogg;

int main(int argc, char **argv)
{
    static unsigned char st[PLAYER_CODEC_STATE_MAX] __attribute__((aligned(8)));
    for (int i = 1; i < argc; i++) {
        const char *e = strrchr(argv[i], '.');
        const codec_t *c = (e && !strcmp(e, ".m4a")) ? &codec_m4a : &codec_ogg;
        codec_format_t f; codec_meta_t m; int rc;
        memset(st, 0, sizeof st);
        rc = c->open(st, argv[i]);
        if (rc) { printf("%s: open %d\n", argv[i], rc); continue; }
        c->format(st, &f);
        memset(&m, 0, sizeof m);
        c->meta(st, &m);
        printf("%s: %d Hz %d ch %d b, b_codec %d, total %ld, %ld ms | '%s' / '%s' / '%s' y%d t%d\n",
               argv[i], f.sample_rate, f.channels, f.bits, f.b_codec, f.total_samples,
               c->duration_ms(st), m.title, m.artist, m.album, m.year, m.track);
        c->close(st);
    }
    return 0;
}
