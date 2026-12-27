#!/usr/bin/env bash
# surface-scenarios.sh SHOT...|all: the consolidation plan §6 surfaces that the notch, lock, W and
# traffic-light scenarios do not already shoot: desktop, menu bar and nL menu, Spotlight from a real
# key press (QMP Alt+Space on the Command layout), Control Center, Notification Centre, Stage Manager, Snap Layouts, split
# view, scenes, Settings panes, Files views, the apps, the Setup Assistant and the installer.
# Same harness as the other scenarios (guest agent over the 9p share, QMP screendumps).
# Shots go to $SHOTS (default /workspace/infi-ai-screens/surfaces).
set -u; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/surfaces}; mkdir -p "$SHOTS"
S=${VMWORK:-/workspace/infi-ai-vm}/qmp.sock
cp "$HERE/conf.py" "$SH/conf.py" 2>/dev/null
run() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "sf-$$-$RANDOM" "$1" 130 >/dev/null 2>&1; }
conf() { echo "sleep 1.05; python3 /mnt/share/conf.py '$1' '$2' '$3'"; }
shot() { SETTLE=${SETTLE:-3} bash "$HERE/vmshot.sh" "$1"; }
keys() { sudo HOLD=${HOLD:-80} python3 "$HERE/qmp.py" "$S" keys "$@" >/dev/null 2>&1; }
click() { sudo python3 "$HERE/qmp.py" "$S" click "$1" "$2" >/dev/null 2>&1; }
bg() { echo "systemd-run --user --collect --unit=sf-\$RANDOM $*"; }
clean() { echo "pkill -x cupertino-setti; pkill -f nexiloop-setup-assistant; pkill -f 'cutefish-(filemanager|terminal|text-editor|preview|calculator|calendar|clock|installer)'; pkill -f nexiloop-terminal; pkill -f nexiloop-ask; true; sleep 2"; }
settings() { echo "$(clean); $(bg cupertino-settings --pane "$1"); sleep 25"; }

D01-desktop() { run "$(clean); $(conf WindowManager StageManager false); sleep 4"; shot D01-desktop-menubar-dock; }
D02-nl-menu() { click 22 14; sleep 4; shot D02-nl-menu; keys esc; sleep 2; }
D03-launchpad() { run "busctl --user call org.cutefish.Launchpad /Launchpad org.cutefish.Launchpad show; sleep 4"; shot D03-launchpad; run "busctl --user call org.cutefish.Launchpad /Launchpad org.cutefish.Launchpad hide; sleep 2"; }
D04-big-clock() { run "$(conf Desktop BigClock true); sleep 5"; shot D04-big-clock-widgets; run "$(conf Desktop BigClock false)"; }
SP1-spotlight-key() { run "$(clean)"; keys alt-spc; sleep 4; shot SP1-spotlight-key-press; keys esc; sleep 2; }
CC1-control-center() { click 1735 15; sleep 6; shot CC1-control-center; keys esc; sleep 3; }
NC1-notification-centre() { run "notify-send -a Files 'Download complete' 'report.pdf is in Downloads'; sleep 1"; click 1880 15; sleep 6; shot NC1-notification-centre; keys esc; sleep 3; }
SM1-stage-manager() { run "$(clean); $(bg cutefish-text-editor); $(bg cutefish-calculator); sleep 20; $(conf WindowManager StageManager true); sleep 8"; shot SM1-stage-manager; run "$(conf WindowManager StageManager false); $(clean)"; }
SL1-snap-layouts() {
  # The compositor offers Snap Layouts on server-decorated caption buttons.
  run "$(clean); $(bg env QT_QPA_PLATFORM=wayland qt6ct); nxctl wait-window qt6ct 25" || exit 1
  run 'set -eo pipefail
    nxctl windows | python3 -c "
import json, subprocess, sys
window = next(w for w in json.load(sys.stdin) if w.get(\"appId\") == \"qt6ct\" and w.get(\"captionButtons\"))
x, y, width, height = window[\"captionButtons\"][2]
subprocess.run([\"nxctl\", \"move\", str(x + width // 2), str(y + height // 2)], check=True)
"' || exit 1
  sleep 2; shot SL1-snap-layouts || exit 1
  click 1500 700; keys esc; run 'pkill -x qt6ct; sleep 2'
}
SV1-split-view() { run "$(clean); $(bg cutefish-calculator); sleep 4; $(bg cutefish-text-editor); sleep 15"; keys ctrl-alt-left; sleep 3; shot SV1-split-view-assist; keys esc; run "$(clean)"; }
SC1-scene() { run "nexiloop-scene winter >/dev/null 2>&1; sleep 6"; shot SC1-scene-winter; run "nexiloop-scene none >/dev/null 2>&1 || nexiloop-scene off >/dev/null 2>&1; true"; }
ST-settings() { for p in appearance notch mac-apps windows-apps default-apps desktop-dock lock-screen displays keyboard; do run "$(settings $p)"; shot "ST-settings-$p"; done; run "$(clean)"; }
FI1-files() { run "$(clean); mkdir -p \$HOME/Pictures/Demo; cp /usr/share/backgrounds/*/*.jpg \$HOME/Pictures/Demo/ 2>/dev/null; setfattr -n user.xdg.tags -v Work \$HOME/Pictures/Demo/* 2>/dev/null; $(bg cutefish-filemanager \$HOME/Pictures/Demo); sleep 20"; shot FI1-files-tags
  keys ctrl-3; sleep 4; shot FI2-files-columns; keys ctrl-4; sleep 4; shot FI3-files-gallery; keys ctrl-1; run "$(clean)"; }
AP1-terminal() { run "$(clean); $(bg nexiloop-terminal); sleep 15"; shot AP1-nexiloop-terminal
  # A script error leaves an empty glass window: fail on it rather than picture it.
  timeout 60 python3 "$HERE/vmstep.py" "$SH" "sf-term-$$" "pgrep -f nexiloop-terminal >/dev/null && ! journalctl --user -b --no-pager -o cat | grep -E 'nexiloop-terminal.*runtime error|^app.luau: runtime error'" 50 || { echo "nexiloop Terminal failed to start its interface" >&2; exit 1; }; run "$(clean); $(bg cutefish-terminal); sleep 15"; shot AP2-terminal-basic; run "$(clean)"; }
AP3-ask() { run "$(clean); $(bg nexiloop-ask https://example.org); sleep 25"; shot AP3-ask; run "$(clean)"; }
AP4-agent-desktop() { run "$(clean); nexiloop-agent-desktop --start >/tmp/ad.log 2>&1; sleep 25"; shot AP4-agent-desktop; run "nexiloop-agent-desktop --stop >/dev/null 2>&1; true"; }
SA-setup() { for n in 1 7 13 15; do run "$(clean); $(bg nexiloop-setup-assistant --page $n); sleep 20"; shot "SA-setup-page-$n"; done; run "$(clean)"; }
IN1-installer() { run "$(clean); $(bg cutefish-installer); sleep 20"; shot IN1-installer; run "$(clean)"; }

ALL="D01-desktop D02-nl-menu D03-launchpad D04-big-clock SP1-spotlight-key CC1-control-center NC1-notification-centre SM1-stage-manager SL1-snap-layouts SV1-split-view SC1-scene ST-settings FI1-files AP1-terminal AP3-ask AP4-agent-desktop SA-setup IN1-installer"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
