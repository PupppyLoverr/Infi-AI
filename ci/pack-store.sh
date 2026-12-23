#!/usr/bin/env bash
# Packages the nexiloop App Store (os/nexiloop/store built in $BUILD) as nexiloop-store.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/store}"
OUT="${OUT:-/workspace/infi-ai-debs}"
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/store"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/nexiloop-store" "$root/usr/bin/nexiloop-store"
strip --strip-debug "$root/usr/bin/nexiloop-store"
install -Dm644 "$SRC/nexiloop-store.desktop" "$root/usr/share/applications/nexiloop-store.desktop"
install -Dm644 "$SRC/nexiloop-store.svg" "$root/usr/share/icons/hicolor/scalable/apps/nexiloop-store.svg"
install -Dm644 "$SRC/flathub.flatpakrepo" "$root/usr/share/nexiloop-store/flathub.flatpakrepo"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-store
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-toolkit, libflatpak0, $(cd "$BUILD" && dpkg-shlibdeps -O -e nexiloop-store 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Recommends: flatpak, curl, appstream, nexiloop-macapps, nexiloop-winapps
Section: admin
Priority: optional
Description: nexiloop App Store
 Finds, installs, updates and removes Flathub and Debian apps, and manages Mac and Windows apps.
CTL
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-store_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-store_${VER}_${ARCH}.deb"
