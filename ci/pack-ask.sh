#!/usr/bin/env bash
# Packages nexiloop Ask (os/nexiloop/ask built in $BUILD) as nexiloop-ask.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/ask}"
OUT="${OUT:-/workspace/infi-ai-debs}"
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/ask"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/nexiloop-ask" "$root/usr/bin/nexiloop-ask"
strip --strip-debug "$root/usr/bin/nexiloop-ask"
install -Dm644 "$SRC/nexiloop-ask.desktop" "$root/usr/share/applications/nexiloop-ask.desktop"
install -Dm644 "$SRC/mimeapps.list" "$root/etc/xdg/mimeapps.list"
install -Dm644 "$SRC/data/nexiloop-ask.svg" "$root/usr/share/icons/hicolor/scalable/apps/nexiloop-ask.svg"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-ask
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-webkit, cutefish-toolkit, $(cd "$BUILD" && dpkg-shlibdeps -O -e nexiloop-ask 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Section: web
Priority: optional
Description: nexiloop Ask, the browser on WPE WebKit
 One field takes an address or a question; built on cutefish-webkit and the Cutefish toolkit.
CTL
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-ask_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-ask_${VER}_${ARCH}.deb"
