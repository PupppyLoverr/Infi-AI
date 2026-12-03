#!/usr/bin/env bash
# Fast-mode headless UEFI disk installer for nexiloopOS Debian 13 ISO (§6.1 & §7 Step 2).
# Creates a bootable GPT disk image (256 MiB FAT32 ESP + ext4 root), unpacks the
# live squashfs in parallel (timed <= 20 s budget), configures fstab + UEFI GRUB
# (BOOTX64.EFI), and marks /etc/nexiloop-first-boot.
#
# Usage: sudo os/nexiloop/iso/install-to-disk.sh <ISO_PATH> <DISK_IMG_OUT> [TIMING_OUT]
set -euo pipefail

iso="${1:?Usage: $0 <iso> <disk.img> [timing.txt]}"
disk="${2:?Usage: $0 <iso> <disk.img> [timing.txt]}"
timing="${3:-/tmp/nexiloop-install-time.txt}"

work="$(mktemp -d)"
iso_mnt="$work/iso"
root_mnt="$work/root"
loop_dev=""

cleanup() {
  set +e
  umount "$root_mnt/boot/efi" 2>/dev/null
  umount "$root_mnt/dev/pts" "$root_mnt/dev" "$root_mnt/proc" "$root_mnt/sys" 2>/dev/null
  umount "$root_mnt" 2>/dev/null
  umount "$iso_mnt" 2>/dev/null
  if [[ -n "$loop_dev" ]]; then
    kpartx -d "$loop_dev" 2>/dev/null || true
    losetup -d "$loop_dev" 2>/dev/null
  fi
  rm -rf "$work"
}
trap cleanup EXIT

mkdir -p "$iso_mnt" "$root_mnt" "$(dirname "$disk")"
mount -o loop,ro "$iso" "$iso_mnt"
squashfs="$iso_mnt/live/filesystem.squashfs"
[[ -f "$squashfs" ]] || { echo "Missing $squashfs" >&2; exit 1; }

# Create 7 GiB GPT virtual disk image with 256 MiB ESP + ext4 root.
truncate -s 7G "$disk"
sgdisk --zap-all "$disk" >/dev/null
sgdisk -n 1:2048:+256M -t 1:EF00 -c 1:"EFI" \
       -n 2:0:0        -t 2:8300 -c 2:"nexiloopOS" "$disk" >/dev/null

loop_dev="$(losetup --find --show --partscan "$disk")"
udevadm settle 2>/dev/null || sleep 1
p1="${loop_dev}p1"
p2="${loop_dev}p2"
if [[ ! -b "$p1" || ! -b "$p2" ]] && command -v kpartx >/dev/null 2>&1; then
  kpartx -avs "$loop_dev" >/dev/null
  base_loop="$(basename "$loop_dev")"
  p1="/dev/mapper/${base_loop}p1"
  p2="/dev/mapper/${base_loop}p2"
fi

mkfs.vfat -F 32 -n EFI "$p1" >/dev/null
mkfs.ext4 -q -F -L nexiloopOS "$p2"
mount "$p2" "$root_mnt"

# Timed fast-mode parallel squashfs image copy (budget <= 20 s).
t0="$(date +%s.%N)"
unsquashfs -f -no-progress -processors "$(nproc)" -d "$root_mnt" "$squashfs" >/dev/null
t1="$(date +%s.%N)"
copy_s="$(python3 -c "print(f'{float(\"$t1\") - float(\"$t0\"):.2f}')")"
installed_mb="$(du -sm "$root_mnt" | awk '{print $1}')"

mkdir -p "$root_mnt/boot/efi"
mount "$p1" "$root_mnt/boot/efi"

# Mark first boot and remove live-only autologin/installer hooks so installed system boots cleanly.
echo "pending" > "$root_mnt/etc/nexiloop-first-boot"
rm -f "$root_mnt/etc/xdg/autostart/cutefish-installer.desktop"

root_uuid="$(blkid -s UUID -o value "$p2")"
efi_uuid="$(blkid -s UUID -o value "$p1")"
cat > "$root_mnt/etc/fstab" <<EOF
UUID=${root_uuid}  /          ext4  defaults,noatime  0 1
UUID=${efi_uuid}   /boot/efi  vfat  umask=0077        0 2
EOF

# Ensure default user 'nexiloop' exists on the installed system with autologin for first-boot verification.
mount --bind /dev "$root_mnt/dev"
mount --bind /proc "$root_mnt/proc"
mount --bind /sys "$root_mnt/sys"

chroot "$root_mnt" /bin/bash -euo pipefail -c '
  if ! id -u nexiloop >/dev/null 2>&1; then
    useradd -m -s /bin/bash -G sudo,video,audio,render,plugdev,netdev nexiloop
    echo "nexiloop:nexiloop" | chpasswd
    echo "nexiloop ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/nexiloop
    chmod 0440 /etc/sudoers.d/nexiloop
  fi
  cat > /etc/cutefish-dm.conf <<DM
[Autologin]
User=nexiloop
Relogin=true
DM
'

# Install standalone UEFI GRUB bootloader (works cleanly under OVMF & bare-metal UEFI without host NVRAM writes).
vmlinuz_rel="$(basename "$(ls "$root_mnt"/boot/vmlinuz-* | head -n1)")"
initrd_rel="$(basename "$(ls "$root_mnt"/boot/initrd.img-* | head -n1)")"

mkdir -p "$root_mnt/boot/efi/EFI/BOOT" "$root_mnt/boot/grub"
cat > "$root_mnt/boot/grub/grub.cfg" <<EOF
insmod part_gpt
insmod ext2
insmod fat
insmod search_fs_uuid
insmod all_video
insmod linux
set timeout=1
set default=0
menuentry "nexiloopOS 1.0 (Debian 13 + Cutefish)" {
    search --no-floppy --fs-uuid --set=root ${root_uuid}
    linux /boot/${vmlinuz_rel} root=UUID=${root_uuid} rw quiet loglevel=3 nouveau.atomic=1 console=ttyS0,115200 console=tty0
    initrd /boot/${initrd_rel}
}
EOF

cp "$root_mnt/boot/grub/grub.cfg" "$root_mnt/boot/efi/EFI/BOOT/grub.cfg"

# Prefer grub-mkstandalone inside the host or chroot to emit a zero-dependency BOOTX64.EFI.
if command -v grub-mkstandalone >/dev/null 2>&1; then
  grub-mkstandalone -O x86_64-efi \
    -o "$root_mnt/boot/efi/EFI/BOOT/BOOTX64.EFI" \
    "boot/grub/grub.cfg=$root_mnt/boot/grub/grub.cfg"
elif chroot "$root_mnt" command -v grub-install >/dev/null 2>&1; then
  chroot "$root_mnt" grub-install --target=x86_64-efi --efi-directory=/boot/efi --removable --no-nvram
else
  echo "ERROR: neither grub-mkstandalone nor chroot grub-install available" >&2
  exit 1
fi

sync
echo "fast_install_copy_s=${copy_s} installed_rootfs_mb=${installed_mb} (budget <= 20s)" | tee "$timing"
