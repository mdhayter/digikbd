# digikbd LED protocol

How a USB host asks digikbd to type, using nothing but the keyboard's LED output report. This is the
contract between the firmware here and the tests that use it (for example Wren's USB host tests).
Protocol version 1.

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
| 5 (Num + Scroll) | `<R:` + 8 lowercase hex digits + `:` + 2 lowercase hex digits of CRC-8 + `>` |
| 7 (all) | `<V:digikbd 1>`: the protocol version |
| 2, 3 or 6 (Caps with others) | nothing; disarms |

- **One command per arm.** After a response, or a disarm, the host arms again for the next command.
  LED changes while the device types are ignored.
- **Keys:** US layout. Each character is a press and a release; capitals and shifted symbols use Left
  Shift. Enter is usage 0x28.
- **A** covers lower and upper case, digits and space. **B** covers every symbol, with and without
  Shift, which checks the host's whole keycode table. **R** is fresh text each time, as described
  below. **V** lets a test check that the firmware speaks the protocol version it expects.

## The random response
- **Value:** 32 bits, typed as 8 lowercase hex digits, most significant first.
- **CRC-8:** CRC-8/SMBUS (polynomial 0x07, initial value 0x00, not reflected, no final XOR), over the
  8 hex characters as typed (ASCII). For example, the CRC of `"12345678"` is that algorithm's result
  over the bytes 0x31 to 0x38.
- **Source:** the ATtiny85 has no random number generator. The value mixes the timer counts at the
  moment the command settles (the host's timing jitter) with a counter kept in EEPROM and bumped once
  per power-up, so consecutive responses differ.
- **What the host checks:** the CRC, and that two R responses in one run differ. That shows the text
  is fresh, not stale buffered input.

## Timing
- **Typing:** V-USB polls the interrupt endpoint every 10 ms, and each character takes a press and a
  release, so the device types about 50 characters a second. A response takes 1–2 s.
- **Power-on:** the Micronucleus bootloader runs for about 5 s after every power-up. It enumerates as
  16d0:0753 (vendor class), then disconnects, and digikbd attaches as 16c0:27db.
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
