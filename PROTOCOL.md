# digikbd LED protocol

How a USB host asks digikbd to type, using nothing but the keyboard's LED output report. This is the
contract between the firmware here and the tests that use it (for example Wren's USB host tests).
Protocol version 1, final since the `v1` tag (2026-12-30).

## LEDs
- The host sets the LEDs with the boot keyboard's output report: a 1-byte HID SET_REPORT (report type
  Output) on the control endpoint. It is the same request a PC sends when Num Lock changes.
- Bits: Num Lock = bit 0, Caps Lock = bit 1, Scroll Lock = bit 2. Compose and Kana (bits 3 and 4) are
  ignored.
- The device acts on **settled** states. An LED state counts once it has been unchanged for 50 ms, so
  a host can send several reports in a row. Hosts should hold each state for at least 100 ms.

## Arming
- **Arm:** settled 7 (all three on), then settled 0. Nothing else makes the device type.
- The arm lasts 2 s. If no command arrives in that time, the device disarms.
- Why: plugged into a PC, the device must never type on its own. Nobody presses all three lock keys
  together by accident, and a desktop that resyncs lock LEDs across keyboards rarely sets all three.

## Commands
While armed, the host sends one settled state, then settled 0. The device types its response once it
sees the 0. So all LEDs, Caps Lock included, are off while it types, and a PC types the text with the
right case. Commands use Num and Scroll only.

| state, then 0 | response (each ends with Enter) |
|---|---|
| 1 (Num) | `<A:The quick brown fox jumps over the lazy dog 0123456789>` |
| 4 (Scroll) | `<B:` + every printable US-ASCII character from `!` (0x21) to `~` (0x7e), in order, + `>` |
| 5 (Num + Scroll) | `<R:` + 8 random hex digits + `:` + four counts + `:` + CRC-8 + `>`; see The random response |
| 7 (all) | `<V:digikbd 1>`: the protocol version |
| 2, 3 or 6 (Caps with others) | nothing; disarms |

- **One command per arm.** After a response, or a disarm, the host arms again for the next command.
  LED changes while the device types are ignored.
- **Wait 100 ms after an answer** before changing the LEDs. The device is still typing when Enter's press
  arrives, because the release follows, so a change sent at once is ignored and looks like a lost report.
- **Cut-off answers:** the device abandons an answer if the host resets or configures it, or does not
  collect a report for 1 s. It does not type the rest later: arm again.
- **Keys:** US layout. Each character is a press and a release; capitals and shifted symbols use Left
  Shift. Enter is usage 0x28.
- **A** covers lower and upper case, digits and space. **B** covers every symbol, with and without
  Shift, which checks the host's whole keycode table. **R** is fresh text each time, as described
  below. **V** lets a test check that the firmware speaks the protocol version it expects.

## The random response
`<R:value:received:damaged:moves:setting:crc>`, for example `<R:12345678:0132:03:02:90:0a>`. Every
field is lowercase hex, most significant digit first, with a fixed number of digits.

| field | digits | what |
|---|---|---|
| value | 8 | 32 random bits |
| received | 4 | LED reports that arrived intact |
| damaged | 2 | packets that arrived with a bad CRC16 |
| moves | 2 | times the device tried another clock setting |
| setting | 2 | the clock setting in use (OSCCAL) |
| crc | 2 | CRC-8 of everything between `<R:` and the last `:` |

- **Counts:** they run from power-up and wrap to 0, so compare two R responses. A report can also be
  lost without counting as damaged: compare *received* with the number sent.
- **Setting:** good values differ between boards, so do not test for one.
- **CRC-8:** CRC-8/SMBUS (polynomial 0x07, initial value 0x00, not reflected, no final XOR), over the
  characters as typed (ASCII), the inner colons included.
- **Source:** the ATtiny85 has no random number generator. The value mixes the timer counts at the
  moment the command settles (the host's timing jitter) with a counter kept in EEPROM and bumped once
  per power-up, so consecutive responses differ.
- **What the host checks:** the CRC, and that two R responses in one run differ. That shows the text
  is fresh, not stale buffered input.

## Lost reports
The device's clock is an RC oscillator, and V-USB acknowledges a report before anything checks it. So a
report can be lost although the host saw it acknowledged. The device then moves its clock to a setting
that works, but it cannot get the lost report back. A host test should:
- **Warm up** after the device attaches: send about 30 harmless reports over a second, Num on and off.
  Without all three LEDs on, nothing can be typed. This gives the device reports to tune on.
- **Get an early R** straight after the warm-up, to compare later counts with. A miss on it counts too.
- **Ask again** if no response starts within 2 s of the final 0, or if the response is another
  command's. Arm from the start each time. Ask up to three times, and report every miss. Three misses
  in a row is a failure.
- **After a double miss, ask for R** and compare its counts with the last R's. Each request sends at
  least 4 reports, one for each LED state; a host may send more. The R request's own reports count too.

| since the last R | what it suggests |
|---|---|
| *received* rose by less than was sent, and *damaged* rose | reports arrived corrupted: the device's clock, or the host's signal or timing |
| *received* rose by less than was sent, *damaged* did not | reports never arrived: the host did not send them, or the device did not hear them |
| *received* rose by at least what was sent | the LED side probably works: look at the LED values and their timing, or at how the host reads key presses |

- **Look for a pattern:** the device's own misses should be rare and scattered. If the same step fails
  every time, suspect the host. When in doubt, run `check.py` on the same device from Linux.

`check.py` is stricter: it fails on two misses in a row, because it checks the device, where a host test
checks the host. Double misses from working devices have been seen twice: once on the first request
after a power-on, with nothing damaged (cause not known), and once in the middle of use, with one
damaged report. The next request was answered each time.

The device sends an empty report (no keys) after moving its clock, to see that the host still polls it, and
after abandoning an answer, so that no key stays down. A host must accept one at any time.

## Timing
- **Typing:** V-USB polls the interrupt endpoint every 10 ms, and each character takes a press and a
  release, so the device types about 50 characters a second. A response takes 1–2 s.
- **Power-on:** the Micronucleus bootloader runs for about 5 s after every power-up. It enumerates as
  16d0:0753 (vendor class), then disconnects, and digikbd attaches as 16c0:27db.
  - Measured on one board, five power-ups by hand on a Linux PC: the keyboard is ready about 6.5 s after
    power-on (6.47–6.52 s, the hand's delay included).
  - A host whose port VBUS is always on sees the keyboard straight away, unless it was just plugged
    in.
  - A host that switches VBUS must allow about 8 s, ignore the bootloader's device, and treat the
    detach and reattach as normal.

## Only if needed: host-chosen values
Do this only if the fixed commands leave a gap in what the tests cover.

- The host chooses the value and clocks it in: Scroll as the clock, Num as the data, 16 or 32 bits.
- The device then types it back with its CRC.
- This tests the LED path bit by bit, but it is slow: two settled states a bit, about 200 ms each.
- It would be protocol version 2, selected by a new command.
