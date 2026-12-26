// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Finding a working OSCCAL while running; see tune.h.

#include "tune.h"

// Neighbours in the order tried, for damage: slower first, as the calibration errs
// fast. For silence the other way round: on the first board the setting that heard
// nothing was just below the good ones, and those just above them damaged data.
static const int8_t offset[] = {0, -1, 1, -2, 2};
#define N_OFFSET (sizeof(offset) / sizeof(offset[0]))

void tune_init(struct tune *t, uint8_t osccal)
{
    t->home = osccal;
    t->cur = osccal;
    t->tried = 0;
    t->dir = 1;
    t->good = 0;
    t->since = 0;
    t->heard = 1;
}

static void next(struct tune *t, uint32_t now)
{
    do {
        if (++t->tried >= N_OFFSET) {
            t->tried = 0;            // none is better: back to home
            t->heard = 0;
        }
        t->cur = t->home + t->dir * offset[t->tried];
    } while ((t->cur ^ t->home) & 0x80);   // the ATtiny85's two ranges meet at 128
    t->good = 0;
    t->since = now;
    t->moves++;
}

uint8_t tune_step(struct tune *t, uint32_t now, uint8_t osccal, uint8_t bad, uint8_t good,
                  uint32_t waiting)
{
    if (osccal != t->cur)
        tune_init(t, osccal);        // calibrated again
    if (!waiting)
        t->heard = 1;
    uint32_t here = now - t->since;  // a report may have been waiting since before the move
    if (bad) {
        if (!t->tried)
            t->dir = 1;
        next(t, now);
    } else if (waiting >= TUNE_SILENT_MS && here >= TUNE_SILENT_MS) {
        if (t->tried || t->heard || here >= TUNE_RETRY_MS) {
            if (!t->tried)
                t->dir = -1;
            next(t, now);
        }
    } else if (t->tried) {
        if (good > TUNE_GOOD - t->good)
            good = TUNE_GOOD - t->good;
        t->good += good;
        if (!waiting && t->good >= TUNE_GOOD) {
            t->home = t->cur;        // this one works
            t->tried = 0;
        }
    }
    return t->cur;
}
