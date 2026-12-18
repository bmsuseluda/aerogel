#!/bin/bash
# Start the Aerogel installer (Linux). Run in a terminal:
#   ./Install-Aerogel.sh            (or: bash Install-Aerogel.sh)
# Needs python3 and, once, the USB tool: bash build-rkdeveloptool-linux.sh
# Arguments are passed on, e.g. ./Install-Aerogel.sh check
cd "$(dirname "$0")" || exit 1
if ! command -v python3 >/dev/null; then
    echo "python3 is needed. Install it with your package manager, e.g."
    echo "  sudo apt install python3     (Debian, Ubuntu, Mint)"
    echo "  sudo dnf install python3     (Fedora)"
    echo "  sudo pacman -S python        (Arch)"
    exit 1
fi
if [ ! -x rkdeveloptool/rkdeveloptool ]; then
    echo "The USB tool is not built yet. Building it once now"
    echo "(bash build-rkdeveloptool-linux.sh; it may ask for your password)."
    echo
    bash build-rkdeveloptool-linux.sh || exit 1
    echo
fi
exec python3 install-aerogel.py "$@"
