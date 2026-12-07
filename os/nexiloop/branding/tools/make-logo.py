#!/usr/bin/env python3
"""Official nexiloop "nL" monogram, rebuilt from the x.com/woozlitofficial
profile picture (white nL on black, 160x160).

The letterforms were recovered by snapping a thresholded trace of that JPEG
to integer rectangles (IoU 0.9968 against the photo). This script emits
crisp vectors and rasters — it does not embed the JPEG.

Usage: make-logo.py [outdir]
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

from PIL import Image, ImageDraw

# 160x160 artboard, same as the official pfp. Rectangles are [x0, y0, x1, y1)
# with exclusive bottom-right, in that coordinate system.
ARTBOARD = 160
MARK = [
    # n
    (32, 70, 46, 113),   # left stem
    (72, 70, 85, 113),   # right stem
    (45, 59, 72, 64),    # flat top
    (39, 64, 79, 69),    # first step
    (34, 69, 84, 70),    # second step
    # L
    (88, 37, 102, 102),  # stem
    (95, 102, 128, 108), # inner elbow
    (101, 108, 128, 113),# foot
]

WHITE = (255, 255, 255, 255)
BLACK = (0, 0, 0, 255)
CLEAR = (0, 0, 0, 0)


def svg_markup(fill: str, background: str | None = None) -> str:
    bg = ""
    if background:
        bg = f'  <rect width="{ARTBOARD}" height="{ARTBOARD}" fill="{background}"/>\n'
    rects = []
    for x0, y0, x1, y1 in MARK:
        rects.append(
            f'  <rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}"/>'
        )
    body = "\n".join(rects)
    return (
        f'<?xml version="1.0" encoding="UTF-8"?>\n'
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{ARTBOARD}" height="{ARTBOARD}" '
        f'viewBox="0 0 {ARTBOARD} {ARTBOARD}" fill="none">\n'
        f'  <!-- Official nL monogram, reconstructed from the woozlitofficial profile picture. -->\n'
        f"{bg}"
        f'  <g fill="{fill}">\n'
        f"{body}\n"
        f"  </g>\n"
        f"</svg>\n"
    )


def raster(size: int, fg=WHITE, bg=CLEAR) -> Image.Image:
    im = Image.new("RGBA", (ARTBOARD, ARTBOARD), bg)
    d = ImageDraw.Draw(im)
    for x0, y0, x1, y1 in MARK:
        d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=fg)
    if size != ARTBOARD:
        im = im.resize((size, size), Image.Resampling.NEAREST if size < ARTBOARD else Image.Resampling.LANCZOS)
    return im


def ascii_logo() -> str:
    """fastfetch file logo: $1 is the first colour, like the previous mark."""
    # Downsample the 160 grid to 24 columns, keeping the official proportions.
    cols, rows = 24, 24
    # Build a mask
    mask = [[False] * ARTBOARD for _ in range(ARTBOARD)]
    for x0, y0, x1, y1 in MARK:
        for y in range(y0, y1):
            for x in range(x0, x1):
                mask[y][x] = True
    lines = [""]  # leading blank for padding, matching the old file
    # Skip nearly-empty outer rows
    row_pix = ARTBOARD / rows
    col_pix = ARTBOARD / cols
    content_rows = []
    for r in range(rows):
        y0 = int(round(r * row_pix))
        y1 = int(round((r + 1) * row_pix))
        cells = []
        for c in range(cols):
            x0 = int(round(c * col_pix))
            x1 = int(round((c + 1) * col_pix))
            total = 0
            hit = 0
            for y in range(y0, max(y1, y0 + 1)):
                for x in range(x0, max(x1, x0 + 1)):
                    if 0 <= y < ARTBOARD and 0 <= x < ARTBOARD:
                        total += 1
                        if mask[y][x]:
                            hit += 1
            cells.append(hit * 2 >= total and total > 0)
        if any(cells):
            content_rows.append(cells)
    # colour bands $1..$4 top to bottom
    n = len(content_rows)
    out = ["$1"]
    for i, cells in enumerate(content_rows):
        band = 1 + min(3, i * 4 // max(n, 1))
        chars = "".join("#" if on else " " for on in cells)
        out.append(f"${band}  {chars}")
    out.append("")
    return "\n".join(out) + "\n"


def main() -> None:
    out = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    out.mkdir(parents=True, exist_ok=True)

    # Vectors
    (out / "nl-logo.svg").write_text(svg_markup("#FFFFFF"))  # white on transparent
    (out / "nl-logo-black.svg").write_text(svg_markup("#000000"))  # black on transparent
    (out / "nl-logo-dark.svg").write_text(svg_markup("#FFFFFF", "#000000"))  # official pfp
    (out / "nl-logo-light.svg").write_text(svg_markup("#000000", "#FFFFFF"))
    # Wordmark slot used by Settings About and the installer: the official badge.
    (out / "nl-wordmark.svg").write_text(svg_markup("#FFFFFF", "#000000"))

    # Menu-bar / toolkit rasters, white on transparent
    for size in (4, 8, 12, 16, 32, 64, 128, 160, 192, 256):
        raster(size, WHITE, CLEAR).save(out / f"nl-logo-{size}.png")
    # Black mark on transparent, for light surfaces
    raster(8, BLACK, CLEAR).save(out / "nl-logo-dark-8.png")
    raster(32, BLACK, CLEAR).save(out / "nl-logo-black-32.png")
    # Official app/menu icon: white on black, same as the pfp
    raster(256, WHITE, BLACK).save(out / "nexiloop-icon-256.png")
    raster(160, WHITE, BLACK).save(out / "nl-logo-pfp.png")

    print(f"wrote official nL monogram into {out}")


if __name__ == "__main__":
    main()
