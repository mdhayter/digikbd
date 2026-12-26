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
#include "tune.h"

#define BOOT_COUNT_ADDR ((uint32_t *)0)   // EEPROM: bumped once per power-up
#define MOD_LEFT_SHIFT 0x02

// Build options (compiler.cpp.extra_flags and compiler.c.extra_flags):
//   -DDIGIKBD_TUNE=0  count damaged packets, but keep the calibrated OSCCAL
//   -DDIGIKBD_SILENCE=0  move only for damaged packets, not when no polls are heard
//   -DDIGIKBD_INJECT  a test: put OSCCAL off by 1 or 2 every 12 s
#ifndef DIGIKBD_TUNE
#define DIGIKBD_TUNE 1
#endif
#ifndef DIGIKBD_SILENCE
#define DIGIKBD_SILENCE 1
#endif

static struct proto proto;
static struct tune tune;
static volatile uint8_t rx_bad, rx_good;  // packets since the last tune_poll()
static uint8_t damaged;                   // counts for R, since power-up
static uint16_t received;
static uint32_t pool;                     // R value state
static uint8_t last_leds = PROTO_LED_NONE;
static uint32_t report_sent;              // when the last report was queued (ms)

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
    report_sent = millis();
}

// Every packet received, from usbconfig.h's USB_RX_USER_HOOK (inside usbPoll). V-USB
// has ACKed it already, so a damaged one cannot be had again. usbdrv.h declares the
// assembler's usbCrc16 without extern "C".
extern "C" unsigned usb_crc16(unsigned data, uchar len) __asm__("usbCrc16");

extern "C" void digikbdRxHook(uchar *data, uchar len)
{
    uint8_t is_setup = usbRxToken == (uchar)USBPID_SETUP;
    if (usb_crc16((unsigned)data, len) != (data[len] | (unsigned)data[len + 1] << 8)) {
        rx_bad = 1;
        damaged++;
    } else if (!is_setup && len) {   // the only data hosts send is LED reports
        received++;
        if (rx_good != 255)
            rx_good++;
    }
}

#ifdef DIGIKBD_INJECT
static void inject_poll(void)
{
    static const int8_t off[] = {2, -1, -2, -1};
    static uint32_t last;
    static uint8_t n;
    if (millis() - last < 12000)
        return;
    last = millis();
    OSCCAL += off[n++ & 3];
}
#endif

// Move to another OSCCAL when packets arrive damaged, or none are heard (tune.h).
// Empty reports (no keys: nothing is typed), after a move and every PROBE_MS, show
// whether the host's polls are heard: it collects them.
#define PROBE_MS 250
static void tune_poll(void)
{
    uint8_t bad = rx_bad, good = rx_good;
    rx_bad = rx_good = 0;
    if (!DIGIKBD_TUNE || !usbConfiguration)
        return;
    uint32_t now = millis();
    uint8_t ready = usbInterruptIsReady(), o = OSCCAL;
    uint8_t n = tune_step(&tune, now, o, bad, good, ready || !DIGIKBD_SILENCE ? 0 : now - report_sent);
    if (n != o)
        OSCCAL = n;
    if (ready && (n != o || now - report_sent >= PROBE_MS))
        send_report(0, 0);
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
    struct proto_r r = {0, received, damaged, tune.moves, OSCCAL};
    if (cmd == PROTO_CMD_R) {
        stir(TCNT1);
        r.value = pool;
    }
    int16_t c;
    for (uint8_t i = 0; (c = proto_char(cmd, &r, i)) >= 0; i++)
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
    tune_init(&tune, OSCCAL);
}

void loop()
{
    DigiKeyboard.update();   // usbPoll()
    tune_poll();
#ifdef DIGIKBD_INJECT
    inject_poll();
#endif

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
