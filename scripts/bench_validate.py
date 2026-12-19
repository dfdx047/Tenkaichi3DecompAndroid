#!/usr/bin/env python3
"""
Bench validation helper for DragonRage across the 3 mandatory devices:
  - poco: POCO X6 Pro      (192.168.1.213:5555)
  - mia3: Xiaomi Mi A3     (192.168.1.136:5555)
  - rp5:  Retroid Pocket 5 (192.168.1.89:5555)
"""
import os
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path("/home/dfdx047/AndroidStudioProjects/DragonRage")
DUMPS_IMG = ROOT / "dumps/imagens"
DUMPS_VID = ROOT / "dumps/videos"
PKG = "com.dfdx047.dragonrage"
FILES_ROOT = f"/sdcard/Android/data/{PKG}/files"

DEVS = {
    "poco": "192.168.1.213:5555",
    "mia3": "192.168.1.136:5555",
    "rp5": "192.168.1.89:5555",
}

KEYS = {
    "select": "KEYCODE_SHIFT_RIGHT",
    "cross": "KEYCODE_K",
    "circle": "KEYCODE_L",
    "square": "KEYCODE_J",
    "triangle": "KEYCODE_I",
    "start": "KEYCODE_ENTER",
    "up": "KEYCODE_DPAD_UP",
    "down": "KEYCODE_DPAD_DOWN",
    "left": "KEYCODE_DPAD_LEFT",
    "right": "KEYCODE_DPAD_RIGHT",
    "l1": "KEYCODE_Q",
    "r1": "KEYCODE_E",
}


def adb(ser: str, *args, check=False, text=True):
    return subprocess.run(["adb", "-s", ser, *args], capture_output=True, text=text, check=check)


def wake(ser: str):
    adb(ser, "shell", "input", "keyevent", "KEYCODE_WAKEUP")
    adb(ser, "shell", "wm", "dismiss-keyguard")
    adb(ser, "shell", "svc", "power", "stayon", "true")


def dump_nodes(ser: str):
    adb(ser, "shell", "uiautomator", "dump", "/sdcard/dr_ui.xml")
    xml_text = adb(ser, "shell", "cat", "/sdcard/dr_ui.xml").stdout
    i = xml_text.find("<?xml")
    if i < 0:
        return []
    root = ET.fromstring(xml_text[i:])
    out = []
    for n in root.iter("node"):
        t = n.get("text", "")
        d = n.get("content-desc", "")
        b = n.get("bounds", "")
        m = re.findall(r"\d+", b)
        if m:
            x1, y1, x2, y2 = map(int, m)
            out.append((t, d, n.get("clickable") == "true", (x1 + x2) // 2, (y1 + y2) // 2))
    return out


def tap_text(ser: str, *queries) -> bool:
    nodes = dump_nodes(ser)
    for q in queries:
        ql = q.lower()
        for t, d, _, x, y in nodes:
            if ql in t.lower() or ql in d.lower():
                adb(ser, "shell", "input", "tap", str(x), str(y))
                print(f"[{ser}] tap '{t or d}' at ({x},{y})", flush=True)
                return True
    return False


def send_keys(ser: str, seq: str):
    for tok in seq.split():
        name, _, ms = tok.partition(":")
        if name == "wait":
            time.sleep(int(ms) / 1000.0)
            continue
        adb(ser, "shell", "input", "keycombination", "-t", ms or "160", "KEYCODE_SCROLL_LOCK", KEYS[name])
        time.sleep(0.18)


def screencap(ser: str, out_name: str):
    DUMPS_IMG.mkdir(parents=True, exist_ok=True)
    out = DUMPS_IMG / out_name
    r = adb(ser, "exec-out", "screencap", "-p", text=False)
    out.write_bytes(r.stdout)
    print(f"[{ser}] saved image {out} ({len(r.stdout)} B)", flush=True)


def screenrecord(ser: str, out_name: str, seconds: int = 6):
    DUMPS_VID.mkdir(parents=True, exist_ok=True)
    remote = "/sdcard/dr_rec.mp4"
    out = DUMPS_VID / out_name
    adb(ser, "shell", "rm", "-f", remote)
    adb(ser, "shell", "screenrecord", "--time-limit", str(seconds), "--bit-rate", "4000000", remote)
    adb(ser, "pull", remote, str(out))
    adb(ser, "shell", "rm", "-f", remote)
    sz = out.stat().st_size if out.exists() else 0
    print(f"[{ser}] saved video {out} ({sz} B)", flush=True)


def install_apk(apk_path: str, targets=None):
    import threading
    targets = targets or list(DEVS.keys())
    procs = []
    stop_flag = threading.Event()
    for name in targets:
        ser = DEVS[name]
        subprocess.run(["adb", "connect", ser], capture_output=True)
        wake(ser)
        p = subprocess.Popen(["adb", "-s", ser, "install", "-r", "-g", apk_path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        procs.append((name, p))

    def poco_confirm():
        ser = DEVS["poco"]
        for _ in range(40):
            if stop_flag.is_set():
                return
            for t, d, c, x, y in dump_nodes(ser):
                if t in ("Instalar", "Install") and c:
                    adb(ser, "shell", "input", "tap", str(x), str(y))
                    print(f"[poco] auto-tapped '{t}' at ({x},{y})", flush=True)
                    return
            time.sleep(1.0)

    t_poco = None
    if "poco" in targets:
        t_poco = threading.Thread(target=poco_confirm, daemon=True)
        t_poco.start()
    for name, p in procs:
        out, err = p.communicate()
        print(f"[install {name}] rc={p.returncode} {out.strip()} {err.strip()}", flush=True)
    stop_flag.set()
    if t_poco:
        t_poco.join(timeout=2)


def check_log(ser: str, game: str = "bt3") -> str:
    sub = "" if game == "bt3" else f"/{game}"
    return adb(ser, "shell", f"cat {FILES_ROOT}{sub}/bt3_log.txt 2>/dev/null || true").stdout


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "install":
        install_apk(sys.argv[2], sys.argv[3:] or None)
    elif cmd == "dump":
        ser = DEVS.get(sys.argv[2], sys.argv[2])
        for t, d, c, x, y in dump_nodes(ser):
            if t or d:
                print(f"{x:5d} {y:5d} {'C' if c else ' '} {t!r} {d!r}")
    elif cmd == "shot":
        ser = DEVS.get(sys.argv[2], sys.argv[2])
        screencap(ser, sys.argv[3])
    elif cmd == "vid":
        ser = DEVS.get(sys.argv[2], sys.argv[2])
        screenrecord(ser, sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 6)
    elif cmd == "keys":
        ser = DEVS.get(sys.argv[2], sys.argv[2])
        send_keys(ser, " ".join(sys.argv[3:]))
    elif cmd == "wake":
        for name, ser in DEVS.items():
            wake(ser)
            print(f"Woke {name} ({ser})")
    else:
        print("Usage: bench_validate.py install <apk> [devs...] | dump <dev> | shot <dev> <file> | vid <dev> <file> [sec] | keys <dev> <seq> | wake")
