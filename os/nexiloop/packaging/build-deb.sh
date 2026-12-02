#!/bin/sh
# Builds a binary deb for the branding files and, when the Rust bins exist,
# a deb that installs them. No packaging toolchain beyond dpkg-deb.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
STAGE=$(mktemp -d)
VER=0.1.0
OUT=${1:-$ROOT/os/nexiloop/packaging/out}
mkdir -p "$OUT" "$STAGE/DEBIAN" "$STAGE/usr/share/backgrounds/nexiloop" \
  "$STAGE/usr/lib/os-release.d" "$STAGE/usr/share/nexiloop" \
  "$STAGE/usr/share/plymouth/themes/nexiloop" "$STAGE/etc"
cp "$ROOT/os/nexiloop/branding/wallpapers/"* "$STAGE/usr/share/backgrounds/nexiloop/"
cp "$ROOT/os/nexiloop/branding/os-release" "$STAGE/usr/lib/os-release.d/nexiloop"
cp "$ROOT/os/nexiloop/branding/greetings.txt" "$STAGE/usr/share/nexiloop/greetings.txt"
cp "$ROOT/os/nexiloop/branding/plymouth/"* "$STAGE/usr/share/plymouth/themes/nexiloop/"
cat > "$STAGE/DEBIAN/control" << EOF
Package: nexiloop-branding
Version: $VER
Architecture: all
Maintainer: nexiloop <nexiloop@localhost>
Description: nexiloopOS branding, wallpapers and boot splash
 Wallpapers, os-release snippet, greetings and the Plymouth theme.
EOF
dpkg-deb --build "$STAGE" "$OUT/nexiloop-branding_${VER}_all.deb"
rm -rf "$STAGE"

if [ -x "$ROOT/os/nexiloop/target/release/nexiloop-settings" ]; then
  STAGE=$(mktemp -d)
  mkdir -p "$STAGE/DEBIAN" "$STAGE/usr/bin"
  for bin in nexiloop-settings nexiloop-settingsd nexiloop-wl-glass nexiloop-macapps nexiloop-winapps nexiloop-setup-helper; do
    if [ -x "$ROOT/os/nexiloop/target/release/$bin" ]; then
      cp "$ROOT/os/nexiloop/target/release/$bin" "$STAGE/usr/bin/$bin"
    fi
  done
  cat > "$STAGE/DEBIAN/control" << EOF
Package: nexiloop-desktop-tools
Version: $VER
Architecture: amd64
Depends: libc6
Maintainer: nexiloop <nexiloop@localhost>
Description: nexiloop settings, glass probe, and Mac/Windows helpers
EOF
  dpkg-deb --build "$STAGE" "$OUT/nexiloop-desktop-tools_${VER}_amd64.deb"
  rm -rf "$STAGE"
fi
echo "packages in $OUT"
