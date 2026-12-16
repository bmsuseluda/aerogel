/*
 * workbuf.h — one shared RAM region for the heavy, MUTUALLY-EXCLUSIVE users
 * that must NOT live in services/scratch (media index/query use that one and
 * can run WHILE a track plays).
 *
 * Owners here never overlap in time:
 *   - FLAC decode pool   (a whole FLAC frame must be buffered: window =
 *                         max_block * 4 bytes * channels, so the pool has to
 *                         hold an 8192-sample stereo block ~= 69.9 KiB)
 *   - mp3 working buffers (feed window + residual frame)
 *   - fw_update staging  (runs at boot, before playback/USB/index)
 *
 * The region is exactly the sum of the three statics it replaces, so the
 * .bss total is unchanged — it does NOT raise the 0x0304A000 ceiling
 * (DFIU R-8cd5fb0eb24a: union the mutually-exclusive big buffers instead of
 * raising the ceiling; FLAC pool / USB-MSC chunk / fw_update staging).
 *
 * Ownership is a single owner id (0 = free); claim returns NULL when taken.
 */
#ifndef RECHORD_WORKBUF_H
#define RECHORD_WORKBUF_H

/* 80896 = old FLAC pool 57344 + fw_update staging 16384 + mp3 buffers 7168.
 * The metadata-only AP never claims the FLAC pool (Core B decodes), so its
 * largest owner is fw_update's 2 x 8 KiB staging: 64.5 KiB less AP .bss.
 * Each owner static-asserts its own need against this size. */
#ifdef RECHORD_AP_METADATA_ONLY
#define WORKBUF_BYTES 16384u
#else
/* Core B: 152 KiB, enough for a 16384-sample stereo FLAC block (128 KiB
 * window) + drflac + a kept seektable (<= 16 KiB). See ipc_shared.h map. */
#define WORKBUF_BYTES 155648u
#endif

#define WORKBUF_OWNER_NONE  0u
#define WORKBUF_OWNER_FLAC  1u
#define WORKBUF_OWNER_MP3   2u
#define WORKBUF_OWNER_FWUPD 3u
#define WORKBUF_OWNER_DSD   4u
#define WORKBUF_OWNER_OVL   5u   /* Core B codec overlay (player/ovl_abi.h) */

/* Take the region for `owner` (the owner id, not NONE). Returns its base
 * address, or NULL when another owner holds it. Re-claiming by the current
 * owner returns the same base. */
void *workbuf_claim(unsigned owner);

/* Release the region (only the current owner can; anything else is ignored). */
void workbuf_release(unsigned owner);

#if defined(BOARD_AP30) && defined(RECHORD_AP_METADATA_ONLY)
/* AP30: the metadata-only AP's only owner is the MP3 probe (window +
 * residual, 7.2 KiB at the start; there is no fw_update on this board), so
 * the upper half is free for the cover decoder's state (jpeg_small.c). */
#define WORKBUF_UPPER_OFF   8192u
#define WORKBUF_UPPER_BYTES (WORKBUF_BYTES - WORKBUF_UPPER_OFF)
extern unsigned char workbuf_region[];
#endif

/* Current owner, WORKBUF_OWNER_NONE when free. */
unsigned workbuf_owner(void);

/* The region when `owner` is its current owner, else NULL. */
void *workbuf_for(unsigned owner);

#endif /* RECHORD_WORKBUF_H */
