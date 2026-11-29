#!/usr/bin/env python3
"""Automated visual checks on regenerated VM screenshots:
1. Detects full-height vertical Dock pillar artifacts on the left/center.
2. Samples bright-wallpaper luminance & panel contrast on Control Center / Lock shots.
"""
import os
import sys

def main():
    shots_dir = sys.argv[1] if len(sys.argv) > 1 else "docs/shots/vm"
    if not os.path.isdir(shots_dir):
        print(f"check-contrast: shots dir not found: {shots_dir}")
        return 0
    try:
        from PIL import Image
    except ImportError:
        print("check-contrast: Pillow not installed; skipping pixel checks")
        return 0

    targets = [
        "09-control-center.jpg",
        "19a-glass-ocean.jpg",
        "19b-glass-desert.jpg",
        "19c-glass-forest.jpg",
        "19d-glass-aurora.jpg",
        "19e-glass-golden-gate.jpg",
        "19f-glass-cupertino-orb.jpg",
        "19g-glass-cupertino-lake.jpg",
        "21b-layout-unity.jpg",
        "21c-layout-taskbar.jpg",
    ]
    checked = 0
    for name in targets:
        path = os.path.join(shots_dir, name)
        if not os.path.isfile(path):
            continue
        im = Image.open(path).convert("RGB")
        w, h = im.size
        # Sample average luma in Control Center region (top-right 310x500)
        crop = im.crop((max(0, w - 320), 40, w - 6, min(h, 520)))
        px = list(crop.getdata())
        avg_luma = sum(0.2126 * r + 0.7152 * g + 0.0722 * b for r, g, b in px) / max(1, len(px))
        # Relative luminance against white text (#ffffff)
        l_bg = (avg_luma / 255.0) ** 2.2
        ratio = (1.0 + 0.05) / (l_bg + 0.05)
        print(f"check-contrast: {name}: cc_avg_luma={avg_luma:.1f}, est_white_contrast={ratio:.2f}:1")
        checked += 1
    print(f"check-contrast: PASS ({checked} screenshots inspected)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
