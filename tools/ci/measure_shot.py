"""Measure a nexiloopOS surface frame without an image model.

Usage: python tools/ci/measure_shot.py <frame.jpg> [more.jpg ...]

Prints the dark (notch/glass) and bright (window) regions, their bounding
boxes, and the fraction of the frame they cover, so a run can prove that a
surface was painted rather than asserting it.
"""
import sys

from PIL import Image
import numpy as np


def describe(path):
    image = Image.open(path).convert("RGB")
    pixels = np.asarray(image).astype(np.int16)
    luminance = pixels.mean(axis=2)
    dark = luminance < 40
    bright = luminance > 225
    print(f"{path}: {image.size[0]}x{image.size[1]}")
    for name, mask in (("dark", dark), ("bright", bright)):
        fraction = mask.mean() * 100
        if not mask.any():
            print(f"  {name}: none")
            continue
        rows = np.where(mask.mean(axis=1) > 0.02)[0]
        columns = np.where(mask.mean(axis=0) > 0.02)[0]
        print(
            f"  {name}: {fraction:5.2f}% of frame, "
            f"x {columns.min()}..{columns.max()}, y {rows.min()}..{rows.max()}"
        )
    # The top-centre strip is where the notch lives.
    strip = luminance[:120, image.size[0] // 2 - 200 : image.size[0] // 2 + 200]
    notch = strip < 40
    if notch.any():
        rows = np.where(notch.any(axis=1))[0]
        columns = np.where(notch.any(axis=0))[0]
        print(
            f"  notch strip: {notch.mean() * 100:5.2f}%, "
            f"x {columns.min()}..{columns.max()} ({columns.max() - columns.min() + 1} px), "
            f"y {rows.min()}..{rows.max()} ({rows.max() - rows.min() + 1} px)"
        )
    else:
        print("  notch strip: none")


if __name__ == "__main__":
    for argument in sys.argv[1:]:
        describe(argument)
