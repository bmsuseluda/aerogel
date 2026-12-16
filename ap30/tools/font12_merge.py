#!/usr/bin/env python3
"""Add glyphs from a second 12 px BDF to an existing FONT12.BIN.

Only code points the base font lacks are added, and only inside the given
ranges, so the base font's own glyphs never change. Used for Hebrew, which
Fusion Pixel 12px does not cover: the extra glyphs come from the public
domain X11 misc-fixed 6x12 font (Markus Kuhn's ucs-fonts, 6x12.bdf).

usage: font12_merge.py base.bin extra.bdf out.bin [range ...]
       range = HEX-HEX, default 0590-05FF (Hebrew)
"""
import struct
import sys

from font12_build import CELL_H, DATA_OFF, PAGE, SLOT, parse


def ranges(args):
    out = []
    for a in args or ["0590-05FF"]:
        lo, hi = (int(x, 16) for x in a.split("-"))
        out.append((lo, hi))
    return out


def main():
    base, extra, dst = sys.argv[1:4]
    want = ranges(sys.argv[4:])
    data = bytearray(open(base, "rb").read())
    magic, cell_h, ascent, count = struct.unpack_from("<4sBBH", data, 0)
    if magic != b"AGF1" or cell_h != CELL_H:
        sys.exit("not a FONT12.BIN")
    table = list(struct.unpack_from("<256H", data, 0x20))
    eascent, glyphs = parse(extra)
    shift = ascent - eascent            # line the extra font up on the baseline
    added = 0
    for cp in sorted(glyphs):
        if not any(lo <= cp <= hi for lo, hi in want):
            continue
        hi = cp >> 8
        if table[hi] == 0:
            count += 1
            table[hi] = count
            data += bytes(PAGE)
        off = DATA_OFF + (table[hi] - 1) * PAGE + (cp & 0xFF) * SLOT
        if data[off] != 0:
            continue                    # the base font has it: keep the base
        adv, cell = glyphs[cp]
        if shift > 0:
            cell = [0] * shift + cell[:CELL_H - shift]
        elif shift < 0:
            cell = cell[-shift:] + [0] * -shift
        data[off] = adv
        struct.pack_into(">12H", data, off + 2, *cell)
        added += 1
    struct.pack_into("<H", data, 6, count)
    struct.pack_into("<256H", data, 0x20, *table)
    with open(dst, "wb") as f:
        f.write(data)
    print(f"{added} glyphs added, {count} pages, {len(data)} bytes")


if __name__ == "__main__":
    main()
