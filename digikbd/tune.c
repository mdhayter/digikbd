// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Finding a working OSCCAL while running; see tune.h.

#include "tune.h"

// Neighbours in the order tried: slower first, as the calibration errs fast.
static const int8_t offset[] = {0, -1, 1, -2, 2};
#define N_OFFSET (sizeof(offset) / sizeof(offset[0]))

void tune_init(struct tune *t, uint8_t osccal)
{
    t->home = osccal;
    t->cur = osccal;
    t->tried = 0;
    t->good = 0;
    t->since = 0;
}

static void next(struct tune *t, uint32_t now)
{
    do {
        if (++t->tried >= N_OFFSET)
            t->tried = 0;            // none is better: back to home
        t->cur = t->home + offset[t->tried];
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
    // Only a new setting is judged by its silence. A report may have been waiting
    // since before the move, so count from the move.
    uint8_t silent = t->tried && waiting >= TUNE_SILENT_MS && now - t->since >= TUNE_SILENT_MS;
    if (bad || silent) {
        next(t, now);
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
