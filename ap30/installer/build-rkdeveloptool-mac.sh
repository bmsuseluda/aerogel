#!/bin/bash
# Build the patched rkdeveloptool the Aerogel installer uses, for macOS
# (Apple silicon or Intel), into ./rkdeveloptool/rkdeveloptool next to this
# script. One-time step; needs Homebrew (https://brew.sh) and git.
#
# Source: https://github.com/rockchip-linux/rkdeveloptool (GPL-2.0), patched
# with patch-rkdeveloptool-echo-mini.sh (finite USB timeout, 32-sector
# transfers, 2207:262d listed as "Maskrom"). Upstream's 128-sector transfers
# can wedge the player's boot loader: never use an unpatched build (or
# Homebrew's own "rkdeveloptool" formula) with the installer.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/rkdeveloptool"
# The patch: next to this script (release zip) or in the source tree.
PATCH="$HERE/patch-rkdeveloptool-echo-mini.sh"
[ -f "$PATCH" ] || PATCH="$HERE/../../tools/patch-rkdeveloptool-echo-mini.sh"
[ -f "$PATCH" ] || { echo "patch-rkdeveloptool-echo-mini.sh not found" >&2; exit 1; }

command -v brew >/dev/null || { echo "Homebrew is needed: https://brew.sh" >&2; exit 1; }
command -v git >/dev/null || { echo "git is needed (xcode-select --install)" >&2; exit 1; }
echo "Installing build dependencies with Homebrew (libusb, autoconf, automake, libtool, pkg-config)..."
brew install libusb autoconf automake libtool pkg-config

SRC="$(mktemp -d)/rkdeveloptool"
trap 'rm -rf "$(dirname "$SRC")"' EXIT
git clone --depth 1 https://github.com/rockchip-linux/rkdeveloptool.git "$SRC"
cd "$SRC"
bash "$PATCH"
autoreconf -i
# Upstream builds with -Werror; Apple clang flags its two variable-length
# arrays (a GCC/clang extension it accepts) as errors. Allow just that.
./configure CXXFLAGS="-g -O2 -Wno-vla-cxx-extension -Wno-unknown-warning-option"
make -j"$(sysctl -n hw.ncpu)"

mkdir -p "$OUT"
cp rkdeveloptool "$OUT/rkdeveloptool"
cp "$HERE/RKDEVELOPTOOL.txt" "$OUT/README.txt" 2>/dev/null || true
git rev-parse HEAD > "$OUT/SOURCE-COMMIT.txt"
echo
echo "Built: $OUT/rkdeveloptool (upstream $(cat "$OUT/SOURCE-COMMIT.txt"))"
"$OUT/rkdeveloptool" -v || true
