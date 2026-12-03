#!/usr/bin/env bash
# w-scenarios.sh SHOT...|all: the master plan Phase 9 (Settings panes) and Phase 10 (Windows 12) shots in the
# scenario VM. Shots go to /workspace/infi-ai-screens/distro/ (SHOTS= overrides).
set -u; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/distro}; mkdir -p "$SHOTS"
S=/workspace/infi-ai-vm/qmp.sock
cp "$HERE/conf.py" "$SH/conf.py" 2>/dev/null
run() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "ws-$$-$RANDOM" "$1" 130 >/dev/null 2>&1; }
conf() { echo "sleep 1.05; python3 /mnt/share/conf.py '$1' '$2' '$3'"; }
shot() { sudo python3 "$HERE/qmp.py" $S move 1900 300 >/dev/null 2>&1; SETTLE=${SETTLE:-3} bash "$HERE/vmshot.sh" "$1"; }
appearance() { echo "gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAppearance $1 >/dev/null 2>&1; sleep 3"; }
settings() { # settings PANE: Settings open on a pane, alone
  echo "pkill -x cupertino-setti; sleep 1; systemd-run --user --collect --unit=ws-settings-\$RANDOM cupertino-settings --pane $1; sleep 25"; }
settings_close() { echo "pkill -x cupertino-setti; true"; }
scroll() { sudo python3 "$HERE/qmp.py" $S scroll "$1" "$2" "$3" >/dev/null 2>&1; sleep 6; }
click() { sudo python3 "$HERE/qmp.py" $S click "$1" "$2" >/dev/null 2>&1; }
# Settings reads ~/.config/cupertino/dock.conf ("Layout = ..."), the shell ~/.config/nexiloop/shell.conf:
# both are set so the Desktop & Dock pane shows the layout the shot is in.
dockconf() { echo "f=\$HOME/.config/cupertino/dock.conf; touch \$f; grep -q '^$1 *=' \$f && sed -i 's/^$1 *=.*/$1 = $2/' \$f || echo '$1 = $2' >> \$f"; }
taskbar_on() { echo "$(dockconf Layout taskbar); $(conf Dock Layout taskbar); sleep 6"; }
taskbar_off() { echo "$(dockconf Layout macos); $(conf Dock Layout macos); sleep 6"; }
music() { echo "systemctl --user stop notch-mpv 2>/dev/null; systemctl --user reset-failed notch-mpv 2>/dev/null; systemd-run --user --unit=notch-mpv mpv --no-video --loop-playlist \$HOME/Music/Demo/*.mp3; for i in 1 2 3 4 5 6 7 8 9 10; do playerctl -l 2>/dev/null | grep -q mpv && break; sleep 1; done"; }
music_stop() { echo "systemctl --user stop notch-mpv 2>/dev/null; systemctl --user reset-failed notch-mpv 2>/dev/null; true"; }

S01-notch-pane() { run "$(settings notch)"; shot S01-notch-pane; scroll 960 600 8; shot S01-notch-pane-widgets; scroll 960 600 14; shot S02-ai-providers; scroll 960 600 20; shot S05-ondemand; run "$(settings_close)"; }
S03-lock-pane() { run "$(settings lock-screen)"; shot S03-lock-pane; scroll 960 600 10; shot S03-lock-pane-while-locked; run "$(settings_close)"; }
S04-dock-layout-picker() { run "$(settings desktop-dock)"; shot S04-dock-layout-picker; run "$(settings_close)"; }
S04-dock-layout-taskbar-options() { run "$(taskbar_on); $(settings desktop-dock); sleep 15"; shot S04-dock-layout-taskbar-options; run "$(settings_close); $(taskbar_off)"; }
W01-taskbar-dark() { run "$(appearance dark); $(music); $(taskbar_on); sleep 6"; shot W01-taskbar-dark; }
W01-taskbar-light() { run "$(appearance light); $(taskbar_on); sleep 12"; shot W01-taskbar-light; run "$(appearance dark)"; }
W01-taskbar-left() { run "$(conf Dock TaskbarAlign left); $(taskbar_on)"; shot W01-taskbar-left; run "$(conf Dock TaskbarAlign center)"; }
W02-taskbar-widgets() { run "$(music); $(taskbar_on); sleep 4"; shot W02-taskbar-widgets; }
W03-tray-clock() { run "$(taskbar_on); notify-send 'Backup finished' 'All files are up to date' 2>/dev/null; sleep 6"; shot W03-tray-clock; }
W01-start-launchpad() { run "$(taskbar_on); sleep 4"; click 776 1043; sleep 15; shot W01-start-opens-launchpad; sudo python3 "$HERE/qmp.py" $S keys esc >/dev/null 2>&1; sleep 4; }
W01-back-to-macos() { run "$(music_stop); $(taskbar_off); sleep 4"; shot W01-back-to-macos-dock; }
W09-desktop-clock() { run "$(conf Desktop BigClock true); sleep 8"; shot W09-desktop-clock; run "$(appearance light); sleep 4"; shot W09-desktop-clock-light; run "$(appearance dark); $(conf Desktop BigClock false)"; }

# W08: the light-mode audit (each surface in light; contrast checked on the shots).
isl() { echo "busctl --user call org.nexiloop.Island /Island org.nexiloop.Island $1 >/dev/null 2>&1"; }
W08-light() {
  run "$(appearance light); sleep 8"; shot W08-light-desktop-menubar-dock
  run "$(isl expand); sleep 6"; shot W08-light-island; run "$(isl collapse); sleep 3"
  run "$(taskbar_on); sleep 6"; shot W08-light-taskbar; run "$(taskbar_off)"
  run "systemd-run --user --collect cutefish-filemanager \$HOME/Documents >/dev/null 2>&1; sleep 25"; shot W08-light-files
  run "pkill -f 'cutefish-filemanager --daemon'; sleep 6; $(settings appearance)"; shot W08-light-settings; run "$(settings_close); sleep 3"
  click 1755 15; sleep 10; shot W08-light-control-center; sudo python3 "$HERE/qmp.py" $S keys esc >/dev/null 2>&1; sleep 4
}

ALL="S01-notch-pane S03-lock-pane S04-dock-layout-picker S04-dock-layout-taskbar-options W01-taskbar-dark W02-taskbar-widgets W03-tray-clock W01-taskbar-light W01-taskbar-left W01-start-launchpad W01-back-to-macos W09-desktop-clock"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
