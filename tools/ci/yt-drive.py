#!/usr/bin/env python3
"""Drive a live nexiloopOS ISO with nothing but the keyboard, mouse and screen (QMP), to test the
notch's media viewer against YouTube playing in Ask. The image is used as built: no probe runs.

Usage: yt-drive.py QMP_SOCKET SERIAL_LOG OUT_DIR URL

The terminal typed into the VM starts a loop that writes the MPRIS player state (as the notch reads
it) to the serial port every two seconds as "MPRIS ..." lines; this script prints the latest one
after every step, so each click on the notch is checked against what the player itself reports.
"""
import json, os, socket, sys, time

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


q = Qmp(qmp_path)
step = 0


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def mpris():
    try:
        lines = [l for l in open(serial, errors="replace") if l.startswith("MPRIS ")]
        return lines[-1].strip() if lines else "MPRIS (nothing yet)"
    except OSError:
        return "MPRIS (no serial log)"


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


# The MPRIS loop: the first player on the session bus, its status, position and title, every 2 s.
LOOP = ("(while sleep 2; do b=$(busctl --user list --no-legend | awk '/^org.mpris.MediaPlayer2/{print $1}' | head -1); "
        "p=/org/mpris/MediaPlayer2; i=org.mpris.MediaPlayer2.Player; "
        "echo \"MPRIS $(date +%T) ${b:-none} $(busctl --user get-property $b $p $i PlaybackStatus 2>/dev/null) "
        "pos=$(busctl --user get-property $b $p $i Position 2>/dev/null) "
        "$(busctl --user get-property $b $p $i Metadata 2>/dev/null | grep -o 'xesam:title\" s \"[^\"]*' | head -1)\"; "
        "done | sudo tee /dev/ttyS0 >/dev/null) &")

log("waiting for the live desktop")
time.sleep(150)
shot("desktop-at-start", 0)
# Terminal is the dock's third icon while the installer is open (00-live-installer).
click(440, 752, pause=6)
shot("terminal", 1)
type_text("pkill -f cutefish-installer; " + LOOP + "\n")
time.sleep(2)
type_text(f"nexiloop-ask '{url}' &\n")
shot("youtube-loading", 35)
shot("youtube-loaded", 15)
# Start playback: a click in the player, then YouTube's own "k" if it is still paused.
click(640, 330, pause=4)
shot("youtube-after-click", 6)
shot("youtube-playing", 10)

# The notch: compact pill while something plays, then open it.
move(200, 400)
shot("notch-compact-while-playing", 3)
click(640, 16, pause=2)
shot("notch-opened", 1)
# The media tab of the open notch (music note in the tab strip under the card).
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
# Lock screen with the track (Super+L), then back.
key("meta_l", "l", pause=4)
shot("lock-screen-playing", 2)
key("esc")
log("done")
