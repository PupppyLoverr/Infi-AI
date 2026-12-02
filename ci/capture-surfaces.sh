#!/bin/sh
# Runs each Rust surface on Xvfb and stores a root-window screenshot.
# The compositor tour is separate: ci/vm/qemu-tour.sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/artifacts/screenshots}
mkdir -p "$OUT"
DISPLAY_NUM=${DISPLAY_NUM:-98}
export DISPLAY=:$DISPLAY_NUM
if ! pgrep -f "Xvfb :$DISPLAY_NUM" >/dev/null 2>&1; then
  Xvfb "$DISPLAY" -screen 0 1280x800x24 >/tmp/xvfb.log 2>&1 &
  sleep 0.4
fi
BIN=$ROOT/os/nexiloop/target/release
shot() {
  name=$1
  shift
  "$@" --seconds 2 --screenshot "$OUT/$name.png" >/tmp/shot-$name.log 2>&1 &
  pid=$!
  sleep 1.2
  import -window root "$OUT/$name-xvfb.png" || true
  wait "$pid" || true
}
if [ -x "$BIN/nexiloop-settings" ]; then
  i=0
  for title in appearance dock control menu wallpaper displays wifi bluetooth sound battery accessibility lock notifications focus keyboard general mac windows defaults; do
    shot "settings-$title" "$BIN/nexiloop-settings" --page "$i"
    i=$((i + 1))
  done
fi
echo "screenshots in $OUT"
ls -l "$OUT" | head
