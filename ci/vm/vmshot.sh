#!/usr/bin/env bash
# vmshot.sh NAME: real screenshot of the scenario VM's display (QEMU QMP screendump of the virtio-gpu scanout)
# into /workspace/infi-ai-screens/NAME.png. Dumps twice, SETTLE seconds apart, and keeps the second, so a frame
# still being presented (window open/close animations under TCG) is not what lands in the report.
set -e
WORK="${VMWORK:-/workspace/infi-ai-vm}"; OUT="${SHOTS:-/workspace/infi-ai-screens}"
mkdir -p "$OUT"
sudo python3 "$(dirname "$0")/qmp.py" "$WORK/qmp.sock" screendump "/tmp/vmshot-$$-a.png"
sleep "${SETTLE:-2}"
sudo python3 "$(dirname "$0")/qmp.py" "$WORK/qmp.sock" screendump "/tmp/vmshot-$$.png"
sudo rm -f "/tmp/vmshot-$$-a.png"
sudo chown "$(id -u):$(id -g)" "/tmp/vmshot-$$.png"; mv "/tmp/vmshot-$$.png" "$OUT/$1.png"
echo "$OUT/$1.png"
