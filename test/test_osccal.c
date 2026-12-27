// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Host test of the vendored calibrateOscillator() (libraries/DigiKeyboard/osccal.c),
// against a model of the oscillator. It runs with interrupts off, so it must end
// whatever the bus does. The original looped for ever when there were no frames.

#include <avr/io.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#define TARGET 2356                  // a 1 ms frame, as usbMeasureFrameLength counts it

volatile uint8_t OSCCAL;
void calibrateOscillator(void);

static int best;                     // the setting nearest to 16.5 MHz
static enum { FRAMES, SILENCE, TRAFFIC, STOPS } bus;
static int calls, highest, failures, checks;

unsigned usbMeasureFrameLength(void)
{
    calls++;
    if (OSCCAL > highest)
        highest = OSCCAL;
    if (bus == SILENCE || (bus == STOPS && calls > 4))
        return 0;                    // its timeout
    if (bus == TRAFFIC)
        return 100 + calls * 37 % 400;   // gaps between packets, not frames
    double x = TARGET;               // each step is about 0.7 %
    for (int o = OSCCAL; o < best; o++)
        x /= 1.007;
    for (int o = OSCCAL; o > best; o--)
        x *= 1.007;
    return (unsigned)(x + 0.5);
}

static void check(const char *what, int start, int lo, int hi)
{
    calls = highest = 0;
    OSCCAL = (uint8_t)start;
    alarm(2);
    calibrateOscillator();
    alarm(0);
    checks++;
    if (OSCCAL < lo || OSCCAL > hi || calls > 11) {
        failures++;
        printf("FAIL %s: from %d to %d in %d measurements, want %d to %d\n", what, start,
               OSCCAL, calls, lo, hi);
    }
}

static void hang(int sig)
{
    (void)sig;
    static const char msg[] = "FAIL calibrateOscillator() does not end\n";
    if (write(1, msg, sizeof(msg) - 1)) {}
    _exit(1);
}

// With no frames (an unplug, for one) the clock must not be raised: only the
// search's first setting, 128, is tried.
static void check_not_raised(const char *what)
{
    checks++;
    if (calls != 1 || highest > 128) {
        failures++;
        printf("FAIL %s: %d measurements, up to OSCCAL %d\n", what, calls, highest);
    }
}

int main(void)
{
    signal(SIGALRM, hang);
    for (best = 5; best <= 250; best++) {
        bus = FRAMES;
        check("frames", 100, best - 1, best + 1);
    }
    best = 131;
    for (int start = 0; start < 256; start++) {
        bus = SILENCE;
        check("silence", start, start, start);
        check_not_raised("silence");
        bus = TRAFFIC;
        check("traffic", start, start, start);
        check_not_raised("traffic");
        bus = STOPS;
        check("frames that stop", start, start, start);
    }
    printf("osccal: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
