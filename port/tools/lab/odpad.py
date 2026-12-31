#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 DFD (dfdx047)
# Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

"""Presses the Odin 2 Mini's built-in controller (evdev "Xbox Wireless Controller", root) from the PC, so the game gets
real gamepad events (not the keyboard). One adb call per sequence.
  odpad.py "cross:150 wait:500 down right:80 l2:300 lsup:600 r1+triangle:600 ..."   (ms after the colon: how long it is
  held; a+b: pressed together)
  ODIN=<serial> to use another serial (default 9cf62eef); nothing is sent unless a Dragon Rage screen is in front
  (ODPAD_ANY=1 to send anyway)
"""
import os, subprocess, sys

SER = os.environ.get("ODIN", "9cf62eef")
DEV = "/dev/input/event7"
# Xbox layout through Android's Generic key layout and SDL: A south (cross), B east (circle), X west (square), Y north
KEYS = {"cross": 0x130, "circle": 0x131, "square": 0x133, "triangle": 0x134, "l1": 0x136, "r1": 0x137,
        "select": 0x13a, "start": 0x13b, "l3": 0x13d, "r3": 0x13e}
AXES = {"up": (0x11, -1), "down": (0x11, 1), "left": (0x10, -1), "right": (0x10, 1),
        "l2": (0x0a, 32767), "r2": (0x09, 32767),
        "lsup": (1, -32767), "lsdown": (1, 32767), "lsleft": (0, -32767), "lsright": (0, 32767),
        "rsup": (5, -32767), "rsdown": (5, 32767), "rsleft": (2, -32767), "rsright": (2, 32767)}


def ev(t, c, v):
    return f"sendevent {DEV} {t} {c} {v}; sendevent {DEV} 0 0 0;"


def script(seq):
    out = []
    for tok in seq.split():
        name, _, ms = tok.partition(":")
        if name == "wait":
            out.append(f"sleep {int(ms) / 1000:.3f};")
            continue
        hold = int(ms or 150) / 1000
        parts = name.split("+")  # "r1+triangle:600": held together
        down = [ev(1, KEYS[n], 1) if n in KEYS else ev(3, AXES[n][0], AXES[n][1]) for n in parts]
        up = [ev(1, KEYS[n], 0) if n in KEYS else ev(3, AXES[n][0], 0) for n in reversed(parts)]
        out.append(" ".join(down) + f" sleep {hold:.3f}; " + " ".join(up))
        out.append("sleep 0.12;")
    return " ".join(out)


def game_on_top():
    """Whether a Dragon Rage game screen is in front (presses sent to anything else land in the launcher or other apps)"""
    top = subprocess.run(["adb", "-s", SER, "shell", "dumpsys activity activities | grep -m1 topResumedActivity"],
                         capture_output=True, text=True).stdout
    return "com.dfdx047.dragonrage" in top, top.strip()


if __name__ == "__main__":
    ok, top = game_on_top()
    if not ok and os.environ.get("ODPAD_ANY") is None:  # ODPAD_ANY=1: send anyway
        sys.exit(f"odpad: not sent, the game is not in front ({top})")
    subprocess.run(["adb", "-s", SER, "shell", f"su -c '{script(' '.join(sys.argv[1:]))}'"], check=True)
