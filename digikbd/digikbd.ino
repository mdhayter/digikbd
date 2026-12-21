// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// digikbd: a Digispark USB keyboard that types known text when the host asks
// through the keyboard LEDs. PROTOCOL.md is the contract; proto.c has the logic.
//
// USB is serviced (usbPoll) at least every few ms, never more than 50 ms apart:
// the main loop polls on every pass, and typing polls while it waits for the
// interrupt endpoint.

#include "DigiKeyboard.h"   // vendored, libraries/DigiKeyboard (danjovic's, with LEDs)
#include <avr/eeprom.h>
#include "proto.h"

#define BOOT_COUNT_ADDR ((uint32_t *)0)   // EEPROM: bumped once per power-up
#define MOD_LEFT_SHIFT 0x02

static struct proto proto;
static uint32_t pool;                     // R value state
static uint8_t last_leds = PROTO_LED_NONE;

// Mix the time of every LED change into the pool: the host's timing jitter.
static void stir(uint32_t extra)
{
    pool = proto_mix(pool + micros() + extra);
}

// One boot keyboard report, key in the first key slot.
static void send_report(uint8_t modifier, uint8_t key)
{
    while (!usbInterruptIsReady()) {
        usbPoll();
        _delay_ms(1);
    }
    keyboard_report_t &r = DigiKeyboard.keyboard_report;
    memset(&r, 0, sizeof(r));
    r.modifier = modifier;
    r.keycode[0] = key;
    usbSetInterrupt((uchar *)&r, sizeof(r));
}

static void type_char(char c)
{
    uint8_t k = proto_key(c);
    if (!k)
        return;
    send_report((k & PROTO_KEY_SHIFT) ? MOD_LEFT_SHIFT : 0, k & ~PROTO_KEY_SHIFT);
    send_report(0, 0);
}

static void type_response(uint8_t cmd)
{
    uint32_t value = 0;
    if (cmd == PROTO_CMD_R) {
        stir(TCNT1);
        value = pool;
    }
    int16_t c;
    for (uint8_t i = 0; (c = proto_char(cmd, value, i)) >= 0; i++)
        type_char((char)c);
}

void setup()
{
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);

    uint32_t boots = eeprom_read_dword(BOOT_COUNT_ADDR) + 1;
    eeprom_update_dword(BOOT_COUNT_ADDR, boots);
    pool = proto_mix(boots);

    proto_init(&proto);
}

void loop()
{
    DigiKeyboard.update();   // usbPoll()

    uint8_t leds = DigiKeyboard.getLEDs();
    if (leds != last_leds) {
        last_leds = leds;
        stir(leds);
    }

    uint8_t cmd = proto_step(&proto, millis(), leds);
    digitalWrite(LED_BUILTIN, proto_busy(&proto) ? HIGH : LOW);
    if (cmd == PROTO_CMD_NONE)
        return;

    digitalWrite(LED_BUILTIN, HIGH);
    type_response(cmd);
    digitalWrite(LED_BUILTIN, LOW);
    proto_resync(&proto, millis(), DigiKeyboard.getLEDs());
    last_leds = DigiKeyboard.getLEDs();
}
