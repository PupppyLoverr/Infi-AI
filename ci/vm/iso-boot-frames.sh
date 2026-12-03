#!/bin/bash
# Boot a live ISO (through its GRUB menu, so with the shipped "quiet splash" line) or an installed disk image
# under QEMU and keep a screendump every INTERVAL seconds, to see Plymouth -> live desktop timing.
#   ci/vm/iso-boot-frames.sh iso|disk IMAGE OUTDIR [SECONDS=540] [INTERVAL=10]
# For "iso", IMAGE is the .iso; a blank 16 GB target disk is created beside OUTDIR if missing.
set -euo pipefail
mode="$1"; img="$2"; out="$3"; secs="${4:-540}"; step="${5:-10}"
here="$(cd "$(dirname "$0")" && pwd)"; mkdir -p "$out"; sock="$out/qmp.sock"; rm -f "$sock"
disk="$out/../target.img"; [[ -f "$disk" ]] || truncate -s 16G "$disk"
args=(-accel tcg,thread=multi,tb-size=512 -cpu max -smp 4 -m 4096
      -device virtio-vga,xres=1920,yres=1080 -display none
      -device virtio-keyboard-pci -device virtio-tablet-pci -nic user,model=virtio-net-pci
      -qmp "unix:$sock,server,nowait")
if [[ "$mode" == iso ]]; then args+=(-cdrom "$img" -boot d -drive "file=$disk,if=virtio,format=raw")
else args+=(-boot c -drive "file=$img,if=virtio,format=raw"); fi
qemu-system-x86_64 "${args[@]}" > "$out/qemu.log" 2>&1 & qpid=$!
start=$(date +%s); n=0
while (( $(date +%s) - start < secs )) && kill -0 $qpid 2>/dev/null; do
  t=$(( $(date +%s) - start )); n=$((n+1))
  python3 "$here/qmp.py" "$sock" screendump "$out/f$(printf %04d $t).png" >/dev/null 2>&1 || true
  [[ "$mode" == iso && $n -eq 2 ]] && python3 "$here/qmp.py" "$sock" keys ret >/dev/null 2>&1 || true
  sleep "$step"
done
echo "frames in $out; qemu pid $qpid still running (quit it through $sock when done)"
