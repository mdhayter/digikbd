#!/usr/bin/env python3
# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
"""Check a digikbd against PROTOCOL.md from Linux.

Finds the keyboard (16c0:27db), grabs it (EVIOCGRAB) so that its keys never
reach the desktop, asks for each response through its LEDs, and checks what it
types: the text, R's CRC-8, that R differs between runs, and the time.

The device can lose an LED report (PROTOCOL.md, Lost reports). So this first
sends some harmless ones, for the device to tune its clock on, and asks once more
after a miss: no response, or the response to another command. It prints every
miss, and fails if the second try fails or if there are more than a few.

  ./check.py               run every command --runs times
  ./check.py --list        list the digikbd input devices
  ./check.py --wait 15     wait up to 15 s for the device first (after power-on)

Needs python3-evdev and read/write access to the device's event node
(udev/99-digikbd.rules).
"""

import argparse
import re
import select
import sys
import time

from evdev import InputDevice, ecodes, list_devices

VENDOR = 0x16C0
PRODUCT = 0x27DB
PROTOCOL_VERSION = "1"

NUM, CAPS, SCROLL = 1, 2, 4
CMD_A, CMD_B, CMD_R, CMD_V = NUM, SCROLL, NUM | SCROLL, NUM | CAPS | SCROLL

HOLD_S = 0.15            # each LED state; PROTOCOL.md asks for at least 100 ms
RESPONSE_TIMEOUT_S = 3.0 # longer than the longest response, and than the arm lasts
QUIET_S = 1.0            # how long to wait to see that nothing is typed
WARMUP_CHANGES = 30      # Num on and off, which can never arm the device
WARMUP_S = 0.033         # between them
MISS_SHARE = 50          # 1 miss is allowed in this many requests, and always 1

TEXT_A = "<A:The quick brown fox jumps over the lazy dog 0123456789>"
TEXT_B = "<B:" + "".join(chr(c) for c in range(0x21, 0x7F)) + ">"
TEXT_V = "<V:digikbd " + PROTOCOL_VERSION + ">"
R_PATTERN = re.compile(r"<R:(([0-9a-f]{8}):([0-9a-f]{4}):([0-9a-f]{2}):([0-9a-f]{2}):([0-9a-f]{2})):([0-9a-f]{2})>")
R_FORM = "<R:value 8:received 4:damaged 2:moves 2:setting 2:CRC 2> in hex digits"


# ---- decoding keys (US layout) --------------------------------------------

def _us_keymap():
    """evdev key code -> (unshifted, shifted) character."""
    m = {}
    for c in "abcdefghijklmnopqrstuvwxyz":
        m[getattr(ecodes, "KEY_" + c.upper())] = (c, c.upper())
    for d, s in zip("1234567890", "!@#$%^&*()"):
        m[getattr(ecodes, "KEY_" + d)] = (d, s)
    for name, plain, shifted in [
        ("SPACE", " ", " "), ("MINUS", "-", "_"), ("EQUAL", "=", "+"),
        ("LEFTBRACE", "[", "{"), ("RIGHTBRACE", "]", "}"), ("BACKSLASH", "\\", "|"),
        ("SEMICOLON", ";", ":"), ("APOSTROPHE", "'", '"'), ("GRAVE", "`", "~"),
        ("COMMA", ",", "<"), ("DOT", ".", ">"), ("SLASH", "/", "?"),
    ]:
        m[getattr(ecodes, "KEY_" + name)] = (plain, shifted)
    return m


US_KEYS = _us_keymap()
SHIFTS = {ecodes.KEY_LEFTSHIFT, ecodes.KEY_RIGHTSHIFT}


class Decoder:
    """Turns key events into lines of text, as a US keyboard would type them."""

    def __init__(self):
        self.shift = set()
        self.line = []
        self.lines = []
        self.problems = []

    def key(self, code, value):
        """One EV_KEY event: value 1 press, 0 release, 2 autorepeat."""
        if code in SHIFTS:
            if value == 1:
                self.shift.add(code)
                if code != ecodes.KEY_LEFTSHIFT:
                    self.problems.append("Right Shift used; PROTOCOL.md says Left Shift")
            elif value == 0:
                self.shift.discard(code)
            return
        if value == 2:
            self.problems.append(f"autorepeat of key {code}: a press was held too long")
            return
        if value != 1:
            return
        if code == ecodes.KEY_ENTER:
            self.lines.append("".join(self.line))
            self.line = []
        elif code in US_KEYS:
            self.line.append(US_KEYS[code][1 if self.shift else 0])
        else:
            self.problems.append(f"unexpected key {ecodes.KEY.get(code, code)}")

    def take_line(self):
        return self.lines.pop(0) if self.lines else None


# ---- checking responses ----------------------------------------------------

def crc8(data):
    """CRC-8/SMBUS: polynomial 0x07, init 0, not reflected, no final XOR."""
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def check_response(cmd, text):
    """Returns a list of problems with the response text (no Enter) to cmd."""
    want = {CMD_A: TEXT_A, CMD_B: TEXT_B, CMD_V: TEXT_V}
    if cmd in want:
        if text == want[cmd]:
            return []
        return [f"got {text!r}, want {want[cmd]!r}"]
    if cmd == CMD_R:
        m = R_PATTERN.fullmatch(text)
        if not m:
            return [f"got {text!r}, want {R_FORM}"]
        crc = crc8(m.group(1).encode())
        if int(m.group(7), 16) != crc:
            return [f"CRC {m.group(7)} in {text!r}, want {crc:02x}"]
        return []
    return [f"no response expected to {cmd}, got {text!r}"]


def r_value(text):
    m = R_PATTERN.fullmatch(text)
    return m.group(2) if m else None


def r_stats(text):
    """R's counts since power-up, as (received, damaged, moves, setting)."""
    m = R_PATTERN.fullmatch(text)
    return tuple(int(m.group(k), 16) for k in (3, 4, 5, 6)) if m else None


def stats_since(old, new):
    """(received, damaged, moves) between two R responses; the counts wrap."""
    return (new[0] - old[0]) & 0xFFFF, (new[1] - old[1]) & 0xFF, (new[2] - old[2]) & 0xFF


def is_miss(cmd, line):
    """A lost LED report, not a typing fault: silence, or another command's response."""
    return line is None or any(c != cmd and not check_response(c, line)
                               for c in (CMD_A, CMD_B, CMD_R, CMD_V))


# ---- the device --------------------------------------------------------------

def find_devices():
    found = []
    for path in list_devices():
        try:
            dev = InputDevice(path)
        except OSError:
            continue
        caps = dev.capabilities()
        if (dev.info.vendor, dev.info.product) == (VENDOR, PRODUCT) and ecodes.EV_LED in caps:
            found.append(dev)
        else:
            dev.close()
    return found


def wait_for_device(timeout):
    end = time.monotonic() + timeout
    while True:
        devs = find_devices()
        if devs or time.monotonic() >= end:
            return devs
        time.sleep(0.1)


class Keyboard:
    def __init__(self, dev):
        self.dev = dev
        self.decoder = Decoder()

    def set_leds(self, state):
        """Set Num, Caps and Scroll together, then hold the state."""
        for bit, led in ((NUM, ecodes.LED_NUML), (CAPS, ecodes.LED_CAPSL),
                         (SCROLL, ecodes.LED_SCROLLL)):
            self.dev.write(ecodes.EV_LED, led, 1 if state & bit else 0)
        self.dev.syn()
        self.pump(HOLD_S)

    def pump(self, seconds):
        """Read key events for this long."""
        end = time.monotonic() + seconds
        while True:
            left = end - time.monotonic()
            if left <= 0:
                return
            r, _, _ = select.select([self.dev.fd], [], [], left)
            if r:
                for ev in self.dev.read():
                    if ev.type == ecodes.EV_KEY:
                        self.decoder.key(ev.code, ev.value)

    def send(self, cmd, arm=True):
        """Arm (7, 0), then cmd, then 0, which is left set."""
        if arm:
            self.set_leds(7)
            self.set_leds(0)
        self.set_leds(cmd)
        for led in (ecodes.LED_NUML, ecodes.LED_CAPSL, ecodes.LED_SCROLLL):
            self.dev.write(ecodes.EV_LED, led, 0)
        self.dev.syn()

    def warm_up(self):
        """Harmless LED reports, for the device to find a clock setting on."""
        for i in range(WARMUP_CHANGES):
            self.dev.write(ecodes.EV_LED, ecodes.LED_NUML, 1 - i % 2)
            self.dev.syn()
            self.pump(WARMUP_S)

    def ask(self, cmd):
        """Arm and send cmd. Returns (line or None, seconds from the 0 to the Enter)."""
        stray = self.quiet(0)            # left over from a stalled or extra response
        if stray:
            self.decoder.problems.append(f"typed outside a response: {stray!r}")
        self.send(cmd)
        start = time.monotonic()
        end = start + RESPONSE_TIMEOUT_S
        while time.monotonic() < end:
            self.pump(0.02)
            line = self.decoder.take_line()
            if line is not None:
                return line, time.monotonic() - start
        return None, None

    def quiet(self, seconds=QUIET_S):
        """Nothing is typed for this long? Returns what was typed, if anything."""
        self.pump(seconds)
        typed = self.decoder.lines + ["".join(self.decoder.line)]
        self.decoder.lines, self.decoder.line = [], []
        return [t for t in typed if t]


def run(dev, runs):
    kb = Keyboard(dev)
    failures = []
    r_values = []

    def fail(msg):
        failures.append(msg)
        print("  FAIL", msg)

    kb.set_leds(0)
    kb.pump(0.5)
    left = kb.quiet(0.1)
    if left:
        fail(f"typed before being asked: {left!r}")

    names = {CMD_A: "A", CMD_B: "B", CMD_R: "R", CMD_V: "V"}
    misses = []

    def request(cmd):
        """Ask, and once more after a miss. Returns (line or None, seconds)."""
        for _ in range(2):
            line, secs = kb.ask(cmd)
            if not is_miss(cmd, line):
                return line, secs
            misses.append(names[cmd])
            print(f"  {names[cmd]}: MISS, {'no response' if line is None else f'got {line!r}'}")
        fail(f"{names[cmd]}: missed twice in a row")
        line, _ = kb.ask(CMD_R)          # evidence only: not a request that counts
        s = r_stats(line) if line else None
        if s:
            counts(s, "after it")
        else:
            print(f"  no counts after it: R gave {line!r}")
        return None, None

    def counts(s, when):
        """Print R's counts since power-up: did the reports reach the device?"""
        print(f"  counts {when}: {s[0]} reports arrived since power-up, {s[1]} damaged, "
              f"{s[2]} clock moves, setting {s[3]}")

    kb.warm_up()
    first = last = None
    for n in range(runs):
        print(f"run {n + 1}/{runs}")
        for cmd in (CMD_V, CMD_A, CMD_B, CMD_R):
            line, secs = request(cmd)
            if line is None:
                continue
            problems = check_response(cmd, line)
            rate = (len(line) + 1) / secs if secs else 0
            print(f"  {names[cmd]}: {len(line) + 1} chars in {secs:.2f} s ({rate:.0f}/s)"
                  f"{'' if problems else ' ok'}")
            for p in problems:
                fail(f"{names[cmd]}: {p}")
            if cmd == CMD_R and not problems:
                r_values.append(r_value(line))
                last = r_stats(line)
                if last and not first:
                    first = last
                    counts(first, "at the first R")
            kb.pump(0.1)

    # Do reports sent one at a time all arrive? R before and after, and at least one
    # report for each of its 4 LED states (Linux may send more).
    before, _ = request(CMD_R)
    kb.warm_up()
    after, _ = request(CMD_R)
    if before and after and not check_response(CMD_R, before) + check_response(CMD_R, after):
        last = r_stats(after)
        got, bad, _ = stats_since(r_stats(before), last)
        print(f"link: sent {WARMUP_CHANGES} reports and an R request ({WARMUP_CHANGES + 4} or more), "
              f"{got} arrived, {bad} damaged")
    if first and last:
        got, bad, moves = stats_since(first, last)
        print(f"device: {got} reports arrived, {bad} packets damaged, {moves} clock moves, "
              f"setting {last[3]}")

    print("negative checks")
    kb.send(CMD_A, arm=False)
    typed = kb.quiet()
    print(f"  unarmed command: {'ok' if not typed else typed}")
    if typed:
        fail(f"typed without being armed: {typed!r}")
    for caps in (2, 3, 6):
        kb.send(caps)
        kb.send(CMD_A, arm=False)
        typed = kb.quiet()
        print(f"  state {caps} then A without arming: {'ok' if not typed else typed}")
        if typed:
            fail(f"typed after state {caps}: {typed!r}")

    if len(set(r_values)) != len(r_values):
        fail(f"R repeated a value: {r_values}")
    elif len(r_values) >= 2:
        print(f"R values all differ: {' '.join(r_values)}")
    for p in sorted(set(kb.decoder.problems)):
        fail(p)

    allowed = max(1, 4 * runs // MISS_SHARE)
    if len(misses) > allowed:
        fail(f"{len(misses)} misses, more than {allowed}: {' '.join(misses)}")
    note = f" ({len(misses)} missed and asked again: {' '.join(misses)})" if misses else ""
    print("PASS" + note if not failures else f"FAIL: {len(failures)} problems")
    return not failures


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--runs", type=int, default=3, help="times to run every command")
    ap.add_argument("--wait", type=float, default=0, help="seconds to wait for the device")
    ap.add_argument("--device", help="the event node, if more than one digikbd is present")
    ap.add_argument("--list", action="store_true", help="list digikbd devices and exit")
    args = ap.parse_args()

    if args.device:
        devs = [InputDevice(args.device)]
    else:
        devs = wait_for_device(args.wait)
    if args.list:
        for d in devs:
            print(d.path, d.name, d.phys)
        return 0
    if not devs:
        print(f"no {VENDOR:04x}:{PRODUCT:04x} keyboard found", file=sys.stderr)
        return 2
    if len(devs) > 1:
        print("more than one digikbd; choose with --device:", file=sys.stderr)
        for d in devs:
            print(" ", d.path, d.phys, file=sys.stderr)
        return 2

    dev = devs[0]
    print(f"{dev.path}: {dev.name} ({dev.phys})")
    with dev.grab_context():          # keys go only to this script
        t0 = time.monotonic()
        ok = run(dev, args.runs)
        print(f"total {time.monotonic() - t0:.1f} s")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
