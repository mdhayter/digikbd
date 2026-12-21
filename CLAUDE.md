# digikbd

A Digispark (ATtiny85) USB keyboard that types known text when the host asks through the LEDs: a
fixture for USB host tests. See README.md, PROTOCOL.md (the contract with its users) and PLAN.md.

**Every session:**
- Start: read `STATUS.md`. Run `git -C ~/claude-sync pull`, then `~/claude-sync/link.sh` if new skills
  or memories appeared. Run `git -C ~/claudetodo pull` and check the open `topic: digikbd` items.
- Before finishing a piece of work: append to the log in `STATUS.md`.
- End: commit and push any changes in `~/claude-sync`.

## Rules
- **Public repo:**
  - Nothing private goes in: no personal details, no other projects' unpublished work, no
    workstation inventories.
  - Host names appear only in per-host file names (`arduino-env-<host>.sh`).
- **GPLv2:**
  - Vendored files (DigiKeyboard, V-USB) keep their headers. Record where each came from, with the
    commit.
  - Our own files carry `Copyright Mark Hayter.` and an SPDX `GPL-2.0-only` line (`GPL-2.0-or-later`
    where the file allows).
- **Protocol changes:** PROTOCOL.md is what other repos' tests are written against. Change it only
  with a new protocol version, and update the version string the firmware types.
- **Tools:** the Arduino data goes under `/tools/arduino/<date>` (set by `arduino-env-<host>.sh`), not
  `~/.arduino15`. Record every installed tool's version in `SETUP.md`. System packages come from apt;
  ask Mark to run the sudo lines.
- **Never let the device type into the desktop:** test on Linux only through `check.py`, which grabs
  the device.
- **Git:** push to `origin` (`git@github.com:mdhayter/digikbd.git`). Commits end with the
  `Co-Authored-By` trailer.
