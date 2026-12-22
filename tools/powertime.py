#!/usr/bin/env python3
# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
"""Time digikbd from power-on to a usable keyboard (PLAN.md step 5; PROTOCOL.md, Timing).

Each cycle switches the Digispark's port off and on, then timestamps:
  on      the port is switched on (uhubctl mode only)
  boot+   the Micronucleus bootloader (16d0:0753) appears
  boot-   it goes
  kbd+    the keyboard (16c0:27db) appears
  event   its input event node exists
and prints the minimum and maximum of each step over all cycles.

The bootloader runs only after a real power-up, so seeing 16d0:0753 proves the
port cut VBUS. (uhubctl also disables the port in sysfs, so the device vanishing
proves nothing.) A cycle without it is reported as "no power cut".

  sudo tools/powertime.py --port <hub-location>:<port> [--cycles 5]
  tools/powertime.py --manual [--cycles 5]    you switch the port by hand

Before switching, it checks with uhubctl what is on that port, USB 3 companion
included, and refuses if anything but the Digispark is there.
"""

import argparse
import glob
import os
import re
import subprocess
import sys
import time

BOOT = ("16d0", "0753")
KBD = ("16c0", "27db")
OURS = {BOOT, KBD}
POLL_S = 0.005
CYCLE_TIMEOUT_S = 20.0


def read(path):
    try:
        with open(path) as f:
            return f.read().strip()
    except OSError:
        return None


def usb_present(ids):
    for d in glob.glob("/sys/bus/usb/devices/*/idVendor"):
        base = os.path.dirname(d)
        if (read(d), read(base + "/idProduct")) == ids:
            return True
    return False


def event_present(ids):
    for d in glob.glob("/sys/class/input/event*/device/id/vendor"):
        base = os.path.dirname(d)
        if (read(d), read(base + "/product")) == ids:
            return True
    return False


def uhubctl(args):
    r = subprocess.run(["uhubctl"] + args, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def port_contents(location, port):
    """What uhubctl sees on that port, on each hub it would switch (USB 3 pairs
    included): a list of (hub, port line, (vid, pid) or None)."""
    rc, out = uhubctl(["-l", location, "-p", str(port)])
    if rc != 0 or "Current status" not in out:
        raise SystemExit(f"uhubctl cannot see {location} port {port}:\n{out.strip()}\n"
                         "(it needs sudo, and a hub that supports power switching)")
    found, hub = [], None
    for line in out.splitlines():
        m = re.match(r"Current status for hub (\S+)", line)
        if m:
            hub = m.group(1)
            continue
        m = re.match(r"\s+Port (\d+):", line)
        if m and hub:
            dev = re.search(r"\[([0-9a-f]{4}):([0-9a-f]{4})", line)
            found.append((hub, line.strip(), dev.groups() if dev else None))
    return found


def check_port(location, port):
    contents = port_contents(location, port)
    print(f"uhubctl will switch {len(contents)} port(s):")
    bad = []
    for hub, line, dev in contents:
        print(f"  {hub}: {line}")
        if dev and dev not in OURS:
            bad.append(f"{hub}: {line}")
    if bad:
        raise SystemExit("refusing: something other than the Digispark is on that port:\n  "
                         + "\n  ".join(bad))
    if not any(dev in OURS for _, _, dev in contents):
        print("note: no Digispark on that port right now")


def wait_until(cond, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if cond():
            return True
        time.sleep(POLL_S)
    return False


def watch(t0, timeout):
    """Timestamp boot+, boot-, kbd+ and event (seconds after t0) until the event
    node appears or the timeout."""
    marks = {}
    end = time.monotonic() + timeout
    while time.monotonic() < end and "event" not in marks:
        now = time.monotonic() - t0
        boot, kbd = usb_present(BOOT), usb_present(KBD)
        if boot and "boot+" not in marks:
            marks["boot+"] = now
        if not boot and "boot+" in marks and "boot-" not in marks:
            marks["boot-"] = now
        if kbd and "kbd+" not in marks:
            marks["kbd+"] = now
        if "kbd+" in marks and event_present(KBD):
            marks["event"] = now
        time.sleep(POLL_S)
    return marks


def cycle(args):
    if args.manual:
        input("Switch the Digispark's port OFF, then press Enter. ")
        if not wait_until(lambda: not usb_present(BOOT) and not usb_present(KBD), 10):
            print("  the Digispark is still there: is the port really off?")
            return None
        input("Switch it ON, and press Enter at the same moment. ")
        t0 = time.monotonic()
    else:
        location, port = args.port
        rc, out = uhubctl(["-l", location, "-p", str(port), "-a", "off", "-r", str(args.repeat)])
        if rc != 0:
            raise SystemExit(f"uhubctl off failed:\n{out}")
        if not wait_until(lambda: not usb_present(BOOT) and not usb_present(KBD), 5):
            print("  the Digispark did not go away")
        time.sleep(args.off)
        rc, out = uhubctl(["-l", location, "-p", str(port), "-a", "on"])
        t0 = time.monotonic()
        if rc != 0:
            raise SystemExit(f"uhubctl on failed:\n{out}")
    return watch(t0, CYCLE_TIMEOUT_S)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    how = ap.add_mutually_exclusive_group(required=True)
    how.add_argument("--port", help="hub location and port for uhubctl, e.g. 1-2.3:4")
    how.add_argument("--manual", action="store_true", help="switch the port by hand")
    ap.add_argument("--cycles", type=int, default=5)
    ap.add_argument("--off", type=float, default=2.0, help="seconds to leave it off")
    ap.add_argument("--repeat", type=int, default=1, help="uhubctl -r: power-off repeats")
    args = ap.parse_args()

    if args.port:
        m = re.fullmatch(r"(\S+):(\d+)", args.port)
        if not m:
            ap.error("--port is <hub-location>:<port>, e.g. 1-2.3:4")
        args.port = (m.group(1), int(m.group(2)))
        check_port(*args.port)

    steps = ["boot+", "boot-", "kbd+", "event"]
    results = []
    for n in range(args.cycles):
        marks = cycle(args)
        if marks is None:
            continue
        if "boot+" not in marks:
            print(f"cycle {n + 1}: no power cut (no bootloader seen)")
        else:
            got = "  ".join(f"{s} {marks[s]:6.3f}" for s in steps if s in marks)
            print(f"cycle {n + 1}: {got}")
            if "event" in marks:
                results.append(marks)
            else:
                print("  the keyboard did not come up within "
                      f"{CYCLE_TIMEOUT_S:.0f} s")
        if args.port and n + 1 < args.cycles:
            time.sleep(1.0)

    if not results:
        print("no complete cycles")
        return 1
    ref = "manual Enter" if args.manual else "port on"
    print(f"\n{len(results)} complete cycles, seconds after {ref}:")
    for s in steps:
        v = [r[s] for r in results]
        print(f"  {s:6} min {min(v):6.3f}  max {max(v):6.3f}")
    boot = [r["boot-"] - r["boot+"] for r in results]
    print(f"  bootloader on the bus: min {min(boot):.3f}  max {max(boot):.3f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
