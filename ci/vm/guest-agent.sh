#!/bin/bash
# Runs inside the logged-in Cutefish session (XDG autostart). It executes the
# scenario steps the host drops into the 9p share (/mnt/share/queue/*.sh) with
# the session's environment, so steps can launch apps, call the shell's D-Bus
# services and take real screenshots with cutefish-screenshot.
SHARE=/mnt/share
ls "$SHARE" >/dev/null 2>&1
mkdir -p "$SHARE/queue" "$SHARE/done" "$SHARE/shots"
env > "$SHARE/session-env.txt"
date +%s > "$SHARE/agent-ready"
while true; do
  for step in "$SHARE"/queue/*.sh; do
    [ -e "$step" ] || continue
    name=$(basename "$step" .sh)
    mv "$step" "$SHARE/done/$name.sh"
    bash "$SHARE/done/$name.sh" > "$SHARE/done/$name.log" 2>&1
    echo $? > "$SHARE/done/$name.rc"
  done
  sleep 0.5
done
