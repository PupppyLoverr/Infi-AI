#!/usr/bin/env bash
# Restores the Debian 13 build/scenario host from nothing (the box can be replaced): Cutefish APT suites
# (debian trixie-nightly + reef), every build dependency of the forks and the Rust clients, QEMU and the
# image tools. Idempotent.
set -Eeuo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
sudo install -Dm644 "$here/apt/cutefish.asc" /etc/apt/keyrings/cutefish.asc
sudo install -Dm644 "$here/apt/cutefish-reef.asc" /usr/share/keyrings/cutefish-reef.asc
echo 'deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main' | sudo tee /etc/apt/sources.list.d/cutefish.list >/dev/null
sudo install -m644 "$here/apt/cutefish-reef.sources" /etc/apt/sources.list.d/cutefish-reef.sources
sudo apt-get update -q
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q --no-install-recommends \
  build-essential cmake ninja-build pkg-config clang lld git rsync ccache python3-pil \
  debhelper devscripts dpkg-dev fakeroot mmdebstrap live-build squashfs-tools xorriso \
  qemu-system-x86 qemu-utils ovmf e2fsprogs dosfstools mtools \
  cutefish-desktop cutefish-toolkit cutefish-framework cutefish-ghostty-vt-dev \
  libdbus-1-dev libxkbcommon-dev libwayland-dev wayland-protocols libfontconfig-dev libfreetype-dev \
  libudev-dev libinput-dev libpipewire-0.3-dev libclang-dev libasound2-dev libpulse-dev libseat-dev \
  libgbm-dev libssl-dev libwebp-dev libtiff-dev libheif-dev libjxl-dev libdrm-dev libegl-dev libgles-dev \
  libsystemd-dev libicu-dev libpng-dev libexpat1-dev libharfbuzz-dev libpam0g-dev \
  gcc-mingw-w64-x86-64 icoutils 7zip cpio libnotify-bin
# Rust 1.100 through rustup (Debian's 1.85 is too old for zgx and Cupertino).
if ! "$HOME/.cargo/bin/rustup" default 1.100.1 2>/dev/null; then
  curl -sSf https://sh.rustup.rs | sh -s -- -y --default-toolchain 1.100.1
fi
