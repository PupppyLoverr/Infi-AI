#!/usr/bin/env python3
"""nexiloopOS dock icons: original artwork drawn here (no third-party icons).

Writes assets/icons/apps/<name>.svg and renders shell/qs/apps/<name>.png
(256 px) with cairosvg. Every icon shares one squircle tile, a soft top
sheen and a hairline rim, so the set reads as one family.
"""
import os
import sys

import cairosvg

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "assets/icons/apps")
OUT = os.path.join(ROOT, "shell/qs/apps")

TILE = "M256 16c118 0 166 0 203 37s37 85 37 203-0 166-37 203-85 37-203 37-166 0-203-37S16 374 16 256s0-166 37-203S138 16 256 16z"


def icon(name, bg_top, bg_bottom, glyph, defs=""):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">
<defs>
  <linearGradient id="bg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{bg_top}"/><stop offset="1" stop-color="{bg_bottom}"/></linearGradient>
  <linearGradient id="sheen" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".34"/><stop offset=".45" stop-color="#fff" stop-opacity="0"/></linearGradient>
  <clipPath id="tile"><path d="{TILE}"/></clipPath>
  {defs}
</defs>
<path d="{TILE}" fill="url(#bg)"/>
<g clip-path="url(#tile)">{glyph}</g>
<path d="{TILE}" fill="url(#sheen)"/>
<path d="{TILE}" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="3"/>
</svg>'''


ICONS = {
    # A white folder with a soft back tab.
    "files": icon("files", "#64d2ff", "#0a6cff", '''
<path d="M104 168c0-17 13-30 30-30h82l30 30h132c17 0 30 13 30 30v20H104z" fill="#d9eeff" opacity=".85"/>
<path d="M96 208c0-14 11-25 25-25h270c14 0 25 11 25 25v150c0 17-13 30-30 30H126c-17 0-30-13-30-30z" fill="url(#fold)"/>
<rect x="146" y="236" width="220" height="14" rx="7" fill="#0a6cff" opacity=".22"/>''',
        '<linearGradient id="fold" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff"/><stop offset="1" stop-color="#e4f2ff"/></linearGradient>'),
    # A glowing sphere with meridians and a tilted orbit (not a compass).
    "browser": icon("browser", "#13254f", "#1e57e0", '''
<circle cx="256" cy="262" r="138" fill="url(#globe)"/>
<g fill="none" stroke="#fff" stroke-opacity=".55" stroke-width="7">
<ellipse cx="256" cy="262" rx="62" ry="138"/><path d="M118 262h276M136 196h240M136 328h240"/></g>
<ellipse cx="256" cy="262" rx="198" ry="66" fill="none" stroke="#9be7ff" stroke-width="12" transform="rotate(-24 256 262)"/>
<circle cx="420" cy="190" r="16" fill="#fff"/>''',
        '<radialGradient id="globe" cx=".38" cy=".32" r=".8"><stop offset="0" stop-color="#8ff1ff"/><stop offset=".55" stop-color="#2f8cff"/><stop offset="1" stop-color="#1a3fb8"/></radialGradient>'),
    # A dark console with a green prompt.
    "terminal": icon("terminal", "#3a3f48", "#121417", '''
<rect x="78" y="104" width="356" height="304" rx="34" fill="#0a0c0f" stroke="#fff" stroke-opacity=".12" stroke-width="3"/>
<path d="M136 196l64 52-64 52" fill="none" stroke="#3ce07a" stroke-width="26" stroke-linecap="round" stroke-linejoin="round"/>
<rect x="224" y="290" width="104" height="22" rx="11" fill="#f2f4f7"/>'''),
    # A folded document with a teal pen stroke.
    "editor": icon("editor", "#2dd4bf", "#0f766e", '''
<path d="M146 92h160l76 76v236c0 18-14 32-32 32H146c-18 0-32-14-32-32V124c0-18 14-32 32-32z" fill="#fff"/>
<path d="M306 92v52c0 13 11 24 24 24h52z" fill="#cdeee9"/>
<g stroke="#9bd8cf" stroke-width="12" stroke-linecap="round"><path d="M160 228h170M160 276h170M160 324h110"/></g>
<path d="M160 384c40-34 74 14 112-18s62-6 92-30" fill="none" stroke="#0f766e" stroke-width="14" stroke-linecap="round"/>'''),
    # Sound waves around a single note on a violet-to-sunset gradient.
    "music": icon("music", "#8b5cf6", "#f97316", '''
<path d="M236 132l96-22v58l-96 22z" fill="#fff"/>
<path d="M236 152v186" stroke="#fff" stroke-width="28" stroke-linecap="round"/>
<ellipse cx="196" cy="350" rx="56" ry="44" fill="#fff" transform="rotate(-18 196 350)"/>
<g fill="none" stroke="#fff" stroke-linecap="round" stroke-opacity=".75" stroke-width="16">
<path d="M326 262c20 22 20 62 0 84"/><path d="M366 228c38 40 38 112 0 152" stroke-opacity=".45"/></g>'''),
    # A machined gear.
    "settings": icon("settings", "#3b4a6b", "#141b2d", '''
<g transform="translate(256 256)">
<g fill="url(#steel)">''' + "".join(f'<rect x="-26" y="-178" width="52" height="70" rx="12" transform="rotate({a})"/>' for a in range(0, 360, 30)) + '''</g>
<circle r="132" fill="url(#steel)"/><circle r="132" fill="none" stroke="#fff" stroke-opacity=".5" stroke-width="4"/>
<circle r="80" fill="#4a5462"/><circle r="52" fill="url(#steel)"/></g>''',
        '<linearGradient id="steel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f4f6f9"/><stop offset="1" stop-color="#b9c1cc"/></linearGradient>'),
    # A folder with a download arrow.
    "downloads": icon("downloads", "#64d2ff", "#0a6cff", '''
<path d="M96 208c0-14 11-25 25-25h270c14 0 25 11 25 25v150c0 17-13 30-30 30H126c-17 0-30-13-30-30z" fill="#fff"/>
<path d="M256 222v104M210 284l46 46 46-46" fill="none" stroke="#0a6cff" stroke-width="26" stroke-linecap="round" stroke-linejoin="round"/>'''),
    # A frosted glass bin with ribs.
    "trash": icon("trash", "#d8dde5", "#9aa3b0", '''
<rect x="140" y="124" width="232" height="34" rx="12" fill="#fff" opacity=".9"/>
<path d="M156 170h200l-18 220c-1 14-13 24-27 24H201c-14 0-26-10-27-24z" fill="#fff" opacity=".55" stroke="#fff" stroke-width="4"/>
<g stroke="#7b8594" stroke-width="10" stroke-linecap="round" opacity=".55"><path d="M206 206v170M256 206v170M306 206v170"/></g>'''),
}


def main():
    os.makedirs(SRC, exist_ok=True)
    os.makedirs(OUT, exist_ok=True)
    for name, svg in ICONS.items():
        p = os.path.join(SRC, name + ".svg")
        open(p, "w").write(svg)
        cairosvg.svg2png(bytestring=svg.encode(), write_to=os.path.join(OUT, name + ".png"), output_width=256, output_height=256)
        print("wrote", name)


if __name__ == "__main__":
    sys.exit(main())
