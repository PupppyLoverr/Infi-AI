"""Build Nexi Arc, the lock screen's numeric display face (requires fonttools)."""
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path

output = Path(__file__).resolve().parents[1] / 'shell/src/main/res/font/nexi_arc.ttf'
digits = [
    'M200 914Q380 914 380 690V210Q380 -14 200 -14Q20 -14 20 210V690Q20 914 200 914Z '
    'M200 797Q146 797 146 703V197Q146 103 200 103Q254 103 254 197V703Q254 797 200 797Z',
    'M27 678V809Q138 830 172 900H284V0H155V736Q103 696 27 678Z',
    'M24 622V688Q24 914 202 914Q374 914 374 682Q374 538 280 415L202 303Q143 218 143 117H374V0H18V75Q18 253 116 395L192 509Q250 592 250 692Q250 797 199 797Q147 797 147 702V622Z',
    'M21 632V687Q21 914 198 914Q371 914 371 689V622Q371 499 288 461Q378 421 378 305V209Q378 -14 197 -14Q17 -14 17 212V281H143V199Q143 103 197 103Q252 103 252 198V309Q252 405 178 405H139V519H179Q247 519 247 612V701Q247 797 198 797Q144 797 144 700V632Z',
    'M3 231V354L167 900H344V346H399V231H344V0H222V231Z M116 346H222V726Z',
    'M45 900H358V784H154L144 557Q176 598 231 598Q378 598 378 399V204Q378 -14 198 -14Q21 -14 21 205V277H144V191Q144 103 198 103Q253 103 253 195V391Q253 481 199 481Q152 481 144 415H22Z',
    'M375 652H253V702Q253 797 201 797Q146 797 146 702V505Q175 552 238 552Q380 552 380 353V204Q380 -14 201 -14Q20 -14 20 204V679Q20 914 201 914Q375 914 375 691Z M201 440Q146 440 146 348V195Q146 103 201 103Q255 103 255 195V348Q255 440 201 440Z',
    'M20 900H380V794Q198 414 198 0H62Q67 431 246 782H20Z',
    'M200 914Q369 914 369 705V620Q369 504 296 465Q380 425 380 302V203Q380 -14 200 -14Q20 -14 20 203V302Q20 425 104 465Q31 504 31 620V705Q31 914 200 914Z '
    'M200 797Q151 797 151 711V608Q151 521 200 521Q249 521 249 608V711Q249 797 200 797Z '
    'M200 410Q145 410 145 320V193Q145 103 200 103Q255 103 255 193V320Q255 410 200 410Z',
]
paths = {'.notdef': '', **{f'd{i}': p for i, p in enumerate(digits)}, 'd9': digits[6],
         'colon': ' '.join(f'M18 {y}q0 61 61 61t61 -61t-61 -61t-61 61Z' for y in (315, 585))}
font = FontBuilder(1000, isTTF=True)
font.setupGlyphOrder(list(paths))
font.setupCharacterMap({**{48+i: f'd{i}' for i in range(10)}, 58: 'colon'})
glyphs = {}
for name, path in paths.items():
    pen = TTGlyphPen(None)
    parse_path(path, pen)
    glyphs[name] = pen.glyph()
    if name == 'd9':
        glyphs[name].coordinates.scale((-1, -1))
        glyphs[name].coordinates.translate((400, 900))
font.setupGlyf(glyphs)
font.setupHorizontalMetrics({n: (158 if n == 'colon' else 430, getattr(g, 'xMin', 0)) for n, g in glyphs.items()})
font.setupHorizontalHeader(ascent=950, descent=-50)
font.setupNameTable({'familyName': 'Nexi Arc', 'styleName': 'Regular', 'psName': 'NexiArc-Regular',
                     'fullName': 'Nexi Arc Regular', 'uniqueFontIdentifier': 'NexiArc-Regular-1.0'})
font.setupOS2(sTypoAscender=950, sTypoDescender=-50, usWinAscent=950, usWinDescent=50)
font.setupPost()
font.save(output)
