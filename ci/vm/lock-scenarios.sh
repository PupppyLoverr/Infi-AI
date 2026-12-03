#!/usr/bin/env bash
# lock-scenarios.sh SHOT...|all: the master plan Phase 8 lock screen shots in the scenario VM. Locks over
# org.freedesktop.ScreenSaver, shoots, and unlocks by typing the password at the lock (QMP keys).
# Shots go to /workspace/infi-ai-screens/lock/ (SHOTS= overrides).
set -u; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/lock}; mkdir -p "$SHOTS"
S=/workspace/infi-ai-vm/qmp.sock
cp "$HERE/conf.py" "$SH/conf.py" 2>/dev/null
# The locked display turns off after 30 s without input (cutefish-services DisplayPolicy), and powering a
# display off locks again, which under TCG lands mid-unlock: a pointer nudge every 6 s keeps it on.
( n=0; while :; do n=$((1 - n)); sudo python3 "$HERE/qmp.py" $S move $((4 + n)) 4 >/dev/null 2>&1; sleep 6; done ) &
JIGGLE=$!; trap 'kill $JIGGLE 2>/dev/null' EXIT
run() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "ls-$$-$RANDOM" "$1" 130 >/dev/null 2>&1; }
runlong() { timeout 720 python3 "$HERE/vmstep.py" "$SH" "ls-$$-$RANDOM" "$1" 700 >/dev/null 2>&1; }
isl() { echo "busctl --user call org.nexiloop.Island /Island org.nexiloop.Island $(printf '%q ' "$@")"; } # each argument quoted for the guest shell
conf() { echo "sleep 1.05; python3 /mnt/share/conf.py --both '$1' '$2' '$3'"; } # 1 s apart: the shell reloads on mtime
# Waits for the lock, then a click on the background (nothing there) wakes a blanked screen.
shot() { wait_locked; sudo python3 "$HERE/qmp.py" $S click 30 30 >/dev/null 2>&1; sleep 3; SETTLE=${SETTLE:-2} bash "$HERE/vmshot.sh" "$1"; }
track() { # track N: play the Nth demo track from the start
  echo "systemctl --user stop notch-mpv 2>/dev/null; systemctl --user reset-failed notch-mpv 2>/dev/null; systemd-run --user --unit=notch-mpv mpv --no-video --loop-playlist --playlist-start=$(( $1 - 1 )) \$HOME/Music/Demo/*.mp3; for i in 1 2 3 4 5 6 7 8 9 10; do playerctl -l 2>/dev/null | grep -q mpv && break; sleep 1; done; playerctl -p mpv play"; }
music_stop() { echo "systemctl --user stop notch-mpv 2>/dev/null; systemctl --user reset-failed notch-mpv 2>/dev/null; true"; }
lock() { echo "busctl --user call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver Lock"; }
ss_active() { timeout 40 python3 "$HERE/vmstep.py" "$SH" "ls-$$-$RANDOM" "busctl --user call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver GetActive" 30 2>/dev/null | grep -q true; }
# Waits (up to ~60 s on the slow VM) for the lock to finish fading in.
wait_locked() { for i in $(seq 1 12); do ss_active && { sleep 8; return 0; }; sleep 4; done; return 1; }
# Types the password until the session is unlocked (PAM is slow under TCG).
unlock() { for attempt in 1 2 3; do
    sudo python3 "$HERE/qmp.py" $S click 30 30 >/dev/null 2>&1; sleep 1
    sudo HOLD=10 GAP=0.3 python3 "$HERE/qmp.py" $S keys ctrl-a backspace >/dev/null 2>&1; sleep 0.5
    sudo HOLD=10 GAP=0.3 python3 "$HERE/qmp.py" $S keys n e x i >/dev/null 2>&1; sleep 1
    sudo HOLD=10 python3 "$HERE/qmp.py" $S keys ret >/dev/null 2>&1
    for i in $(seq 1 10); do sleep 3; ss_active || return 0; done
  done; echo "unlock failed" >&2; }

W08-light-lock() { run "gdbus call --session --dest org.cupertino.Session1 --object-path /org/cupertino/Session1 --method org.cupertino.Session1.SetAppearance light >/dev/null 2>&1; sleep 4; $(music_stop); $(conf Lock Layout classic); $(lock); sleep 4"; shot W08-light-lock; unlock; }
# The lock's picture pool is released 8 s after unlock: the next island trim logs lock_pictures=0.
lock-pool-release() { run "$(conf Lock MediaLayout full-art); $(track 1); sleep 3; $(lock); sleep 4"; shot lock-pool-while-locked; unlock;
  run "sleep 15; busctl --user call org.nexiloop.Island /Island org.nexiloop.Island expand s home; sleep 5; busctl --user call org.nexiloop.Island /Island org.nexiloop.Island collapse; sleep 20; $(music_stop); journalctl --user --no-pager --since -3min | grep island-trim > /mnt/share/lock-pool-trim.txt"; }
L10-lock-no-music() { run "$(music_stop); $(conf Lock Layout classic); $(conf Lock MediaLayout full-art); $(lock); sleep 4"; shot L10-lock-no-music-classic; unlock; }
L01-lock-full-art() { run "$(conf Lock Layout classic); $(conf Lock MediaLayout full-art); $(track 1); sleep 3; $(lock); sleep 5"; shot L01-lock-full-art; unlock; }
L01-lock-full-art-b() { run "$(conf Lock MediaLayout full-art); $(track 5); sleep 3; $(lock); sleep 5"; shot L01-lock-full-art-night-drive; unlock; }
L06-lock-lyrics() { run "$(conf Lock MediaLayout lyrics); $(track 1); playerctl -p mpv position 21; sleep 2; $(lock); sleep 4"; shot L06-lock-lyrics; unlock; }
L07-lock-playing-next() { run "$(conf Lock MediaLayout playing-next); $(track 2); sleep 2; $(lock); sleep 4"; shot L07-lock-playing-next; unlock; }
L08-lock-pill() { # the layout pill picks Lyrics while locked (a click at the pill's left segment)
  run "$(conf Lock MediaLayout full-art); $(track 1); playerctl -p mpv position 30; sleep 2; $(lock); sleep 4"
  sudo python3 "$HERE/qmp.py" $S click 1745 1026 >/dev/null 2>&1; sleep 3; shot L08-lock-pill-to-lyrics; unlock; }
L12-lock-privacy() { run "$(conf Lock MediaLayout lyrics); $(conf Lock ShowLyricsLocked false); $(conf Lock ShowControlsLocked false); $(track 1); sleep 2; $(lock); sleep 4"; shot L12-lock-privacy-hidden; unlock
  run "$(conf Lock ShowLyricsLocked true); $(conf Lock ShowControlsLocked true)"; }
L14-lock-pomodoro() { run "$(music_stop); $(conf Lock Layout classic); $(isl pomodoro s start); sleep 2; $(lock); sleep 4"; shot L14-lock-pomodoro; unlock; run "$(isl pomodoro s stop)"; }
L14-lock-pomodoro-music() { run "$(conf Lock MediaLayout full-art); $(track 3); $(isl pomodoro s start); sleep 2; $(lock); sleep 4"; shot L14-lock-pomodoro-full-art; unlock; run "$(isl pomodoro s stop)"; }
# The cutout runs once per cover (U2-Net-p on the CPU: minutes under TCG), then is cached: wait for it.
depth_wait() { echo "for i in \$(seq 1 120); do ls \$HOME/.cache/nexiloop/depth/*.stats >/dev/null 2>&1 && [ \$(ls \$HOME/.cache/nexiloop/depth/*.stats | wc -l) -ge $1 ] && break; sleep 5; done; sleep 8"; }
L03-depth() { runlong "$(conf Lock MediaLayout full-art); $(track 1); sleep 2; $(lock); $(depth_wait 1)"; shot L03-depth-occlusion; unlock; }
L03-no-depth() { runlong "$(conf Lock MediaLayout full-art); $(track 3); sleep 2; $(lock); $(depth_wait 2)"; shot L03-no-depth; unlock; }
L13-lock-mediaoff() { run "$(conf Lock MediaLayout off); $(conf Lock Layout glance); $(track 1); sleep 2; $(lock); sleep 4"; shot L13-lock-media-off-glance; unlock; run "$(conf Lock MediaLayout full-art); $(conf Lock Layout classic)"; }

ALL="L10-lock-no-music L01-lock-full-art L01-lock-full-art-b L06-lock-lyrics L07-lock-playing-next L08-lock-pill L12-lock-privacy L14-lock-pomodoro L14-lock-pomodoro-music L13-lock-mediaoff"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
run "$(music_stop)"
