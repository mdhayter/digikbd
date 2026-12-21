#!/bin/bash
# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Install the pinned Digistump core into this host's Arduino data directory and
# print the tool versions for SETUP.md.
#
# Before this, as root (once per host):
#   sudo apt install arduino-cli python3-evdev uhubctl
#   sudo cp udev/99-digikbd.rules /etc/udev/rules.d/
#   sudo udevadm control --reload-rules && sudo udevadm trigger
#
# Usage: ./setup-tools.sh            (uses arduino-env-$(hostname -s).sh)

set -euo pipefail

CORE=digistump:avr@1.7.5

repo=$(cd "$(dirname "$0")" && pwd)
env="$repo/arduino-env-$(hostname -s).sh"
if [[ ! -f $env ]]; then
    echo "no $env: copy another host's and set its date" >&2
    exit 1
fi
# shellcheck source=/dev/null
. "$env"
mkdir -p "$ARDUINO_DIRECTORIES_DATA" "$ARDUINO_DIRECTORIES_DOWNLOADS"

arduino-cli core update-index
arduino-cli core install "$CORE"

echo
echo "== versions =="
arduino-cli version
arduino-cli core list
tools="$ARDUINO_DIRECTORIES_DATA/packages"
echo "avr-gcc: $(ls "$tools/arduino/tools/avr-gcc")"
"$tools"/arduino/tools/avr-gcc/*/bin/avr-gcc --version | head -1
echo "micronucleus: $(ls "$tools/digistump/tools/micronucleus")"
python3 -c 'import evdev, importlib.metadata as m; print("python3-evdev", m.version("evdev"))'
command -v uhubctl >/dev/null && echo "uhubctl $(uhubctl -v)" || echo "uhubctl: not installed"
