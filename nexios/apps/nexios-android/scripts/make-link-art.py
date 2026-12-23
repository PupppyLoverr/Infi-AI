"""Compose the Link device illustration from the shipping wallpapers and icons."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageOps

res = Path(__file__).resolve().parents[1] / "shell/src/main/res/drawable-nodpi"


def tile(name, size, radius, center=(.5, .5)):
    im = ImageOps.fit(Image.open(res / name).convert("RGBA"), size, Image.Resampling.LANCZOS, centering=center)
    mask = Image.new("L", size)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size[0]-1, size[1]-1), radius, 255)
    im.putalpha(mask)
    return im


art = Image.new("RGBA", (1080, 600))
draw = ImageDraw.Draw(art)
draw.rounded_rectangle((119, 50, 902, 509), 32, "#242836", "#474b55", 5)
art.alpha_composite(tile("wall_peak.jpg", (744, 420), 16, (.5, .43)), (139, 72))
draw.ellipse((507, 56, 516, 65), "#101321")
draw.rounded_rectangle((72, 506, 950, 528), 11, "#8a919f")
draw.rounded_rectangle((64, 504, 959, 519), 7, "#c2c6cd")
draw.rounded_rectangle((420, 504, 600, 513), 5, "#9297a1")
phone = Image.new("RGBA", (239, 494))
draw = ImageDraw.Draw(phone)
draw.rounded_rectangle((0, 0, 238, 493), 47, "#12141c", "#41404a", 6)
phone.alpha_composite(tile("wall_rose.jpg", (213, 468), 34), (13, 13))
draw.ellipse((111, 21, 127, 37), "#080809")
draw.rounded_rectangle((30, 302, 208, 324), 11, "#fff4f5")
draw.ellipse((39, 307, 49, 317), outline="#3780fe", width=3)
draw.line((48, 316, 52, 320), fill="#3780fe", width=3)
for i, icon in enumerate(("files", "gallery", "music", "notes", "phone", "messages", "browser", "camera")):
    phone.alpha_composite(tile(f"nexi_{icon}.webp", (34, 34), 9), (29 + i % 4 * 48, 346 + i // 4 * 72))
draw.rounded_rectangle((83, 470, 155, 473), 2, "white")
art.alpha_composite(phone.rotate(-5, Image.Resampling.BICUBIC, expand=True), (735, 49))
shadow = Image.new("RGBA", art.size, "#18122c")
shadow.putalpha(art.getchannel("A").filter(ImageFilter.GaussianBlur(21)).point(lambda x: x // 4))
canvas = Image.new("RGBA", art.size)
canvas.alpha_composite(shadow, (0, 12))
canvas.alpha_composite(art)
canvas.save(res / "link_devices.webp", quality=92)
