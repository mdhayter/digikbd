# digikbd

A USB keyboard for testing USB hosts. It runs on a Digispark (ATtiny85, V-USB, low speed) and types
known text, but only when the host asks for it through the keyboard LEDs. That lets keyboard tests of a
USB host stack run with nobody at the keyboard.

- [PROTOCOL.md](PROTOCOL.md): how a host asks, and what comes back.
- [PLAN.md](PLAN.md): the design, the tools (command line only), and the steps.
- [STATUS.md](STATUS.md): where things stand.

Built on danjovic's DigiKeyboard with LED support and on V-USB, and licensed GPLv2
([LICENSE](LICENSE)).
