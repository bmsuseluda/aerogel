/*
 * art_embed.h — cover art read from the track itself (FLAC PICTURE, JPEG),
 * decoded on the device. Takes precedence over ARTPACK.BIN.
 */
#ifndef RECHORD_SERVICES_ART_EMBED_H
#define RECHORD_SERVICES_ART_EMBED_H

#include <stdint.h>

#define ART_EMBED_SIDE 112

/* Decode the embedded cover of `path`: 0 = ok, < 0 = none / unsupported. */
int art_embed_load(const char *path);
void art_embed_clear(void);
int art_embed_ok(void);
/* ART_EMBED_SIDE x ART_EMBED_SIDE RGB565 rows, or NULL when none. */
const uint16_t *art_embed_pixels(void);

#endif /* RECHORD_SERVICES_ART_EMBED_H */
