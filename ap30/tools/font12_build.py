#!/usr/bin/env python3
"""Build Aerogel's FONT12.BIN from a 12 px BDF (Fusion Pixel 12px Mono).

Layout (little endian), read by firmware/drivers/font12.c:
  0x000  "AGF1", u8 cell_h (12), u8 ascent, u16 page_count, 24 bytes reserved
  0x020  u16 page[256]: BMP high byte -> 1-based page number, 0 = no glyphs
  0x400  pages, 8192 bytes each: 256 slots of 32 bytes for the low byte
         slot: u8 advance (0 = missing), u8 0, 12 x u16 BE rows (bit 15 =
         leftmost pixel, row 0 = top of the cell), 6 bytes pad
A slot never crosses a 512-byte sector, so a glyph is one sector read.

usage: font12_build.py in.bdf out.bin
"""
import struct
import sys

CELL_H = 12
SLOT = 32
PAGE = 256 * SLOT
DATA_OFF = 0x400


def parse(path):
    glyphs = {}
    ascent = 10
    cp = None
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = iter(f.read().splitlines())
    for line in lines:
        if line.startswith("FONT_ASCENT"):
            ascent = int(line.split()[1])
        elif line.startswith("ENCODING"):
            cp = int(line.split()[1])
        elif line.startswith("DWIDTH"):
            adv = int(line.split()[1])
        elif line.startswith("BBX"):
            w, h, xo, yo = map(int, line.split()[1:5])
        elif line == "BITMAP":
            rows = [next(lines) for _ in range(h)]
            if cp is None or cp < 0 or cp > 0xFFFF:
                continue
            cell = [0] * CELL_H
            top = ascent - (yo + h)          # cell row of the bitmap's top
            nbits = len(rows[0]) * 4 if rows else 0
            for i, r in enumerate(rows):
                y = top + i
                if not 0 <= y < CELL_H or not r:
                    continue
                v = int(r, 16)
                for x in range(w):
                    if v & (1 << (nbits - 1 - x)):
                        px = xo + x
                        if 0 <= px < 16:
                            cell[y] |= 0x8000 >> px
            glyphs[cp] = (max(1, min(adv, 16)), cell)
            cp = None
    return ascent, glyphs


def main():
    src, dst = sys.argv[1], sys.argv[2]
    ascent, glyphs = parse(src)
    his = sorted({cp >> 8 for cp in glyphs})
    table = [0] * 256
    for n, hi in enumerate(his, 1):
        table[hi] = n
    out = bytearray(DATA_OFF + PAGE * len(his))
    struct.pack_into("<4sBBH", out, 0, b"AGF1", CELL_H, ascent, len(his))
    struct.pack_into("<256H", out, 0x20, *table)
    for cp, (adv, cell) in glyphs.items():
        off = DATA_OFF + (table[cp >> 8] - 1) * PAGE + (cp & 0xFF) * SLOT
        out[off] = adv
        struct.pack_into(">12H", out, off + 2, *cell)
    with open(dst, "wb") as f:
        f.write(out)
    print(f"{len(glyphs)} glyphs, {len(his)} pages, {len(out)} bytes, ascent {ascent}")


if __name__ == "__main__":
    main()
