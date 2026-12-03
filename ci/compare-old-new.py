#!/usr/bin/env python3
# Old vs new: each demo/*.jpg of the old Arch/Hyprland/Quickshell desktop beside the nexiloopOS shot of
# the same surface, into /workspace/infi-ai-out/compare/compare-NAME.jpg.
import os, subprocess, io
from PIL import Image, ImageDraw, ImageFont
R='/workspace/infi-ai'; N='/workspace/infi-ai-screens'; O='/workspace/infi-ai-out/compare'
pairs = [
 ('01-desktop-idle-notch','6.1-iso0729-live-desktop-downloads-stack','desktop'),
 ('03-island-media','6.5-island-expanded-music','island-media'),
 ('04-island-clipboard','6.5-island-clipboard','island-clipboard'),
 ('05-island-shelf','6.5-island-shelf','island-shelf'),
 ('06-island-tools','6.5-island-tools','island-tools'),
 ('06a-island-calendar','6.5-island-calendar','island-calendar'),
 ('06b-island-notchface','6.5-island-face','island-face'),
 ('06c-island-widgets-3col','6.5-island-widgets','island-widgets'),
 ('06e-island-pomodoro','6.5-island-pomodoro','island-pomodoro'),
 ('06f-island-storage-cleaner','6.5-island-storage','island-storage'),
 ('06g-island-audio-mixer','6.5-island-mixer','island-mixer'),
 ('06h-island-ai-usage','6.5-island-ai','island-ai'),
 ('07-hud-volume','6.5-island-hud-volume','hud-volume'),
 ('07c-tri-island-three-activities','6.5-island-compact-3-activities','island-3-activities'),
 ('07e-hud-airpods-battery-ring','6.5-island-hud-airpods-ring','hud-airpods'),
 ('08-spotlight-in-island','6.6-spotlight-all-term','spotlight'),
 ('09-control-center','6.4-control-center','control-center'),
 ('10-notification','6.7-notification-banner','notification'),
 ('11-snap-layouts','6.9-snap-layouts-popover','snap-layouts'),
 ('12-terminal','6.14-nexiloop-terminal-glass','terminal'),
 ('12b-mission-control','6.9-mission-control-overview','mission-control'),
 ('15b-finder','6.13-files-mac-windows-apps-sidebar','files'),
 ('15d-dock-downloads-stack','6.4-dock-downloads-stack-open','dock-downloads-stack'),
 ('16a-lock-screen-full-art-depth','6.8-lock-layout-depth','lock-depth'),
 ('16b-lock-screen-live-lyrics','6.8-lock-layout-lyrics','lock-lyrics'),
 ('16c-lock-screen-playing-next','6.8-lock-layout-playing-next','lock-playing-next'),
]
font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
made=[]
for old,new,name in pairs:
    op=f'{R}/demo/{old}.jpg'; np_=f'{N}/{new}.png'
    if not os.path.exists(op) or not os.path.exists(np_):
        print('skip',name); continue
    a=Image.open(op).convert('RGB'); b=Image.open(np_).convert('RGB')
    W=960
    a=a.resize((W,int(a.height*W/a.width))); b=b.resize((W,int(b.height*W/b.width)))
    H=max(a.height,b.height)
    img=Image.new('RGB',(2*W+30,H+44),(24,25,28)); d=ImageDraw.Draw(img)
    d.text((10,10),f'OLD (Arch/Hyprland/Quickshell): demo/{old}.jpg',fill=(230,200,120),font=font)
    d.text((W+20,10),f'NEW (Debian/Cutefish): {new}.png',fill=(140,210,250),font=font)
    img.paste(a,(10,40)); img.paste(b,(W+20,40))
    out=f'{O}/compare-{name}.jpg'; img.save(out,quality=88); made.append(out)
print(len(made),'made')
