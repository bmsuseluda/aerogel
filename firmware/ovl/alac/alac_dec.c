/*
 * alac_dec.c -- ALAC packet decoder producing interleaved int32 PCM,
 * left-justified (codec.h). C port of Apple's ALACDecoder::Decode
 * (ALACDecoder.cpp, Apache-2.0, https://github.com/macosforge/alac), mono and
 * stereo only, with the output stage rewritten for int32. The entropy decoder
 * and predictor (ag_dec.c, dp_dec.c) are Apple's, unmodified.
 *
 * Copyright (c) 2011 Apple Inc. (original); port for Aerogel.
 * Licensed under the Apache License, Version 2.0.
 */
#include "alac_dec.h"

#include <string.h>

#include "apple/ALACBitUtilities.h"
#include "apple/aglib.h"
#include "apple/dplib.h"

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int alac_init(alac_t *a, const uint8_t *cookie, uint32_t len)
{
    if (len >= 12 && memcmp(cookie + 4, "frma", 4) == 0) {
        cookie += 12;
        len -= 12;
    }
    if (len >= 12 && memcmp(cookie + 4, "alac", 4) == 0) {
        cookie += 12;
        len -= 12;
    }
    if (len < 24)
        return -1;
    a->frame_length = rd32(cookie);
    a->bit_depth = cookie[5];
    a->pb = cookie[6];
    a->mb = cookie[7];
    a->kb = cookie[8];
    a->channels = cookie[9];
    a->max_run = (uint16_t)(cookie[10] << 8 | cookie[11]);
    a->max_frame_bytes = rd32(cookie + 12);
    a->sample_rate = rd32(cookie + 20);
    if (cookie[4] > 0 || a->frame_length == 0 || a->frame_length > ALAC_MAX_FRAME ||
        a->channels < 1 || a->channels > 2 ||
        (a->bit_depth != 16 && a->bit_depth != 20 && a->bit_depth != 24 && a->bit_depth != 32))
        return -1;
    return 0;
}

/* Fill / data-stream elements: skipped (Apple FillElement/DataStreamElement). */
static int skip_fil(BitBuffer *bits)
{
    int16_t count = BitBufferReadSmall(bits, 4);

    if (count == 15)
        count += (int16_t)BitBufferReadSmall(bits, 8) - 1;
    BitBufferAdvance(bits, (uint32_t)count * 8);
    return bits->cur <= bits->end ? 0 : -1;
}

static int skip_dse(BitBuffer *bits)
{
    uint16_t count;
    int align;

    (void)BitBufferReadSmall(bits, 4);
    align = BitBufferReadOne(bits);
    count = BitBufferReadSmall(bits, 8);
    if (count == 255)
        count += BitBufferReadSmall(bits, 8);
    if (align)
        BitBufferByteAlign(bits, 0);
    BitBufferAdvance(bits, (uint32_t)count * 8);
    return bits->cur <= bits->end ? 0 : -1;
}

/* Read the per-channel predictor parameters. */
typedef struct { uint8_t mode, den, pbf, num; int16_t coefs[32]; } chpar_t;

static void read_par(BitBuffer *bits, chpar_t *c)
{
    uint8_t h = (uint8_t)BitBufferRead(bits, 8);

    c->mode = h >> 4;
    c->den = h & 0xFu;
    h = (uint8_t)BitBufferRead(bits, 8);
    c->pbf = h >> 5;
    c->num = h & 0x1Fu;
    for (uint32_t i = 0; i < c->num; i++)
        c->coefs[i] = (int16_t)BitBufferRead(bits, 16);
}

static int decomp(alac_t *a, BitBuffer *bits, const chpar_t *c, int32_t *out,
                  uint32_t n, uint32_t chan_bits)
{
    AGParamRec ag;
    uint32_t nb;

    set_ag_params(&ag, a->mb, (a->pb * c->pbf) / 4, a->kb, n, n, a->max_run);
    if (dyn_decomp(&ag, bits, a->pred, (int32_t)n, (int32_t)chan_bits, &nb) != 0)
        return -1;
    if (c->mode == 0) {
        unpc_block(a->pred, out, (int32_t)n, (int16_t *)c->coefs, c->num, chan_bits, c->den);
    } else {
        unpc_block(a->pred, a->pred, (int32_t)n, 0, 31, chan_bits, 0);
        unpc_block(a->pred, out, (int32_t)n, (int16_t *)c->coefs, c->num, chan_bits, c->den);
    }
    return 0;
}

/* Uncompressed ("escape") samples of chan_bits each. */
static int32_t read_raw(BitBuffer *bits, uint32_t chan_bits)
{
    uint32_t shift = 32 - chan_bits;
    int32_t v;

    if (chan_bits <= 16) {
        v = (int32_t)BitBufferRead(bits, (uint8_t)chan_bits);
        return (int32_t)((uint32_t)v << shift) >> shift;
    }
    v = (int32_t)BitBufferRead(bits, 16);
    v = (int32_t)((uint32_t)v << 16) >> shift;
    return v | (int32_t)BitBufferRead(bits, (uint8_t)(chan_bits - 16));
}

int alac_decode(alac_t *a, const uint8_t *pkt, uint32_t len, int32_t *pcm)
{
    BitBuffer bits, shift_bits;
    uint32_t n = a->frame_length, ch = a->channels, lj = 32u - a->bit_depth;
    int done = 0;

    BitBufferInit(&bits, (uint8_t *)pkt, len);
    while (!done) {
        uint8_t tag, hb, shifted, escape;
        uint32_t i, chan_bits, sh;

        if (bits.cur >= bits.end)
            return -1;
        tag = BitBufferReadSmall(&bits, 3);
        switch (tag) {
        case ID_SCE:
        case ID_LFE:
        case ID_CPE: {
            int pair = (tag == ID_CPE);
            chpar_t pu, pv;
            int8_t mix_res = 0;
            uint8_t mix_bits = 0;

            if (pair && ch != 2)
                return -1;
            (void)BitBufferReadSmall(&bits, 4);           /* element tag */
            if (BitBufferRead(&bits, 12) != 0)
                return -1;
            hb = (uint8_t)BitBufferRead(&bits, 4);
            shifted = (hb >> 1) & 3u;
            escape = hb & 1u;
            if (shifted == 3)
                return -1;
            sh = shifted * 8u;
            chan_bits = a->bit_depth - sh + (pair ? 1u : 0u);
            if (hb >> 3) {                                /* partial frame */
                n = BitBufferRead(&bits, 16) << 16;
                n |= BitBufferRead(&bits, 16);
                if (n == 0 || n > a->frame_length)
                    return -1;
            }
            if (!escape) {
                mix_bits = (uint8_t)BitBufferRead(&bits, 8);
                mix_res = (int8_t)BitBufferRead(&bits, 8);
                read_par(&bits, &pu);
                if (pair)
                    read_par(&bits, &pv);
                if (shifted) {
                    shift_bits = bits;
                    BitBufferAdvance(&bits, sh * (pair ? 2u : 1u) * n);
                }
                if (decomp(a, &bits, &pu, a->mix_u, n, chan_bits) != 0)
                    return -1;
                if (pair && decomp(a, &bits, &pv, a->mix_v, n, chan_bits) != 0)
                    return -1;
            } else {
                chan_bits = a->bit_depth;
                for (i = 0; i < n; i++) {
                    a->mix_u[i] = read_raw(&bits, chan_bits);
                    if (pair)
                        a->mix_v[i] = read_raw(&bits, chan_bits);
                }
                shifted = 0;
                sh = 0;
            }
            if (shifted) {
                for (i = 0; i < n * (pair ? 2u : 1u); i++)
                    a->shift_buf[i] = (uint16_t)BitBufferRead(&shift_bits, (uint8_t)sh);
            }
            /* unmix + left-justify into the interleaved output */
            for (i = 0; i < n; i++) {
                int32_t l = a->mix_u[i], r;

                if (pair) {
                    int32_t v = a->mix_v[i];

                    if (mix_res != 0) {
                        l = a->mix_u[i] + v - ((mix_res * v) >> mix_bits);
                        r = l - v;
                    } else {
                        r = v;
                    }
                    if (shifted) {
                        l = (int32_t)((uint32_t)l << sh) | a->shift_buf[2 * i];
                        r = (int32_t)((uint32_t)r << sh) | a->shift_buf[2 * i + 1];
                    }
                    pcm[2 * i] = (int32_t)((uint32_t)l << lj);
                    pcm[2 * i + 1] = (int32_t)((uint32_t)r << lj);
                } else {
                    if (shifted)
                        l = (int32_t)((uint32_t)l << sh) | a->shift_buf[i];
                    pcm[i * ch] = (int32_t)((uint32_t)l << lj);
                    if (ch == 2)
                        pcm[i * 2 + 1] = pcm[i * 2];      /* mono element in a stereo cfg */
                }
            }
            if (pair || ch == 1)
                done = 1;
            break;
        }
        case ID_DSE:
            if (skip_dse(&bits) != 0)
                return -1;
            break;
        case ID_FIL:
            if (skip_fil(&bits) != 0)
                return -1;
            break;
        case ID_END:
            done = 1;
            break;
        default:                                          /* CCE / PCE */
            return -1;
        }
    }
    return (int)n;
}
