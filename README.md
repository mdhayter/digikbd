# digikbd

A USB keyboard for testing USB hosts. It runs on a Digispark (ATtiny85, V-USB, low speed) and types
known text, but only when the host asks for it through the keyboard LEDs. That lets keyboard tests of a
USB host stack run with nobody at the keyboard.

- [PROTOCOL.md](PROTOCOL.md): how a host asks, and what comes back. Tests are written against this.
- [PLAN.md](PLAN.md): the design, the tools (command line only), and the steps.
- [SETUP.md](SETUP.md): installing the tools, and the versions in use.
- [STATUS.md](STATUS.md): where things stand.

Built on danjovic's DigiKeyboard with LED support and on V-USB, and licensed GPLv2
([LICENSE](LICENSE)).

## Quick start
Set up the tools once per host (SETUP.md), then, from the repo:
```
. ./arduino-env-<host>.sh
arduino-cli compile --fqbn digistump:avr:digispark-tiny --output-dir build/digikbd digikbd
arduino-cli upload  --fqbn digistump:avr:digispark-tiny --input-dir  build/digikbd digikbd
```
Start the upload, then plug the Digispark in (or power its port) within 60 s. When it is done, unplug it
and plug it in again: it is not reliable when the uploader starts it (SETUP.md). After that, every
power-up spends about 5 s in the bootloader (16d0:0753) before the keyboard (16c0:27db) appears.

Check it from Linux:
```
./check.py
```
It grabs the keyboard, so its keys never reach the desktop, asks for every response through the LEDs,
and checks them. Never let it type into a desktop any other way.

Run the tests that need no device:
```
make -C test
```

## Asking it to type
In short (PROTOCOL.md has the details and the timing): hold each LED state for at least 100 ms.
1. Arm: all three LEDs on (Num, Caps, Scroll), then all off.
2. Within 2 s, a command state, then all off.
3. It types the response, ending with Enter. Arm again for the next one.

| command | response |
|---|---|
| Num | `<A:The quick brown fox jumps over the lazy dog 0123456789>` |
| Scroll | `<B:` + every character from `!` to `~` + `>` |
| Num + Scroll | `<R:value:received:damaged:moves:setting:crc>` in hex: a random value, and how well the USB link does |
| all three | `<V:digikbd 1>` |

A request can be lost now and then (PROTOCOL.md, Lost reports): send some harmless LED changes first, and
ask again if there is no answer. `check.py` does both, and reports every miss.

## Layout
| path | what |
|---|---|
| `digikbd/` | the firmware: `digikbd.ino` (USB, EEPROM, timing), and in plain C `proto.c` (the protocol logic) and `tune.c` (keeping the clock right) |
| `libraries/DigiKeyboard/` | danjovic's DigiKeyboard and V-USB, vendored with our changes listed in `VENDORED.md` |
| `bringup/` | sketches for bring-up that never type: `enumerate`, and danjovic's `DigiKeyboardLEDs` |
| `check.py` | the Linux check of a real device |
| `test/` | `test_proto.c`, `test_tune.c` and `test_osccal.c` (the plain C on a PC) and `test_check.py` (`check.py` without a device) |
| `tools/lockkeys.py` | presses the desktop's lock keys from a virtual keyboard, to show it never types unasked |
| `tools/powertime.py` | times power-on → bootloader → keyboard |
| `udev/99-digikbd.rules` | access to the bootloader and the keyboard without root |
| `arduino-cli.yaml`, `arduino-env-<host>.sh`, `setup-tools.sh` | the arduino-cli setup, with its data under `/tools/arduino/<date>` |
