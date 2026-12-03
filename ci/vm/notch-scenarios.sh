#!/usr/bin/env bash
# notch-scenarios.sh SHOT...|all|baseline-dock: drives the notch in the scenario VM over D-Bus
# (org.nexiloop.Island), nxctl and QMP, and takes the master plan §7 shots into
# /workspace/infi-ai-screens/notch/ (SHOTS= overrides). Each shot is one function.
set -u; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/notch}
mkdir -p "$SHOTS"
cp "$HERE/conf.py" "$SH/conf.py" 2>/dev/null
run() { timeout 120 python3 "$HERE/vmstep.py" "$SH" "ns-$$-$RANDOM" "$1" 100 >/dev/null 2>&1; }
isl() { echo "busctl --user call org.nexiloop.Island /Island org.nexiloop.Island $(printf '%q ' "$@")"; } # each argument quoted for the guest shell
conf() { echo "sleep 1.05; python3 /mnt/share/conf.py '$1' '$2' '$3'"; } # 1 s apart: the shell reloads on mtime
shot() { SETTLE=${SETTLE:-2} bash "$HERE/vmshot.sh" "$1"; }
reset() { echo "$(isl collapse); $(conf Island Material black); $(conf Island IdleShape squircle); nxctl move 1500 700"; }
media_on() { echo "systemctl --user is-active -q notch-mpv || systemd-run --user --unit=notch-mpv mpv --no-video --loop-playlist \$HOME/Music/Demo/*.mp3; sleep 2; playerctl -p mpv play"; }
media_off() { echo "playerctl -p mpv pause 2>/dev/null; true"; }

N01-idle-squircle() { run "$(media_off); $(reset); sleep 2"; shot N01-idle-squircle; }
N01-idle-dot() { run "$(media_off); $(isl collapse); $(conf Island IdleShape dot); sleep 2"; shot N01-idle-dot; }
N01-idle-hardware() { run "$(media_off); $(isl collapse); $(conf Island IdleShape hardware); sleep 2"; shot N01-idle-hardware; run "$(conf Island IdleShape squircle)"; }
N05-compact-music() { run "$(reset); $(media_on); sleep 6"; shot N05-compact-music; }
N07-peek() { run "$(media_on); $(isl collapse); nxctl move 1500 700; sleep 2; nxctl move 960 14; sleep 2.5"; shot N07-peek; run "nxctl move 1500 700"; }
N12-media-expanded() { run "$(media_on); $(isl expand s media:none); nxctl move 960 90; sleep 2"; shot N12-media-expanded; }
N09-tab-pill() { run "$(isl expand s media); nxctl move 960 90; sleep 1"; shot N09-tab-pill; }
N14-lyrics-drawer() { run "$(media_on); playerctl -p mpv open \$HOME/Music/Demo/'01 Harbour Lights.mp3' 2>/dev/null; $(isl expand s media:lyrics); nxctl move 960 90; sleep 3"; shot N14-lyrics-drawer; }
N15-queue-drawer() { run "$(isl collapse); $(isl expand s media:queue); nxctl move 960 90; sleep 2"; shot N15-queue-drawer; }
N16-output-picker() { run "$(isl collapse); $(isl expand s media:output); nxctl move 960 90; sleep 3"; shot N16-output-picker; }
N21-dashboard() { run "$(media_on); $(isl expand s home); nxctl move 960 80; sleep 3"; shot N21-dashboard; }
N24-edit-mode() { run "$(isl expand s edit); nxctl move 960 80; sleep 3"; shot N24-edit-mode; run "$(isl setEditing b false)"; }
N20-calendar() { run "$(isl expand s calendar); nxctl move 960 80; sleep 2"; shot N20-calendar; }
N20-calendar-glass() { run "$(conf Island Material glass); $(isl expand s calendar); nxctl move 960 80; sleep 3"; shot N20-calendar-glass; run "$(conf Island Material black)"; }
N22-weather() { run "nexiloop-weather >/dev/null 2>&1; $(isl expand s weather); nxctl move 960 80; sleep 2"; shot N22-weather; }
N26-pomodoro() { run "$(isl pomodoro s stop); $(isl expand s pomodoro); nxctl move 960 80; sleep 2"; shot N26-pomodoro; }
N26-pomodoro-running-compact() { run "$(media_off); $(isl pomodoro s start); $(isl collapse); nxctl move 1500 700; sleep 3"; shot N26-pomodoro-running-compact; }
N06-tri-island() { run "$(media_off); $(isl pomodoro s start); $(isl setActivity sssu agent 'Claude' 'Refactoring' 16739166); $(isl collapse); nxctl move 1500 700; sleep 3"; shot N06-tri-island;
  run "$(isl clearActivity s agent); $(isl pomodoro s stop)"; }
N08-recording() { run "$(media_off); $(isl setActivity sssu recording '00:12' 'Screen recording' 16334402); $(isl collapse); sleep 2"; shot N08-recording; run "$(isl clearActivity s recording)"; }
N32-hud-volume() { run "$(media_off); $(isl collapse); sleep 1; $(isl hud sd volume 0.62); sleep 0.5"; SETTLE=0.1 shot N32-hud-volume; }
N33-airpods-lrc-test() { run "$(isl headset siii 'Test AirPods (test device)' 80 70 50); sleep 1.2"; SETTLE=0.1 shot N33-airpods-lrc-test-device; }
N41-approval() { run "$(isl requestApproval sss 'Claude' 'Run rm -rf build/' 'in ~/Projects/demo'); sleep 2"; shot N41-approval
  # Answered by a click only (Deny), then the answer is read back over the bus.
  run "nxctl click 856 106; sleep 1; $(isl approvalAnswer u 1) > /tmp/n41.txt; $(isl state) >> /tmp/n41.txt; cp /tmp/n41.txt /mnt/share/n41-answer.txt"; }
N34-reply() { run "notify-send -a Messages -A inline-reply=Reply 'Sam' 'Lunch at 1?' & sleep 3"; shot N34-reply; run "nxctl key esc"; }
N27-shelf() { run "$(isl shelfAdd s \$HOME/Desktop/ShelfDemo/Hills.jpg); $(isl shelfAdd s \$HOME/Desktop/ShelfDemo/Coast.jpg); $(isl shelfAdd s \$HOME/Desktop/ShelfDemo/Keynote_Deck.pdf); $(isl shelfAdd s \$HOME/Desktop/ShelfDemo/Notes.md); $(isl expand s shelf); nxctl move 960 80; sleep 3"; shot N27-shelf; }
N28-compress-toast() { run "$(isl expand s shelf); nxctl move 960 80; sleep 1; nxctl click 773 37; sleep 6"; shot N28-compress-toast; }
N10-toast() { run "$(isl expand s shelf); nxctl move 960 80; $(isl toast ss 'Compressed Hills.jpg' '1.2 MB → 410 KB (−66%)'); sleep 1"; SETTLE=0.5 shot N10-toast; }
N35-mixer() { run "$(media_on); $(isl expand s audio); nxctl move 960 80; sleep 4"; shot N35-mixer; }
N36-cleaner() { run "$(isl expand s storage); nxctl move 960 80; sleep 8"; shot N36-cleaner; }
N37-ai-usage-not-signed-in() { run "$(isl expand s ai); nxctl move 960 80; sleep 3"; shot N37-ai-usage-not-signed-in; }
N30-clipboard() { run "printf 'https://example.org/notes' | wl-copy 2>/dev/null; $(isl expand s clipboard); nxctl move 960 80; sleep 2"; shot N30-clipboard; }
N31-notes() { run "$(isl expand s notes); nxctl move 960 80; sleep 2"; shot N31-notes; }
N42-system() { run "$(isl expand s system); nxctl move 960 80; sleep 3"; shot N42-system; }
N45-lyrics-card() { run "$(media_on); $(isl expand s lyrics); nxctl move 960 80; sleep 2"; shot N45-lyrics-card; }
N43-text-capture() { run "$(isl expand s capture); nxctl move 960 80; sleep 2"; shot N43-text-capture; }
N44-remover() { run "$(isl expand s remover); nxctl move 960 80; sleep 2"; shot N44-remover; }
N39-tools() { run "$(isl expand s tools); nxctl move 960 80; sleep 2"; shot N39-tools; }
N40-face() { run "$(isl expand s face); nxctl move 960 80; sleep 2"; shot N40-face; }
N25-widgets() { run "$(isl expand s widgets); nxctl move 960 80; sleep 2"; shot N25-widget-catalogue; }
N04-materials() { for m in black glass acrylic; do run "$(conf Island Material $m); $(isl expand s calendar); nxctl move 960 80; sleep 3"; shot N04-material-$m; done
  run "$(conf Island Material glass); $(conf Island GlassTone light); sleep 2"; shot N04-material-glass-light; run "$(conf Island GlassTone dark); $(conf Island Material black)"; }
baseline-dock() { SHOTS=/workspace/infi-ai-screens/baseline; run "$(isl collapse); nxctl move 960 600; sleep 2"; SHOTS=/workspace/infi-ai-screens/baseline shot dock-idle; }
# The T00 baseline was taken with System Settings open on Bluetooth (its running-app section in
# the Dock), so the after shot opens the same window before the shot.
G6-dock-after() { run "$(media_off); $(isl collapse); pkill -x cupertino-settings; sleep 1; systemd-run --user --collect --unit=g6-settings-\$RANDOM cupertino-settings --pane bluetooth; sleep 25; nxctl move 960 600; sleep 2"; SHOTS=/workspace/infi-ai-screens/notch shot G6-dock-after; run "pkill -x cupertino-settings; true"; }

ALL="N01-idle-squircle N01-idle-dot N01-idle-hardware N05-compact-music N07-peek N12-media-expanded N09-tab-pill N14-lyrics-drawer
N15-queue-drawer N16-output-picker N21-dashboard N24-edit-mode N20-calendar N20-calendar-glass N22-weather N26-pomodoro
N26-pomodoro-running-compact N06-tri-island N08-recording N32-hud-volume N33-airpods-lrc-test N41-approval N34-reply N27-shelf
N28-compress-toast N10-toast N35-mixer N36-cleaner N37-ai-usage-not-signed-in N30-clipboard N31-notes N42-system N45-lyrics-card
N43-text-capture N44-remover N39-tools N40-face N25-widgets N04-materials G6-dock-after"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
