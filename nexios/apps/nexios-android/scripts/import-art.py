"""Turns the approved v5 artwork into launcher tiles, wallpapers and the depth mask.

    scripts/import-art.py <art folder>
"""
import sys
from pathlib import Path
import cv2
import numpy as np

art = Path(sys.argv[1])
root = Path(__file__).resolve().parents[1]
res = root / 'shell/src/main/res/drawable-nodpi'
NAMES = dict(phone='phone', messages='messages', browser='browser', camera='camera', photos='gallery', music='music', files='files',
             weather='weather', calendar='calendar', clock='clock', settings='settings', notes='notes', ai='ai', link='link',
             calculator='calc', recorder='recorder', contacts='contacts')
for src, dst in NAMES.items():
    im = cv2.imread(str(art / f'i-{src}.png'), cv2.IMREAD_UNCHANGED)
    # The launcher cuts the corners itself, so carry the tile's colour out to a full square.
    hole = cv2.dilate((im[..., 3] < 250).astype('uint8'), np.ones((9, 9)))
    tile = cv2.inpaint(im[..., :3], hole, 5, cv2.INPAINT_TELEA)
    if src == 'calendar':
        y0, y1 = 82, 214
        a, b = tile[y0 - 2, :].mean(0), tile[y1 + 2, :].mean(0)
        t = np.linspace(0, 1, y1 - y0)[:, None, None]
        tile[y0:y1, :] = a * (1 - t) + b * t
    tile = cv2.resize(tile, (216, 216), interpolation=cv2.INTER_AREA)
    cv2.imwrite(str(res / f'nexi_{dst}.webp'), tile, [cv2.IMWRITE_WEBP_QUALITY, 96])


def fit(path, x, y, w, size=(1080, 2400)):
    im = cv2.imread(str(path), cv2.IMREAD_UNCHANGED)
    h = round(w * size[1] / size[0])
    return cv2.resize(im[y:y + h, x:x + w], size, interpolation=cv2.INTER_CUBIC)


# Same crop for the photo and its mask: the summit sits just under the clock.
crop = (315, 270, 569)
cv2.imwrite(str(res / 'wall_peak.jpg'), fit(art / 'summit.jpg', *crop), [cv2.IMWRITE_JPEG_QUALITY, 90])
cv2.imwrite(str(res / 'wall_peak_mask.webp'), cv2.resize(fit(art / 'summit-front.png', *crop), (540, 1200), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_WEBP_QUALITY, 80])
cv2.imwrite(str(res / 'wall_drift.jpg'), fit(art / 'ribbon.jpg', 166, 0, 691), [cv2.IMWRITE_JPEG_QUALITY, 92])

# The Pet Pals lock theme, framed so the ears just reach the clock.
crop = (170, 0, 691)
cv2.imwrite(str(res / 'wall_pals.jpg'), fit(art / 'pet.jpg', *crop), [cv2.IMWRITE_JPEG_QUALITY, 90])
cv2.imwrite(str(res / 'wall_pals_mask.webp'), cv2.resize(fit(art / 'pet-front.png', *crop), (540, 1200), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_WEBP_QUALITY, 80])
orb = cv2.imread(str(art / 'orb.png'), cv2.IMREAD_UNCHANGED)
cv2.imwrite(str(res / 'ai_orb.webp'), cv2.resize(orb, (400, 400), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_WEBP_QUALITY, 90])

# The same mountain for tablets and phones on their side.
cv2.imwrite(str(res / 'wall_peak_wide.jpg'), cv2.resize(cv2.imread(str(art / 'summit-wide.jpg')), (1920, 1280), interpolation=cv2.INTER_CUBIC), [cv2.IMWRITE_JPEG_QUALITY, 88])
cv2.imwrite(str(res / 'wall_peak_wide_mask.webp'), cv2.resize(cv2.imread(str(art / 'summit-wide-front.png'), cv2.IMREAD_UNCHANGED), (960, 640), interpolation=cv2.INTER_AREA), [cv2.IMWRITE_WEBP_QUALITY, 80])
