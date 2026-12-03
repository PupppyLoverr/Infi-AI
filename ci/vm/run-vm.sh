#!/usr/bin/env bash
# Boots the scenario VM: KVM (or ACCEL=tcg where nested KVM is unavailable), 4 vCPU, 6 GB, virtio-vga (no host GPU, so the
# guest renders with Mesa llvmpipe: memory numbers from such runs are labelled
# llvmpipe), the 9p scenario share and a QMP socket for screendumps.
#   ci/vm/run-vm.sh <workdir> <share-dir> [extra kernel args]
# Settings tests: OUTPUTS=2 gives virtio-vga a second head (Displays), USB_KBD=1 adds an xHCI
# controller with a USB keyboard (Keyboard); Bluetooth has no QEMU device, so the guest uses btvirt.
set -Eeuo pipefail
WORK="${1:?workdir}"; SHARE="${2:?share}"; shift 2
EXTRA="${*:-}"
mkdir -p "$SHARE"
[[ -f "$WORK/overlay.qcow2" ]] || qemu-img create -q -f qcow2 -F raw -b "$WORK/disk.raw" "$WORK/overlay.qcow2"
ACCEL="${ACCEL:-kvm}"
DEV=()
[[ "${USB_KBD:-0}" == 1 ]] && DEV+=(-device qemu-xhci,id=xhci -device usb-kbd,bus=xhci.0)
if [[ "$ACCEL" == kvm ]]; then CPU=(-accel kvm -cpu host -smp 4); else CPU=(-accel tcg,thread=multi,tb-size=1024 -cpu max -smp "${SMP:-6}"); fi
exec qemu-system-x86_64 "${CPU[@]}" -m 6144 \
  -kernel "$WORK/vmlinuz" -initrd "$WORK/initrd.img" \
  -append "root=/dev/vda rw console=ttyS0 quiet splash loglevel=3 systemd.show_status=false $EXTRA" \
  -drive file="$WORK/overlay.qcow2",if=virtio,format=qcow2 \
  -device virtio-vga,id=gpu0,xres=1920,yres=1080,max_outputs="${OUTPUTS:-1}" -display none "${DEV[@]}" \
  -device virtio-keyboard-pci -device virtio-tablet-pci \
  -virtfs local,path="$SHARE",mount_tag=share,security_model=none,id=share \
  -audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0 \
  -nic user,model=virtio-net-pci \
  -qmp unix:"$WORK/qmp.sock",server,nowait \
  -serial file:"$WORK/serial.log"
