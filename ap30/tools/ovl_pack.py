#!/usr/bin/env python3
"""Finish a Core B codec overlay image (firmware/player/ovl_abi.h).

usage: ovl_pack.py IN.bin OUT.bin ID NAME

Fills the header fields the linker cannot: id, image_bytes (= file size),
crc32 (IEEE, over everything after the 40-byte header) and name.
"""
import struct
import sys
import zlib

HDR = 40
MAGIC = 0x4C564F42
BASE = 0x01031000
SIZE = 155648

src, dst, oid, name = sys.argv[1], sys.argv[2], int(sys.argv[3], 0), sys.argv[4]
img = bytearray(open(src, "rb").read())
magic, abi, _, _, bss0, bss1, _, entry = struct.unpack_from("<8I", img, 0)
if magic != MAGIC:
    sys.exit(f"{src}: no overlay header")
if not (BASE + HDR <= bss0 <= bss1 <= BASE + SIZE) or not BASE < entry < BASE + len(img):
    sys.exit(f"{src}: header out of range (bss {bss0:#x}..{bss1:#x}, entry {entry:#x})")
if len(name.encode()) > 7:
    sys.exit("name too long")
struct.pack_into("<I", img, 8, oid)
struct.pack_into("<I", img, 12, len(img))
struct.pack_into("8s", img, 32, name.encode())
struct.pack_into("<I", img, 24, zlib.crc32(bytes(img[HDR:])) & 0xFFFFFFFF)
open(dst, "wb").write(img)
heap = BASE + SIZE - bss1
print(f"{dst}: {len(img)} bytes, bss {bss1 - bss0}, heap {heap} ({heap // 1024} KiB)")
