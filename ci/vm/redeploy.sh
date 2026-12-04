#!/usr/bin/env bash
# redeploy.sh DEB...: install debs from /workspace/infi-ai-debs into the scenario VM, restart cutefish-dm and sign in again.
# SH= (the 9p share) and VMWORK= (its QMP socket) point it at another scenario VM.
set -u; cd "$(dirname "$0")"; SH=${SH:-/workspace/infi-ai-vmshare}; names=""
for d in "$@"; do cp "$d" $SH/debs/; names="$names /mnt/share/debs/$(basename "$d")"; done
timeout 240 python3 vmstep.py $SH redeploy-$$ "sudo dpkg -i $names 2>&1 | tail -1; sudo systemd-run --no-block --on-active=3 systemctl restart cutefish-dm" 220
sleep 70; sudo SH="$SH" VMWORK="${VMWORK:-/workspace/infi-ai-vm}" timeout 330 ./login.sh || true
timeout 200 python3 vmstep.py $SH alive-$$ "echo session-up" 190
