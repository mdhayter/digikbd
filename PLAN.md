# digikbd plan

Status: 2026-12-21. Repo created; nothing built or installed yet.

## Goal
A USB keyboard that types known text when a host asks for it through the keyboard LEDs
([PROTOCOL.md](PROTOCOL.md)). It is a test fixture: it replaces a person typing in USB host tests (first
user: the TinyUSB host tests of an FPGA SoC's OHCI controller), so they can run unattended.

The hardware is a Digispark clone (AiTrip Digispark Kickstarter):
- an ATtiny85 at 16.5 MHz on its internal PLL;
- V-USB, which does USB in software at **low speed**;
- the Micronucleus bootloader, for programming over USB;
- a micro-USB plug, which goes into a USB-A port through an adapter, or behind a hub.

## Design notes
- **Library:** danjovic's DigiKeyboard
  ([Danjovic/DigistumpArduino](https://github.com/Danjovic/DigistumpArduino), last pushed 2020-03,
  `digistump-avr/libraries/DigisparkKeyboard/`):
  - The report descriptor is 63 bytes and adds a 5-bit LED output.
  - The interface is a **boot keyboard** (class 3, subclass 1, protocol 1) with the full 8-byte boot
    input report.
  - The host sends the LEDs by SET_REPORT on the control endpoint. `usbFunctionWrite` stores the byte,
    and `DigiKeyboard.getLEDs()` returns it.
  - Default IDs: 16c0:27db, product "DigiKey".
- **Low speed:** on a root port it tests low-speed signalling, and behind a hub it tests PRE. V-USB is
  not fully compliant: it does not check received CRCs, and it calibrates its oscillator from the USB
  frame timing. When a test fails with digikbd, confirm with a real keyboard before blaming the host.
- **Bootloader:** keep Micronucleus, so reprogramming is just "run the uploader, power the port". The
  5 s it costs at power-on is handled by the tests (PROTOCOL.md, Timing). ArminJo's
  [micronucleus-firmware](https://github.com/ArminJo/micronucleus-firmware) has builds that leave the
  bootloader sooner. Look at those only if the delay becomes a real nuisance: replacing the bootloader
  needs an ISP programmer if it goes wrong.
- **Never type unasked:** the arming sequence (PROTOCOL.md). The Linux check script grabs the device
  (EVIOCGRAB) so its keys never reach the desktop.
- **Licence:** V-USB is GPLv2 (or commercial), and DigiKeyboard and the Digistump core build on it, so
  this repo is GPLv2. Projects that use digikbd only speak the protocol over USB and take none of this
  code.

## Tools: all command line, no Arduino IDE
| what | how | notes |
|---|---|---|
| `arduino-cli` | `sudo apt install arduino-cli` (1.2.2 on Ubuntu 26.04) | compiles and uploads without the IDE |
| Digispark core | `arduino-cli core install digistump:avr@<pinned>` from ArminJo's index (`https://raw.githubusercontent.com/ArminJo/DigistumpArduino/master/package_digistump_index.json`) | the maintained Digistump core; the original digistump.com index is dead. It brings its own AVR gcc and micronucleus |
| danjovic's DigiKeyboard | `DigiKeyboard.h` and `usbconfig.h` (plus the V-USB files if the core's differ) copied into the sketch, with their GPL headers and the commit they came from | avoids installing his whole 2020 core fork |
| `micronucleus` | comes with the core; if that fails, build [micronucleus](https://github.com/micronucleus/micronucleus) `commandline/` (v2.6) from source (needs `libusb-1.0-0-dev`) | not in apt |
| udev rules | `udev/99-digikbd.rules` in this repo, copied to `/etc/udev/rules.d/`: 16d0:0753 (the bootloader, to upload without root) and the input device of 16c0:27db (for the check script) | needs sudo |
| `python3-evdev` | `sudo apt install python3-evdev` | the check script: set that one device's LEDs, grab it, read its keys |
| `uhubctl` (optional) | `sudo apt install uhubctl` | power-cycle the Digispark from a script, on a hub that really switches power per port |

**Arduino data under `/tools`.** arduino-cli keeps cores, toolchains and its index in a data directory
(default `~/.arduino15`) and downloads in a downloads directory. Both go to `/tools/arduino/<install
date>`, beside the other toolchains in `/tools`: dated, so a newer one can sit alongside, and not hidden
in home. Recorded here so another host can be set up the same way:
- `arduino-cli.yaml`: the board-manager URL, and `directories.user` pointing into this repo.
- `arduino-env-<host>.sh`: sets `ARDUINO_DIRECTORIES_DATA` and `ARDUINO_DIRECTORIES_DOWNLOADS` to that
  host's `/tools/arduino/<date>`.
- `setup-tools.sh`: installs the pinned core into that directory and prints the versions (arduino-cli,
  core, avr-gcc, micronucleus) for `SETUP.md`, with the apt lines and the udev step.

**Build and flash:**
- Compile: `arduino-cli compile --fqbn digistump:avr:digispark-tiny digikbd`.
- Upload: `arduino-cli upload --fqbn digistump:avr:digispark-tiny digikbd`, or
  `micronucleus --run <hex>`.
- The uploader waits up to 60 s for the board, so plug it in, or power its port, after starting it.

## VBUS control: how to tell
- **A hub, for `uhubctl`:**
  - The hub descriptor's `wHubCharacteristic` says "Per-port power switching", "Ganged power switching"
    or "No power switching". Read it with `sudo lsusb -v | grep -E "^Bus|power switching"`.
    `sudo uhubctl` lists the hubs it thinks can switch.
  - Many hubs claim per-port switching but leave VBUS on. The real test is
    `uhubctl -l <path> -p <port> -a off` with the Digispark in that port: its power LED should go out.
  - Never switch a port that feeds other hubs you need.
- **A port on the host under test:**
  - VBUS control means the host controller can turn the port's 5 V off. It depends on the board: a
    PMOD-USBHOST keeps VBUS always on, while a ULPI PHY in host mode usually switches it.
  - To check, plug the Digispark in, have the host turn port power off, and see whether its LED goes
    out (or measure VBUS).

## Steps
1. **Setup:**
   - Install the tools above; the sudo lines are for Mark to run.
   - Write `arduino-cli.yaml`, `arduino-env-<host>.sh`, `setup-tools.sh` and `SETUP.md`.
   - Compile the stock DigiKeyboard example and flash it.
   - Check that `lsusb` shows 16d0:0753, then 16c0:27db.
   - Record `micronucleus --info` (the bootloader version on these clones).
2. **danjovic's LED example:** `DigiKeyboardLEDs`, where the on-board LED follows Caps Lock. Check it
   with an evdev LED write to that device only, not through the desktop.
3. **Firmware:** PROTOCOL.md: settling, arming, the commands, random + CRC-8, the version. Keep
   `usbPoll()` within 50 ms at all times (`DigiKeyboard.delay`).
4. **Linux check script** (`check.py`):
   - Find 16c0:27db and grab it.
   - Run every command several times.
   - Check the responses, the CRC, and that R differs between runs.
   - Time a run.
5. **Bootloader delay:** measure power-on → bootloader → keyboard (hub switch or `uhubctl`), and record
   it in PROTOCOL.md's Timing.
6. **Hand-off:** tag a release, `v1` for protocol version 1. The users' tests (for example Wren's
   `usb_ohci_tinyusb_keyboard_emu_test`) are written in their own repos against PROTOCOL.md.
