#!/usr/bin/env bash
# vmshot.sh NAME: real screenshot of the scenario VM's display (QEMU QMP
# screendump of the virtio-gpu scanout) into /workspace/infi-ai-screens/NAME.png
set -e
WORK="${VMWORK:-/workspace/infi-ai-vm}"; OUT="${SHOTS:-/workspace/infi-ai-screens}"
mkdir -p "$OUT"
sudo python3 "$(dirname "$0")/qmp.py" "$WORK/qmp.sock" screendump "/tmp/vmshot-$$.png"
sudo chown "$(id -u):$(id -g)" "/tmp/vmshot-$$.png"; mv "/tmp/vmshot-$$.png" "$OUT/$1.png"
echo "$OUT/$1.png"
