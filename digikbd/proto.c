// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// digikbd protocol logic; see proto.h and PROTOCOL.md.

#include "proto.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#define ROM_BYTE(p) pgm_read_byte(p)
#else
#define PROGMEM
#define ROM_BYTE(p) (*(const uint8_t *)(p))
#endif

void proto_init(struct proto *p)
{
    p->state = PROTO_IDLE;
    p->cmd = PROTO_CMD_NONE;
    p->raw = PROTO_LED_NONE;
    p->settled = PROTO_LED_NONE;
    p->raw_since = 0;
    p->state_since = 0;
}

static void enter(struct proto *p, uint8_t state, uint32_t now)
{
    p->state = state;
    p->state_since = now;
}

// A new settled state s. Returns a command to type, or PROTO_CMD_NONE.
static uint8_t settled(struct proto *p, uint32_t now, uint8_t s)
{
    switch (p->state) {
    case PROTO_SAW7:
        if (s == 0) {
            enter(p, PROTO_ARMED, now);
            return PROTO_CMD_NONE;
        }
        break;                       // anything else: start again
    case PROTO_ARMED:
        if (s == PROTO_CMD_A || s == PROTO_CMD_B || s == PROTO_CMD_R || s == PROTO_CMD_V) {
            p->cmd = s;
            enter(p, PROTO_CMD, now);
            return PROTO_CMD_NONE;
        }
        enter(p, PROTO_IDLE, now);   // Caps with others: disarm
        return PROTO_CMD_NONE;
    case PROTO_CMD:
        if (s == 0) {
            enter(p, PROTO_IDLE, now);
            return p->cmd;
        }
        break;                       // not 0: disarm, and start again
    default:
        break;
    }
    enter(p, s == 7 ? PROTO_SAW7 : PROTO_IDLE, now);
    return PROTO_CMD_NONE;
}

uint8_t proto_step(struct proto *p, uint32_t now, uint8_t leds)
{
    if (leds == PROTO_LED_NONE)
        return PROTO_CMD_NONE;
    leds &= PROTO_LED_MASK;

    if ((p->state == PROTO_ARMED || p->state == PROTO_CMD) &&
        now - p->state_since >= PROTO_ARM_TIMEOUT_MS)
        enter(p, PROTO_IDLE, now);

    if (leds != p->raw) {
        p->raw = leds;
        p->raw_since = now;
        return PROTO_CMD_NONE;
    }
    if (leds != p->settled && now - p->raw_since >= PROTO_SETTLE_MS) {
        p->settled = leds;
        return settled(p, now, leds);
    }
    return PROTO_CMD_NONE;
}

void proto_resync(struct proto *p, uint32_t now, uint8_t leds)
{
    if (leds != PROTO_LED_NONE)
        leds &= PROTO_LED_MASK;
    p->raw = leds;
    p->settled = leds;
    p->raw_since = now;
    p->cmd = PROTO_CMD_NONE;
    enter(p, PROTO_IDLE, now);
}

uint8_t proto_busy(const struct proto *p)
{
    return p->state == PROTO_ARMED || p->state == PROTO_CMD;
}

static const char text_a[] PROGMEM = "<A:The quick brown fox jumps over the lazy dog 0123456789>";
static const char text_v[] PROGMEM = "<V:digikbd " PROTO_VERSION ">";
static const char hex[] PROGMEM = "0123456789abcdef";

#define B_FIRST 0x21                 // '!'
#define B_LAST 0x7e                  // '~'

static int16_t rom_text(const char *t, uint8_t len, uint8_t i)
{
    if (i < len)
        return ROM_BYTE(t + i);
    return i == len ? '\n' : -1;
}

static char hex_digit(uint8_t n)
{
    return ROM_BYTE(hex + (n & 0x0f));
}

// R's body: value (8 hex digits), received (4), damaged, moves, setting (2 each).
#define R_BODY 22
static char r_body(const struct proto_r *r, uint8_t i)
{
    if (i < 8)
        return hex_digit(r->value >> (4 * (7 - i)));
    if (i > 8 && i < 13)
        return hex_digit(r->received >> (4 * (12 - i)));
    if (i == 8 || (i - 13) % 3 == 0)
        return ':';
    uint8_t v = i < 16 ? r->damaged : i < 19 ? r->moves : r->setting;
    return hex_digit((i - 13) % 3 == 1 ? v >> 4 : v);
}

int16_t proto_char(uint8_t cmd, const struct proto_r *r, uint8_t i)
{
    if (cmd == PROTO_CMD_A)
        return rom_text(text_a, sizeof(text_a) - 1, i);
    if (cmd == PROTO_CMD_V)
        return rom_text(text_v, sizeof(text_v) - 1, i);
    if (cmd != PROTO_CMD_B && cmd != PROTO_CMD_R)
        return -1;

    // "<B:" or "<R:"
    if (i == 0)
        return '<';
    if (i == 1)
        return cmd == PROTO_CMD_B ? 'B' : 'R';
    if (i == 2)
        return ':';
    i -= 3;

    if (cmd == PROTO_CMD_B) {
        uint8_t n = B_LAST - B_FIRST + 1;
        if (i < n)
            return B_FIRST + i;
        if (i == n)
            return '>';
        return i == n + 1 ? '\n' : -1;
    }

    // R: the body, ':', 2 hex digits of CRC-8 over the body, '>'
    if (i < R_BODY)
        return r_body(r, i);
    i -= R_BODY;
    if (i == 0)
        return ':';
    if (i == 1 || i == 2) {
        uint8_t body[R_BODY];
        for (uint8_t k = 0; k < R_BODY; k++)
            body[k] = r_body(r, k);
        uint8_t crc = proto_crc8(body, R_BODY);
        return hex_digit(i == 1 ? crc >> 4 : crc);
    }
    if (i == 3)
        return '>';
    return i == 4 ? '\n' : -1;
}

uint8_t proto_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0;
    while (len--) {
        crc ^= *data++;
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)(crc << 1) ^ 0x07 : (uint8_t)(crc << 1);
    }
    return crc;
}

// US layout: the keys for space and the symbols. Letters and digits are computed.
#define S PROTO_KEY_SHIFT
static const char sym_chars[] PROGMEM = " !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
static const uint8_t sym_keys[] PROGMEM = {
    0x2c,                            // space
    S | 0x1e, S | 0x34, S | 0x20,    // ! " #
    S | 0x21, S | 0x22, S | 0x24,    // $ % &
    0x34, S | 0x26, S | 0x27,        // ' ( )
    S | 0x25, S | 0x2e, 0x36,        // * + ,
    0x2d, 0x37, 0x38,                // - . /
    S | 0x33, 0x33, S | 0x36,        // : ; <
    0x2e, S | 0x37, S | 0x38,        // = > ?
    S | 0x1f, 0x2f, 0x31,            // @ [ backslash
    0x30, S | 0x23, S | 0x2d,        // ] ^ _
    0x35, S | 0x2f, S | 0x31,        // ` { |
    S | 0x30, S | 0x35,              // } ~
};
#undef S
_Static_assert(sizeof(sym_chars) - 1 == sizeof(sym_keys), "sym_chars and sym_keys differ");

uint8_t proto_key(char c)
{
    if (c >= 'a' && c <= 'z')
        return 0x04 + (c - 'a');
    if (c >= 'A' && c <= 'Z')
        return PROTO_KEY_SHIFT | (0x04 + (c - 'A'));
    if (c >= '1' && c <= '9')
        return 0x1e + (c - '1');
    if (c == '0')
        return 0x27;
    if (c == '\n')
        return 0x28;                 // Enter
    for (uint8_t k = 0; k < sizeof(sym_keys); k++)
        if (ROM_BYTE(sym_chars + k) == (uint8_t)c)
            return ROM_BYTE(sym_keys + k);
    return 0;
}

uint32_t proto_mix(uint32_t x)
{
    // MurmurHash3's fmix32: a bijection with good avalanche.
    x ^= x >> 16;
    x *= 0x85ebca6bUL;
    x ^= x >> 13;
    x *= 0xc2b2ae35UL;
    x ^= x >> 16;
    return x;
}
