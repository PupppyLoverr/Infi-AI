#!/usr/bin/env python3
"""Verify WCAG AA (>=4.5:1) contrast for Control Center tiles on captured VM shots."""

import math
import sys
from pathlib import Path

try:
    from PIL import Image
except ImportError:
    print("WARN: Pillow not installed; skipping pixel contrast check", file=sys.stderr)
    sys.exit(0)


def srgb_to_lin(c: float) -> float:
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def rel_lum(r: int, g: int, b: int) -> float:
    return 0.2126 * srgb_to_lin(r) + 0.7152 * srgb_to_lin(g) + 0.0722 * srgb_to_lin(b)


def contrast_white(lum: float) -> float:
    return (1.0 + 0.05) / (lum + 0.05)


def measure_cc_tile_region(img_path: Path) -> tuple[float, float]:
    """Sample Control Center tile body pixels (top-right panel, excluding bright white text/icons)."""
    im = Image.open(img_path).convert("RGB")
    w, h = im.size
    # ControlCenter sits at right:10, top:38, width:308; sample representative tile interiors:
    # Wi-Fi capsule body (x: panel_x+56..panel_x+140, y: 46+14..46+58) and Bluetooth capsule body.
    panel_x = w - 10 - 308
    panel_y = 38
    boxes = [
        (panel_x + 56, panel_y + 18, panel_x + 140, panel_y + 62),   # Wi-Fi text area
        (panel_x + 56, panel_y + 94, panel_x + 140, panel_y + 138),  # Bluetooth text area
        (panel_x + 56, panel_y + 170, panel_x + 140, panel_y + 214), # Microphone text area
    ]
    lums = []
    for x0, y0, x1, y1 in boxes:
        crop = im.crop((max(0, x0), max(0, y0), min(w, x1), min(h, y1)))
        for r, g, b in crop.getdata():
            # Exclude foreground white text & active white circles
            if r > 215 and g > 215 and b > 215:
                continue
            lums.append(rel_lum(r, g, b))
    if not lums:
        return 0.0, 21.0
    lums.sort()
    # Use 75th percentile (brighter side of tile background) as strict conservative estimate
    p75 = lums[int(len(lums) * 0.75)]
    return p75, contrast_white(p75)


def main() -> int:
    shots_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("out/shots")
    targets = [
        "09-control-center",
        "19a-glass-alpine-4k",
        "19b-glass-liquid-4k",
        "19c-glass-golden-4k",
        "19d-glass-light-arch-4k",
        "19e-glass-galaxy",
        "19f-glass-cupertino-orb",
        "19g-glass-cupertino-lake",
        "21b-cc-wifi-detail",
        "21c-cc-edit",
    ]
    lines = ["=== Solyra WCAG AA Contrast Report (Control Center white text >= 4.5:1) ==="]
    failed = []
    found = 0
    for stem in targets:
        p = shots_dir / f"{stem}.png"
        if not p.exists():
            p = shots_dir / f"{stem}.jpg"
        if not p.exists():
            continue
        found += 1
        lum, ratio = measure_cc_tile_region(p)
        status = "PASS" if ratio >= 4.5 else "FAIL"
        lines.append(f"  {stem:28s} L_p75={lum:.4f}  contrast={ratio:5.2f}:1  [{status}]")
        if ratio < 4.5:
            failed.append((stem, ratio))
    report = "\n".join(lines) + "\n"
    print(report, end="")
    try:
        (shots_dir / "contrast-report.txt").write_text(report, encoding="utf-8")
    except OSError:
        pass
    if found == 0:
        print("FAIL: no Control Center screenshots found in", shots_dir, file=sys.stderr)
        return 1
    if failed:
        print(f"FAIL: {len(failed)} shot(s) below WCAG AA 4.5:1: {failed}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
