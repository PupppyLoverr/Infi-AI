#!/usr/bin/env python3
"""Renders the boot-menu art (nL mark on black, "nexiloopOS" under it) used by GRUB and ISOLINUX on the live ISO:
  os/cutefish/packaging/iso/config/includes.binary/boot/grub/themes/nexiloop/background.png  1024x768
  os/cutefish/packaging/iso/config/bootloaders/grub-pc/splash.png                              800x600
  os/cutefish/packaging/iso/config/bootloaders/isolinux/splash.png                             640x480
  python3 make-boot-art.py   (needs Pillow and rsvg-convert)"""
import io, subprocess, pathlib
from PIL import Image, ImageDraw, ImageFont

here = pathlib.Path(__file__).resolve().parent
logo_svg = here.parent / "logo" / "nl-logo.svg"
iso = here.parents[2] / "cutefish" / "packaging" / "iso" / "config"

def art(w, h, mark, title_px, top, name="nexiloopOS"):
    img = Image.new("RGB", (w, h), (0, 0, 0))
    png = subprocess.run(["rsvg-convert", "-w", str(mark), "-h", str(mark), str(logo_svg)], capture_output=True, check=True).stdout
    img.paste(Image.open(io.BytesIO(png)).convert("RGB"), ((w - mark) // 2, top))
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", title_px)
    tw = d.textlength(name, font=font)
    d.text(((w - tw) / 2, top + mark + title_px * 0.2), name, font=font, fill=(255, 255, 255))
    return img

for path, args in {
    iso / "includes.binary/boot/grub/themes/nexiloop/background.png": (1024, 768, 230, 46, 50),
    iso / "bootloaders/grub-pc/splash.png": (800, 600, 180, 36, 40),
    iso / "bootloaders/isolinux/splash.png": (640, 480, 140, 28, 30),
}.items():
    path.parent.mkdir(parents=True, exist_ok=True)
    art(*args).save(path, optimize=True)
    print(path)
