#!/usr/bin/env python3
"""Runs compare-ref.py for every notch/lock/distro shot that has a reference (master plan §7).

Notch shots are cropped to the island: the dark body found in the top 420 px of the window
band (x 560-1360), padded by 28 px. Lock and distro shots are compared whole. References are
compared whole (they are mock-ups in device frames; the overlay panel is skipped when the
aspects differ, as compare-ref.py does).
"""
import os, subprocess, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REFS = "/workspace/infi-ai-design/refs"
SHOTS = "/workspace/infi-ai-screens"
OUT = "/workspace/infi-ai-screens/compare"

NOTCH = [("N12-media-expanded", "ref-03"), ("N21-dashboard", "ref-05"), ("N24-edit-mode", "ref-06"),
         ("N20-calendar", "ref-02"), ("N27-shelf", "ref-12"), ("N36-cleaner", "ref-17"), ("N35-mixer", "ref-20"),
         ("N37-ai-usage-not-signed-in", "ref-23"), ("N26-pomodoro", "ref-24"), ("N06-tri-island", "ref-19"),
         ("N07-peek", "ref-18"), ("N33-airpods-lrc-test-device", "ref-04"), ("N22-weather", "ref-07"),
         ("N25-widget-catalogue", "ref-21"), ("N14-lyrics-drawer", "ref-11")]
LOCK = [("L01-lock-full-art", "ref-09"), ("L01-lock-full-art", "ref-01"), ("L06-lock-lyrics", "ref-10"),
        ("L07-lock-playing-next", "ref-08"), ("L14-lock-pomodoro", "ref-24"), ("L03-depth-occlusion", "ref-15")]
# (shot, ref[, shot crop]): the taskbar band is the bottom 76 px of a 1920x1080 shot.
BAR = "0,1004,1920,76"
DISTRO = [("W02-taskbar-widgets", "ref-25", "0,1000,520,80", "50,130,860,130"),
          ("W01-taskbar-dark", "ref-25", "740,1000,440,80", "1185,135,663,120"),
          ("W01-taskbar-light", "ref-26", BAR, "0,925,1780,80"),
          ("W03-tray-clock", "ref-26", "1676,1000,236,80", "1500,925,260,80"),
          ("W01-taskbar-dark", "ref-25"), ("W01-taskbar-light", "ref-26"),
          ("W09-desktop-clock-light", "ref-26"), ("W09-desktop-clock", "ref-26"),
          ("S03-lock-pane", "ref-16"), ("S01-notch-pane", "ref-16")]
# G6: the macOS Dock after the work against the T00 baseline, on the dock's band.
G6 = [("/workspace/infi-ai-screens/notch/G6-dock-after.png", "/workspace/infi-ai-screens/baseline/dock-idle.png",
       "0,960,1920,120")]


def island_crop(path):
    """The island's body (the dark shape hanging from the top edge) plus anything dark that
    starts just under it (the tab pill), padded by 28 px."""
    from collections import deque
    im = np.asarray(Image.open(path).convert("L"), dtype=np.int16)[:440:2, 560:1360:2]
    dark = im < 40
    h, w = dark.shape
    seen = np.zeros_like(dark)
    comps = []
    for sy in range(h):
        for sx in range(w):
            if not dark[sy, sx] or seen[sy, sx]:
                continue
            q = deque([(sy, sx)]); seen[sy, sx] = True
            y0 = y1 = sy; x0 = x1 = sx
            while q:
                y, x = q.popleft()
                y0, y1, x0, x1 = min(y0, y), max(y1, y), min(x0, x), max(x1, x)
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < h and 0 <= nx < w and dark[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True; q.append((ny, nx))
            comps.append((y0, y1, x0, x1))
    body = [c for c in comps if c[0] <= 8 and (c[3] - c[2]) >= 4]
    if not body:
        return "560,0,800,200"
    y0, y1, x0, x1 = max(body, key=lambda c: (c[1] - c[0]) * (c[3] - c[2]))
    for c in comps:  # the tab pill and side bubbles just under or beside the body
        if c[0] <= y1 + 15 and c[0] >= y0 and (c[3] - c[2]) >= 6 and c[2] >= x0 - 40 and c[3] <= x1 + 40:
            y1, x0, x1 = max(y1, c[1]), min(x0, c[2]), max(x1, c[3])
    X0, X1 = max(0, x0 * 2 - 28) + 560, min(800, x1 * 2 + 28) + 560
    Y1 = min(440, y1 * 2 + 28)
    return f"{X0},0,{X1 - X0},{Y1}"


def run_g6(shot, base, crop):
    os.makedirs(f"{OUT}/dock", exist_ok=True)
    out = f"{OUT}/dock/G6-dock-after--baseline-dock-idle.png"
    subprocess.run([sys.executable, f"{HERE}/compare-ref.py", "--ref", base, "--ref-crop", crop, "--shot", shot,
                    "--shot-crop", crop, "--out", out, "--title", "G6 macOS Dock: after vs T00 baseline"], check=True)
    print(out)


def run(kind, shot, ref, crop=None, suffix="", refcrop=None):
    s = f"{SHOTS}/{kind}/{shot}.png"
    r = f"{REFS}/{ref}.png"
    if not os.path.exists(s):
        print(f"missing shot {s}")
        return False
    os.makedirs(f"{OUT}/{kind}", exist_ok=True)
    out = f"{OUT}/{kind}/{shot}--{ref}{suffix}.png"
    cmd = [sys.executable, f"{HERE}/compare-ref.py", "--ref", r, "--shot", s, "--out", out, "--title", f"{shot} vs {ref}"]
    if crop:
        cmd += ["--shot-crop", crop]
    if refcrop:
        cmd += ["--ref-crop", refcrop]
    subprocess.run(cmd, check=True)
    print(out)
    return True


if __name__ == "__main__":
    which = sys.argv[1:] or ["notch", "lock", "distro", "g6"]
    for kind, pairs in (("notch", NOTCH), ("lock", LOCK), ("distro", DISTRO)):
        if kind not in which:
            continue
        for shot, ref, *rest in pairs:
            s = f"{SHOTS}/{kind}/{shot}.png"
            crop = rest[0] if rest else (island_crop(s) if kind == "notch" and os.path.exists(s) else None)
            run(kind, shot, ref, crop, "-band" if rest and kind == "distro" else "", rest[1] if len(rest) > 1 else None)
    if "g6" in which or not sys.argv[1:]:
        for shot, base, crop in G6:
            if os.path.exists(shot) and os.path.exists(base):
                run_g6(shot, base, crop)
