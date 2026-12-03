#!/usr/bin/env python3
"""Side-by-side compare of a reference image and a VM shot (notch/lock master plan §3.1).

  compare-ref.py --ref REF.png [--ref-crop x,y,w,h] --shot SHOT.png [--shot-crop x,y,w,h]
                 --out OUT.png --title "<ID> <name>"

Writes OUT.png (ref left, VM right, each 900 px high, a title bar, and a 50% overlay
panel when both crops have the same aspect within 6%) and OUT.json with the metrics:
aspect delta, corner-radius estimate of the dark body, mean dE of the 5 dominant
colours and a greyscale SSIM (informational). Text content is not compared.
"""
import argparse, json, math, sys
from PIL import Image, ImageDraw, ImageFont
import numpy as np

H = 900

def crop(img, spec):
    if not spec:
        return img
    x, y, w, h = [int(v) for v in spec.split(",")]
    return img.crop((x, y, x + w, y + h))

def srgb_to_lab(rgb):
    c = rgb / 255.0
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    m = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]])
    xyz = c @ m.T / np.array([0.95047, 1.0, 1.08883])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)

def dominant(img, k=5, iters=12):
    a = np.asarray(img.convert("RGB").resize((64, 64))).reshape(-1, 3).astype(float)
    rng = np.random.default_rng(1)
    cent = a[rng.choice(len(a), k, replace=False)]
    for _ in range(iters):
        d = ((a[:, None, :] - cent[None]) ** 2).sum(-1)
        lab = d.argmin(1)
        for i in range(k):
            if (lab == i).any():
                cent[i] = a[lab == i].mean(0)
    counts = np.bincount(lab, minlength=k)
    order = counts.argsort()[::-1]
    return cent[order], counts[order] / counts.sum()

def mean_de(a, b):
    ca, wa = dominant(a); cb, _ = dominant(b)
    la, lb = srgb_to_lab(ca), srgb_to_lab(cb)
    # Greedy match each ref colour to its nearest shot colour, weighted by ref share.
    total = 0
    for i in range(len(la)):
        total += wa[i] * np.sqrt(((lb - la[i]) ** 2).sum(-1)).min()
    return float(total)

def radius_estimate(img):
    """Corner radius of the darkest large body: scan the top-left corner of its bbox."""
    g = np.asarray(img.convert("L")).astype(float)
    mask = g < 40
    if mask.sum() < 100:
        return None
    ys, xs = np.nonzero(mask)
    y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()
    h = y1 - y0
    best = 0
    for dy in range(0, max(1, h // 2)):
        row = mask[y0 + dy, x0:x1]
        if not row.any():
            continue
        inset = int(np.argmax(row))
        if inset == 0:
            best = dy
            break
    return float(best) / max(1.0, h)  # radius as a fraction of body height

def ssim(a, b):
    a = np.asarray(a.convert("L").resize((256, 256))).astype(float)
    b = np.asarray(b.convert("L").resize((256, 256))).astype(float)
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    ma, mb = a.mean(), b.mean(); va, vb = a.var(), b.var(); cov = ((a - ma) * (b - mb)).mean()
    return float(((2 * ma * mb + c1) * (2 * cov + c2)) / ((ma ** 2 + mb ** 2 + c1) * (va + vb + c2)))

def scaled(img):
    return img.resize((max(1, round(img.width * H / img.height)), H), Image.LANCZOS)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", required=True); ap.add_argument("--ref-crop")
    ap.add_argument("--shot", required=True); ap.add_argument("--shot-crop")
    ap.add_argument("--out", required=True); ap.add_argument("--title", default="")
    o = ap.parse_args()
    ref = crop(Image.open(o.ref).convert("RGB"), o.ref_crop)
    shot = crop(Image.open(o.shot).convert("RGB"), o.shot_crop)
    ar, ash = ref.width / ref.height, shot.width / shot.height
    aspect = abs(ash - ar) / ar
    rr, rs = radius_estimate(ref), radius_estimate(shot)
    rdelta = abs(rs - rr) / rr if rr and rs is not None else None
    de = mean_de(ref, shot)
    m = {"title": o.title, "ref": o.ref, "ref_crop": o.ref_crop, "shot": o.shot, "shot_crop": o.shot_crop,
         "aspect_ref": round(ar, 3), "aspect_shot": round(ash, 3), "aspect_delta": round(aspect, 4),
         "radius_ref": rr, "radius_shot": rs, "radius_delta": None if rdelta is None else round(rdelta, 3),
         "dominant_dE": round(de, 2), "ssim": round(ssim(ref, shot), 3)}
    m["pass"] = bool(aspect <= 0.06 and (rdelta is None or rdelta <= 0.15) and de <= 8)
    a, b = scaled(ref), scaled(shot)
    panels = [a, b]
    if aspect <= 0.06:
        bb = b.resize(a.size)
        panels.append(Image.blend(a, bb, 0.5))
    gap, bar = 24, 70
    W = sum(p.width for p in panels) + gap * (len(panels) + 1)
    out = Image.new("RGB", (W, H + bar + gap * 2), (24, 24, 28))
    d = ImageDraw.Draw(out)
    try:
        font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30)
        small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 20)
    except OSError:
        font = small = ImageFont.load_default()
    d.text((gap, 14), o.title, fill=(245, 245, 247), font=font)
    line = (f"aspect Δ {m['aspect_delta']*100:.1f}%  ·  radius Δ "
            f"{'n/a' if m['radius_delta'] is None else f'{m['radius_delta']*100:.0f}%'}  ·  colour ΔE {m['dominant_dE']}"
            f"  ·  SSIM {m['ssim']}  ·  {'PASS' if m['pass'] else 'CHECK'}")
    d.text((gap, 48), line, fill=(160, 200, 160) if m["pass"] else (230, 180, 120), font=small)
    x = gap
    for i, p in enumerate(panels):
        out.paste(p, (x, bar + gap))
        d.text((x + 8, bar + gap + 8), ["REFERENCE", "nexiloopOS (VM)", "50% OVERLAY"][i], fill=(255, 220, 0), font=small)
        x += p.width + gap
    out.save(o.out)
    json.dump(m, open(o.out.rsplit(".", 1)[0] + ".json", "w"), indent=1)
    print(json.dumps(m))

if __name__ == "__main__":
    main()
