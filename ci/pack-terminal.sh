#!/usr/bin/env bash
# Packages the nexiloop Terminal fork (os/cutefish/terminal built in $BUILD) as
# nexiloop-terminal: it diverts Cutefish's /usr/bin/cutefish-terminal and installs the fork
# in its place, so the Dock, Launchpad and xdg-open start the fork with no other change.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/terminal}"
OUT="${OUT:-/workspace/infi-ai-debs}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
root=$(mktemp -d); trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/cutefish-terminal" "$root/usr/bin/cutefish-terminal"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-terminal
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-terminal, $(cd "$BUILD" && dpkg-shlibdeps -O -e cutefish-terminal 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Section: utils
Priority: optional
Description: nexiloop fork of cutefish-terminal (nexiloop colour scheme and names)
 Built from os/cutefish/terminal on the nexiloop branch. Diverts the stock binary.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
dpkg-divert --package nexiloop-terminal --add --rename --divert /usr/bin/cutefish-terminal.cutefish /usr/bin/cutefish-terminal
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  dpkg-divert --package nexiloop-terminal --remove --rename --divert /usr/bin/cutefish-terminal.cutefish /usr/bin/cutefish-terminal
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-terminal_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-terminal_${VER}_${ARCH}.deb"
