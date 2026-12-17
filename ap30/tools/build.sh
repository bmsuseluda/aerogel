#!/bin/bash
# Build Aerogel (the AP30 target of this ReChord fork) and produce
# build/ap30/aerogel_ap30.bin, the file the installer flashes.
#
# Run in an MSYS2 UCRT64 shell (Windows) or any Linux/macOS shell with
# arm-none-eabi-gcc and python3 on PATH:
#
#   ap30/tools/build.sh            # build + bin + codec overlays
#   ap30/tools/build.sh clean
#
# PYTHON can point at a specific interpreter (default: python3, then python).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
PY="${PYTHON:-$(command -v python3 || command -v python)}"
OUT=build/ap30

if [ "${1:-}" = clean ]; then
    rm -rf "$OUT"
    exit 0
fi

make PYTHON="$PY" BOARD=ap30 CFW_BUILD_DIR="$OUT" "$OUT/rechord_ap.elf"

# Module 0 load image: .vectors .text .data from 0x03050000 plus .text2 at
# 0x03083000. objcopy zero-fills the 0x03081000..0x03083000 hole (where the
# boot loader copies stock module 1 on older installs; keep it unused).
arm-none-eabi-objcopy -O binary -j .vectors -j .text -j .data -j .text2 \
    "$OUT/rechord_ap.elf" "$OUT/aerogel_ap30.bin"

# aerogel.apx (firmware/startup/apx.h): the FW_EXT code for the SD card.
# Its CRC goes into the file's header and into the main image's
# apx_expect_crc, so the player only runs the matching file.
arm-none-eabi-objcopy -O binary -j .apx "$OUT/rechord_ap.elf" "$OUT/aerogel.apx"
addr=$(arm-none-eabi-nm "$OUT/rechord_ap.elf" | awk '$3 == "apx_expect_crc" {print $1}')
"$PY" - "$OUT/aerogel.apx" "$OUT/aerogel_ap30.bin" "$addr" <<'PYEOF'
import struct, sys, zlib
apx, img, addr = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
a = bytearray(open(apx, 'rb').read())
assert struct.unpack_from('<I', a, 0)[0] == 0x58504141, 'apx header'
crc = zlib.crc32(bytes(a[16:])) & 0xFFFFFFFF
struct.pack_into('<I', a, 12, crc)
open(apx, 'wb').write(a)
b = bytearray(open(img, 'rb').read())
off = addr - 0x03050000
assert 0 <= off <= len(b) - 4 and struct.unpack_from('<I', b, off)[0] == 0
struct.pack_into('<I', b, off, crc)
open(img, 'wb').write(b)
print('aerogel.apx: %d bytes, crc %08x' % (len(a), crc))
PYEOF

size=$(wc -c < "$OUT/aerogel_ap30.bin")
if [ "$size" -gt $((0x38000)) ]; then
    echo "aerogel_ap30.bin is $size bytes: larger than the 0x38000 code window" >&2
    exit 1
fi
first=$(od -An -tx4 -N4 "$OUT/aerogel_ap30.bin" | tr -d ' ')
if [ "$first" != "03004000" ]; then
    echo "aerogel_ap30.bin does not start with SP 0x03004000 (got $first)" >&2
    exit 1
fi
( cd "$OUT" && sha256sum aerogel_ap30.bin > aerogel_ap30.bin.sha256 )
echo "$OUT/aerogel_ap30.bin: $size bytes, $(cut -d' ' -f1 "$OUT/aerogel_ap30.bin.sha256")"

# Core B decoder overlays for the SD card (/.rechord/codecs/*.bin):
# ALAC, AAC, Vorbis, Opus.
make PYTHON="$PY" BOARD=ap30 CFW_BUILD_DIR="$OUT" codecs
ls -l "$OUT"/codecs/*.bin
