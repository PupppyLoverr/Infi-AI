#!/usr/bin/env bash
# traffic-lights-scenarios.sh SHOT...|all: the window lights round (2026-12-04): a native toolkit app,
# GTK 3, GTK 4 / libadwaita, a Qt 6 app (xdg-decoration SSD), an XWayland app (SSD), a dialog, an
# unfocused window and hover close-ups. SH= the 9p share, VMWORK= the VM's QMP socket directory,
# SHOTS= the output folder. The CI fixtures install toolkit samples in the live overlay only.
set -eu; HERE=$(cd "$(dirname "$0")" && pwd); SH=${SH:-/workspace/infi-ai-vmshare}
export SHOTS=${SHOTS:-/workspace/infi-ai-screens/traffic-lights}
mkdir -p "$SHOTS"
run() { timeout 150 python3 "$HERE/vmstep.py" "$SH" "tl-$$-$RANDOM" "$1" 130; }
# Waits for the screen to settle (windows fade in for a long time under TCG), then keeps it.
shot() { python3 "$HERE/stableshot.py" "${VMWORK:-/workspace/infi-ai-vm}/qmp.sock" "$SHOTS/$1.png" "${MIN:-80}" "${MAX:-150}"; }
# Anchored: the step's own command line names the apps too.
clean() { echo "for p in gtk3-widget-factory zenity qt6ct xclock cutefish-calculator cutefish-settings nexiloop-terminal; do pkill -f \"^(/usr/bin/)?(env QT_QPA_PLATFORM=wayland )?\$p\"; done; sleep 2; nxctl move 1700 900"; }
# Closes the test apps and waits for their fade-out, so the next shot shows only the next app.
reset() { run "$(clean)"; NOWAIT=1 python3 "$HERE/stableshot.py" "${VMWORK:-/workspace/infi-ai-vm}/qmp.sock" /tmp/tl-reset.png 6 60 >/dev/null; }
bg() { echo "setsid -f $* >/dev/null 2>&1"; }

T01-native() { reset; run "$(bg cutefish-calculator); sleep 3"; shot T01-native; }
T02-gtk3() { reset; run "$(bg gtk3-widget-factory); nxctl wait-window gtk3-widget-factory 25"; shot T02-gtk3; }
T03-gtk4-dialog() { reset; run "$(bg zenity --question --title=Lights --text=\"GTK 4 / libadwaita dialog\"); nxctl wait-window zenity 25"; shot T03-gtk4-dialog; }
T04-qt() { reset; run "$(bg env QT_QPA_PLATFORM=wayland qt6ct); nxctl wait-window qt6ct 25"; shot T04-qt; }
T05-xwayland() { reset; run "$(bg xclock -geometry 360x240+700+300); nxctl wait-window xclock 25"; shot T05-xwayland; }
T06-native-settings() { reset; run "$(bg cutefish-settings); sleep 3"; shot T06-native-settings; }
T07-unfocused() { reset; run "$(bg cutefish-calculator); sleep 3"; shot T07-unfocused-a; rm -f "$SHOTS/T07-unfocused-a.png"
  run "$(bg gtk3-widget-factory); nxctl wait-window gtk3-widget-factory 25"; shot T07-unfocused; }
# The pointer on the row: every light shows its glyph (in the lights' style); close-up crops come from this.
T08-hover-native() { reset; run "$(bg cutefish-calculator); sleep 3"; shot T08-hover-native-a; rm -f "$SHOTS/T08-hover-native-a.png"
  run "nxctl move 866 281; sleep 2"; MIN=10 NOWAIT=1 shot T08-hover-native; }
T09-terminal() { reset; run "$(bg nexiloop-terminal); sleep 3"; shot T09-terminal; }
ALL="T01-native T02-gtk3 T03-gtk4-dialog T04-qt T05-xwayland T06-native-settings T07-unfocused T08-hover-native T09-terminal"
[ $# -eq 0 ] && { echo "usage: $0 all|SHOT..." >&2; exit 2; }
[ "$1" = all ] && set -- $ALL
for s in "$@"; do echo "== $s"; "$s"; done
