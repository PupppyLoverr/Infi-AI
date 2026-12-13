#!/usr/bin/env bash
set -Eeuo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/store"
BUILD="${BUILD:-/workspace/infi-ai-build/store}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
chmod 755 "$root"
install -Ds "$BUILD/nexiloop-store" "$root/usr/bin/nexiloop-store"
install -Dm755 "$SRC/nexiloop-store-apt" "$root/usr/libexec/nexiloop-store-apt"
install -Dm644 "$SRC/nexiloop-store.desktop" "$root/usr/share/applications/nexiloop-store.desktop"
install -Dm644 "$SRC/nexiloop-store.svg" "$root/usr/share/icons/hicolor/scalable/apps/nexiloop-store.svg"
install -Dm644 "$SRC/flathub.flatpakrepo" "$root/usr/share/nexiloop-store/flathub.flatpakrepo"
mkdir -p "$root/DEBIAN" "$OUT" "$BUILD/debian"
touch "$BUILD/debian/control"
deps=$(cd "$BUILD" && dpkg-shlibdeps -O -e nexiloop-store | sed 's/^shlibs:Depends=//')
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-store
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-toolkit, appstream, flatpak, libflatpak0, pkexec, curl, $deps
Section: admin
Priority: optional
Description: Native app catalog and updates for nexiloopOS
CTL
rm -f "$OUT"/nexiloop-store_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-store_${VER}_${ARCH}.deb"
