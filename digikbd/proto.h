// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// digikbd protocol logic (PROTOCOL.md): settling, arming, commands, the response
// text, CRC-8 and the US key map. Plain C with no AVR dependency except PROGMEM,
// so that it also builds on a PC for the host test (test/).

#ifndef DIGIKBD_PROTO_H
#define DIGIKBD_PROTO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROTO_VERSION "1"            // typed by the V command; PROTOCOL.md's version

#define PROTO_SETTLE_MS 50           // a state counts once unchanged this long
#define PROTO_ARM_TIMEOUT_MS 2000    // armed with no command: disarm

#define PROTO_LED_MASK 0x07          // Num, Caps, Scroll; Compose and Kana ignored
#define PROTO_LED_NONE 0xff          // the host has not set the LEDs yet

// Commands: the settled LED state that selects them.
#define PROTO_CMD_NONE 0
#define PROTO_CMD_A 1                // Num
#define PROTO_CMD_B 4                // Scroll
#define PROTO_CMD_R 5                // Num + Scroll
#define PROTO_CMD_V 7                // all

enum proto_state {
    PROTO_IDLE,                      // waiting for settled 7
    PROTO_SAW7,                      // saw settled 7, waiting for settled 0
    PROTO_ARMED,                     // armed, waiting for a command state
    PROTO_CMD,                       // have a command state, waiting for settled 0
};

struct proto {
    uint8_t state;                   // enum proto_state
    uint8_t cmd;                     // in PROTO_CMD: the command state
    uint8_t raw;                     // LED state last seen
    uint8_t settled;                 // LED state last settled
    uint32_t raw_since;              // when raw last changed (ms)
    uint32_t state_since;            // when state was entered (ms)
};

void proto_init(struct proto *p);

// Call often (at least every few ms) with the time in ms and the LED byte from
// the host (PROTO_LED_NONE before the first report). Returns a command to type
// (PROTO_CMD_A, _B, _R or _V) when one completes, else PROTO_CMD_NONE. The
// protocol is then disarmed: type the response, then call proto_resync().
uint8_t proto_step(struct proto *p, uint32_t now, uint8_t leds);

// After typing: take the current LED state as already settled (LED changes
// while typing are ignored) and wait for a new arm.
void proto_resync(struct proto *p, uint32_t now, uint8_t leds);

// Nonzero while armed or holding a command (for an indicator LED).
uint8_t proto_busy(const struct proto *p);

// What R types. The counts run from power-up and wrap.
struct proto_r {
    uint32_t value;                  // random
    uint16_t received;               // LED reports that arrived intact
    uint8_t damaged;                 // packets with a bad CRC
    uint8_t moves;                   // OSCCAL settings tried (tune.h)
    uint8_t setting;                 // OSCCAL
};

// Character i of the response to cmd, ending with '\n' (Enter); -1 past the
// end or for an unknown command. r is used by the R command only.
int16_t proto_char(uint8_t cmd, const struct proto_r *r, uint8_t i);

// CRC-8/SMBUS: polynomial 0x07, init 0, not reflected, no final XOR.
uint8_t proto_crc8(const uint8_t *data, uint8_t len);

// The US key for ASCII c (0x20..0x7e or '\n'): the HID usage, with bit 7 set
// when it needs Left Shift. 0 if c has no key.
#define PROTO_KEY_SHIFT 0x80
uint8_t proto_key(char c);

// A 32-bit mixing function (bijective), for the R value.
uint32_t proto_mix(uint32_t x);

#ifdef __cplusplus
}
#endif

#endif // DIGIKBD_PROTO_H
