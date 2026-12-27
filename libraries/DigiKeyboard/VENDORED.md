# Vendored: danjovic's DigiKeyboard with LED support

- **From:** <https://github.com/Danjovic/DigistumpArduino>, `digistump-avr/libraries/DigisparkKeyboard/`
- **Commit:** `109617be026cb8b483782f30778c4c6e00c89bf6` (2020-03-08, "Add example with LEDs")
- **Copied:** 2026-12-21, every file in that directory except build leftovers (`osccal.o`,
  `osccal.c.lst`) and `examples/`. Its `DigiKeyboardLEDs` example is in `bringup/DigiKeyboardLEDs/`,
  unchanged.
- **Licence:** V-USB is GNU GPL v2 or v3, or commercial (`License.txt`, `CommercialLicense.txt`). The
  Digistump and danjovic changes are under the same terms. digikbd uses it under GPLv2.
- **USB IDs:** 16c0:27db is Objective Development's shared keyboard ID, under `USBID-License.txt`.

The whole library is vendored, not only `DigiKeyboard.h` and `usbconfig.h`, because V-USB's
`usbdrv.c` compiles against the `usbconfig.h` beside it. With only those two copied, the core's V-USB
would be built with the core's config (35-byte descriptor, no `usbFunctionWrite`). danjovic's V-USB is
also newer (20100715, against the core's 20090822 with backports).

The folder is named `DigiKeyboard`, after the header, so arduino-cli picks it over the core's
`DigisparkKeyboard` (the build log says `Used: .../libraries/DigiKeyboard`). This needs the repo to be
arduino-cli's user directory, which `arduino-env-<host>.sh` sets.

## Changes
Each one is marked in the file with a `digikbd <date>` comment.

| file | change | why |
|---|---|---|
| `DigiKeyboard.h` | `usbHidReportDescriptor` is `uchar`, not `char` | avr-gcc 7 rejects the narrowing in C++; the core does the same |
| `usbdrv.h` | `usbDescriptorHidReport` declared `uchar`, not `char` | to match |
| `osccal.c` | `#include "usbdrv.h"` | declares `usbMeasureFrameLength()`; the core does the same |
| `osccal.c` | the last loop runs 3 times, not while `OSCCAL <= trialValue + 1`; a result more than 3 % off is dropped for the setting from before; the search stops at the first measurement that cannot be a frame | with no frames to measure, `trialValue` was 255 and the loop never ended, with interrupts off: the device was dead until unplugged. It also raised the clock, which must not happen as the power falls |
| `DigiKeyboard.h` | handles HID GET_PROTOCOL and SET_PROTOCOL (`protocolValue`) | boot devices must (HID 1.11, 7.2.5–6), and TinyUSB's host sets the protocol. Before, SET was acknowledged by accident and GET returned no data. The report is the boot report either way |
| `usbconfig.h` | `USB_RX_USER_HOOK` calls `digikbdRxHook()` if the sketch has one (weak symbol) | V-USB ACKs packets without checking their CRC; `digikbd.ino` checks it, to correct the oscillator (`tune.h`) |
| `usbdrv.c` | SET_CONFIGURATION resets the data toggle; it and SET_INTERFACE first drop a queued report (`usbDropQueued()`) | USB requires the reset (USB 2.0, 9.1.1.5). Without it, a host that restarts without a replug can lose the first key press |

## Checked
- Report descriptor: 63 bytes, a boot keyboard with a 5-bit LED output (Num, Caps, Scroll, Compose,
  Kana) and 3 bits of padding. The interface is class 3, subclass 1, protocol 1.
- `usbconfig.h`: `USB_CFG_IMPLEMENT_FN_WRITE 1`, `USB_CFG_HID_REPORT_DESCRIPTOR_LENGTH 63`, D- on PB3,
  D+ on PB4, pin-change interrupt, oscillator calibrated from the frame length (`osccal.c`).
- LEDs: SET_REPORT with `wLength == 1` goes to `usbFunctionWrite`, which stores the byte in
  `ledState`, and `DigiKeyboard.getLEDs()` returns it.

## Quirks the firmware must allow for
- `ledState` starts at `0xff` until the host first sets the LEDs.
- `sendKeyPress()` puts the key in `keycode[1]`, leaving `keycode[0]` empty. Hosts that look only at
  the first key slot would miss it. The firmware sends its own reports, with the key in `keycode[0]`.
- `write()` / `print()` use Right Shift, but PROTOCOL.md says Left Shift. The firmware does not use
  them.
- `sendKeyPress()` waits for the interrupt endpoint with `usbPoll()` and `_delay_ms(5)`.
