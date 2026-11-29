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

# First boot after install shows the Setup Assistant: a near-black screen
# with the pixel nL logo and greeting in the middle, and nothing in the top
# corner (where firmware and console text sit).
def is_setup(path):
    try:
        im = Image.open(path).convert("L")
    except OSError:
        return False
    w, h = im.size
    full = ImageStat.Stat(im.resize((160, 100))).mean[0]
    corner = ImageStat.Stat(im.crop((0, 0, w // 3, h // 8))).extrema[0][1]
    mid = im.crop((w // 3, h // 4, 2 * w // 3, 3 * h // 4))
    bright = sum(mid.histogram()[200:]) / (mid.size[0] * mid.size[1])
    return full < 30 and corner < 90 and 0.002 < bright < 0.08

for i in range(len(frames) - 1):
    if is_setup(frames[i]) and is_setup(frames[i + 1]):
        t = float(open(frames[i][:-4] + ".t").read())
        print(f"boot_to_setup_s={t - start:.1f}")
        print(f"first_setup_frame={os.path.basename(frames[i])}")
        break
else:
    print("boot_to_setup_s=not reached in the recorded window")
