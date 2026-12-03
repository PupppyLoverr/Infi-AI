#!/usr/bin/env bash
# Virtual devices for the Settings tests, run in the guest session (see run-vm.sh OUTPUTS=2 USB_KBD=1 and the kernel
# argument video=Virtual-2:1280x800e, which forces QEMU's second virtio-gpu head on under -display none).
#   virtual-devices.sh bluetooth   two btvirt controllers on hci_vhci; hci1 is a discoverable "Virtual Speaker"
#   virtual-devices.sh repeat      keyboard.conf repeat settings -> org.cutefish.Keyboard1 -> what Wayland clients get
set -u
case "${1:-}" in
bluetooth)
  sudo modprobe hci_vhci
  systemctl is-active -q btvirt || sudo systemd-run --unit=btvirt /usr/bin/btvirt -l2   # bluez-test-tools
  sleep 5
  sudo btmgmt --index 1 name 'Virtual Speaker' >/dev/null
  sudo btmgmt --index 1 connectable on >/dev/null; sudo btmgmt --index 1 discov on >/dev/null
  bluetoothctl list ;;
repeat)
  C=~/.config/cupertino/keyboard.conf; saved=$(cat "$C" 2>/dev/null)
  for p in "250 30" "500 83" "0 83"; do
    set -- $p; printf 'repeat_delay = %s\nrepeat_interval = %s\n' "$1" "$2" > "$C"; sleep 8
    echo "keyboard.conf delay=$1 interval=$2 -> $(wayland-info 2>/dev/null | grep -i repeat | tr -s ' \t' ' ' | tr '\n' ';')"
  done
  if [ -n "$saved" ]; then printf '%s\n' "$saved" > "$C"; else rm -f "$C"; fi ;;
*) echo "usage: virtual-devices.sh bluetooth|repeat" >&2; exit 2 ;;
esac
