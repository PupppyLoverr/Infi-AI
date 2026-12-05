#!/usr/bin/env python3
"""Drive a live nexiloopOS ISO with nothing but the keyboard, mouse and screen (QMP), to test the
notch's media viewer against YouTube playing in Ask. The image is used as built: no probe runs.

Usage: yt-drive.py QMP_SOCKET SERIAL_LOG OUT_DIR URL

One short line typed into the VM's terminal fetches a helper script from this host (QEMU user
networking reaches it as 10.0.2.2:8000). The helper closes the installer, opens the URL in Ask, posts
the MPRIS player state (as the notch reads it) back every two seconds and runs the few shell commands
this driver queues (locking the session). The notch itself is only ever clicked.
"""
import http.server, json, os, socket, sys, threading, time

qmp_path, serial, out, url = sys.argv[1:5]
W, H = 1280, 800
os.makedirs(out, exist_ok=True)


class Qmp:
    def __init__(self, path):
        for _ in range(120):
            try:
                self.s = socket.socket(socket.AF_UNIX)
                self.s.connect(path)
                break
            except OSError:
                time.sleep(1)
        self.f = self.s.makefile("rw")
        self.f.readline()
        self.cmd("qmp_capabilities")

    def cmd(self, name, **args):
        self.f.write(json.dumps({"execute": name, "arguments": args}) + "\n")
        self.f.flush()
        while True:
            msg = json.loads(self.f.readline())
            if "return" in msg or "error" in msg:
                return msg


HELPER = r"""#!/bin/sh
H=http://10.0.2.2:8000
post() { curl -s -m 5 --data-binary "$1" "$H/log" >/dev/null 2>&1; }
post "helper started as $(id -un)"
pkill -f 'cutefish-installer|nexiloop-setup-assistant' 2>/dev/null
sudo -n pkill -f 'cutefish-installer|nexiloop-setup-assistant' 2>/dev/null
sleep 1; post "installer left: $(pgrep -fa 'cutefish-installer|setup-assistant' | head -3 | tr '\n' ' ')"
(setsid nexiloop-ask "$URL" >/tmp/ask.log 2>&1 &)
post "ask started"
while sleep 2; do
  b=$(busctl --user list --no-legend 2>/dev/null | awk '/^org[.]mpris[.]MediaPlayer2/{print $1}' | tr '\n' ' ')
  f=${b%% *}; p=/org/mpris/MediaPlayer2; i=org.mpris.MediaPlayer2.Player
  if [ -n "$f" ]; then
    st=$(busctl --user get-property "$f" $p $i PlaybackStatus 2>/dev/null)
    po=$(busctl --user get-property "$f" $p $i Position 2>/dev/null)
    ti=$(busctl --user get-property "$f" $p $i Metadata 2>/dev/null | grep -o 'xesam:title" s "[^"]*' | head -1)
    post "MPRIS players=[$b] $st pos=$po $ti"
  else
    post "MPRIS players=[] (none on the bus)"
  fi
  c=$(curl -s -m 3 "$H/cmd"); [ -n "$c" ] && { post "ran: $c"; sh -c "$c" >/dev/null 2>&1 & }
done
"""
LOG, CMDS = [], []


class Helper(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = (HELPER.replace('"$URL"', "'" + url + "'") if self.path == "/t" else (CMDS.pop(0) if CMDS and self.path == "/cmd" else "")).encode()
        self.send_response(200); self.end_headers(); self.wfile.write(body)

    def do_POST(self):
        line = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode(errors="replace").strip()
        LOG.append(time.strftime("%H:%M:%S ") + line)
        with open(os.path.join(out, "mpris.log"), "a") as f:
            f.write(LOG[-1] + "\n")
        if not line.startswith("MPRIS"):
            log("vm:", line)
        self.send_response(200); self.end_headers()

    def log_message(self, *a):
        pass


threading.Thread(target=http.server.ThreadingHTTPServer(("0.0.0.0", 8000), Helper).serve_forever, daemon=True).start()
q = Qmp(qmp_path)
step = 0


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def mpris():
    m = [l for l in LOG if " MPRIS " in l]
    return m[-1] if m else "MPRIS (nothing yet)"


def shot(name, wait=2):
    global step
    time.sleep(wait)
    step += 1
    r = q.cmd("screendump", filename=os.path.join(out, f"{step:02d}-{name}.ppm"))
    log("shot", f"{step:02d}-{name}", "ok" if "return" in r else r, "|", mpris())


def move(x, y):
    q.cmd("input-send-event", events=[
        {"type": "abs", "data": {"axis": "x", "value": int(x * 32767 / W)}},
        {"type": "abs", "data": {"axis": "y", "value": int(y * 32767 / H)}}])


def click(x, y, pause=1.5):
    move(x, y)
    time.sleep(0.2)
    for down in (True, False):
        q.cmd("input-send-event", events=[{"type": "btn", "data": {"down": down, "button": "left"}}])
        time.sleep(0.08)
    log("click", x, y)
    time.sleep(pause)


def key(*keys, pause=0.6):
    q.cmd("send-key", keys=[{"type": "qcode", "data": k} for k in keys])
    log("key", "+".join(keys))
    time.sleep(pause)


PLAIN = {" ": "spc", "-": "minus", "=": "equal", "/": "slash", ".": "dot", ",": "comma", ";": "semicolon",
         "'": "apostrophe", "`": "grave_accent", "[": "bracket_left", "]": "bracket_right", "\\": "backslash",
         "\n": "ret"}
SHIFT = {"!": "1", "@": "2", "#": "3", "$": "4", "%": "5", "^": "6", "&": "7", "*": "8", "(": "9", ")": "0",
         "_": "minus", "+": "equal", "{": "bracket_left", "}": "bracket_right", "|": "backslash",
         ":": "semicolon", '"': "apostrophe", "<": "comma", ">": "dot", "?": "slash", "~": "grave_accent"}


def type_text(text):
    for c in text:
        if c.isalpha() and c.isascii():
            keys = ["shift", c.lower()] if c.isupper() else [c]
        elif c.isdigit():
            keys = [c]
        elif c in PLAIN:
            keys = [PLAIN[c]]
        elif c in SHIFT:
            keys = ["shift", SHIFT[c]]
        else:
            continue
        q.cmd("send-key", keys=[{"type": "qcode", "data": k} for k in keys], **{"hold-time": 20})
        time.sleep(0.03)
    log("typed", repr(text[:80]))


log("waiting for the live desktop")
time.sleep(150)
shot("desktop-at-start", 0)
# Terminal is the dock's third icon while the installer is open (00-live-installer).
click(440, 752, pause=6)
shot("terminal", 1)
type_text("curl -s 10.0.2.2:8000/t | sh\n")
shot("youtube-loading", 40)
shot("youtube-loaded", 15)
# YouTube often starts by itself; if the player is not playing, click the video, then its "k" key.
if "Playing" not in mpris():
    click(450, 330, pause=4)
    shot("youtube-after-click", 6)
if "Playing" not in mpris():
    key("k", pause=4)
    shot("youtube-after-k", 4)
shot("youtube-playing", 6)

# The notch: compact pill while something plays, then open it.
move(200, 400)
shot("notch-compact-while-playing", 3)
click(640, 16, pause=2)
shot("notch-opened", 1)
# The media tab of the open notch (music note in the tab strip under the card, as in 11-notch-media).
click(675, 192, pause=2)
shot("notch-media", 1)
# Pause from the notch, then play again.
click(640, 135, pause=3)
shot("notch-after-pause-click", 1)
shot("notch-paused-5s-later", 5)
click(640, 135, pause=3)
shot("notch-after-play-click", 1)
# Seek by clicking the scrubber at 70% and at 20%.
click(679, 98, pause=3)
shot("notch-seek-70", 1)
click(581, 98, pause=3)
shot("notch-seek-20", 1)
# Skip forward (next) and back (previous).
click(690, 135, pause=5)
shot("notch-after-next", 1)
click(589, 135, pause=4)
shot("notch-after-previous", 1)
# Home view of the notch with the track, then close the notch and look at the page.
click(564, 192, pause=2)
shot("notch-home", 1)
key("esc", pause=1)
move(200, 400)
shot("page-after-notch-closed", 3)
# Lyrics view (YouTube has no synced lyrics; the view should say so).
click(640, 16, pause=2)
click(675, 192, pause=2)
shot("notch-media-again", 1)
key("esc")
# Lock screen with the track, then back.
CMDS.append("loginctl lock-session")
shot("lock-screen-playing", 8)
key("esc")
log("done")
