#!/usr/bin/env python3
"""stableshot.py QMP_SOCK OUT.png [MIN_S] [MAX_S]: screendumps every 4 s until two in a row barely differ
(windows opening or closing under TCG fade for a long time): three frames in a row within a mean 0.03 levels, at least MIN_S after the start, at most MAX_S."""
import os, subprocess, sys, time
from PIL import Image, ImageChops, ImageStat
sock, out = sys.argv[1], sys.argv[2]
lo = float(sys.argv[3]) if len(sys.argv) > 3 else 8
hi = float(sys.argv[4]) if len(sys.argv) > 4 else 120
qmp = os.path.join(os.path.dirname(os.path.abspath(__file__)), "qmp.py")
start, prev, n, calm, first, changed = time.time(), None, 0, 0, None, os.environ.get("NOWAIT") == "1"
while True:
    tmp = f"/tmp/stableshot-{os.getpid()}-{n % 2}.png"; n += 1
    subprocess.run(["sudo", "python3", qmp, sock, "screendump", tmp], check=True, capture_output=True)
    subprocess.run(["sudo", "chown", str(os.getuid()), tmp], check=True)
    img = Image.open(tmp).convert("RGB")
    # Where test windows open: clear of the menu bar clock, the notch, the dock and the desktop widgets.
    body = img.crop((200, 60, img.width - 420, img.height - 120))
    if first is None:
        first = body
    elif not changed:
        # Something has to appear (or go) first: an app can take half a minute to start under TCG.
        changed = sum(ImageStat.Stat(ImageChops.difference(body, first)).mean) / 3 > 0.4
    if prev is not None:
        diff = sum(ImageStat.Stat(ImageChops.difference(body, prev)).mean) / 3
        calm = calm + 1 if diff < 0.03 else 0
        if time.time() - start >= lo and calm >= 2 and changed:
            img.save(out); print(out, f"{time.time() - start:.0f}s"); break
    if time.time() - start > hi:
        img.save(out); print(out, "max", f"{time.time() - start:.0f}s"); break
    prev = body
    time.sleep(4)
