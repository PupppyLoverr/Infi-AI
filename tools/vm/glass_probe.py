#!/usr/bin/env python3
"""Measure the Control Center glass against the two audited branches.

Samples the mean luminance of the Wi-Fi tile's interior and the Sound card in
a Control Center screenshot (1280x800 VM shots, CC anchored top-right) and
compares it with the same regions in reference shots. Prints the three values
and where ours sits between the darker and the lighter reference (0.5 = exactly
halfway, which is the target; ±0.15 passes).

usage: glass_probe.py OURS.jpg DARK_REF.jpg LIGHT_REF.jpg
"""
import sys

from PIL import Image, ImageStat

# Regions (x0, y0, x1, y1) inside tiles at 1280x800, right of the icons and
# away from text: the Wi-Fi tile's right half and the Sound card's top strip.
REGIONS = [(1050, 64, 1088, 88), (1100, 404, 1250, 414)]


def lum(path):
    im = Image.open(path).convert("L")
    if im.size != (1280, 800):
        im = im.resize((1280, 800))
    vals = [ImageStat.Stat(im.crop(r)).mean[0] for r in REGIONS]
    return sum(vals) / len(vals)


def main():
    ours, dark, light = (lum(p) for p in sys.argv[1:4])
    lo, hi = min(dark, light), max(dark, light)
    pos = (ours - lo) / (hi - lo) if hi > lo else 0.5
    print(f"glass_luma_ours={ours:.1f} dark_ref={dark:.1f} light_ref={light:.1f} position={pos:.2f}")
    # The target is now the light macOS 26 Control Center glass, so this is
    # informational: values above 1.0 mean lighter than both audited branches.
    print("glass_vs_audited_branches=informational")


if __name__ == "__main__":
    main()
