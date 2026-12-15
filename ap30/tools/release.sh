#!/bin/bash
# Assemble the Windows release zip after ap30/tools/build.sh:
#
#   dist/aerogel-ap30-<version>/
#     Install-Aerogel.cmd  Install-Aerogel.ps1   installer
#     aerogel_ap30.bin  aerogel_ap30.bin.sha256  Aerogel module 0 (GPL-3.0)
#     rkdeveloptool/                              patched rkdeveloptool (GPL-2.0) + DLLs
#     sd/.rechord/FONT12.BIN  FONT12-OFL.txt      SD card files
#     README.txt  LICENSE.txt
#
# Inputs (environment):
#   RKDEV_DIR  folder with rkdeveloptool.exe and its DLLs, built from
#              rockchip-linux/rkdeveloptool + tools/patch-rkdeveloptool-echo-mini.sh
#   FONT12     FONT12.BIN built with ap30/tools/font12_build.py
#   VERSION    release name, e.g. v0.1.0
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
: "${RKDEV_DIR:?set RKDEV_DIR}" "${FONT12:?set FONT12}" "${VERSION:?set VERSION}"
NAME="aerogel-ap30-$VERSION"
D="$ROOT/dist/$NAME"
rm -rf "$D" "$ROOT/dist/$NAME.zip"
mkdir -p "$D/rkdeveloptool" "$D/sd/.rechord"

cp "$ROOT/ap30/installer/Install-Aerogel.cmd" "$ROOT/ap30/installer/Install-Aerogel.ps1" "$D/"
cp "$ROOT/build/ap30/aerogel_ap30.bin" "$ROOT/build/ap30/aerogel_ap30.bin.sha256" "$D/"
cp "$RKDEV_DIR"/rkdeveloptool.exe "$RKDEV_DIR"/*.dll "$D/rkdeveloptool/"
cp "$ROOT/ap30/installer/RKDEVELOPTOOL.txt" "$D/rkdeveloptool/README.txt"
cp "$FONT12" "$D/sd/.rechord/FONT12.BIN"
cp "$ROOT/ap30/sd/FONT12-OFL.txt" "$D/sd/.rechord/FONT12-OFL.txt"
cp "$ROOT/ap30/installer/README.txt" "$D/README.txt"
cp "$ROOT/LICENSE" "$D/LICENSE.txt"
# Windows line endings for the files people open in Notepad / cmd.
for f in "$D/README.txt" "$D/Install-Aerogel.cmd" "$D/Install-Aerogel.ps1" "$D/rkdeveloptool/README.txt"; do
    sed -i 's/\r$//; s/$/\r/' "$f"
done
PY="${PYTHON:-$(command -v python3 || command -v python)}"
( cd "$ROOT/dist" && "$PY" -m zipfile -c "$NAME.zip" "$NAME" )
( cd "$ROOT/dist" && sha256sum "$NAME.zip" > "$NAME.zip.sha256" )
echo "dist/$NAME.zip"
