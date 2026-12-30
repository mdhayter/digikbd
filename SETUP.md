# digikbd setup

How the tools are installed, and the versions in use. See PLAN.md (Tools) for why.

## Installed tools
| tool | version | from |
|---|---|---|
| arduino-cli | 1.2.2 (Debian 1.2.2-1) | apt |
| Digistump core `digistump:avr` | 1.7.5 | ArminJo's board-manager index (`arduino-cli.yaml`) |
| avr-gcc | 7.3.0-atmel3.6.1-arduino7 (GCC 7.3.0) | `arduino:avr-gcc`, pulled in by the core |
| micronucleus (host uploader) | package 2.6; the binary says "micronucleus-cli version: 2.5 from Nov 4 2021" | `digistump:micronucleus`, pulled in by the core |
| python3-evdev | 1.9.3 | apt |
| uhubctl | 2.6.0 | apt |
| avrdude | 7.1 (Debian 7.1+dfsg-4) | apt; for the USBasp programmer. Its own udev rule gives the seat user the USBasp (16c0:05dc) |
| libusb-1.0-0-dev | 1.0.29 | apt (only needed to build micronucleus from source) |

The core's `DigisparkKeyboard` library has no LED report (35-byte report descriptor,
`USB_CFG_IMPLEMENT_FN_WRITE 0`). danjovic's library, with V-USB, is vendored in
`libraries/DigiKeyboard/` (see its `VENDORED.md`) and is used instead, because this repo is
arduino-cli's user directory.

## A new host
1. As root (Mark runs these):
   ```
   sudo apt install arduino-cli python3-evdev uhubctl avrdude
   sudo cp udev/99-digikbd.rules /etc/udev/rules.d/
   sudo udevadm control --reload-rules && sudo udevadm trigger
   ```
   The udev rules give group `plugdev` (and the seat user) the bootloader (16d0:0753) and the
   keyboard's input event node (16c0:27db).
2. Copy an `arduino-env-<host>.sh` to `arduino-env-<this host>.sh` and set `DIGIKBD_ARDUINO_ROOT` to
   `/tools/arduino/<today>`.
3. `./setup-tools.sh`: installs the pinned core there and prints the versions for the table above.

Always source the env script before using arduino-cli, or it falls back to `~/.arduino15`:
```
. ./arduino-env-<host>.sh
```

## Build and flash
```
arduino-cli compile --fqbn digistump:avr:digispark-tiny --output-dir build/enumerate bringup/enumerate
arduino-cli upload  --fqbn digistump:avr:digispark-tiny --input-dir  build/enumerate bringup/enumerate
```
Start the upload first, then plug the Digispark in (or power its port) within 60 s.

**Unplug it and plug it in again after every flash** (or power-cycle its port). Started by the uploader
(`--run`, which `arduino-cli upload` uses), the firmware loses LED reports after the first 20 s or so
(2 of 2 tries, 2026-12-26; cause unknown). Started by power-on it is far better,
but not perfect: 1 request in about 700 got no response, over four boards.

`bringup/enumerate` enumerates as DigiKeyboard but never sends a key, and `bringup/DigiKeyboardLEDs`
(danjovic's example) lights the on-board LED with Caps Lock; neither types. The core's own
`Keyboard` example types "Hello Digispark!" every 5 s, so do not flash it on a desktop.

## Hosts
| host | Arduino data | set up |
|---|---|---|
| fw-desk | `/tools/arduino/2026-12-21` | 2026-12-21 |

## Bootloader
`micronucleus --info` on these clones (first board, 2026-12-26; the uploader above, without sudo):
- Firmware version 1.6 (`bcdDevice` 1.06). The uploader recognises it and gives no warnings.
- 6012 bytes for user programs (94 pages of 64 bytes), less than the 6650 that arduino-cli's size
  check allows, so check sizes against 6012.
- Suggested page write sleep 8 ms, erase sleep 752 ms.
