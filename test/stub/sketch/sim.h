// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// For test_sketch: what the sketch, DigiKeyboard.h and V-USB need from Arduino and
// avr-libc. The other headers here only include this one.

#ifndef STUB_SIM_H
#define STUB_SIM_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
extern volatile uint8_t PORTB, DDRB, PCMSK, GIMSK, GIFR, OSCCAL, TCNT1;
uint8_t sim_pinb(void);              // the USB lines
void sim_ms(void);                   // 1 ms passes
extern uint32_t sim_now;             // ms
#ifdef __cplusplus
}
#endif

#define PINB sim_pinb()
// usbdrv.h tests for these with #ifdef.
#define GIMSK GIMSK
#define GIFR GIFR
#define PCIE 5
#define PCIF 5
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_byte_near(p) pgm_read_byte(p)
#define cli()
#define sei()
#define _delay_ms(n) do { for (int i_ = 0; i_ < (n); i_++) sim_ms(); } while (0)

#define millis() sim_now
#define micros() (sim_now * 1000)
#define LED_BUILTIN 1
#define OUTPUT 1
#define HIGH 1
#define LOW 0
#define pinMode(p, m)
#define digitalWrite(p, v)
#define eeprom_read_dword(p) 0
#define eeprom_update_dword(p, v) ((void)(v))

#ifdef __cplusplus
struct Print {
    virtual size_t write(uint8_t) = 0;
};
#endif

#endif // STUB_SIM_H
