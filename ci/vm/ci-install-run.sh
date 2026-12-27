#!/usr/bin/env bash
# ci-install-run.sh ISO OUTDIR: hosted-CI install test (plan P4, H3). Boots the live ISO under UEFI
# (OVMF, KVM if present) with a blank 20 GB disk and the kernel argument nexiloop.install=/dev/vdb (the ISO is the first virtio disk:
# under OVMF live-boot found no medium on the emulated CD drive):
# the image's nexiloop-ci-install drives the real installer service onto that disk, reports on the
# serial port and powers off. Then the installed disk boots alone under the same firmware (its
# NVRAM entry kept) and is pictured every 15 s; the installed size is read from the disk after.
# Writes OUTDIR/install.txt (NXP lines), OUTDIR/shots/install/*.png, OUTDIR/install-summary.md.
set -uo pipefail
ISO="$(realpath "${1:?iso}")"; OUT="$(realpath -m "${2:?outdir}")"
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$OUT/vm" "$OUT/shots/install"
log() { echo "[$(date -u +%H:%M:%S)] $*"; }
ACCEL=(-accel tcg,thread=multi -cpu max); [[ -w /dev/kvm ]] && ACCEL=(-accel kvm -cpu host)
code=$(ls /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd 2>/dev/null | head -1)
vars=$(ls /usr/share/OVMF/OVMF_VARS_4M.fd /usr/share/OVMF/OVMF_VARS.fd 2>/dev/null | head -1)
[[ -n "$code" && -n "$vars" ]] || { echo "OVMF not installed" >&2; exit 1; }
cp "$vars" "$OUT/vm/vars.fd"
FW=(-drive if=pflash,format=raw,readonly=on,file="$code" -drive if=pflash,format=raw,file="$OUT/vm/vars.fd")
DISK="$OUT/vm/disk.qcow2"; rm -f "$DISK"; qemu-img create -q -f qcow2 "$DISK" 20G
mkdir -p "$OUT/k"; (cd "$OUT/k" && bsdtar -xf "$ISO" live/vmlinuz live/initrd.img)
APPEND="boot=live components quiet loglevel=3 username=nexi user-fullname=nexiloop hostname=nexiloop nexiloop.install=/dev/vdb"
# PLAIN=1: the advanced unencrypted option (nexiloop.encrypt=0).
[[ "${PLAIN:-0}" == 1 ]] && APPEND="$APPEND nexiloop.encrypt=0"
COMMON=(-smp 4 -m "${VM_MEM:-6144}" -device virtio-vga,xres=1920,yres=1080 -display none
  -device virtio-keyboard-pci -device virtio-tablet-pci -nic user,model=virtio-net-pci)
log "live boot, installing"
start=$(date +%s)
qemu-system-x86_64 "${ACCEL[@]}" "${FW[@]}" "${COMMON[@]}" \
  -kernel "$OUT/k/live/vmlinuz" -initrd "$OUT/k/live/initrd.img" -append "$APPEND" \
  -drive file="$ISO",if=virtio,format=raw,readonly=on -drive file="$DISK",if=virtio,format=qcow2 \
  -qmp unix:"$OUT/vm/inst.sock",server,nowait -serial file:"$OUT/vm/install-serial.log" > "$OUT/vm/qemu-install.log" 2>&1 & Q=$!
n=0
while kill -0 $Q 2>/dev/null; do
  t=$(( $(date +%s) - start ))
  (( t > ${INSTALL_TIMEOUT:-2700} )) && { log "install still running after $t s; stopping"; kill $Q; break; }
  if (( t % 60 < 5 && n < 40 )); then
    python3 "$HERE/qmp.py" "$OUT/vm/inst.sock" screendump "$OUT/shots/install/I$(printf %04d $t)-live.png" >/dev/null 2>&1; n=$((n + 1))
  fi
  sleep 5
done
wait $Q 2>/dev/null
grep -a '^NXP install' "$OUT/vm/install-serial.log" | tr -d '\r' > "$OUT/install.txt" || true
log "live run ended after $(( $(date +%s) - start )) s"; cat "$OUT/install.txt"
ok=$(awk '$4 ~ /^finished/ {print $3}' "$OUT/install.txt" | tail -1)
secs=$(awk '$4 == "seconds" {print $3}' "$OUT/install.txt" | tail -1)
# Installed size from the disk itself.
size_mb=""; encrypted=0; firewall=0
if sudo modprobe nbd max_part=8 2>/dev/null && sudo qemu-nbd -c /dev/nbd0 "$DISK" 2>/dev/null; then
  sleep 2; mkdir -p "$OUT/vm/mnt"
  # Installs are encrypted by default (LUKS2, unlocked with the account password "nexiloop").
  luks=$(lsblk -lnpo NAME,FSTYPE /dev/nbd0 | awk '$2 == "crypto_LUKS" {print $1}' | tail -1)
  if [[ -n "$luks" ]]; then
    encrypted=1
    printf %s nexiloop | sudo cryptsetup open --key-file - "$luks" nlci-root && sleep 1
  fi
  root=$(lsblk -lnpo NAME,FSTYPE /dev/nbd0 /dev/mapper/nlci-root 2>/dev/null | awk '$2 ~ /ext4|btrfs|xfs/ {print $1}' | tail -1)
  if [[ -n "$root" ]] && sudo mount -o ro "$root" "$OUT/vm/mnt"; then
    size_mb=$(sudo du -sxm "$OUT/vm/mnt" | awk '{print $1}')
    sudo ls "$OUT/vm/mnt/home" > "$OUT/vm/homes.txt" 2>/dev/null
    sudo test -L "$OUT/vm/mnt/etc/systemd/system/sysinit.target.wants/nexiloop-firewall.service" \
      && sudo test -x "$OUT/vm/mnt/usr/local/sbin/nexiloop-firewall" && firewall=1
    sudo umount "$OUT/vm/mnt"
  fi
  sudo lsblk -o NAME,SIZE,FSTYPE,PARTLABEL /dev/nbd0 > "$OUT/vm/partitions.txt" 2>&1
  [[ -e /dev/mapper/nlci-root ]] && sudo cryptsetup close nlci-root
  sudo qemu-nbd -d /dev/nbd0 >/dev/null
fi
log "installed size: ${size_mb:-?} MB"
# The installed disk alone.
booted=0; rules=0
if [[ "$ok" == 1 ]]; then
  log "booting the installed disk"
  qemu-system-x86_64 "${ACCEL[@]}" "${FW[@]}" "${COMMON[@]}" -drive file="$DISK",if=virtio,format=qcow2 \
    -qmp unix:"$OUT/vm/boot.sock",server,nowait -serial file:"$OUT/vm/installed-serial.log" > "$OUT/vm/qemu-installed.log" 2>&1 & B=$!
  for t in 15 30 45 60 75 90 105 120 150 180; do
    sleep 15; [[ $t -gt 120 ]] && sleep 15
    # GRUB asks for the passphrase of the encrypted root; the initramfs then uses its key file.
    [[ $encrypted == 1 && $t -le 30 ]] && GAP=0.05 python3 "$HERE/qmp.py" "$OUT/vm/boot.sock" keys n e x i l o o p ret >/dev/null 2>&1
    python3 "$HERE/qmp.py" "$OUT/vm/boot.sock" screendump "$OUT/shots/install/J$(printf %03d $t)-installed.png" >/dev/null 2>&1 && booted=1
  done
  kill $B 2>/dev/null; wait $B 2>/dev/null
  # The rules the installed system loaded at that boot, read back from its disk.
  if sudo qemu-nbd -c /dev/nbd0 "$DISK" 2>/dev/null; then
    sleep 2
    luks=$(lsblk -lnpo NAME,FSTYPE /dev/nbd0 | awk '$2 == "crypto_LUKS" {print $1}' | tail -1)
    [[ -n "$luks" ]] && { printf %s nexiloop | sudo cryptsetup open --key-file - "$luks" nlci-root; sleep 1; }
    root=$(lsblk -lnpo NAME,FSTYPE /dev/nbd0 /dev/mapper/nlci-root 2>/dev/null | awk '$2 ~ /ext4|btrfs|xfs/ {print $1}' | tail -1)
    if [[ -n "$root" ]] && sudo mount -o ro "$root" "$OUT/vm/mnt"; then
      sudo cat "$OUT/vm/mnt/var/lib/nexiloop/firewall-loaded.nft" > "$OUT/vm/firewall-journal.txt" 2>&1
      grep -q 'policy drop' "$OUT/vm/firewall-journal.txt" && grep -q 'table inet nexiloop_firewall' "$OUT/vm/firewall-journal.txt" && rules=1
      sudo umount "$OUT/vm/mnt"
    fi
    [[ -e /dev/mapper/nlci-root ]] && sudo cryptsetup close nlci-root
    sudo qemu-nbd -d /dev/nbd0 >/dev/null
  fi
fi
{
  echo "### Install test (UEFI, real installer service$([[ "${PLAIN:-0}" == 1 ]] && echo ", unencrypted option"))"
  echo "- result: $([[ "$ok" == 1 ]] && echo PASS || echo FAIL)"
  echo "- install time: ${secs:-?} s (Install call to Finished)"
  echo "- installed size: ${size_mb:-?} MB (du of the installed root)"
  echo "- root encrypted (LUKS2): $([[ $encrypted == 1 ]] && echo yes || echo no)"
  echo "- firewall enabled at boot on the installed disk: $([[ $firewall == 1 ]] && echo yes || echo no)"
  echo "- firewall rules loaded on the installed boot (read back from the disk): $([[ $rules == 1 ]] && echo yes || echo no)"
  echo "- installed disk pictured: $([[ $booted == 1 ]] && echo yes || echo no)"
  echo "- stages: $(awk '$4 ~ /^stage:/ {sub(/^stage:/, "", $4); printf "%s ", $4}' "$OUT/install.txt")"
  [[ -s "$OUT/vm/partitions.txt" ]] && { echo; echo '```'; cat "$OUT/vm/partitions.txt"; echo '```'; }
} > "$OUT/install-summary.md"
cat "$OUT/install-summary.md"
want=1; [[ "${PLAIN:-0}" == 1 ]] && want=0
[[ "$ok" == 1 && $encrypted == $want && $rules == 1 ]]
