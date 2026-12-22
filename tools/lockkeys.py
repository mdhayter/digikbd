#!/usr/bin/env python3
# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
"""Press the desktop's lock keys from a virtual keyboard, to check that digikbd
never types unasked (PLAN.md, Needs the board, step 5).

Creates a uinput keyboard with only Caps Lock, Num Lock and Scroll Lock, and
presses them at random, alone and together, all three included. The desktop
treats it as a keyboard: it changes the lock state and copies the lock LEDs to
every keyboard, digikbd included, as it would for real lock keys.

Meanwhile it reads (does not grab) digikbd's LEDs and logs what the desktop set,
and says whether it ever sent the arming pattern (settled 7, then settled 0).
With no digikbd plugged in it still runs, and shows whether the desktop follows
the virtual keys. At the end it puts the lock states back as they were.

Needs /dev/uinput, which is root only:
  sudo python3 tools/lockkeys.py [--seconds 60]
Have a scratch text editor focused while it runs: nothing should be typed.
"""

import argparse
import os
import random
import sys
import time

from evdev import UInput, UInputError, ecodes

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import check  # noqa: E402  (finding digikbd)

KEYS = {  # bit in the LED state -> (lock key, LED)
    check.NUM: (ecodes.KEY_NUMLOCK, ecodes.LED_NUML),
    check.CAPS: (ecodes.KEY_CAPSLOCK, ecodes.LED_CAPSL),
    check.SCROLL: (ecodes.KEY_SCROLLLOCK, ecodes.LED_SCROLLL),
}
SETTLE_S = 0.05     # PROTOCOL.md: a state counts once unchanged for 50 ms
POLL_S = 0.005


def led_state(dev):
    """The Num/Caps/Scroll LED state of an input device, as PROTOCOL.md numbers it."""
    on = set(dev.leds())
    return sum(bit for bit, (_, led) in KEYS.items() if led in on)


def names(state):
    n = [name for bit, name in ((1, "Num"), (2, "Caps"), (4, "Scroll")) if state & bit]
    return "+".join(n) if n else "none"


class Watch:
    """Follows one device's LED state; logs changes and settled states."""

    def __init__(self, label, dev, t0):
        self.label, self.dev, self.t0 = label, dev, t0
        self.raw = self.settled = led_state(dev)
        self.since = time.monotonic()
        self.settled_seen = {self.settled}
        self.changes = 0
        self.arm_patterns = 0
        self.prev_settled = None

    def poll(self, verbose):
        now = time.monotonic()
        s = led_state(self.dev)
        if s != self.raw:
            self.raw, self.since = s, now
            self.changes += 1
            if verbose:
                print(f"  {now - self.t0:7.3f} s  {self.label}: {s} ({names(s)})")
        elif s != self.settled and now - self.since >= SETTLE_S:
            if self.settled == 7 and s == 0:
                self.arm_patterns += 1
                print(f"  {now - self.t0:7.3f} s  {self.label}: ARMING PATTERN (settled 7, then 0)")
            self.settled = s
            self.settled_seen.add(s)


def press(ui, bits):
    """Press the lock keys for these bits together, then release them."""
    keys = [KEYS[b][0] for b in bits]
    random.shuffle(keys)
    for k in keys:
        ui.write(ecodes.EV_KEY, k, 1)
    ui.syn()
    time.sleep(random.uniform(0.01, 0.05))
    for k in keys:
        ui.write(ecodes.EV_KEY, k, 0)
    ui.syn()


def wait(seconds, watches, verbose):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        for w in watches:
            w.poll(verbose)
        time.sleep(POLL_S)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--seconds", type=float, default=60, help="how long to press keys")
    ap.add_argument("--seed", type=int, help="random seed, to repeat a run")
    ap.add_argument("--device", help="digikbd's event node, if not found by itself")
    ap.add_argument("--quiet", action="store_true", help="do not log every LED change")
    args = ap.parse_args()

    seed = args.seed if args.seed is not None else random.randrange(1 << 30)
    random.seed(seed)
    verbose = not args.quiet

    if args.device:
        digikbds = [check.InputDevice(args.device)]
    else:
        digikbds = check.find_devices()
    if not digikbds:
        print("no digikbd plugged in: checking only that the desktop follows the virtual keys")

    caps = {ecodes.EV_KEY: [k for k, _ in KEYS.values()],
            ecodes.EV_LED: [led for _, led in KEYS.values()]}
    try:
        ui = UInput(caps, name="digikbd lockkeys")
    except (PermissionError, UInputError):
        print("no access to /dev/uinput: run with sudo", file=sys.stderr)
        return 2

    t0 = time.monotonic()
    try:
        time.sleep(1.0)                  # let the desktop pick the keyboard up
        desktop = Watch("desktop", ui.device, t0)
        watches = [desktop] + [Watch(f"digikbd {d.path}", d, t0) for d in digikbds]
        start_state = desktop.raw
        print(f"seed {seed}; desktop lock state at the start: {start_state} ({names(start_state)})")
        for w in watches[1:]:
            print(f"{w.label}: LEDs {w.raw} ({names(w.raw)}) at the start")

        presses = 0
        end = time.monotonic() + args.seconds
        while time.monotonic() < end:
            r = random.random()
            if r < 0.15:
                bits = [check.NUM, check.CAPS, check.SCROLL]          # all three
            elif r < 0.5:
                bits = random.sample(list(KEYS), random.choice((2, 2, 3)))
            else:
                bits = [random.choice(list(KEYS))]
            press(ui, bits)
            presses += 1
            wait(random.uniform(0.02, 0.4), watches, verbose)

        # Put the lock states back.
        wait(0.5, watches, verbose)
        for attempt in range(3):
            diff = [b for b in KEYS if (desktop.raw ^ start_state) & b]
            if not diff:
                break
            for b in diff:
                press(ui, [b])
                wait(0.2, watches, False)
        wait(0.3, watches, False)
    finally:
        ui.close()

    print()
    print(f"{presses} presses in {args.seconds:.0f} s")
    restored = desktop.raw == start_state
    print(f"desktop: {desktop.changes} LED changes, settled states {sorted(desktop.settled_seen)}; "
          f"lock state {'restored' if restored else 'NOT restored'} ({names(desktop.raw)})")
    if desktop.changes == 0:
        print("  the desktop did not follow the virtual keys: this run tests nothing")
    for w in watches[1:]:
        print(f"{w.label}: {w.changes} LED changes, settled states {sorted(w.settled_seen)}, "
              f"arming patterns {w.arm_patterns}")
        if 7 not in w.settled_seen:
            print("  the desktop never set all three LEDs, so it cannot arm digikbd")
        if w.arm_patterns:
            print("  the desktop sent the arming pattern: see whether anything was typed")
    print("Now check the text editor: nothing should have been typed.")
    return 0 if restored else 1


if __name__ == "__main__":
    sys.exit(main())
