"""Rasterize the NexiOS launcher set (CairoSVG + Pillow)."""
from pathlib import Path
from itertools import count
from io import BytesIO
import cairosvg
from PIL import Image

ids=count()
def gradient(name,*colors,radial=False,diag=False):
    typ='radialGradient' if radial else 'linearGradient'
    attrs='cx="40%" cy="32%" r="70%"' if radial else f'x2="{1 if diag else 0}" y2="1"'
    return f'<{typ} id="_{name}" {attrs}>'+''.join(f'<stop offset="{i/(len(colors)-1)}" stop-color="{c}"/>' for i,c in enumerate(colors))+f'</{typ}>'
def c(x,y,r,col):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{col}"/>'
def rect(x,y,w,h,r,col):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{col}"/>'
def p(d,col='#fff'):
    return f'<path d="{d}" fill="{col}"/>'
def svg(d,size=100):
    return f'<svg viewBox="0 0 {size} {size}">{d}</svg>'.replace('_',f'g{next(ids)}')
white=('white','#f4f6fc')
art={}
art['Phone']=(('#4de585','#00bf66','#059e6c'),gradient('receiver','#ffffff','#e6fff6','#8fffb9',diag=True)+p('M23 19 Q31 11 35 16 L43 31 Q45 35 41 39 L35 44 Q39 57 56 65 L62 58 Q65 55 69 57 L84 65 Q88 68 83 76 Q78 86 66 84 Q46 81 31 66 Q18 52 16 35 Q15 25 23 19','url(#_receiver)'))
art['Browser']=(white,gradient('a','#55dbff','#078aff','#423bee',diag=True)+gradient('b','#72f8fa','#4fc6ff','#9583fe',diag=True)+c(50,50,40,'url(#_a)')+p('M12 63C36 77 64 42 88 37C72 35 40 43 12 63','url(#_b)')+p('M20 68C42 63 71 41 81 32C75 47 46 73 20 68')+p('M14 47C23 18 45 12 63 15C47 17 26 27 14 47','#9dfbff'))
art['Camera']=(('#fcfdff','#dadce1','#fff'),gradient('a','#fdfdfd','#aeb2b9','#f8f9fd','#828284',diag=True)+gradient('b','#41414c','#080912','#333038','#06060a',radial=True)+gradient('d','#342c42','#080714','#111822','#422330',diag=True)+c(50,52,42,'url(#_a)')+c(50,52,39,'#15151a')+c(50,52,35,'url(#_b)')+c(50,52,26,'#060608')+c(50,52,23,'url(#_d)')+c(50,52,16,'#07070c')+c(52,55,8,'#161628')+c(42,42,6,'#383a52')+c(41,40,2,'#9ab5df')+c(62,64,3,'#583a44')+c(84,16,3.6,'#ff713d'))
art['Music']=(('#ff9180','#ff3556','#d9095c'),gradient('a','#fff','#ffaaa8')+p('M46 31Q46 24 52 22L73 16Q79 15 79 21V33L53 41V65C53 84 22 91 20 74C19 62 34 54 46 57Z','url(#_a)'))
art['Files']=(('#ffbc17','#ff8c00'),gradient('a','#fff','#ffe28b')+rect(12,24,39,28,6,'#ffdc59')+rect(12,32,76,47,7,'#ffda4b')+rect(17,36,66,27,4,'white')+p('M10 43Q10 38 16 38H40L47 44H85Q90 44 90 49L86 76Q85 80 80 80H20Q15 80 14 76Z','url(#_a)'))
art['Weather']=(('#2e7bff','#7ecaff'),gradient('b','#fff87e','#ffb400')+gradient('a','#fff','#d9edff','#a5ceff')+c(66,37,18,'url(#_b)')+p('M32 79A23 23 0 1 1 55 47A18 18 0 1 1 69 79Z','url(#_a)'))
art['Calendar']=(white,rect(30,9,40,6,3,'#3476fc'))
art['Clock']=(white,''.join(f'<g transform="rotate({i*6} 50 50)">'+rect(49.2,4,1.6,8 if i%5==0 else 3,.8,'#141519' if i%5==0 else '#89909c')+'</g>' for i in range(60))+'<path d="M27 38L50 50L66 19" stroke="#11131b" fill="none" stroke-width="3.7" stroke-linecap="round"/><path d="M48 46L72 85" stroke="#ff6426" stroke-width="1.5"/>'+c(50,50,4,'#ff5829'))
art['Settings']=(('#8a95a7','#4b5266'),gradient('a','#fff','#d9dfe9','#9ca6bb',diag=True)+''.join(f'<g transform="rotate({i*18} 50 50)">'+p('M45 19L48 9H52L55 19Z','#e3e6f0')+'</g>' for i in range(20))+c(50,50,35,'url(#_a)')+c(50,50,27,'#454c5c')+c(50,50,24,'#707c91')+c(50,50,20,'#394358')+''.join(f'<g transform="rotate({i*120+10} 50 50)">'+p('M45 49L48 22H52L55 49Z','#e3e6ef')+'</g>' for i in range(3))+c(50,50,12,'url(#_a)')+c(50,50,6,'#515766'))
art['Nexi AI']=(white,gradient('a','#11e7dc','#198bff','#6044ff','#f177df',diag=True)+p('M50 7C56 32 67 42 93 50C68 57 56 70 50 93C43 69 31 56 7 50C31 43 44 31 50 7','url(#_a)')+c(79,21,7,'#5082fc'))
art['Nexi Link']=(('#41b5ff','#375bff'),gradient('a','#8edbff','#61fcea',diag=True)+rect(13,23,64,47,7,'white')+rect(19,29,52,35,3,'url(#_a)')+rect(8,73,73,6,3,'#fff')+rect(55,36,36,48,6,'#286aff')+rect(59,40,29,44,5,'white')+rect(63,44,21,32,2,'#74c9ff'))
art['Calculator']=(('#424a59','#1a1a22'),''.join(c(x,y,19,'#64666e' if x+y<125 else '#ff9e0c') for x in (28,72) for y in (28,72))+'<path d="M18 28H38M28 18V38M62 28H82M21 65L35 79M35 65L21 79M62 67H82M62 77H82" stroke="white" stroke-width="4"/>')
art['Recorder']=(white,''.join(rect(10+9*i,50-h/2,5,h,2.5,'#ff3146' if i==4 else '#0c182a') for i,h in enumerate([10,25,45,31,76,52,25,36,17])))
art['Contacts']=(('#37df7c','#0bb869'),c(50,32,18,'white')+p('M16 83C16 42 84 42 84 83Z'))
art['Space']=(('#7157fa','#3532be'),p('M9 55L42 75Q50 81 58 75L91 55V69L50 94L9 69Z','#9a99ff')+p('M9 40L50 12L91 40L50 66Z'))

art['Notes']=(white,gradient('a','#ffd743','#ff9c00',diag=True)+rect(0,0,100,28,0,'url(#_a)')+''.join(rect(16,40+15*i,66 if i==0 else 42,5,2.5,'#a9afb9') for i in range(3))+p('M68 68L82 54Q86 50 90 54Q94 58 90 62L76 76L64 80Z','url(#_a)'))
art['Messages']=(white,gradient('a','#53d4ff','#2861fa',diag=True)+rect(12,16,65,46,22,'#ace5ff')+p('M40 26H65A24 24 0 0 1 65 74H50L32 86V73A24 24 0 0 1 40 26','url(#_a)')+''.join(c(x,50,4,'#fff') for x in [37,52,67]))
art['Albums']=(('#2c53f4','#00cbff'),gradient('h','#91fbd6','#11d2a0',diag=True)+c(71,26,10,'white')+p('M10 80L71 44Q76 41 81 44L103 59V105H10Z','#89efff')+p('M-2 64L32 41Q39 35 46 41L101 87V103H-2Z','url(#_h)')+p('M35 40L42 39L100 86V101H87Z','#b2ffe2'))
art['Music']=(art['Music'][0],art['Music'][1]+c(73,63,6,'#ffc4ca'))
art['SIM']=(('#65b5ff','#1863d2'),p('M26 18H60L77 35V80H26Z')+rect(34,38,34,30,6,'#ffb935')+rect(49,37,3,32,1,'white'))
art['Nexi AI']=(white,art['Nexi AI'][1]+p('M50 33Q51 49 65 50Q51 51 50 67Q49 51 35 50Q49 49 50 33'))
art['NexiOS']=(('#31cdff','#4657ff','#904ef6'),p('M17 67V29Q17 14 32 20L66 54V27Q66 17 75 17Q84 17 84 27V73Q84 89 69 81L35 47V67Q35 77 26 77Q17 77 17 67')+c(26,85,5,'#88f8ff'))
resources = Path(__file__).resolve().parents[1]/'shell/src/main/res/drawable-nodpi'
for name,(colors,artwork) in art.items():
    key={'Albums':'gallery','Calculator':'calc','Nexi AI':'ai','Nexi Link':'link'}.get(name,name.lower())
    body=gradient('tile',*colors,diag=True)+rect(0,0,100,100,0,'url(#_tile)')+artwork
    drawing=svg(body).replace('<svg ','<svg xmlns="http://www.w3.org/2000/svg" ')
    data=cairosvg.svg2png(bytestring=drawing.encode(),output_width=512,output_height=512)
    tile=Image.open(BytesIO(data)).convert('RGB').resize((192,192),Image.Resampling.LANCZOS)
    tile.save(resources/f'nexi_{key}.webp',lossless=True)
