#!/usr/bin/env python3
# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
"""Tests of check.py's decoding and checks, with no device.

The keyboard reports come from the firmware's own logic (test_proto --dump).
They go through Linux's HID usage -> key code table (copied here from
drivers/hid/hid-input.c, independent of check.py) and then check.py's decoder.
So this also checks the firmware's US key map against check.py's.

  make -C test check-py
"""

import contextlib
import io
import json
import os
import subprocess
import sys
import unittest
from types import SimpleNamespace

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import check  # noqa: E402

# hid_keyboard[] in drivers/hid/hid-input.c: HID usage -> Linux key code, for
# the usages a US keyboard types text with.
HID_KEYBOARD = {
    0x04: 30, 0x05: 48, 0x06: 46, 0x07: 32, 0x08: 18, 0x09: 33, 0x0a: 34, 0x0b: 35,
    0x0c: 23, 0x0d: 36, 0x0e: 37, 0x0f: 38, 0x10: 50, 0x11: 49, 0x12: 24, 0x13: 25,
    0x14: 16, 0x15: 19, 0x16: 31, 0x17: 20, 0x18: 22, 0x19: 47, 0x1a: 17, 0x1b: 45,
    0x1c: 21, 0x1d: 44,
    0x1e: 2, 0x1f: 3, 0x20: 4, 0x21: 5, 0x22: 6, 0x23: 7, 0x24: 8, 0x25: 9,
    0x26: 10, 0x27: 11,
    0x28: 28, 0x29: 1, 0x2a: 14, 0x2b: 15, 0x2c: 57, 0x2d: 12, 0x2e: 13, 0x2f: 26,
    0x30: 27, 0x31: 43, 0x32: 43, 0x33: 39, 0x34: 40, 0x35: 41, 0x36: 51, 0x37: 52,
    0x38: 53,
}
# Modifier byte bits -> key codes (LeftCtrl, LeftShift, LeftAlt, LeftMeta, Right...).
MODIFIERS = [29, 42, 56, 125, 97, 54, 100, 126]


def reports_to_events(reports):
    """Boot keyboard reports [modifier, usage] -> (code, value) key events, as
    the kernel produces them: modifier changes first, then key changes."""
    events = []
    mod, keys = 0, set()
    for m, usage in reports:
        for bit, code in enumerate(MODIFIERS):
            was, now = mod >> bit & 1, m >> bit & 1
            if was != now:
                events.append((code, now))
        new = {usage} if usage else set()
        for u in sorted(keys - new):
            events.append((HID_KEYBOARD[u], 0))
        for u in sorted(new - keys):
            events.append((HID_KEYBOARD[u], 1))
        mod, keys = m, new
    return events


def decode(events):
    d = check.Decoder()
    for code, value in events:
        d.key(code, value)
    return d


def firmware_reports():
    exe = os.path.join(HERE, "test_proto")
    if not os.path.exists(exe):
        subprocess.run(["make", "-C", HERE, "test_proto"], check=True,
                       stdout=subprocess.DEVNULL)
    out = subprocess.run([exe, "--dump"], check=True, capture_output=True, text=True).stdout
    return json.loads(out)


class FirmwareResponses(unittest.TestCase):
    """What the firmware's logic would type decodes and checks as correct."""

    @classmethod
    def setUpClass(cls):
        cls.reports = firmware_reports()

    def line(self, name):
        d = decode(reports_to_events(self.reports[name]))
        self.assertEqual(d.problems, [])
        self.assertEqual(len(d.lines), 1, d.lines)
        self.assertEqual(d.line, [], "text after the Enter")
        return d.lines[0]

    def test_a(self):
        text = self.line("A")
        self.assertEqual(text, check.TEXT_A)
        self.assertEqual(check.check_response(check.CMD_A, text), [])

    def test_b(self):
        text = self.line("B")
        self.assertEqual(text, check.TEXT_B)
        self.assertEqual(check.check_response(check.CMD_B, text), [])

    def test_v(self):
        text = self.line("V")
        self.assertEqual(text, "<V:digikbd 1>")
        self.assertEqual(check.check_response(check.CMD_V, text), [])

    def test_r(self):
        for name, value in (("R_12345678", "12345678"), ("R_deadbeef", "deadbeef")):
            text = self.line(name)
            self.assertEqual(check.check_response(check.CMD_R, text), [])
            self.assertEqual(check.r_value(text), value)

    def test_left_shift_only(self):
        for name, reports in self.reports.items():
            for m, _ in reports:
                self.assertIn(m, (0, 2), name)


class Checks(unittest.TestCase):
    def test_crc(self):
        self.assertEqual(check.crc8(b"123456789"), 0xF4)
        self.assertEqual(check.crc8(b"12345678"), 0xC7)

    def test_r_bad_crc(self):
        self.assertEqual(check.check_response(check.CMD_R, "<R:12345678:c7>"), [])
        self.assertTrue(check.check_response(check.CMD_R, "<R:12345678:c8>"))
        self.assertTrue(check.check_response(check.CMD_R, "<R:1234567:c7>"))
        self.assertTrue(check.check_response(check.CMD_R, "<R:1234567G:c7>"))
        self.assertTrue(check.check_response(check.CMD_R, "<R:12345678:C7>"))

    def test_wrong_text(self):
        self.assertTrue(check.check_response(check.CMD_A, check.TEXT_A.lower()))
        self.assertTrue(check.check_response(check.CMD_B, check.TEXT_B[:-2] + ">"))
        self.assertTrue(check.check_response(check.CMD_V, "<V:digikbd 2>"))
        self.assertTrue(check.check_response(2, "anything"))


class DecoderProblems(unittest.TestCase):
    def test_right_shift_noted(self):
        d = decode([(54, 1), (30, 1), (30, 0), (54, 0), (28, 1), (28, 0)])
        self.assertEqual(d.lines, ["A"])
        self.assertTrue(any("Right Shift" in p for p in d.problems))

    def test_autorepeat_noted(self):
        d = decode([(30, 1), (30, 2), (30, 0)])
        self.assertTrue(any("autorepeat" in p for p in d.problems))

    def test_unknown_key_noted(self):
        d = decode([(1, 1), (1, 0)])          # Esc
        self.assertTrue(any("unexpected" in p for p in d.problems))


class FakeDigikbd:
    """Stands in for the evdev device in check.run(). It follows the LED states
    the script sets (one per SYN) through the arming sequence, and answers with
    the firmware's reports as key events. faults: "unarmed" (also answers
    without arming), "same_r" (R never changes), "stall" (the first response
    stops half way)."""

    R_NAMES = ["R_12345678", "R_deadbeef"]

    def __init__(self, reports, faults=()):
        self.reports, self.faults = reports, set(faults)
        self.fd, self._w = os.pipe()
        self.pending = {}
        self.queue = []
        self.state, self.cmd, self.mode = 0, 0, "idle"
        self.r_count = 0
        self.stalled = False

    def write(self, etype, code, value):
        assert etype == check.ecodes.EV_LED
        self.pending[code] = value

    def syn(self):
        bits = {check.ecodes.LED_NUML: 1, check.ecodes.LED_CAPSL: 2, check.ecodes.LED_SCROLLL: 4}
        new = self.state
        for code, value in self.pending.items():
            new = new | bits[code] if value else new & ~bits[code]
        self.pending = {}
        if new != self.state:
            self.state = new
            self.settled(new)

    def settled(self, s):
        if self.mode == "saw7" and s == 0:
            self.mode = "armed"
        elif self.mode == "armed" and s in (1, 4, 5, 7):
            self.mode, self.cmd = "cmd", s
        elif self.mode == "cmd" and s == 0:
            self.mode = "idle"
            self.respond(self.cmd)
        elif "unarmed" in self.faults and self.mode == "idle" and s == 0 and self.cmd_prev in (1, 4, 5):
            self.respond(self.cmd_prev)
        else:
            self.mode = "saw7" if s == 7 else "idle"
        self.cmd_prev = s

    cmd_prev = 0

    def respond(self, cmd):
        if cmd == 5:
            name = self.R_NAMES[0 if "same_r" in self.faults else self.r_count % 2]
            self.r_count += 1
        else:
            name = {1: "A", 4: "B", 7: "V"}[cmd]
        events = reports_to_events(self.reports[name])
        if "stall" in self.faults and not self.stalled:
            self.stalled = True
            events = events[:len(events) // 2]
        self.queue += events
        os.write(self._w, b"x")

    def read(self):
        os.read(self.fd, 4096)
        events, self.queue = self.queue, []
        return [SimpleNamespace(type=check.ecodes.EV_KEY, code=c, value=v) for c, v in events]


class RunWithFakeDevice(unittest.TestCase):
    """check.run() end to end, against FakeDigikbd, with short hold times."""

    @classmethod
    def setUpClass(cls):
        cls.reports = firmware_reports()

    def setUp(self):
        self.saved = check.HOLD_S, check.QUIET_S, check.RESPONSE_TIMEOUT_S
        check.HOLD_S, check.QUIET_S, check.RESPONSE_TIMEOUT_S = 0.001, 0.02, 0.2

    def tearDown(self):
        check.HOLD_S, check.QUIET_S, check.RESPONSE_TIMEOUT_S = self.saved

    def run_check(self, faults=(), runs=2):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            ok = check.run(FakeDigikbd(self.reports, faults), runs)
        return ok, out.getvalue()

    def test_pass(self):
        ok, out = self.run_check()
        self.assertTrue(ok, out)
        self.assertIn("R values all differ", out)

    def test_unarmed_fails(self):
        ok, out = self.run_check(["unarmed"])
        self.assertFalse(ok, out)
        self.assertIn("without being armed", out)

    def test_same_r_fails(self):
        ok, out = self.run_check(["same_r"])
        self.assertFalse(ok, out)
        self.assertIn("R repeated", out)

    def test_stall_fails_once(self):
        ok, out = self.run_check(["stall"])
        self.assertFalse(ok, out)
        self.assertIn("no response", out)
        self.assertIn("typed outside a response", out)
        self.assertEqual(out.count("FAIL "), 2, out)   # the stall and its leftovers, nothing else


if __name__ == "__main__":
    unittest.main()
