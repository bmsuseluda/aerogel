/*
 * png_host.c -- run ovl_png.c on the host: decode a PNG at a file offset and
 * write the 112x112 RGB565 thumbnail as raw little-endian words.
 *
 *   png_host <file> <offset> <out.raw>      exit 0 = decoded, else ART_ERR_*
 *
 * Built with -DOVL_HOST; png_check.py drives it and compares the output
 * with a Pillow reference.
 */
#include <stdio.h>
#include <stdlib.h>

#include "ovl_abi.h"

int png_decode(codec_io_t *io, long off);
const uint16_t *png_pixels(void);
uint32_t png_width(void);
uint32_t png_height(void);

static long f_read(void *ctx, void *buf, long len)
{
    /* Short reads like the file ring: at most 1500 bytes per call. */
    if (len > 1500)
        len = 1500;
    return (long)fread(buf, 1, (size_t)len, (FILE *)ctx);
}

static long f_seek(void *ctx, long off)
{
    return fseek((FILE *)ctx, off, SEEK_SET) == 0 ? off : -1;
}

int main(int argc, char **argv)
{
    codec_io_t io = { 0 };
    FILE *f, *o;
    int rc;

    if (argc != 4)
        return 100;
    f = fopen(argv[1], "rb");
    if (f == 0)
        return 101;
    io.ctx = f;
    io.read = f_read;
    io.seek = f_seek;
    rc = png_decode(&io, strtol(argv[2], 0, 0));
    fclose(f);
    printf("%ux%u rc %d\n", (unsigned)png_width(), (unsigned)png_height(), rc);
    if (rc != 0)
        return rc;
    o = fopen(argv[3], "wb");
    if (o == 0)
        return 102;
    fwrite(png_pixels(), 2, OVL_ART_SIDE * OVL_ART_SIDE, o);
    fclose(o);
    return 0;
}
