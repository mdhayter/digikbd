# digikbd plan

Status: 2026-12-30. Protocol version 1 is released (tag `v1`). What is left is in STATUS.md, "Now". The steps
below are kept as a record, and for setting up another board.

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
| danjovic's DigiKeyboard | the whole library, V-USB included, vendored in `libraries/DigiKeyboard/` with its GPL headers, the commit it came from and our changes (`VENDORED.md`) | avoids installing his whole 2020 core fork. All of it, because V-USB compiles against the `usbconfig.h` beside it |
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

## When the board arrives
Until the boards come, do the work that needs no hardware, so that their arrival means "flash and run
`check.py`".

**Ahead of the board:**
1. **Vendor danjovic's files (step 2):** `DigiKeyboard.h` and `usbconfig.h` from
   Danjovic/DigistumpArduino, plus the V-USB files if they differ from the core's, with their GPL
   headers and the source commit recorded. Compare them with core 1.7.5's, check the 63-byte descriptor
   and `usbFunctionWrite`, and compile `DigiKeyboardLEDs`.
2. **The firmware (step 3):** all of PROTOCOL.md v1: 50 ms settling, arming and disarming with its 2 s
   timeout, A/B/R/V, CRC-8/SMBUS, the random value (timer jitter plus an EEPROM boot counter), and
   `usbPoll()` within 50 ms. Compile it and check that it fits in 6650 bytes of flash and 512 bytes
   of RAM.
3. **A host test of the protocol logic:** the settle/arm/command state machine, the CRC and the
   response text are plain C with no AVR dependencies. A host test program feeds it timestamped LED
   sequences and checks what it would type, including the timeouts, the Caps-combination disarm,
   LED changes ignored while typing, and the CRC against reference values.
4. **`check.py` (step 4):** find 16c0:27db, grab it, set its LEDs through evdev, decode the keys with
   the US layout, and check every response, the CRC, that R differs between runs, and the timing.
   Its decoding and checks can be tested on recorded key events.
5. **Get ready for step 5:** find out whether any hub here really switches per-port power
   (`sudo lsusb -v`, `uhubctl`), and write a script that times power-on → 16d0:0753 → 16c0:27db.

**Needs the board.** In order: each step needs the one before it to work. Run everything from the
repo after `. ./arduino-env-fw-desk.sh`, with the board on a hub port with a power switch.
`$MN` below is `$ARDUINO_DIRECTORIES_DATA/packages/digistump/tools/micronucleus/2.6/micronucleus`.
1. **The bootloader works with the micronucleus 2.x uploader:**
   - Start `$MN --info --timeout 60`, then plug the board in (or switch its port on).
   - Expect it to find the device and print the bootloader's version and free flash. Check it ran
     without sudo (the udev rule).
   - `lsusb` during the first 5 s shows 16d0:0753. Afterwards the board's own program runs; some
     clones ship with a test program, so watch what enumerates.
   - Record the bootloader version, free flash and any warnings in SETUP.md (Bootloader).
   - If the uploader does not recognise it (a 1.x bootloader), stop and decide with Mark: an older
     uploader, or a bootloader upgrade (needs an ISP programmer if it goes wrong).
2. **It enumerates as a keyboard (`bringup/enumerate`, never types):**
   - Compile it, start `arduino-cli upload --fqbn digistump:avr:digispark-tiny --input-dir
     build/enumerate bringup/enumerate`, then plug in. Check "Micronucleus done".
   - Unplug and replug: `lsusb` shows 16d0:0753 for about 5 s, then 16c0:27db "DigiKey".
   - `journalctl -k -f` while it attaches: a low-speed device, bound by hid-generic as an input
     device with no errors or resets.
   - The on-board LED blinks once a second. If it does not, the clone may have its LED on P0, not P1
     (`LED_BUILTIN`); check the board, and change the sketches if so.
   - `./check.py --list` finds the event node without sudo (the udev rule).
3. **LED round-trips (`bringup/DigiKeyboardLEDs`, never types):**
   - Flash it as in 2.
   - Set Caps Lock on that device only, through evdev:
     `python3 -c "import evdev; d=evdev.InputDevice('/dev/input/eventN'); d.set_led(evdev.ecodes.LED_CAPSL, 1)"`
     (then 0). The board's LED follows it.
   - Num and Scroll alone leave its LED off.
   - Press Caps Lock on the desktop keyboard: note whether the desktop copies lock LEDs to every
     keyboard. That is the resync the arming sequence guards against.
4. **The firmware passes `check.py`:**
   - Flash `digikbd` as in 2 (`--input-dir build/digikbd digikbd`).
   - `./check.py`: expect PASS, with V, A, B and R each run 3 times and the negative checks clean.
   - Typing: about 50 characters a second, each response within 1–2 s. No autorepeat, no Right
     Shift, and no dropped or doubled characters.
   - V-USB under load: `./check.py --runs 20`, and watch `journalctl -k` for resets or errors while
     it types. Repeat behind a second hub.
   - R stays fresh across boots: power-cycle the board, rerun, and compare the R values with the
     previous run.
5. **It never types unasked** (`tools/lockkeys.py`, so no Num or Scroll Lock key is needed):
   - Plug the board in with `check.py` not running, and focus a scratch text editor.
   - Run `sudo python3 tools/lockkeys.py` (`/dev/uinput` is root only). For a minute, a virtual
     keyboard presses Caps, Num and Scroll Lock at random, alone and together, all three included.
     The desktop copies the lock LEDs to every keyboard, digikbd included.
   - It reads digikbd's LEDs without grabbing them, logs every change the desktop made, and reports
     whether the desktop ever set all three and whether it sent the arming pattern (settled 7, then
     0). At the end it puts the lock states back.
   - Expect nothing typed in the editor. If anything appears, unplug and fix the arming before going
     on.
   - Note in STATUS.md which LEDs the desktop sets. GNOME on Wayland never lights Scroll Lock
     (seen 2026-12-21), so it can never arm digikbd; the run then shows that a minute of Num and Caps
     traffic types nothing. To exercise the arming guard against a desktop as well, the xkb option
     `grp_led:scroll` with a second input source makes the Scroll LED show the layout.
   - It can be tried before the board arrives: with no digikbd plugged in, it checks that the desktop
     follows the virtual keys.
6. **The bootloader delay (PLAN.md step 5):**
   - Find a hub that really switches per-port power: `sudo uhubctl`, and
     `sudo lsusb -v | grep -E "^Bus|power switching"` (Mark runs these). Then confirm that
     `uhubctl -l <hub> -p <port> -a off` turns the board's power LED off. Never switch a port that
     feeds hubs you need.
   - Time it with `sudo tools/powertime.py --port <hub>:<port> --cycles 5`, or
     `tools/powertime.py --manual` with the hand switches. It timestamps the port going on →
     16d0:0753 appears → it goes → 16c0:27db appears → its event node exists, and prints the minimum
     and maximum of each.
   - It first asks uhubctl what is on that port, USB 3 companion included, and refuses if anything
     but the Digispark is there.
   - A cycle with no 16d0:0753 is reported as "no power cut": the bootloader runs only after a
     real power-up, while uhubctl's sysfs disable can make the device vanish with VBUS still on. So
     the script also tells whether the hub really switches.
   - Record the minimum and maximum in PROTOCOL.md (Timing).
7. **Then:** merge the branches into `main`, and go on to PLAN.md step 6 (tag `v1`).

## When the programmer arrives
A USBasp, to turn on brown-out detection and to look at board 1. Not tried yet: check each step as it is
done.

**Prepare**
- `avrdude` 7.1 is installed (SETUP.md). Its package has a udev rule for the USBasp (16c0:05dc), so no rule
  of ours should be needed.
- Set the USBasp's jumper to 5 V. **Never connect the board to USB and the USBasp at the same time.**
- Mark wants no header pins soldered: use loose pins, or a SOIC-8 clip.

| USBasp | ATtiny85 pin | Digispark |
|---|---|---|
| MOSI | 5 (PB0) | P0 |
| MISO | 6 (PB1) | P1 |
| SCK | 7 (PB2) | P2 |
| RESET | 1 (PB5) | P5 |
| VCC | 8 | 5V (not VIN) |
| GND | 4 | GND |

**Read first, on every board, starting with board 1.** Several times, until the answers agree:
```
avrdude -c usbasp -p t85 -B 10 -U signature:r:-:h -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h -U lock:r:-:h
avrdude -c usbasp -p t85 -B 10 -U flash:r:build/board<n>-flash.hex:i -U eeprom:r:build/board<n>-eeprom.hex:i
```
- Signature: 1e 93 0b. Board 3's fuses, read by its own firmware: low 0xf1, high 0xdf, extended 0xfe, lock
  0xff. If a board differs, stop and find out why.
- Keep the flash images: they show what was lost. The bootloader is at 0x1780 to 0x1fff; CRC-16 on board
  3: 0x2597.

**Brown-out level: decide with Mark**
| high fuse | level | for | against |
|---|---|---|---|
| 0xdd | 2.7 V | hardly any unwanted resets | partial: 16.5 MHz needs about 3.9 V by the datasheet |
| 0xdc | 4.3 V | covers the whole range | can trip at up to about 4.5 V, which USB power may be close to |

Suggested: 0xdd, unless the chip's supply, measured on the hubs in use, stays well above 4.5 V.

**Set it** on each board, then read it back:
```
avrdude -c usbasp -p t85 -B 10 -U hfuse:w:0xdd:m
```
- Write only the high fuse. The same byte has RSTDISBL and SPIEN: both values above leave the reset pin and
  SPI programming on. A wrong value can lock the USBasp out.
- Writing a fuse does not erase the flash. **Writing the flash does, bootloader included**, so only ever write
  a whole image.

**Board 1:** compare its flash with board 3's. If the bootloader is damaged, write board 3's whole image to it,
then its fuses. If the flash is good, the fault is elsewhere: the USB contacts, or the board.

**Then, on every board**
1. Flash `toggle-reset` with the uploader (SETUP.md), replug, `./check.py --runs 20`.
2. On one board, restart the host without a replug, between answers and in the middle of one. The other
   project's host test does this: tell its session once a board has passed step 1.
3. A number of replugs, then read the flash again and compare: is anything still lost? (Skipped, Mark,
   2026-12-30: putting the clip on again is the greater risk to a board.)
4. Merge `toggle-reset` into `main` (it contains `clock-tune`), then step 6 (tag `v1`).

## Branches
Each branch is one commit on top of the one above it. The link compares it with the previous branch.

| branch | description |
|---|---|
| [`baseline`](https://github.com/mdhayter/digikbd/compare/main...baseline) | This plan: the "when the board arrives" list and this table. |
| [`vendor-danjovic`](https://github.com/mdhayter/digikbd/compare/baseline...vendor-danjovic) | Item 1: danjovic's DigiKeyboard with LED support, vendored with its source commit; `DigiKeyboardLEDs` compiles. |
| [`firmware`](https://github.com/mdhayter/digikbd/compare/vendor-danjovic...firmware) | Item 2: the protocol v1 firmware, with its logic in plain C. |
| [`host-test`](https://github.com/mdhayter/digikbd/compare/firmware...host-test) | Item 3: a host build of the protocol logic, and tests of it. |
| [`check-script`](https://github.com/mdhayter/digikbd/compare/host-test...check-script) | Item 4: `check.py`, and tests of it on recorded key events. |
| [`board-steps`](https://github.com/mdhayter/digikbd/compare/check-script...board-steps) | The "needs the board" list as steps to follow when the boards arrive. |
| [`lockkeys`](https://github.com/mdhayter/digikbd/compare/board-steps...lockkeys) | `tools/lockkeys.py`: lock keys from a virtual keyboard, for step 5 without Num or Scroll Lock keys. |
| [`power-timing`](https://github.com/mdhayter/digikbd/compare/lockkeys...power-timing) | Item 5: `tools/powertime.py`, power-on to keyboard timing, refusing ports with other devices. |
| [`review`](https://github.com/mdhayter/digikbd/compare/power-timing...review) | Review fixes: GET/SET_PROTOCOL in the vendored header; `check.py` clears leftovers; an end-to-end test of `check.py` on a fake device. |
| [`readme`](https://github.com/mdhayter/digikbd/compare/review...readme) | README: quick start, how to ask it to type, and the repo layout. |
