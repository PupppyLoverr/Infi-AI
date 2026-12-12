#!/usr/bin/env bash
set -euo pipefail
disk=${1:?expected raw disk image}
log=${2:?expected serial log path}
firmware=/usr/share/OVMF/OVMF_CODE_4M.fd
[[ -r "$firmware" ]] || firmware=/usr/share/OVMF/OVMF_CODE.fd
[[ -r "$firmware" && -r "$disk" ]] || { echo "Missing OVMF or disk" >&2; exit 1; }
: > "$log"
qemu-system-x86_64 -machine accel=kvm:tcg -m 2048 -smp 2 -display none -monitor none -nic none \
    -drive "if=pflash,format=raw,readonly=on,file=$firmware" \
    -drive "file=$disk,format=raw,if=virtio,snapshot=on" -serial "file:$log" &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true' EXIT
for ((i=0; i<180; ++i)); do
    if grep -q ' login:' "$log"; then
        echo "UEFI disk reached the serial login prompt."
        exit 0
    fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 1
done
tail -40 "$log" >&2
echo "UEFI disk did not reach login" >&2
exit 1
