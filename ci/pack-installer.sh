#!/usr/bin/env bash
# Packages the nexiloop installer fork (os/cutefish/installer built in $BUILD) as nexiloop-installer:
# it diverts Cutefish's installer, its service and its launchers, so the live session runs the fork (os-release
# name, fast mode) with no other change. The installer removes cutefish-installer from the target
# at the end of an install, and this package with it (it depends on it).
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/installer}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/src/cutefish-installer" "$root/usr/bin/cutefish-installer"
install -Dm755 "$BUILD/daemon/cutefish-installer-service" "$root/usr/libexec/cutefish-installer-service"
# The launchers too: the menu bar names the focused app from its .desktop Name, which in the stock
# package says "Install Cutefish" (and every translation, "Cutefish"). The built files come from
# the fork's own data/ (Name=Install nexiloopOS); a stray "Cutefish" in a name is renamed here.
src="$(dirname "$0")/../os/cutefish/installer/data"
launcher() { # built file (or data/ file), destination
  local f="$BUILD/$1"; [ -f "$f" ] || f="$src/$1"
  install -Dm644 "$f" "$root/$2"
  sed -i -E '/^(Name|Comment|GenericName)(\[[^]]*\])?=/ s/Cutefish/nexiloopOS/g' "$root/$2"
}
launcher cutefish-installer.desktop usr/share/applications/cutefish-installer.desktop
launcher cutefish-installer-autostart.desktop etc/xdg/autostart/cutefish-installer.desktop
strip --strip-unneeded "$root/usr/bin/cutefish-installer" "$root/usr/libexec/cutefish-installer-service"
mkdir -p "$root/DEBIAN"
deps=$(cd "$BUILD" && mkdir -p debian && touch debian/control && dpkg-shlibdeps -O -e src/cutefish-installer -e daemon/cutefish-installer-service 2>/dev/null | sed 's/^shlibs:Depends=//')
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-installer
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-installer, ${deps:-libc6}
Section: admin
Priority: optional
Description: nexiloop fork of cutefish-installer (named after os-release, fast image copy)
 Built from os/cutefish/installer. Diverts the stock installer and its service.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
for f in /usr/bin/cutefish-installer /usr/libexec/cutefish-installer-service \
         /usr/share/applications/cutefish-installer.desktop /etc/xdg/autostart/cutefish-installer.desktop; do
  dpkg-divert --package nexiloop-installer --add --rename --divert "$f.cutefish" "$f"
done
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  for f in /usr/bin/cutefish-installer /usr/libexec/cutefish-installer-service \
           /usr/share/applications/cutefish-installer.desktop /etc/xdg/autostart/cutefish-installer.desktop; do
    dpkg-divert --package nexiloop-installer --remove --rename --divert "$f.cutefish" "$f"
  done
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-installer_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-installer_${VER}_${ARCH}.deb"
