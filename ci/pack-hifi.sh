#!/usr/bin/env bash
# Packages Hi-Fi (os/nexiloop/hifi built in $BUILD) as nexiloop-hifi. The package holds Hi-Fi
# itself; the WebKit engine is the shared system library cutefish-webkit. The package must stay
# under 50 MB installed: the script fails when it does not. Ask stays installed beside it as the
# fallback browser; Hi-Fi is the default (etc/xdg/mimeapps.list).
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/hifi}"
OUT="${OUT:-/workspace/infi-ai-debs}"
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/hifi"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
root=$(mktemp -d); trap 'rm -rf "$root"' EXIT
for bin in hifi hifi-browser; do
  install -Dm755 "$BUILD/$bin" "$root/usr/bin/$bin"
  strip --strip-debug "$root/usr/bin/$bin"
done
install -Dm644 "$SRC/hifi.desktop" "$root/usr/share/applications/hifi.desktop"
install -Dm644 "$SRC/mimeapps.list" "$root/etc/xdg/mimeapps.list"
install -Dm644 "$SRC/data/hifi.svg" "$root/usr/share/icons/hicolor/scalable/apps/hifi.svg"
installed_kb=$(du -sk "$root" | cut -f1)
if [ "$installed_kb" -ge 51200 ]; then
  echo "nexiloop-hifi is ${installed_kb} KB installed: over the 50 MB budget" >&2
  exit 1
fi
mkdir -p "$root/DEBIAN" "$BUILD/debian"
touch "$BUILD/debian/control"
deps=$(cd "$BUILD" && dpkg-shlibdeps -O -e hifi -e hifi-browser | sed 's/^shlibs:Depends=//')
# The toolkit fork keeps the ABI (ci/pack-toolkit.sh), so either build satisfies it.
toolkit=$(dpkg-query -W -f='${Version}' cutefish-toolkit)
toolkit=${toolkit%%+nexiloop*}
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-hifi
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Installed-Size: $installed_kb
Depends: cutefish-webkit, cutefish-toolkit (>= $toolkit), $deps
Provides: www-browser
Recommends: nexiloop-ask
Section: web
Priority: optional
Description: Hi-Fi, the nexiloop browser
 Spaces and vertical tabs, background tabs that sleep to save memory, and agents that work in
 Spaces of their own (the hifi-browser command) and stop for approval before they pay, delete
 or send. Built on cutefish-webkit and the Cutefish toolkit.
CTL
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-hifi_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-hifi_${VER}_${ARCH}.deb"
echo "nexiloop-hifi: ${installed_kb} KB installed, $(du -k "$OUT/nexiloop-hifi_${VER}_${ARCH}.deb" | cut -f1) KB packed"
