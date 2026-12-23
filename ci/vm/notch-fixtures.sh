#!/usr/bin/env bash
# notch-fixtures.sh: VM demo media for the notch and lock work (master plan §3.4). Everything is generated
# here (CC0, ours): 5 synth tracks with tags and covers (one cover with a person silhouette for the depth
# test), an enhanced (word-timed) .lrc and a line-level .lrc, 4 calendar events, shelf files; then, in the
# test VM only, installs mpv + mpv-mpris + playerctl and copies the media into the session's home.
set -Eeuo pipefail; HERE=$(cd "$(dirname "$0")" && pwd)
SH=${SH:-/workspace/infi-ai-vmshare}; F=$SH/fixtures; rm -rf "$F"; mkdir -p "$F/Music" "$F/shelf" "$F/cal"
cd "$F"
python3 - <<'PY'
from PIL import Image, ImageDraw, ImageFilter
import math, random
def cover(path, top, bottom, person=False, sun=False):
    im = Image.new("RGB", (1024, 1024)); d = ImageDraw.Draw(im)
    for y in range(1024):
        t = y / 1023; d.line([(0, y), (1024, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    if sun:
        d.ellipse((90, 80, 420, 410), fill=(120, 170, 230))
    if person:  # a generated figure: head, neck and shoulders, centred, for the subject mask
        d.ellipse((392, 250, 632, 520), fill=(236, 196, 160)); d.rectangle((470, 500, 554, 600), fill=(220, 180, 146))
        d.rounded_rectangle((250, 580, 774, 1100), 180, fill=(214, 70, 120))
        d.pieslice((372, 210, 652, 470), 180, 360, fill=(240, 205, 120))
    im = im.filter(ImageFilter.GaussianBlur(1.2)); im.save(path, quality=92)
specs = [("Harbour Lights", "Studio One", (16, 30, 70), (190, 70, 110), True, True),
         ("Moonlit Water", "Studio One", (10, 20, 40), (40, 90, 150), False, True),
         ("Clear Sky", "Clear Sky", (70, 150, 230), (240, 200, 150), False, False),
         ("Paper Planes", "Clear Sky", (240, 120, 60), (120, 30, 90), False, False),
         ("Night Drive", "Studio One", (30, 10, 50), (220, 60, 60), False, False)]
for i, (t, a, top, bot, person, sun) in enumerate(specs):
    cover(f"Music/cover{i+1}.jpg", top, bot, person, sun)
# Shelf files: two 2560x1440 photos-like JPEGs and a big image-heavy PDF made from one.
for n, (c1, c2) in {"Hills.jpg": ((40, 160, 90), (200, 60, 120)), "Coast.jpg": ((30, 60, 160), (120, 170, 230))}.items():
    im = Image.new("RGB", (2560, 1440)); d = ImageDraw.Draw(im); random.seed(n)
    for y in range(1440):
        t = y / 1439; d.line([(0, y), (2560, y)], fill=tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3)))
    for _ in range(4000):
        x, y = random.randrange(2560), random.randrange(1440); r = random.randrange(2, 14)
        d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(random.randrange(256) for _ in range(3)))
    im.save("shelf/" + n, quality=95)
pages = [Image.open("shelf/Hills.jpg").convert("RGB"), Image.open("shelf/Coast.jpg").convert("RGB")]
pages[0].save("shelf/Keynote_Deck.pdf", save_all=True, append_images=pages[1:] * 3, resolution=150, quality=98)
open("shelf/Notes.md", "w").write("# Launch notes\n\n- Review the deck with Sam\n- Book the room for Friday\n- Ship the build\n- Send the summary to the team\n- Archive the old drafts\n- Check the shelf compressor\n- Reply to the design thread\n")
PY
i=0
for t in "Harbour Lights" "Moonlit Water" "Clear Sky" "Paper Planes" "Night Drive"; do
  i=$((i+1)); a="Studio One"; [ $i = 3 ] || [ $i = 4 ] && a="Clear Sky"
  f=$((180 + i * 40)); dur=$((190 + i * 9))
  ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=$f:duration=$dur" -f lavfi -i "sine=frequency=$((f*3/2)):duration=$dur" \
    -i "Music/cover$i.jpg" -filter_complex "[0][1]amix=inputs=2,volume=0.25[a]" -map "[a]" -map 2 -c:a libmp3lame -q:a 6 \
    -c:v mjpeg -id3v2_version 3 -metadata title="$t" -metadata artist="$a" -metadata album="Demo Sessions" \
    -metadata:s:v comment="Cover (front)" "Music/$(printf %02d $i) $t.mp3"
done
# Enhanced LRC (word tags) for track 1, line-level for track 2.
cat > "Music/01 Harbour Lights.lrc" <<'L'
[ar:Studio One]
[ti:Harbour Lights]
[00:02.00]<00:02.00>Lights <00:02.60>along <00:03.10>the <00:03.40>harbour <00:04.20>wall
[00:06.00]<00:06.00>We <00:06.30>count <00:06.80>the <00:07.10>boats <00:07.60>coming <00:08.20>home
[00:10.00]<00:10.00>Every <00:10.60>light <00:11.00>a <00:11.20>story <00:12.00>told
[00:14.00]<00:14.00>Every <00:14.60>wave <00:15.10>a <00:15.30>quiet <00:16.00>song
[00:18.00]<00:18.00>Hold <00:18.50>the <00:18.80>rope <00:19.30>and <00:19.60>wait <00:20.10>for <00:20.40>me
[00:22.00]<00:22.00>The <00:22.30>tide <00:22.80>will <00:23.10>bring <00:23.60>you <00:24.00>back
[00:26.00]<00:26.00>Lights <00:26.60>along <00:27.10>the <00:27.40>harbour <00:28.20>wall
L
for k in $(seq 30 4 190); do printf '[%02d:%02d.00]Lights along the harbour wall (%d)\n' $((k/60)) $((k%60)) $k >> "Music/01 Harbour Lights.lrc"; done
cat > "Music/02 Moonlit Water.lrc" <<'L'
[00:01.00]Moonlit water, silver road
[00:05.00]Carry me where the rivers go
[00:09.00]Quiet harbour, open sky
[00:13.00]Every star is passing by
[00:17.00]Moonlit water, silver road
L
# Calendar (Personal): today's events, one starting 5 minutes from when the fixture is applied (N07).
cat > "$F/cal/make.sh" <<'C'
#!/bin/bash
set -e; D=~/.local/share/cutefish-calendar/calendars/personal; mkdir -p "$D"
printf Personal > "$D/displayname"; printf '#006FFA' > "$D/color"
for d in ~/.local/share/cutefish-calendar/calendars/*/; do :; done
ev() { local uid=$1 title=$2 s=$3 e=$4; cat > "$D/$uid.ics" <<E
BEGIN:VCALENDAR
VERSION:2.0
PRODID:-//nexiloop//notch fixtures//EN
BEGIN:VEVENT
UID:$uid@fixtures
DTSTAMP:$(date -u +%Y%m%dT%H%M%SZ)
DTSTART:$s
DTEND:$e
SUMMARY:$title
END:VEVENT
END:VCALENDAR
E
}
T=$(date +%Y%m%d)
ev design-sync "Design sync" ${T}T100000 ${T}T104500
ev lunch-sam "Lunch with Sam" ${T}T133000 ${T}T143000
ev launch-review "Launch review" ${T}T150000 ${T}T160000
ev design-review "Design review" $(date -d '+5 min' +%Y%m%dT%H%M00) $(date -d '+35 min' +%Y%m%dT%H%M00)
C
chmod +x "$F/cal/make.sh"
du -sh "$F"; ls -la "$F/Music" "$F/shelf"
if [ "${APPLY:-1}" = 1 ]; then
  timeout 600 python3 "$HERE/vmstep.py" "$SH" fixtures-$$ '
    (sudo -n DEBIAN_FRONTEND=noninteractive timeout -k 5 120 apt-get -o Acquire::Retries=0 -o Acquire::http::Timeout=15 install -y -q mpv mpv-mpris playerctl >/tmp/apt-fix.log 2>&1 || tail -3 /tmp/apt-fix.log)
    mkdir -p ~/Music/Demo ~/Desktop/ShelfDemo && cp /mnt/share/fixtures/Music/* ~/Music/Demo/ && (cd ~/Music/Demo && i=0; for m in *.mp3; do i=$((i+1)); cp cover$i.jpg "${m%.mp3}.jpg"; done) && cp /mnt/share/fixtures/shelf/* ~/Desktop/ShelfDemo/
    bash /mnt/share/fixtures/cal/make.sh; ls ~/.local/share/cutefish-calendar/calendars/personal; which mpv playerctl' 590
fi
