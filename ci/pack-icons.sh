#!/usr/bin/env bash
# Packages the Cutefish icon theme from os/cutefish/icons as cutefish-icon-theme, so the image
# carries our copy (Dove's K22 symbolic icons and Symbols file-type cards, written by
# os/nexiloop/dove-icons/apply.py) instead of Cutefish's published one; the local-repository pin in
# os/nexiloop/iso/build.sh makes this build win over the published package of the same name.
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${OUT:-/workspace/infi-ai-debs}"
VER="${VER:-1.0~nexiloop$(date +%Y%m%d%H%M)}"
work=$(mktemp -d); root="$work/root"; mkdir -p "$root"; chmod 755 "$root"; trap 'rm -rf "$work"' EXIT
cmake -S "$REPO/os/cutefish/icons" -B "$work/build" -DCMAKE_INSTALL_PREFIX=/usr >/dev/null
DESTDIR="$root" cmake --install "$work/build" >/dev/null
install -Dm644 "$REPO/os/nexiloop/dove-icons/LICENSE-dove-apache-2.0.txt" "$root/usr/share/doc/cutefish-icon-theme/LICENSE-dove-k22.txt"
install -Dm644 "$REPO/os/nexiloop/dove-icons/symbols/LICENSE.symbols" "$root/usr/share/doc/cutefish-icon-theme/LICENSE-symbols.txt"
install -Dm644 "$REPO/os/nexiloop/dove-icons/NOTICE.md" "$root/usr/share/doc/cutefish-icon-theme/NOTICE.md"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: cutefish-icon-theme
Version: $VER
Architecture: all
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Section: x11
Priority: optional
Description: nexiloopOS icon theme (Cutefish, with Dove's K22 and Symbols icons)
 The Cutefish icon theme (based on Colloid) with the interface icons of Dove's K22 pack
 and the Symbols file-type glyphs used by Dove.
CTL
printf '#!/bin/sh\nset -e\ncommand -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -f /usr/share/icons/Cutefish || true\n' > "$root/DEBIAN/postinst"
chmod 755 "$root/DEBIAN/postinst"
mkdir -p "$OUT"; rm -f "$OUT"/cutefish-icon-theme_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/cutefish-icon-theme_${VER}_all.deb"
