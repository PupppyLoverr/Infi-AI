#!/usr/bin/env python3
"""Draws the original nexiloop pixel "nL" logo (no third-party artwork).

The glyphs are a 7x9 pixel grid each; every lit cell is a rounded square so
the mark reads as pixel art at boot size and stays crisp when scaled.
Usage: make-logo.py <outdir>
"""
import sys, os
from PIL import Image, ImageDraw

N = [".......",
     ".......",
     "XXXXX..",
     "XX..XX.",
     "XX..XX.",
     "XX..XX.",
     "XX..XX.",
     "XX..XX.",
     "......."]
L = ["XX.....",
     "XX.....",
     "XX.....",
     "XX.....",
     "XX.....",
     "XX.....",
     "XX.....",
     "XXXXXXX",
     "......."]

def draw(cell, fg=(255, 255, 255, 255), bg=(0, 0, 0, 0), pad=1):
    cols = len(N[0]) + 1 + len(L[0])
    rows = len(N)
    w, h = (cols + 2 * pad) * cell, (rows + 2 * pad) * cell
    im = Image.new("RGBA", (w, h), bg)
    d = ImageDraw.Draw(im)
    gap = max(0, cell // 16)
    rad = max(1, cell // 6)
    for glyph, ox in ((N, 0), (L, len(N[0]) + 1)):
        for y, row in enumerate(glyph):
            for x, ch in enumerate(row):
                if ch == "X":
                    x0 = (pad + ox + x) * cell + gap
                    y0 = (pad + y) * cell + gap
                    d.rounded_rectangle([x0, y0, x0 + cell - 2 * gap, y0 + cell - 2 * gap], rad, fill=fg)
    return im

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    for cell in (4, 8, 12, 16, 32):
        draw(cell).save(os.path.join(out, f"nl-logo-{cell}.png"))
    draw(8, fg=(20, 20, 24, 255)).save(os.path.join(out, "nl-logo-dark-8.png"))
    # Square app/menu icon: white mark on a glass-blue squircle.
    size = 256
    icon = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(icon)
    d.rounded_rectangle([8, 8, size - 8, size - 8], 58, fill=(36, 99, 235, 255))
    mark = draw(12)
    mark.thumbnail((200, 200), Image.LANCZOS)
    icon.alpha_composite(mark, ((size - mark.width) // 2, (size - mark.height) // 2))
    icon.save(os.path.join(out, "nexiloop-icon-256.png"))

if __name__ == "__main__":
    main()
