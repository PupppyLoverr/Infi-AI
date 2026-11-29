#!/usr/bin/env python3
"""Time from power-on to the first desktop frame, from QEMU screendumps.

Each frame fNNN.ppm has a matching fNNN.t (wall-clock time it was taken).
The desktop counts as up at the first frame that is both bright and varied
(a wallpaper with the shell on it, not a black console or a text log), and
stays so for two frames. Prints boot_to_desktop_s (includes VM firmware).
"""
import glob
import os
import sys

from PIL import Image, ImageStat

d, start = sys.argv[1], float(sys.argv[2])
frames = sorted(glob.glob(os.path.join(d, "f*.ppm")))
up = []
for f in frames:
    try:
        im = Image.open(f).convert("L").resize((160, 100))
    except OSError:
        up.append(False)
        continue
    st = ImageStat.Stat(im)
    up.append(st.mean[0] > 40 and st.stddev[0] > 30)
for i in range(len(frames) - 1):
    if up[i] and up[i + 1]:
        t = float(open(frames[i][:-4] + ".t").read())
        print(f"boot_to_desktop_s={t - start:.1f}")
        print(f"first_desktop_frame={os.path.basename(frames[i])}")
        break
else:
    print("boot_to_desktop_s=not reached in the recorded window")
