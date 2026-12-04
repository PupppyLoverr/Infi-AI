#!/usr/bin/env bash
# Packages the nexiloop Files fork (os/cutefish/filemanager built in $BUILD) as
# nexiloop-filemanager: it diverts Cutefish's /usr/bin/cutefish-filemanager and installs the fork
# in its place, so the Dock, Launchpad and xdg-open start the fork with no other change.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/filemanager}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/cutefish-filemanager" "$root/usr/bin/cutefish-filemanager"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-filemanager
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-filemanager, $(cd "$BUILD" && dpkg-shlibdeps -O -e cutefish-filemanager 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Section: utils
Priority: optional
Description: nexiloop fork of cutefish-filemanager (Mac Apps / Windows Apps sidebar)
 Built from os/cutefish/compositor on the nexiloop branch. Diverts the stock binary.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
dpkg-divert --package nexiloop-filemanager --add --rename --divert /usr/bin/cutefish-filemanager.cutefish /usr/bin/cutefish-filemanager
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  dpkg-divert --package nexiloop-filemanager --remove --rename --divert /usr/bin/cutefish-filemanager.cutefish /usr/bin/cutefish-filemanager
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-filemanager_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-filemanager_${VER}_${ARCH}.deb"
