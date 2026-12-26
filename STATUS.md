# digikbd status

## Now
- The firmware runs on four boards. `check.py --runs 20` passes on three; the fourth missed 1 of 80
  requests, then passed a repeat. The first also passed the rest of steps 1–5 (PLAN.md, Needs the
  board). None typed unasked.
- **Open:** LED reports are sometimes lost, rarely after a power-on (1 request in about 700), often
  after an uploader start. Decide before tagging `v1`: fix it, or tell hosts to retry.
  Merged into `main` on 2026-12-26.
- Replug the board after every flash: started by the uploader it loses LED reports (SETUP.md). Cause
  unknown.
- Step 6: power-on to keyboard is timed by hand, about 6.5 s. Still to do: a port that really switches
  power, for `tools/powertime.py --port`. The keyboard's built-in hub does not work with the board.
- PROTOCOL.md is unchanged. PLAN.md step 6 wants the timing recorded there: decide with Mark.
- Branch `clock-tune`: the firmware moves OSCCAL when reports arrive damaged (`digikbd/tune.c`). Better,
  but not a cure: board 3 still misses about 1 request in 100. So hosts warm
  up and ask again after a miss, and R reports the link's counts. The new R has not run on a board yet.
- Next: the lost reports (branch `clock-tune`), then the `v1` tag (PLAN.md step 6).
- GNOME (Wayland) never lights Scroll Lock, so it cannot arm digikbd.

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

- 2026-12-26 (Mark): protocol version 1 is a draft until the `v1` tag, since nothing outside this repo has
  used it. So R's longer form (link counts and clock setting) changes version 1, not a new version.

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
- 2026-12-26 — Step 1: `micronucleus --info` works without sudo on the first board: bootloader 1.6,
  6012 bytes free, no warnings. On the keyboard's built-in hub (full speed) the same board did not
  enumerate in two insertions: seen as low speed, then descriptor errors -32 and address errors -71.
  On another port, behind high-speed hubs, it enumerated at the first try. So that hub, first choice
  for step 6, looks unusable. All three sketches rebuilt; the firmware (4394 B) fits in 6012.
- 2026-12-26 — Step 2: `bringup/enumerate` flashed on the first board. The uploader lost the device
  during the erase, reconnected and finished. Three replugs: each time 16d0:0753 for about 5 s, then
  16c0:27db "DigiKey", low speed, hid-generic, no errors; about 5.6 s from attach to keyboard. The LED
  (P1) blinks once a second, and `check.py --list` finds the event node without sudo.
  - Watch: right after flashing (uploader's `--run`), the first enumeration timed out reading the
    configuration (-110) and the kernel's retry worked 5 s later. Not seen in the three replugs.
- 2026-12-26 — Step 3: `bringup/DigiKeyboardLEDs` flashed on the first board (again the uploader lost
  the device during the erase and reconnected; this time the keyboard enumerated at the first try).
  With the device grabbed and its LEDs set through evdev, the board's LED followed Caps (3 s and 0.5 s
  blinks) and stayed off for 10 s of Num + Scroll. Caps Lock on the desktop's own keyboard also lights
  it: GNOME (Wayland) copies Caps to every keyboard, the traffic that the arming sequence guards
  against.
- 2026-12-26 — Step 4: `digikbd` flashed on the first board.
  - `./check.py` right after flashing: PASS, 53–61 chars/s, R values differ.
  - `./check.py --runs 20` next: 23 of 80 requests failed. 22 had no response in 5 s; one R (LEDs 5)
    was answered with A (LEDs 1), so the Scroll change was missed. The other responses were all
    correct, and the kernel logged no USB errors.
  - Sending the three LED changes back to back or 8 ms apart makes no difference (7/15 and 8/15 ok):
    reports are lost at random.
  - After a replug, same firmware: 97 of 97 V requests, then `./check.py --runs 20` PASS (80 of 80)
    1.5 to 3.5 minutes after attaching. So it seems to depend on the attach, not on time running.
  - Suspect, not confirmed: the RC oscillator calibration, which runs once per USB reset
    (`osccal.c`), sometimes ends on a poor value. V-USB ACKs without checking the CRC
    (`USB_CFG_CHECK_CRC 0`), so a damaged report is lost silently. The bad attach was the one started
    by the uploader's `--run`, not by power-on.
  - Six more replugs: 12 of 12 V requests after each. So 7 of 7 power-on attaches are good, and the one
    bad attach is the one started by the uploader's `--run`. Next: flash again with `--run` and
    measure, to see whether that start is the cause. Until then, replug after every flash.
  - Flashed again with `--run` and measured from the start: bad again. 19 of 19 ok in the first 20 s,
    then 9/12, 7/10, 4/7 per 20 s (stopped after 10 failures), so it gets worse with time.
  - Not settled: both bad sessions also began after the board had been unplugged for longer (cooler)
    than the 3 to 10 s of the good replugs. Calibrating cool and then warming up would explain it
    too, and would hit ordinary power-ons. Next: power on normally after 5 minutes unplugged, and
    measure for 2 minutes.
  - Ordinary power-on after 7 minutes unplugged: 111 of 111 ok over 2 minutes, then `./check.py` PASS.
    So a cool start is fine, and the difference is the uploader's `--run` start: 2 of 2 bad, against
    8 of 8 good power-ons. Why is not known. SETUP.md and README.md now say to replug after flashing.
  - R: 38 values over three starts, none repeated.
  - Step 4 passes on power-on: `--runs 20` 80 of 80 with no kernel errors, on a port already behind two
    hubs in a row. Still true: the board does not enumerate on the keyboard's built-in hub.
- 2026-12-26 — Step 5: Mark ran `tools/lockkeys.py` with the firmware on the board: 232 presses in 60 s,
  224 LED changes on digikbd, settled states 0 to 3, no arming pattern, and nothing typed in the editor.
  As expected, GNOME (Wayland) sets only Num and Caps, so this shows that such traffic types nothing; it
  does not try the arming guard against a desktop that lights Scroll Lock.
- 2026-12-26 — Step 6, by hand: Mark ran `tools/powertime.py --manual --cycles 5`. Seconds after Enter
  (so the start includes the hand's delay), minimum to maximum: bootloader appears 0.93–1.04, goes
  5.81–6.03, keyboard appears 6.37–6.41, event node 6.47–6.52. Bootloader on the bus 4.79–5.07. All
  within the 8 s that PROTOCOL.md tells hosts to allow. Not done: a port that really switches power.
- 2026-12-26 — Merged `readme` (all the stacked branches) into `main`, fast-forward.
- 2026-12-26 — Second board: same bootloader (1.6, 6012 bytes free). `digikbd` flashed, replugged, then
  `./check.py --runs 20` PASS, 80 of 80, no kernel errors. As on the first board, the uploader lost the
  device during the erase and reconnected. Started by the uploader, before the replug, it enumerated
  with a 5 s stall before the input device appeared; after the replug there was none. That start was not
  measured further.
- 2026-12-26 — Third board: same bootloader (1.6, 6012 bytes free). Flashed with no lost connection
  during the erase, replugged, then `./check.py --runs 20` PASS, 80 of 80, no kernel errors.
- 2026-12-26 — Fourth board: same bootloader. Flashed and replugged; `./check.py --runs 20` FAIL: 79 of
  80, one A with no response in run 5. A repeat on the same connection: PASS, 80 of 80. No kernel errors
  in either. Probably the same lost LED report as after an uploader start, only rarer; not proved. So
  a power-on start is not immune: over the four boards, 1 of 704 requests failed.
- 2026-12-26 — Lost reports, branch `clock-tune`: a `DIGIKBD_DIAG` build makes R type OSCCAL, a clock
  measurement, and counts of received packets. First board (15 earlier starts, so its count read 15):
  - Uploader start: OSCCAL 133. 12 of 43 requests failed in 76 s. Bad CRC16s: 1 in the first 13 s, 87 by
    70 s; 69 of 371 SET_REPORTs lost their data. So reports arrive damaged and V-USB drops them.
  - Power-on: OSCCAL 132. 140 of 140 in 120 s, no bad CRC.
  - So one OSCCAL step apart, one start is bad and the other is good (one start of each).
  - The clock measurement (`digikbd/clock.c`) is wrong: it read about -2.3 % in the bad start and -2.7 %
    in the good one. A bug: it read Timer 0, but the core counts on Timer 1 on the ATtiny85. Fixed;
    not yet measured again. Correcting from the wrong values would have raised OSCCAL, towards the bad
    setting. `CLOCK_TUNE` is off by default and was never flashed.
  - `DIGIKBD_SWEEP` build (counts damaged reports at each OSCCAL near the calibrated one): the first run
    is void, for the same timer bug.
  - Second run, timer fixed (first board, uploader start, calibrated to 132), 3 s at each setting with
    an LED change every 20 ms. Bad CRCs / SET_REPORTs seen / their data:
    128: 211/211/0. 129: 219/219/0. 130: nothing received. 131: 0/153/153. 132: 0/141/141.
    133: 179/179/5. 134: 240/220/34. 135 to 137: mostly nothing or bad.
  - So only two settings work, 131 and 132. The calibration has ended on 131, 132 and 133 on this board
    in different starts, so it can miss, and any drift can carry a good start out of the window.
  - The clock reading is still not trusted: it is typed in one byte and may have wrapped (+2.34 % or
    -2.78 %), and neither fits a setting that receives well.
- 2026-12-26 — Self-correction (`digikbd/tune.c`, `test/test_tune.c`: 209 checks), instead of measuring the
  clock (removed). Every packet's CRC16 is checked in `USB_RX_USER_HOOK`. After a damaged packet the
  firmware tries OSCCAL -1, +1, -2, +2 around the present value, and keeps one once 2 data packets
  arrive intact. An empty report after each move shows whether the host's polls are heard; if not, it
  moves on after 100 ms. 4868 B flash, 123 B RAM.
  - First board, uploader start: 140 of 140, but it started at 131 and nothing was damaged: no proof.
  - `DIGIKBD_INJECT` build (puts OSCCAL off by +1, +2, -1, -2 in turn every 12 s), 2 minutes: 116 of 121.
    Every 1-step fault stayed within 131 to 132 and did no harm. The 2-step ones (134 or 129) damaged 3
    reports each; four of four recovered, after 0, 1, 2 and 1 failed requests. A fifth came as the run ended.
  - Not covered: a setting where nothing at all is received (130 on this board). The search starts only
    from a damaged packet, so it would then depend on the host resetting the device.
  - Normal build of the self-correcting firmware, first board, uploader start with no replug:
    `./check.py --runs 20` PASS, 80 of 80, no kernel errors. The old firmware failed this start twice in
    two tries; but some starts land on a good setting by themselves, so one pass is not proof.
  - Fourth board, same build and start: PASS, 80 of 80.
  - Third board, same build and start: FAIL, 77 of 80. Run 6: A had no response. Run 18: V (LEDs 7) was
    answered with A (LEDs 1). Run 19: R had no response. No kernel errors. With the old firmware this
    board passed 80 of 80 after a power-on; it was never measured after an uploader start.
  - Suspects: `TUNE_GOOD` accepts a setting after only 2 intact packets, so it can settle on one that
    still loses a few in a hundred; or this board has no clean setting. Not known yet, because the
    normal build does not report its moves. (Boards told apart by label only.)
  - Third board again, `DIGIKBD_DIAG` build, uploader start: 129 of 131. Calibrated to 145, moved to 144
    at once. Two requests failed at 5 and 10 s, when only 2 packets were damaged but about 15 reports
    never arrived. Then 143, and back to 144 by 18 s; after that 100 s with no loss. So reports can also
    be missed outright, which leaves no damage to react to (inferred from the counts).
  - Change: the firmware now sends an empty report every 250 ms; one not collected for 100 ms means that
    the host's polls are not heard, and starts the search too, faster settings first. Host test: a deaf
    setting, idle and busy, and a sleeping host. Not yet on a board.
  - That build on the third board, uploader start: worse, 52 of 69, with about 100 moves in 2 minutes. A
    bug in the sketch: the wait of a typed report was timed from the last empty one, so after every
    response the host seemed silent, and the search left a good setting. The host test covers only
    `tune.c`, not this. Now every report is timed from when it is queued.
  - Bug fixed, third board, `DIGIKBD_DIAG` build, uploader start: 134 of 135. The first request failed;
    2 moves, then OSCCAL 144 with no loss for the other 115 s (1 damaged packet in 860 reports). It
    does not show that the silence check helps: that needs a start on, or a push to, a deaf setting.
  - Normal build of that version, third board, uploader start: `./check.py --runs 20` FAIL, 79 of 80. An A
    in run 20 had no response, so not at the start. No kernel errors. With the run before: 213 of 215.
    Correcting only starts once a report is lost, and V-USB has ACKed it by then, so the firmware cannot
    get it back: some requests will always need asking again.
- 2026-12-26 — Protocol 1 changed (draft): R types `<R:value:received:damaged:moves:setting:crc>`, the
  CRC over all of it. PROTOCOL.md has a new section, Lost reports: warm up, ask again, the empty
  reports. `check.py` warms up, asks once more after a miss, prints every miss, and fails on a second
  miss in a row or on more than 1 in 50 (1 is always allowed). It also compares reports sent with
  reports arrived. The `DIGIKBD_DIAG` and `DIGIKBD_SWEEP` builds are gone; `DIGIKBD_INJECT`,
  `DIGIKBD_SILENCE=0` and `DIGIKBD_TUNE=0` remain, for tests. Host tests only so far.
