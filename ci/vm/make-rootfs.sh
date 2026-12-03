#!/usr/bin/env bash
# Builds a bootable nexiloopOS (Debian 13 trixie + Cutefish) disk image for the
# CI VM scenario: debootstrap -> Cutefish APT suite -> local nexiloop debs ->
# autologin session -> raw ext4 image booted by QEMU with -kernel/-initrd.
#   sudo ci/vm/make-rootfs.sh <workdir> [extra .deb ...]
set -Eeuo pipefail
WORK="${1:?workdir}"; shift || true
ROOT="$WORK/rootfs"
MIRROR="${MIRROR:-http://deb.debian.org/debian}"
mkdir -p "$WORK"
if [[ ! -x "$ROOT/usr/bin/apt-get" ]]; then
  debootstrap --variant=minbase --include=systemd-sysv,udev,dbus,ca-certificates,curl,gnupg,locales \
    trixie "$ROOT" "$MIRROR"
fi
mountpoint -q "$ROOT/proc" || mount -t proc proc "$ROOT/proc"
mountpoint -q "$ROOT/sys" || mount -t sysfs sys "$ROOT/sys"
mountpoint -q "$ROOT/dev" || mount --bind /dev "$ROOT/dev"
trap 'umount -l "$ROOT/proc" "$ROOT/sys" "$ROOT/dev" 2>/dev/null || true' EXIT
install -Dm644 /etc/apt/keyrings/cutefish.asc "$ROOT/etc/apt/keyrings/cutefish.asc"
echo "deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main" \
  > "$ROOT/etc/apt/sources.list.d/cutefish.list"
echo nexiloop > "$ROOT/etc/hostname"
chroot "$ROOT" /bin/bash -euxc '
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends linux-image-amd64 initramfs-tools \
  cutefish-desktop cutefish-terminal cutefish-settings cutefish-text-editor cutefish-calculator \
  cutefish-calendar cutefish-clock cutefish-preview cutefish-system-monitor cutefish-disk-utility \
  cutefish-video-player cutefish-computer-use cutefish-installer \
  libgl1-mesa-dri libegl-mesa0 libgbm1 mesa-vulkan-drivers xwayland fonts-inter \
  network-manager pipewire wireplumber sudo python3 p7zip-full icoutils wine64 || true
id nexi >/dev/null 2>&1 || useradd -m -s /bin/bash -G sudo,video,input,render nexi
echo "nexi:nexi" | chpasswd
echo "root:root" | chpasswd
'
if (( $# )); then
  mkdir -p "$ROOT/tmp/debs"; cp "$@" "$ROOT/tmp/debs/"
  chroot "$ROOT" /bin/bash -c 'dpkg -i --force-overwrite /tmp/debs/*.deb || apt-get -f install -y'
fi
