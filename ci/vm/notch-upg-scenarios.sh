#!/usr/bin/env bash
# notch-upg-scenarios.sh SHOT...|all: the shots of the notch UX round (2026-12-04): Up Next calendar,
# the idle peek's weather glance, hover states, the HUD glide, cover-tinted activity, System and the
# shrink-to-fit labels. Same plumbing as notch-scenarios.sh: SH= the 9p share, VMWORK= the VM's
# QMP socket directory, SHOTS= the output folder.
set -u; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/notch-upg}
mkdir -p "$SHOTS"
cp "$HERE/conf.py" "$SH/conf.py" 2>/dev/null
run() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "nu-$$-$RANDOM" "$1" 130 >/dev/null 2>&1; }
isl() { echo "busctl --user call org.nexiloop.Island /Island org.nexiloop.Island $(printf '%q ' "$@")"; }
shot() { SETTLE=${SETTLE:-2} bash "$HERE/vmshot.sh" "$1"; }
media_on() { echo "systemctl --user is-active -q notch-mpv || systemd-run --user --unit=notch-mpv mpv --no-video --loop-playlist \$HOME/Music/Demo/*.mp3; sleep 2; playerctl -p mpv play"; }
media_off() { echo "playerctl -p mpv pause 2>/dev/null; true"; }
quiet() { echo "$(media_off); $(isl pomodoro s stop); $(isl collapse); nxctl move 1500 700"; }
# Today's agenda relative to now: one over, one in progress, one in 30 min, one this evening.
agenda() { cat <<'S'
d=$HOME/.local/share/cutefish-calendar/calendars/upg; mkdir -p $d; echo '#0A84FF' > $d/color
now=$(date +%s); u() { date -u -d @$(( now + $1 )) +%Y%m%dT%H%M%SZ; }
ev() { printf 'BEGIN:VEVENT\r\nUID:upg-%s\r\nSUMMARY:%s\r\nDTSTART:%s\r\nDTEND:%s\r\nEND:VEVENT\r\n' "$1" "$2" "$(u $3)" "$(u $4)"; }
{ printf 'BEGIN:VCALENDAR\r\nVERSION:2.0\r\n'; ev 1 'Standup' -10800 -9000; ev 2 'Design sync' -1200 2400
  ev 3 'Lunch with Sam' 1800 5400; ev 4 'Launch review' 10800 14400; printf 'END:VCALENDAR\r\n'; } > $d/today.ics
S
}

U01-calendar-up-next() { run "$(quiet); $(agenda); sleep 3; $(isl expand s calendar); nxctl move 960 80; sleep 4"; shot U01-calendar-up-next; }
U02-dashboard-up-next() { run "$(media_on); $(agenda); $(isl expand s home); nxctl move 960 80; sleep 5"; shot U02-dashboard-up-next; }
U03-peek-weather-glance() { run "$(quiet); nexiloop-weather >/dev/null 2>&1; sleep 3; nxctl move 960 14; sleep 8"; shot U03-peek-weather-glance; run "nxctl move 1500 700"; }
U04-hover-tab() { run "$(quiet); $(isl expand s calendar); nxctl move 960 80; sleep 4; nxctl move 876 230; sleep 3"; shot U04-hover-tab; }
U05-hover-close() { run "nxctl move 1049 230; sleep 3"; shot U05-hover-close; }
U06-hover-target() { run "$(isl expand s calendar); nxctl move 919 30; sleep 3"; shot U06-hover-target; run "nxctl move 1500 700"; }
U07-compact-cover-tint() { run "$(quiet); $(media_on); sleep 10"; shot U07-compact-cover-tint; }
U08-media-cover-tint() { run "$(media_on); $(isl expand s media:none); nxctl move 960 90; sleep 6"; shot U08-media-cover-tint; }
U09-system-memory() { run "$(isl expand s system); nxctl move 960 80; sleep 6"; shot U09-system-memory; }
U10-edit-tray-labels() { run "$(isl expand s edit); nxctl move 960 80; sleep 6"; shot U10-edit-tray-labels; run "$(isl setEditing b false)"; }
# The glide: the level goes 20 -> 90 while the HUD shows; frames are dumped every ~0.25 s from the
# host while the step runs, and kept as U11-hud-glide-NN.
U11-hud-glide() { run "$(quiet); sleep 2"
  # dbus-send (one small process a call) so the second level lands while the first HUD shows.
  local ds="dbus-send --session --type=method_call --dest=org.nexiloop.Island /Island org.nexiloop.Island.hud string:volume"
  run "$ds double:0.2; sleep 0.6; $ds double:0.9; sleep 4" &
  local W=${VMWORK:-/workspace/infi-ai-vm}
  for i in $(seq -w 1 24); do sudo python3 "$HERE/qmp.py" "$W/qmp.sock" screendump "/tmp/nu-hud-$i.png"; sleep 0.2; done; wait
  for i in $(seq -w 1 24); do sudo chown "$(id -u)" "/tmp/nu-hud-$i.png"; mv "/tmp/nu-hud-$i.png" "$SHOTS/U11-hud-glide-$i.png"; done; }
U12-text-capture-button() { run "$(isl expand s capture); nxctl move 960 80; sleep 5"; shot U12-text-capture-button; }
U13-cleaner-zero-kb() { run "$(isl expand s storage); nxctl move 960 80; sleep 10"; shot U13-cleaner-zero-kb; }
U14-ai-labels() { run "$(isl expand s ai); nxctl move 960 80; sleep 5"; shot U14-ai-labels; run "$(quiet)"; }

ALL="U01-calendar-up-next U02-dashboard-up-next U03-peek-weather-glance U04-hover-tab U05-hover-close U06-hover-target
U07-compact-cover-tint U08-media-cover-tint U09-system-memory U10-edit-tray-labels U11-hud-glide U12-text-capture-button
U13-cleaner-zero-kb U14-ai-labels"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
