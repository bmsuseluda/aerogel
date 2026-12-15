/*
 * ovl_host.c -- run a codec overlay's codec_t on the host (tests).
 *
 *   ovl_host IN OUT.raw [seek_ms]
 *
 * Opens IN through a stdio codec_io (standing in for Core B's file ring),
 * prints the format, decodes everything as interleaved int32 (the target's
 * left-justified layout) to OUT.raw. With seek_ms, seeks there first.
 * Compile with -DOVL_HOST together with the overlay's sources.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ovl_rt.h"

uint8_t ovl_host_heap[OVL_BYTES];
size_t ovl_host_heap_bytes = OVL_BYTES - 16384;   /* leave room like the target */

static FILE *s_f;
static const char *s_path;

static long h_read(void *c, void *b, long n) { (void)c; return (long)fread(b, 1, (size_t)n, s_f); }
static long h_seek(void *c, long o) { (void)c; return fseek(s_f, o, SEEK_SET) == 0 ? o : -1; }
static long h_tell(void *c) { (void)c; return ftell(s_f); }
static long h_size(void *c)
{
    long p = ftell(s_f), n;

    (void)c;
    fseek(s_f, 0, SEEK_END);
    n = ftell(s_f);
    fseek(s_f, p, SEEK_SET);
    return n;
}
static void h_close(void *c) { (void)c; }

static codec_io_t s_io = { 0, h_read, h_seek, h_tell, h_size, h_close };
long g_seeks;

codec_io_t *ovl_io_open(void)
{
    s_f = fopen(s_path, "rb");
    return s_f ? &s_io : 0;
}

void ovl_io_close(codec_io_t *io)
{
    (void)io;
    if (s_f)
        fclose(s_f);
    s_f = 0;
}

int main(int argc, char **argv)
{
    static int32_t pcm[4096 * 2];
    codec_format_t f;
    FILE *o;
    long total = 0;
    int n;

    if (argc < 3)
        return 2;
    s_path = argv[1];
    if (getenv("OVL_HEAP"))                  /* try a smaller heap */
        ovl_host_heap_bytes = (size_t)atol(getenv("OVL_HEAP"));
    ovl_heap_reset();
    n = ovl_codec.open(0, s_path);
    if (n != 0) {
        printf("open failed %d\n", n);
        return 1;
    }
    ovl_codec.format(0, &f);
    printf("rate %d ch %d bits %d total %ld dur %ld ms heap free %lu\n", f.sample_rate,
           f.channels, f.bits, f.total_samples, ovl_codec.duration_ms(0),
           (unsigned long)ovl_heap_free_bytes());
    if (argc > 3 && ovl_codec.seek(0, atol(argv[3])) != 0) {
        printf("seek failed\n");
        return 1;
    }
    o = fopen(argv[2], "wb");
    while ((n = ovl_codec.decode(0, pcm, 1024)) > 0) {
        fwrite(pcm, sizeof(int32_t) * (size_t)f.channels, (size_t)n, o);
        total += n;
    }
    fclose(o);
    {
        extern size_t ovl_heap_low;

        printf("heap low-water free %lu of %lu\n", (unsigned long)ovl_heap_low,
               (unsigned long)ovl_host_heap_bytes);
    }
    ovl_codec.close(0);
    printf("decoded %ld frames, last rc %d\n", total, n);
    return n < 0;
}
