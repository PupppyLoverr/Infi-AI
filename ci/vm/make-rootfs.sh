#!/usr/bin/env bash
# Builds the nexiloopOS (Debian 13 trixie + Cutefish) VM disk used by the CI
# scenario (ci/vm/run-scenario.sh): mmdebstrap -> Cutefish APT suite ->
# cutefish-desktop + apps -> cutefish-dm autologin -> guest scenario agent.
# The result is a raw ext4 image booted by QEMU with -kernel/-initrd.
#   sudo ci/vm/make-rootfs.sh <workdir> [size]
set -Eeuo pipefail
WORK="${1:?workdir}"; SIZE="${2:-12G}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$WORK/rootfs"
MIRROR="${MIRROR:-http://deb.debian.org/debian}"
mkdir -p "$WORK"
PKGS=(
  systemd-sysv udev dbus dbus-user-session ca-certificates curl gnupg locales sudo
  linux-image-amd64 initramfs-tools kmod iproute2 ifupdown isc-dhcp-client procps less
  libgl1-mesa-dri libegl-mesa0 libgbm1 mesa-vulkan-drivers xwayland fonts-inter fonts-noto-core
  network-manager pipewire pipewire-pulse wireplumber upower udisks2 bluez polkitd
  python3 python3-gi gir1.2-glib-2.0 p7zip-full icoutils imagemagick jq
  wine wine64 xdg-utils
)
CF_PKGS=(
  cutefish-desktop cutefish-dm cutefish-terminal cutefish-settings cutefish-text-editor
  cutefish-calculator cutefish-calendar cutefish-clock cutefish-preview cutefish-system-monitor
  cutefish-disk-utility cutefish-video-player cutefish-computer-use cutefish-installer
  cutefish-filemanager cutefish-icon-theme cutefish-wallpapers cutefish-plymouth-theme
  xdg-desktop-portal-cutefish
)
if [[ ! -x "$ROOT/usr/bin/apt-get" ]]; then
  rm -rf "$ROOT"
  mmdebstrap --variant=important --components="main contrib non-free-firmware" \
    --include="$(IFS=,; echo "${PKGS[*]}")" \
    --setup-hook='mkdir -p "$1/etc/apt/keyrings"' \
    --setup-hook='install -m644 /etc/apt/keyrings/cutefish.asc "$1/etc/apt/keyrings/cutefish.asc"' \
    --setup-hook='echo "deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main" > "$1/etc/apt/sources.list.d/cutefish.list"' \
    --customize-hook="chroot \"\$1\" env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends ${CF_PKGS[*]}" \
    trixie "$ROOT" "$MIRROR" "deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main"
fi
# Session user, autologin, networking, serial console and the scenario agent.
chroot "$ROOT" /bin/bash -euxc '
id nexi >/dev/null 2>&1 || useradd -m -s /bin/bash -G sudo,video,input,render,audio nexi
echo "nexi:nexi" | chpasswd; echo "root:root" | chpasswd
echo nexiloop > /etc/hostname
printf "auto lo\niface lo inet loopback\n" > /etc/network/interfaces
systemctl enable cutefish-dm || true
systemctl set-default graphical.target
systemctl enable serial-getty@ttyS0 || true
sed -i "s/^# *en_US.UTF-8/en_US.UTF-8/" /etc/locale.gen && locale-gen
echo "LANG=en_US.UTF-8" > /etc/default/locale
ln -sf /usr/share/zoneinfo/Australia/Melbourne /etc/localtime
echo "nexi ALL=(ALL) NOPASSWD: ALL" > /etc/sudoers.d/nexi
'
cat > "$ROOT/etc/cutefish-dm.conf" <<CONF
[Autologin]
User=nexi
Session=cutefish-wayland
CONF
echo "share /mnt/share 9p trans=virtio,version=9p2000.L,msize=1048576,nofail,x-systemd.automount 0 0" > "$ROOT/etc/fstab.share"
grep -q /mnt/share "$ROOT/etc/fstab" 2>/dev/null || cat "$ROOT/etc/fstab.share" >> "$ROOT/etc/fstab"
echo "/dev/vda / ext4 defaults 0 1" | cat - "$ROOT/etc/fstab" | sort -u > "$ROOT/etc/fstab.new" && mv "$ROOT/etc/fstab.new" "$ROOT/etc/fstab"
mkdir -p "$ROOT/mnt/share"
printf '9p\n9pnet\n9pnet_virtio\nvirtio_gpu\n' > "$ROOT/etc/initramfs-tools/modules"
install -Dm755 "$HERE/guest-agent.sh" "$ROOT/usr/local/bin/nexiloop-guest-agent"
install -Dm644 "$HERE/nexiloop-guest-agent.desktop" "$ROOT/etc/xdg/autostart/nexiloop-guest-agent.desktop"
chroot "$ROOT" update-initramfs -u -k all
cp -L "$ROOT/vmlinuz" "$WORK/vmlinuz"; cp -L "$ROOT/initrd.img" "$WORK/initrd.img"
rm -f "$WORK/disk.raw"
mkfs.ext4 -q -L nexiloop -d "$ROOT" "$WORK/disk.raw" "$SIZE"
chown "${SUDO_UID:-0}:${SUDO_GID:-0}" "$WORK/disk.raw" "$WORK/vmlinuz" "$WORK/initrd.img"
echo "disk: $WORK/disk.raw"
