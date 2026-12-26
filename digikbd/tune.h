// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Finding a working OSCCAL while running. V-USB calibrates the RC oscillator
// once per USB reset, but only about two OSCCAL steps receive reliably, and the
// calibration can miss them. V-USB ACKs without checking the CRC, so a damaged
// packet is lost for good; the sketch counts those and gives them to
// tune_step(), which moves to a neighbouring setting and keeps it once data
// arrives intact. A setting can also hear nothing at all, which damages nothing:
// that shows as reports the host does not collect. Plain C, so that it also builds on a PC for the host test.

#ifndef DIGIKBD_TUNE_H
#define DIGIKBD_TUNE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TUNE_GOOD 2                  // keep a setting after this many intact data packets
#define TUNE_SILENT_MS 100           // a report waiting this long: the host's polls are not heard
#define TUNE_RETRY_MS 1000           // no setting hears any (host asleep?): wait before trying again

struct tune {
    uint8_t home;                    // the setting to search around
    uint8_t cur;                     // the setting in use
    uint8_t tried;                   // 0: settled at home; else which neighbour
    int8_t dir;                      // 1: slower neighbours first; -1: faster first
    uint8_t good;                    // intact data packets at this neighbour
    uint8_t heard;                   // a report was collected since the last full round
    uint8_t moves;                   // settings tried since power-up (wraps)
    uint32_t since;                  // when cur was set (ms)
};

void tune_init(struct tune *t, uint8_t osccal);

// Call often. osccal: the register now (a USB reset may have changed it). bad:
// nonzero if a damaged packet came since the last call. good: intact data packets
// since then. waiting: how long the last interrupt report has waited for the host
// to collect it (ms, 0 if collected). Returns the OSCCAL to use.
uint8_t tune_step(struct tune *t, uint32_t now, uint8_t osccal, uint8_t bad, uint8_t good,
                  uint32_t waiting);

#ifdef __cplusplus
}
#endif

#endif // DIGIKBD_TUNE_H
