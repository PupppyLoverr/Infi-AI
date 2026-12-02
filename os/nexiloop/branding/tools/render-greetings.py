#!/usr/bin/env python3
"""Renders the 19 greetings to PNGs for the Plymouth theme (white on transparent, 44 px Noto,
shaped with raqm), so boot does not depend on Plymouth's label plugin finding fonts in the
initramfs. Run on a host with the Noto fonts; the PNGs are committed under greetings/png.
Usage: render-greetings.py <branding-dir>"""
import json, os, sys
from PIL import Image, ImageDraw, ImageFont, features
assert features.check("raqm"), "needs Pillow with raqm for Arabic/Devanagari shaping"
src = sys.argv[1]
G = "/usr/share/fonts/truetype/sand-box/google"
FONTS = {
    "latin": (f"{G}/Noto Sans/NotoSans-VariableFont_wdth,wght.ttf", 0),
    "ja": ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 0),
    "zh": ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 2),
    "ko": ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 1),
    "hi": (f"{G}/Noto Sans Devanagari/NotoSansDevanagari-VariableFont_wdth,wght.ttf", 0),
    "ar": (f"{G}/Noto Sans Arabic/NotoSansArabic-VariableFont_wdth,wght.ttf", 0),
}
g = json.load(open(os.path.join(src, "greetings/greetings.json")))
out = os.path.join(src, "greetings/png"); os.makedirs(out, exist_ok=True)
for i, item in enumerate(g["greetings"]):
    lang = item.get("lang", "en").split("-")[0]
    path, index = FONTS.get(lang, FONTS["latin"])
    font = ImageFont.truetype(path, 44, index=index)
    direction = "rtl" if lang == "ar" else None
    box = ImageDraw.Draw(Image.new("L", (1, 1))).textbbox((0, 0), item["text"], font=font, direction=direction)
    w, h = box[2] - box[0] + 8, box[3] - box[1] + 12
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(im).text((4 - box[0], 6 - box[1]), item["text"], font=font, fill=(255, 255, 255, 235), direction=direction)
    im.save(os.path.join(out, f"greeting-{i:02d}.png"))
    print(i, item["text"], lang, im.size)
