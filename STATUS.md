# digikbd status

## Now
- Step 1 in progress: tools installed on fw-desk (SETUP.md), `bringup/enumerate` compiles.
- udev rules installed on fw-desk. Waiting for the Digispark boards to arrive.
- `vendor-danjovic`: danjovic's library vendored (`libraries/DigiKeyboard/VENDORED.md`, three small
  fixes for avr-gcc 7); `bringup/DigiKeyboardLEDs` compiles.
- `firmware`: protocol v1 in `digikbd/` (logic in plain C, `proto.c`); 4362 bytes flash, 106 RAM.
- `host-test`: `make -C test` runs the protocol logic on the PC (381 checks pass).
- `check-script`: `check.py` written; its decoding and checks pass on the firmware's reports
  (`make -C test`). Not yet run against a device.
- `lockkeys`: `tools/lockkeys.py` for Needs the board step 5. Run by Mark without a board: GNOME
  follows the virtual keys but never lights Scroll Lock, so it cannot arm digikbd.
- `power-timing`: `tools/powertime.py` for Needs the board step 6.
- `review`: fixes from reviewing the firmware and `check.py` without a board (see the log).
- `readme`: README with a quick start and the repo layout.
- Meanwhile: the no-board items in PLAN.md (When the board arrives), one branch each (PLAN.md,
  Branches).
- Next (boards here): follow PLAN.md, When the board arrives, Needs the board, steps 1–7.

## Decisions
- 2026-12-21 (Mark):
  - Fixed commands. Host-chosen values only if needed.
  - Its own public repo, worked in its own sessions.
  - Arduino data under `/tools/arduino/<date>`, recorded so that another host can be set up the same
    way.
  - Keep the Micronucleus bootloader.
  - Program and check on the workstation (power-cycle by hand on a hub's port switch), then move the
    device to the board.
  - Power-cycle experiment (Needs the board, step 6): try the keyboard's built-in hub first. If it
    does not really switch, use a front port of the workstation, and pause the FPGA tests that need
    that port until digikbd is done. Port details are in private notes, not here.
- 2026-12-21: Step 1 flashes `bringup/enumerate` (never sends a key) instead of the core's `Keyboard`
  example, which types every 5 s and would type into the desktop.

## Log
- 2026-12-21 — Repo created: README, PROTOCOL (from the Pavona workspace plan's section 2, now the
  plan), PLAN, STATUS, CLAUDE.md, GPLv2 LICENSE.
- 2026-12-21 — Step 1 tools: apt arduino-cli 1.2.2, python3-evdev 1.9.3, uhubctl 2.6.0; core
  digistump:avr 1.7.5 (avr-gcc 7.3.0, micronucleus package 2.6) in `/tools/arduino/2026-12-21`.
  Added `arduino-cli.yaml`, `arduino-env-fw-desk.sh`, `setup-tools.sh`, `SETUP.md`,
  `udev/99-digikbd.rules`, `bringup/enumerate`. Stock example and `bringup/enumerate` compile.
- 2026-12-21 — udev rules installed on fw-desk; waiting for the boards.
- 2026-12-21 — PLAN.md: "When the board arrives" and the branch table. Branch `baseline`.
- 2026-12-21 — Item 1 (branch `vendor-danjovic`): vendored danjovic's DigisparkKeyboard at
  109617be with V-USB 20100715, as `libraries/DigiKeyboard` (wins over the core's library). Fixed
  descriptor char→uchar and an osccal.c include for avr-gcc 7. `DigiKeyboardLEDs` 2698 bytes.
- 2026-12-21 — Item 2 (branch `firmware`): `digikbd/digikbd.ino` + `proto.c/h`. Readings of
  PROTOCOL.md where it is silent: the 2 s timeout also covers waiting for the 0 after a command
  state; a settled 7 that breaks a sequence starts a new arm; the LED state when typing ends counts as
  already settled. Keys go in `keycode[0]` with Left Shift. R = fmix32 pool stirred with micros() at
  every LED change, seeded from an EEPROM boot counter (address 0). Compiles, 4362 B flash, 106 B RAM.
- 2026-12-21 — Item 3 (branch `host-test`): `test/test_proto.c`, `make -C test`. Checks the response
  text, CRC (against independent values), key map, and the state machine with simulated time
  (arming, timeouts, settling, Caps disarm, Compose/Kana, millis() wrap). `--dump` writes every
  response's reports as JSON for the check.py tests. 381 checks, 0 failures.
- 2026-12-21 — Item 4 (branch `check-script`): `check.py` finds 16c0:27db, grabs it, sets the LEDs
  (all three, one SYN), runs V/A/B/R `--runs` times, checks text, CRC, R freshness, Left Shift, no
  autorepeat, the unarmed and Caps-disarm cases, and prints chars/s. `test/test_check.py` feeds the
  firmware's reports through the kernel's HID usage table to the decoder (catches key-map mistakes:
  checked by swapping a key). `make -C test`: 381 + 11 pass.
- 2026-12-21 — PLAN.md: "Needs the board" expanded into steps (branch `board-steps`).
- 2026-12-21 — `tools/lockkeys.py` (branch `lockkeys`): a uinput keyboard presses the lock keys at
  random so that the desktop (GNOME, Wayland here) pushes lock LEDs to digikbd, which it watches
  for the arming pattern. Replaces pressing real Num/Scroll Lock keys in step 5. Untested: needs sudo.
- 2026-12-21 — Mark ran `tools/lockkeys.py` several times (no board): GNOME (Wayland) never sets the
  Scroll Lock LED, so the desktop can never send 7 and cannot arm digikbd. Noted in PLAN.md step 5.
- 2026-12-21 — Item 5 (branch `power-timing`): `tools/powertime.py` times port on → bootloader →
  keyboard → event node over N cycles, by uhubctl or by hand. Checks the port holds only the
  Digispark (uhubctl status, USB 3 pair included). Uses the bootloader's appearance as proof of a
  real power cut. Port check tested on canned uhubctl output; the rest needs the board.
- 2026-12-21 — Review (branch `review`) of the firmware, vendored library and `check.py`:
  - Fixed: danjovic's header ignored HID GET/SET_PROTOCOL (boot devices must support them; TinyUSB's
    host sets the protocol). Now handled; marked and listed in VENDORED.md. 4394 B flash, 108 B RAM.
  - Fixed: `check.py` kept a stalled response's half line and glued it to the next response. It now
    clears before each command and reports leftovers.
  - Added: `test/test_check.py` runs `check.run()` end to end on a fake device that answers the LED
    sequence with the firmware's reports, with faults (unarmed typing, repeated R, a stall). 15 tests.
  - Checked, fine: V-USB resets the data toggle on SET_CONFIGURATION; avr-libc's EEPROM write masks
    interrupts for 2 instructions only, and `setup()` stalls `usbPoll()` at most 4 × 3.4 ms;
    `check.py`'s grab also blocks the desktop's LED writes (input_inject_event ignores non-grabbers).
  - Left: GET_REPORT zeroes part of the live report buffer (Linux does not send it); SET_IDLE is
    stored but not acted on (hosts set 0). Note: some clones have the LED on P0.
- 2026-12-21 — README: quick start, the protocol in short, the repo layout (branch `readme`).
