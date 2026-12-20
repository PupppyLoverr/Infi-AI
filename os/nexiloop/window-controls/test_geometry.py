#!/usr/bin/env python3
"""Check that switching the generated GTK stylesheet changes paint only."""
import re
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path


SHARE = Path(__file__).resolve().parent / "share"
PAINT = {"background", "background-color", "background-image", "background-position", "background-repeat",
         "background-size", "box-shadow", "opacity", "outline", "-gtk-icon-shadow", "text-shadow"}


def geometry(css):
    text = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    rows = {}
    for selector, declarations in re.findall(r"([^{}]+)\{([^{}]*)\}", text):
        props = dict(pair.strip().split(": ", 1) for pair in declarations.split(";") if pair.strip())
        layout = {key: value for key, value in props.items() if key not in PAINT}
        if layout:
            rows[selector.strip()] = layout
    return rows


class WindowControlGeometry(unittest.TestCase):
    def test_gtks_share_layout_but_not_artwork(self):
        for version in (3, 4):
            with self.subTest(version=version):
                classic = (SHARE / f"gtk-{version}.0.css").read_text()
                plain = (SHARE / f"gtk-{version}.0-plain.css").read_text()
                self.assertEqual(geometry(classic), geometry(plain))
                self.assertGreaterEqual(len(geometry(plain)), 2)
                self.assertEqual(classic.count("min-width: 14px;"), 1)
                self.assertIn("margin: 7px 2px 7px 0;" if version == 3 else "border-spacing: 8px;", plain)
                self.assertIn("light-close-active.svg", classic)
                self.assertNotIn('glyphs/light-', plain)
                files = set(re.findall(r'"(glyphs/plain-\w+-symbolic\.svg)"', plain))
                self.assertEqual(files, {f"glyphs/plain-{kind}-symbolic.svg"
                                         for kind in ("close", "minimize", "maximize", "restore")})
                for filename in files:
                    artwork = ET.parse(SHARE / filename).getroot()
                    self.assertEqual((artwork.attrib["width"], artwork.attrib["height"]), ("14", "14"))


if __name__ == "__main__":
    unittest.main()
