#!/usr/bin/env bash
# Packages the nexiloop compositor fork (os/cutefish/compositor built in $BUILD) as
# nexiloop-compositor: it diverts Cutefish's /usr/bin/cutefish-compositor and installs the fork
# in its place, so cutefish-session starts the fork with no other change.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/compositor}"
OUT="${OUT:-/workspace/infi-ai-debs}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/cutefish-compositor" "$root/usr/bin/cutefish-compositor"
# Artwork the fork adds (new files only: the rest comes from the stock package).
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/cutefish/compositor/data/shell"
for f in controlcenter/light/stage-manager.svg controlcenter/dark/stage-manager.svg; do
  install -Dm644 "$SRC/$f" "$root/usr/share/cutefish-compositor/shell/$f"
done
# Decoration scenes and the command that picks one.
SCENES="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/scenes"
for d in "$SCENES"/*/; do
  n=$(basename "$d"); for f in "$d"*; do install -Dm644 "$f" "$root/usr/share/nexiloop/scenes/$n/$(basename "$f")"; done
done
install -Dm755 "$SCENES/nexiloop-scene" "$root/usr/bin/nexiloop-scene"
# The isolated Agent Desktop (a nested Weston in a window, apps sandboxed with bubblewrap).
AD="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/agent-desktop"
install -Dm755 "$AD/nexiloop-agent-desktop" "$root/usr/bin/nexiloop-agent-desktop"
install -Dm644 "$AD/nexiloop-agent-desktop.desktop" "$root/usr/share/applications/nexiloop-agent-desktop.desktop"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-compositor
Version: $VER
Architecture: amd64
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-compositor, $(cd "$BUILD" && dpkg-shlibdeps -O -e cutefish-compositor 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Recommends: weston, bubblewrap
Section: x11
Priority: optional
Description: nexiloop fork of cutefish-compositor (Dynamic Island, Spotlight, Liquid Glass)
 Built from os/cutefish/compositor on the nexiloop branch. Diverts the stock binary.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
dpkg-divert --package nexiloop-compositor --add --rename --divert /usr/bin/cutefish-compositor.cutefish /usr/bin/cutefish-compositor
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  dpkg-divert --package nexiloop-compositor --remove --rename --divert /usr/bin/cutefish-compositor.cutefish /usr/bin/cutefish-compositor
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-compositor_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-compositor_${VER}_amd64.deb"
