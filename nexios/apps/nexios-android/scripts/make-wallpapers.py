#!/usr/bin/env python3
"""Generates the original NexiOS wallpapers (soft colour fields with fine grain)."""
import numpy as np
from PIL import Image, ImageFilter
import os, sys

W, H = 1080, 2400
OUT = os.path.join(os.path.dirname(__file__), "..", "shell", "src", "main", "res", "drawable-nodpi")

def field(seed, base, blobs):
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    x /= W; y /= H
    img = np.ones((H, W, 3), np.float32) * np.array(base, np.float32)
    for (cx, cy, r, col, a) in blobs:
        # Warp the distance a little so shapes read as flowing light rather than circles.
        wx = x + 0.06 * np.sin(y * 5.1 + seed) ; wy = y + 0.04 * np.sin(x * 4.3 + seed * 1.7)
        d = ((wx - cx) ** 2 + ((wy - cy) * H / W * 0.62) ** 2) / (r * r)
        m = np.exp(-d * 1.6)[..., None] * a
        img = img * (1 - m) + np.array(col, np.float32) * m
    img += rng.normal(0, 0.012, (H, W, 1)).astype(np.float32)
    return Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8))

def c(h):
    return [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]

SETS = {
    "wall_aurora": (c("05070d"), [(0.15, 0.2, 0.55, c("2c5cff"), 0.9), (0.85, 0.32, 0.5, c("7a4dff"), 0.85), (0.5, 0.05, 0.4, c("9fd4ff"), 0.7), (0.5, 0.95, 0.75, c("04050a"), 0.95)]),
    "wall_ember": (c("0b0607"), [(0.2, 0.3, 0.5, c("ff5d3e"), 0.9), (0.9, 0.2, 0.5, c("ff9f5a"), 0.8), (0.6, 0.5, 0.45, c("7a1f5c"), 0.8), (0.4, 1.0, 0.8, c("07040a"), 0.95)]),
    "wall_tide": (c("04090b"), [(0.8, 0.25, 0.55, c("00b8a9"), 0.85), (0.1, 0.15, 0.45, c("2c7bff"), 0.8), (0.5, 0.45, 0.35, c("a8ffe4"), 0.45), (0.5, 1.0, 0.8, c("03070a"), 0.95)]),
    "wall_mist": (c("e9ecf3"), [(0.2, 0.25, 0.6, c("b9c9ff"), 0.9), (0.9, 0.4, 0.55, c("f6c9e2"), 0.8), (0.5, 0.9, 0.7, c("fdfdff"), 0.9), (0.6, 0.1, 0.4, c("d8f0ff"), 0.7)]),
    "wall_graphite": (c("0c0d11"), [(0.3, 0.2, 0.6, c("2a2e3a"), 0.9), (0.9, 0.5, 0.5, c("191b24"), 0.8), (0.5, 1.0, 0.7, c("050608"), 0.95)]),
}
for i, (name, (base, blobs)) in enumerate(SETS.items()):
    im = field(i + 3, base, blobs)
    im.save(os.path.join(OUT, name + ".jpg"), quality=86, optimize=True)
    print(name, os.path.getsize(os.path.join(OUT, name + ".jpg")) // 1024, "KB")
