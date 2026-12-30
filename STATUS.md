# digikbd status

## Now
- **`v1` tagged on 2026-12-30:** protocol version 1 is final. `toggle-reset` (with `clock-tune`) is merged into
  `main`. The tag builds the same firmware as is on all four boards.
- **All four boards (2026-12-30):** brown-out detection on at 2.7 V (high fuse 0xdd, Mark's choice), bootloader
  intact, `./check.py --runs 20` PASS.

| board | state | firmware |
|---|---|---|
| 1 | bootloader repaired, brown-out detection on at 2.7 V; passed 80 of 80 (2026-12-30) | `toggle-reset`, b6a9cbe |
| 2 | flash was intact, brown-out detection on at 2.7 V; passed 80 of 80 (2026-12-30) | `toggle-reset`, acf72a0 |
| 3 | flash was intact (it lost a page before, reflashed 2026-12-26), brown-out detection on at 2.7 V; passed 80 of 80 with one miss asked again (2026-12-30) | `toggle-reset`, 288ff22 |
| 4 | flash was intact, brown-out detection on at 2.7 V; passed 80 of 80 (2026-12-30) | `toggle-reset`, b6a5490 |

- **Watch for:** lost flash. Before brown-out detection was on, board 3 lost a page of its program and board 1 one
  of its bootloader, probably as the power fell at an unplug. That the fuse stops it is not shown: the replug
  test was skipped. If a board stops enumerating, read it with the USBasp (PLAN.md).
- **Fixed, shown on a board:** the first key lost after a host restart (board 4, another project's host test).
- **To test on a board:** answers stuck when the host stops in the middle of one.
- **Known and accepted:** LED reports are still lost now and then, about 1 request in 100 on board 3. Hosts
  warm up and ask up to three times (PROTOCOL.md, Lost reports).
- **Unexplained:** on board 1, the first request after a power-on missed twice in a row, no packet damaged.
- **Also left:** a port that really switches power, for `tools/powertime.py --port`. The keyboard's built-in
  hub does not work with the board.
- Replug a board after flashing it with the uploader (SETUP.md).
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
  - Checked, fine: V-USB resets the data toggle on SET_CONFIGURATION (**wrong**, see 2026-12-27); avr-libc's EEPROM write masks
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
  - On the third board, uploader start: `./check.py --runs 20` PASS with no miss. Over the run, 483 reports
    arrived and 2 packets were damaged; 2 moves, ending at 144. Link check: 30 reports and an R request
    sent, 37 arrived, 0 damaged. R takes 0.53 s.
- 2026-12-26 — Is the silence check worth keeping? Two runs on the first board, uploader start, OSCCAL
  knocked by +2, -1, -2, -1 every 12 s (`DIGIKBD_INJECT`), `./check.py --runs 20`:
  - Without it (`DIGIKBD_SILENCE=0`): 16 misses, 4 of them pairs that missed twice in a row. 533 reports
    arrived, 28 packets damaged, 28 moves, ending at 132.
  - With it: 12 misses, 3 of them pairs. 496 reports arrived, 30 packets damaged, 30 moves, ending at 131.
  - Not clearly better, and in both runs there were as many moves as damaged packets, so nothing shows the
    check ever acted. Removed, with the 250 ms empty reports and `DIGIKBD_SILENCE`. Kept: one empty
    report after a move, so that the search does not stop on a setting that hears nothing (130 on the
    first board). A board that starts on such a setting is not found. The earlier runs on board 3 had the
    check, so they need repeating.
- 2026-12-26 — Build without the silence check, first board, normal power-on: `./check.py --runs 20` FAIL. The
  first V was missed twice in a row, then no miss. 0 packets damaged, 0 moves, OSCCAL 132, no kernel
  errors: not the clock fault as known. The same first steps, repeated 3 times without a replug, were
  clean, and no other program changed the LEDs. Next: the same after real replugs.
  - Eight replugs of that board, 5 requests after each: 39 of 40. Attach 1 lost an A, with 1 damaged packet
    and 1 move to 132: the clock fault. Attach 2 also made 1 move, and lost nothing. The double miss with
    no damage did not come back: unexplained, seen once. No other program changed the LEDs.
  - `check.py` now prints R's counts since power-up at the first R and after a double miss, so that the next one shows
    whether the reports arrived.
- 2026-12-26 — PROTOCOL.md, Lost reports (Mark agreed): host tests ask up to three times, not two, and
  use R's counts to tell the device's misses from the host's. `check.py` still fails on two in a row.
- 2026-12-26 — Build without the silence check, third board, `./check.py --runs 20` twice, no kernel errors:
  - Uploader start: PASS, 80 of 80, no miss. 490 reports arrived, 1 damaged, 1 move, 146 to 145.
  - Power-on: PASS, 80 of 80, no miss. 1 damaged and 1 move before the first R, then none, at 144.
- 2026-12-26 — The same build, fourth board, power-on: `./check.py --runs 20` PASS, 80 of 80, no miss. 482
  reports arrived, 0 damaged, 0 moves, OSCCAL 130 (which hears nothing on the first board).
- 2026-12-26 — The same build, second board, power-on: `./check.py --runs 20` PASS, 80 of 80, no miss. 496
  reports arrived, 0 damaged, 0 moves, OSCCAL 128. That is the bottom of the ATtiny85's upper range, so
  on this board the search can only go up (it never crosses to 127).
- 2026-12-26 — The same build, first board, power-on again: FAIL, nothing answered at all, not even R. The
  20-round check ran out of time (400 s); a 1-round check after it had 12 misses of 12. It attached with no
  kernel errors and does not recover by itself. Not known yet: deaf from the start, or after a move by
  the search. The silence check was removed today, so that decision is open again. Not ready for `v1`.
  - Still in that state: 10 of 10 reads of the device descriptor fail at once with a protocol error, and
    the LED is off (idle). So it hears nothing at all, or the firmware has stopped. Next: a USB reset with
    the power kept on, which makes V-USB calibrate again, then R's counts.
  - The USB reset did not bring it back: over 6 s of resets by the kernel it never answered. Each reset makes
    running firmware calibrate again, so it looks like a hang, not a deaf setting.
  - Found a hang in the vendored V-USB `osccal.c`, in every build so far: if it measures no frames, the
    search ends at 255, and the last loop's `OSCCAL <= 256` is always true, with interrupts off. A host
    test of the original code hangs, and the compiled firmware has the same comparison. It fits what
    was seen (deaf, LED unchanged, no reset helps), but nothing shows that it was the cause.
  - Fixed: the loop runs 3 times, and a result more than 3 % off keeps the old setting. New host test,
    `test/test_osccal.c`. The silence check would not have helped with a hang; it stays out.
- 2026-12-26 — Build with the `osccal.c` fix, first board, power-on: `./check.py --runs 20` PASS, 80 of 80, no
  miss. 492 reports arrived, 0 damaged, 0 moves, OSCCAL 131. One more replug: 5 of 5. Nine to go.
  - Two more replugs clean (5 of 5 each), then at the next one the board did not appear at all, not even its
    bootloader: the hub cannot enable the port ("Maybe the USB cable is bad?"), over and over. Our
    firmware runs only after the bootloader, so this points to the contact, the hub port or the board.
    A poor contact could also explain the dead spell and the double miss on this board: open.
  - Unplugged for some seconds and plugged in again: the same, no bootloader. The power LED is on. Next: the
    third board in that port, and the first board in another port.
  - The third board, in the same port: the bootloader and the keyboard appear, but the kernel rejects the
    keyboard ("item fetching failed at offset 44/63"): its report descriptor arrived damaged, so there is
    no input device. V-USB does not wait for the host's ACK, so one lost packet towards the host would do
    that. So the port or its hub is suspect again, and with it today's failures on the first board.
  - Both boards tried in a second port of that hub, with the same results: one never shows its bootloader,
    the other fails at the same byte, 44 of 63. So the fault goes with the boards, not the port.
  - Cause of the third board's failure: **damaged program memory** (confirmed below; the first board's is a guess). Byte 43 of the report descriptor is at 0xc0,
    the start of a 64-byte flash page. That page blank (0xff) gives exactly "offset 44/63" in a copy of the
    kernel's parser; a lost 8-byte packet gives no error. The same on the first board would explain the dead
    spell (cured by flashing again) and the missing bootloader. Our firmware has no SPM instruction; the
    bootloader does. AVRs without brown-out detection can corrupt flash as the power falls, so every unplug
    is a chance. To do: read the descriptor back, flash that board again, and read the fuses (the
    chip can read its own; changing them needs an ISP programmer). Until then the `osccal.c` hang is a real bug, but probably not what stopped the first board.
  - Confirmed on the third board: 10 of 10 reads of its report descriptor are the same, right up to byte 42
    and 0xff from byte 43 (flash 0xc0) to the end. The page at 0xc0 is blank.
- 2026-12-26 — Fuses of the third board, read by a test build (it works again after flashing): lock 0xff,
  extended 0xfe, high 0xdf, low 0xf1. BODLEVEL is 111: **brown-out detection is off**, and self-programming
  is on, as the bootloader needs. So corruption as the power falls is possible; it has not been seen
  happening. The reset pin and SPI programming are enabled, so an ordinary ISP programmer can set the
  fuses: high 0xdd for 2.7 V (0xdc is 4.3 V, close to what USB power gives). CRC-16 of flash 0x1780 to
  0x1fff: 0x2597, to compare with other boards.
  - Idea, not tried: at an unplug the lines look like a USB reset, so `calibrateOscillator()` may run with no
    frames and raise the clock while the power falls. Stop it at the first measurement that times out.
- 2026-12-26 — Did that: `calibrateOscillator()` stops at the first measurement that is 0 or under a quarter
  of a frame, and keeps the old setting. `test/test_osccal.c` checks that the clock is never raised
  without frames. Host tests and builds only: not on a board yet, and not shown to prevent the corruption.
  Mark has no ISP programmer yet; a USBasp or an Arduino with ArduinoISP would do.
- 2026-12-26 — Commit 685c6a9 on the third board, uploader start: `./check.py --runs 20` FAIL. All 80 requests
  of the 20 rounds were answered; the R after them, for the link check, was missed twice in a row, and the
  next R was answered. Setting 145 at the first R, 144 after round 20, 143 after the misses; 2 packets
  damaged and 2 moves in all. No kernel errors.
  - From round 20's R to the R after the misses, 59 reports arrived, where 3 requests normally give about 20.
    So reports did reach the device. Repeats would fit: the host sends again when it does not hear the
    device's ACK. Not confirmed.
  - The same again without a replug: PASS, 80 of 80, no miss. 4 damaged and 4 moves by its first R, then none
    in 539 reports, at 144. So the calibration change works on a board; the rare misses remain.
- 2026-12-27 — Branch `toggle-reset`, from a report by another project's USB host test (third board, 685c6a9):
  - Seen there: after a host restart without a replug, the first key press of the first answer can be lost,
    with one data toggle error counted by the host. Cause, confirmed in the source: V-USB resets the toggle
    on SET_INTERFACE but not on SET_CONFIGURATION. The review of 2026-12-21 had this wrong.
  - Fixed in the vendored `usbdrv.c`: SET_CONFIGURATION resets it, and both requests first drop a report
    still queued, which would otherwise go out with the wrong toggle.
  - Also seen there, twice: the host stopped collecting reports in the middle of an answer; the LED stayed
    on, and the device did not enumerate again until a replug. `send_report()` waited with no limit, and
    `tune_poll()` does not run meanwhile, so a poor calibration at the restart would never be corrected.
    That fits, but it is not shown to be the cause.
  - Now an answer is abandoned when the host resets or configures the device, or leaves a report waiting for
    1 s. A report with no keys replaces the one waiting, so no key stays down. The clock search no longer
    takes silence for a deaf setting before the host has configured the device (no test covers this yet).
  - New host test, `test/test_sketch.cpp`: the sketch and V-USB's C code against a simulated host that checks
    the toggle. 154 checks pass. With the old driver, or without the drop, it fails; without the abandoning
    it never ends. 5330 B flash of 6012, 132 B RAM.
  - To do: on a board, `check.py`, then host restarts without a replug, between and in the middle of answers.
- 2026-12-27 — PROTOCOL.md (Mark agreed; still the version 1 draft): wait 100 ms after an answer, when an
  answer is abandoned, and empty reports at any time.
- 2026-12-27 — Paused until the programmer arrives. Now rewritten; PLAN.md has the steps for the fuses. The
  other project was told that the fix is not on a board yet.
- 2026-12-30 — avrdude 7.1 is installed; its package brings a udev rule for the USBasp. The programmer was not
  on USB yet, so nothing has been read from a board.
- 2026-12-30 — The USBasp works without sudo. Its firmware cannot set the clock ("cannot set sck period"), so
  `-B` has no effect; the reads are good all the same.
- 2026-12-30 — Board 1 read with it, three times, all the same: signature 1e 93 0b; fuses low 0xf1, high 0xdf,
  extended 0xfe, lock 0xff, as on board 3. Nothing written.
  - Its bootloader is micronucleus 1.06 as published (tag v1.06, `firmware/releases/micronucleus-1.06.hex`)
    except for the page at 0x1fc0, which is blank. The published file has CRC-16 0x2597 from 0x1780 to 0x1fff,
    the same as board 3; board 1 has 0x26d9.
  - So this is the same kind of damage as on board 3: one whole 64-byte page blank. It explains the missing
    bootloader. It fits corruption as the power falls, but does not prove it.
  - The program (5190 bytes) has no blank page. It was not compared with its own build, which was not kept.
- 2026-12-30 — Board 1 repaired (Mark agreed): only the page at 0x1fc0 written, from the published 1.06, with
  `avrdude -D` (no erase, so the rest stays). The whole flash then matched the expected image, twice.
  - Then the high fuse set to 0xdd (brown-out at 2.7 V, Mark's choice). Read back twice: low 0xf1, high 0xdd,
    extended 0xfe, lock 0xff; flash still as expected. Not tried on USB yet.
  - `avrdude` leaves trailing 0xff out of the files it reads: pad them to 8192 bytes before comparing.
- 2026-12-30 — Board 1 on USB again: bootloader seen (1.6), `toggle-reset` flashed, no upload errors. After a
  replug: bootloader for 5 s, then the keyboard; `./check.py --runs 20` PASS, 80 of 80, no miss, negative
  checks clean. 518 reports arrived, 0 damaged, 0 moves, OSCCAL 132, no kernel errors. The first run of
  `toggle-reset` on a board, and of brown-out detection. One replug says little about the flash losses.
- 2026-12-30 — Board 2 read with the USBasp, three times, all the same: signature and fuses as on boards 1 and 3.
  Its bootloader is the published 1.06 with no difference, and its program has no blank page. High fuse set to
  0xdd and read back twice; flash unchanged after it.
- 2026-12-30 — Board 2 on USB after its fuse was set:
  - First plug-in: it did not enumerate (descriptor reads failed with -32, then -71), and no keyboard followed.
    Cause not known: a poor contact would fit. The next plug-in, same port, was normal.
  - `toggle-reset` flashed; the uploader lost the device during the erase and reconnected, as seen before.
    Started by the uploader, the keyboard took 11 s to enumerate, with one error (-62).
  - After a replug it enumerated cleanly. `./check.py --runs 20` PASS, 80 of 80, no miss, negative checks clean.
    525 reports arrived, 0 damaged, 0 moves, OSCCAL 128, no kernel errors.
- 2026-12-30 — Board 4 read with the USBasp, three times, all the same: signature and fuses as on the others. Its
  bootloader is the published 1.06, its program has no blank page, and the whole flash differs from board 2's
  (same firmware, before today's flashing) in one byte only. High fuse set to 0xdd and read back twice; flash
  unchanged after it.
- 2026-12-30 — Board 4 on USB after its fuse was set: enumerated at the first plug-in; `toggle-reset` flashed (the
  uploader lost the device during the erase and reconnected). After a replug, `./check.py --runs 20` PASS, 80 of
  80, no miss, negative checks clean. 524 reports arrived, 0 damaged, 0 moves, OSCCAL 130, no kernel errors for it.
- 2026-12-30 — Board 3 read with the USBasp, three times, all the same: signature and fuses as its own firmware read
  them. Its bootloader is the published 1.06. Its program is a rebuild of 685c6a9, except where the bootloader
  puts its own values: the reset and pin-change vectors, and 6 bytes at 0x177a. So it has lost nothing since it
  was reflashed on 2026-12-26. High fuse set to 0xdd and read back twice; flash unchanged after it.
- 2026-12-30 — Board 3 on USB after its fuse was set: enumerated at the first plug-in; `toggle-reset` flashed (lost
  during the erase and reconnected, as before). After a replug, `./check.py --runs 20` PASS: 80 of 80, one of them
  missed and asked again. 519 reports arrived, 1 damaged, 1 move, OSCCAL 144, no kernel errors.
  - The miss was a V that got A's answer. It fits one lost report: `check.py` sets the three LEDs one after the
    other, so Linux can send Num alone, then all three. Without the last one the device sees 1, then 0: the A
    command. Not confirmed (which report was damaged is not recorded). PROTOCOL.md already says to ask again when
    the response is another command's.
  - Today, over the four boards: 1 miss in 321 requests.
- 2026-12-30 — Host restarts with `toggle-reset` on board 4, reported by the other project: its unmodified test
  passes 5 times out of 5, 45 requests, none missed. With the old firmware this case lost the first character. The
  report does not say whether a restart in the middle of an answer was tried.
- 2026-12-30 — Mark decided: no replug test, since putting the clip on again is more likely to damage a board;
  PROTOCOL.md gets the measured power-on time (from 2026-12-26); merge and tag.
- 2026-12-30 — `toggle-reset` merged into `main`, fast-forward, and tagged `v1`. Host tests pass, and a build of it is
  the same, byte for byte, as what was flashed. Not tested on a board: a host restart in the middle of an answer.
