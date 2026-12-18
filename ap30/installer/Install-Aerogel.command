#!/bin/bash
# Double-click in Finder to start the Aerogel installer (macOS).
# The first time, macOS may refuse to open it: right-click > Open, or run
#   bash Install-Aerogel.command
# in Terminal. It needs python3 (macOS offers to install the Command Line
# Tools the first time python3 is used).
cd "$(dirname "$0")" || exit 1
/usr/bin/env python3 install-aerogel.py "$@"
status=$?
echo
read -r -p "Press Enter to close this window. " _
exit $status
