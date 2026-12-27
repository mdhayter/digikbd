// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Host test of digikbd's OSCCAL search (digikbd/tune.c), against a model of what
// the first board did: settings lo..hi receive, the next ones out damage data,
// and "deaf" ones hear nothing, polls included.

#include <stdio.h>

#include "../digikbd/tune.h"

static int failures, checks;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);               \
            printf(__VA_ARGS__);                                      \
            printf("\n");                                             \
        }                                                             \
    } while (0)

struct model { int lo, hi, deaf; };  // deaf: a setting that hears nothing, or -1

static uint32_t sent;                // the last report: when, and
static int out;                      // whether it still waits for the host

// One damaged packet, and the report that the sketch sends after the move.
static uint8_t damage(struct tune *t, uint8_t osccal, uint32_t now)
{
    uint8_t n = tune_step(t, now, osccal, 1, 0, 0);
    if (n != osccal) {
        out = 1;
        sent = now;
    }
    return n;
}

// Run for ms, with a data packet every gap ms (0: an idle host). Returns the
// packets lost; *osccal is updated. gap < 0: the host is asleep.
static int run(struct tune *t, const struct model *m, uint8_t *osccal, uint32_t *now, int ms, int gap)
{
    int lost = 0;
    for (int i = 0; i < ms; i++, (*now)++) {
        int deaf = *osccal == m->deaf, ok = *osccal >= m->lo && *osccal <= m->hi;
        int pkt = gap > 0 && i % gap == 0;
        if (pkt && !ok)
            lost++;
        // A report goes out after a move, and is collected 10 ms later unless the
        // setting is deaf or the host is asleep (gap < 0).
        if (out && !deaf && gap >= 0 && *now - sent >= 10)
            out = 0;
        uint8_t was = *osccal;
        *osccal = tune_step(t, *now, was, pkt && !ok && !deaf, pkt && ok, out ? *now - sent : 0);
        if (!out && *osccal != was) {
            out = 1;
            sent = *now;
        }
    }
    return lost;
}

int main(void)
{
    uint32_t starts[] = {0, 0xffffff80u};
    for (int s = 0; s < 2; s++) {
        for (int start = 129; start <= 134; start++) {
            struct model m = {131, 132, start == 130 ? -1 : 130};   // a deaf start is not found
            struct tune t = {0};
            uint8_t o = (uint8_t)start;
            uint32_t now = starts[s];
            tune_init(&t, o);
            int lost = run(&t, &m, &o, &now, 3000, 50);
            CHECK(o == 131 || o == 132, "from %d ends at %d", start, o);
            CHECK(lost <= 8, "from %d loses %d", start, lost);
            CHECK(run(&t, &m, &o, &now, 3000, 50) == 0, "from %d is not settled", start);
        }
    }

    struct model m = {131, 132, 130};
    struct tune t = {0};
    uint32_t now = 5;
    uint8_t o = 133;
    tune_init(&t, o);
    CHECK(run(&t, &m, &o, &now, 1000, 50) == 1 && o == 132, "133: one loss, then 132 (at %d)", o);

    // A stray damaged packet in the working range: 131 -> 130 (deaf) -> 132.
    tune_init(&t, o = 131);
    o = damage(&t, o, now);
    CHECK(o == 130, "tries 130");
    run(&t, &m, &o, &now, 150, 0);
    CHECK(o == 132, "leaves a deaf setting without any data (at %d)", o);
    CHECK(run(&t, &m, &o, &now, 1000, 50) == 0, "loses nothing more");

    // No damage: never moves, busy or idle.
    tune_init(&t, o = 131);
    uint8_t moves = t.moves;
    run(&t, &m, &o, &now, 5000, 7);
    run(&t, &m, &o, &now, 5000, 0);
    CHECK(o == 131 && t.moves == moves, "stays put");

    // An idle host after a move: stays where polls are heard.
    tune_init(&t, o = 133);
    o = damage(&t, o, now);
    run(&t, &m, &o, &now, 5000, 0);
    CHECK(o == 132, "waits at 132 (at %d)", o);

    // The host goes to sleep just after a move: one round, home, and works on waking.
    tune_init(&t, o = 132);
    moves = t.moves;
    o = damage(&t, o, now);
    run(&t, &m, &o, &now, 60000, -1);
    CHECK(o == 132 && (uint8_t)(t.moves - moves) == 5, "asleep: at %d after %d moves", o,
          (uint8_t)(t.moves - moves));
    CHECK(run(&t, &m, &o, &now, 3000, 50) == 0, "works after the host wakes (at %d)", o);

    // Drift: the window moves down while running, one step at a time.
    tune_init(&t, o = 135);
    int lost = 0;
    for (int hi = 135; hi >= 131; hi--) {
        struct model d = {hi - 1, hi, hi - 2};
        lost += run(&t, &d, &o, &now, 3000, 50);
        CHECK(o == hi || o == hi - 1, "window up to %d, at %d", hi, o);
    }
    CHECK(lost <= 12, "drift loses %d", lost);

    // The ranges meet at 128: never crossed, from either side.
    struct model none = {300, 300, -1};
    for (int start = 126; start <= 129; start++) {
        tune_init(&t, o = (uint8_t)start);
        for (int i = 0; i < 40; i++) {
            run(&t, &none, &o, &now, 20, 20);
            CHECK(((o ^ start) & 0x80) == 0, "%d crossed to %d", start, o);
        }
    }

    // A USB reset calibrates again: search around the new value.
    tune_init(&t, 140);
    o = tune_step(&t, now, 132, 0, 0, 0);
    CHECK(o == 132 && t.home == 132 && t.tried == 0, "takes the new calibration");

    printf("tune: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
