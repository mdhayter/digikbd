# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Source this (". arduino-env-<host>.sh") before using arduino-cli for digikbd.
# Arduino data for this host lives in a dated directory under /tools/arduino.

DIGIKBD_ARDUINO_ROOT=/tools/arduino/2026-12-21

_digikbd_repo=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
export ARDUINO_CONFIG_FILE="$_digikbd_repo/arduino-cli.yaml"
export ARDUINO_DIRECTORIES_DATA="$DIGIKBD_ARDUINO_ROOT/data"
export ARDUINO_DIRECTORIES_DOWNLOADS="$DIGIKBD_ARDUINO_ROOT/downloads"
export ARDUINO_DIRECTORIES_USER="$_digikbd_repo"
unset _digikbd_repo
