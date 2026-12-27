// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// For the host test of the vendored osccal.c: just what it needs from avr/io.h and
// usbdrv.h (whose include guard is set, so that the real one adds nothing).

#ifndef STUB_AVR_IO_H
#define STUB_AVR_IO_H

#include <stdint.h>

#define __usbdrv_h_included__
#define F_CPU 16500000L

extern volatile uint8_t OSCCAL;
unsigned usbMeasureFrameLength(void);

#endif // STUB_AVR_IO_H
