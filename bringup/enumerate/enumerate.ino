// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Bring-up (PLAN.md step 1): enumerate as DigiKeyboard (16c0:27db; since the
// vendored library, libraries/DigiKeyboard, danjovic's with LEDs) and keep USB serviced, but never send a key, so it is safe to plug into a
// desktop. The on-board LED (P1) blinks once a second to show the sketch runs.

#include "DigiKeyboard.h"

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
    digitalWrite(LED_BUILTIN, HIGH);
    DigiKeyboard.delay(100);    // keeps calling usbPoll()
    digitalWrite(LED_BUILTIN, LOW);
    DigiKeyboard.delay(900);
}
