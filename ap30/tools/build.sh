#!/bin/bash
# Build Aerogel (the AP30 target of this ReChord fork) and produce
# build/ap30/aerogel_ap30.bin, the file the installer flashes.
#
# Run in an MSYS2 UCRT64 shell (Windows) or any Linux/macOS shell with
# arm-none-eabi-gcc and python3 on PATH:
#
#   ap30/tools/build.sh            # build + bin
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
# 0x03083000. objcopy zero-fills the 0x03081000..0x03083000 hole (boot ROM
# workspace; must stay unused).
arm-none-eabi-objcopy -O binary -j .vectors -j .text -j .data -j .text2 \
    "$OUT/rechord_ap.elf" "$OUT/aerogel_ap30.bin"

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
