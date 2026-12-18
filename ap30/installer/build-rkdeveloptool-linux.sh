#!/bin/bash
# Build the patched rkdeveloptool the Aerogel installer uses, for Linux, into
# ./rkdeveloptool/rkdeveloptool next to this script, and install a udev rule
# so the player's recovery device (2207:262d) can be used without root.
# One-time step. Installs the build dependencies with apt, dnf, pacman or
# zypper (asks for your password through sudo) unless they are present.
#
#   bash build-rkdeveloptool-linux.sh             build + udev rule
#   bash build-rkdeveloptool-linux.sh --no-deps   do not install packages
#   bash build-rkdeveloptool-linux.sh --no-udev   skip the udev rule
#
# Source: https://github.com/rockchip-linux/rkdeveloptool (GPL-2.0), patched
# with patch-rkdeveloptool-echo-mini.sh (finite USB timeout, 32-sector
# transfers, 2207:262d listed as "Maskrom"). Upstream's 128-sector transfers
# can wedge the player's boot loader: never use an unpatched build (or your
# distribution's "rkdeveloptool" package) with the installer.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/rkdeveloptool"
RULE_NAME="70-aerogel-ap30.rules"
RULE_DST="/etc/udev/rules.d/$RULE_NAME"

DEPS=1 UDEV=1
for a in "$@"; do
    case "$a" in
        --no-deps) DEPS=0 ;;
        --no-udev) UDEV=0 ;;
        -h|--help) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "unknown option: $a" >&2; exit 2 ;;
    esac
done

[ "$(uname -s)" = Linux ] || { echo "This script is for Linux (macOS: build-rkdeveloptool-mac.sh)." >&2; exit 1; }

# The patch: next to this script (release zip) or in the source tree.
PATCH="$HERE/patch-rkdeveloptool-echo-mini.sh"
[ -f "$PATCH" ] || PATCH="$HERE/../../tools/patch-rkdeveloptool-echo-mini.sh"
[ -f "$PATCH" ] || { echo "patch-rkdeveloptool-echo-mini.sh not found" >&2; exit 1; }

SUDO=""
if [ "$(id -u)" -ne 0 ]; then
    if command -v sudo >/dev/null; then SUDO="sudo"; else SUDO="__none__"; fi
fi
as_root() {
    if [ "$SUDO" = "__none__" ]; then
        echo "Needs root, but sudo is not installed. Run as root: $*" >&2
        return 1
    fi
    $SUDO "$@"
}

have_deps() {
    local t
    for t in git make g++ autoreconf libtoolize pkg-config python3; do
        command -v "$t" >/dev/null || return 1
    done
    pkg-config --exists libusb-1.0
}

install_deps() {
    if command -v apt-get >/dev/null; then
        as_root apt-get update
        as_root apt-get install -y git build-essential autoconf automake libtool \
            pkg-config libusb-1.0-0-dev python3
    elif command -v dnf >/dev/null; then
        as_root dnf install -y git gcc-c++ make autoconf automake libtool \
            pkgconf-pkg-config 'pkgconfig(libusb-1.0)' python3
    elif command -v pacman >/dev/null; then
        as_root pacman -S --needed --noconfirm git base-devel libusb python
    elif command -v zypper >/dev/null; then
        as_root zypper --non-interactive install git gcc-c++ make autoconf automake \
            libtool pkg-config libusb-1_0-devel python3
    else
        echo "Unknown package manager. Install by hand: git, a C++ compiler, make," >&2
        echo "autoconf, automake, libtool, pkg-config, python3 and the libusb-1.0" >&2
        echo "development files, then run this script again with --no-deps." >&2
        return 1
    fi
}

if have_deps; then
    echo "Build dependencies: present."
elif [ "$DEPS" = 1 ]; then
    echo "Installing build dependencies (git, compiler, autotools, pkg-config, libusb-1.0)..."
    install_deps
    have_deps || { echo "Build dependencies are still missing." >&2; exit 1; }
else
    echo "Build dependencies are missing (see --help)." >&2
    exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
SRC="$TMP/rkdeveloptool"
git clone --depth 1 https://github.com/rockchip-linux/rkdeveloptool.git "$SRC"
cd "$SRC"
bash "$PATCH"
autoreconf -i
# Upstream builds with -Werror; newer GCC versions warn about code that is
# fine (format truncation and the like). Keep the warnings, drop -Werror.
./configure CXXFLAGS="-g -O2 -Wno-error"
make -j"$(nproc 2>/dev/null || echo 2)"

mkdir -p "$OUT"
cp rkdeveloptool "$OUT/rkdeveloptool"
cp "$HERE/RKDEVELOPTOOL.txt" "$OUT/README.txt" 2>/dev/null || true
git rev-parse HEAD > "$OUT/SOURCE-COMMIT.txt"
echo
echo "Built: $OUT/rkdeveloptool (upstream $(cat "$OUT/SOURCE-COMMIT.txt"))"
"$OUT/rkdeveloptool" -v || true

if [ "$UDEV" = 1 ]; then
    RULE_SRC="$HERE/$RULE_NAME"
    if [ ! -f "$RULE_SRC" ]; then
        echo "$RULE_NAME not found next to this script; skipping the udev rule." >&2
    elif [ -f "$RULE_DST" ] && cmp -s "$RULE_SRC" "$RULE_DST"; then
        echo "udev rule: already installed ($RULE_DST)."
    else
        echo
        echo "Installing the udev rule $RULE_DST, so the installer can talk to the"
        echo "player in recovery mode without root (USB ID 2207:262d only)."
        if as_root install -D -m 0644 "$RULE_SRC" "$RULE_DST"; then
            if as_root udevadm control --reload-rules 2>/dev/null \
                && as_root udevadm trigger --subsystem-match=usb 2>/dev/null; then
                echo "udev rule installed. If the player is already plugged in, unplug it first."
            else
                echo "udev rule installed, but udev could not be told to reload it:"
                echo "restart the computer (or udev) before using the installer."
            fi
        else
            echo "Could not install the udev rule. The installer then needs root:" >&2
            echo "  sudo ./Install-Aerogel.sh" >&2
        fi
    fi
fi
