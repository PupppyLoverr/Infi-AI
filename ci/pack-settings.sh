#!/usr/bin/env bash
# Packages the nexiloop Settings fork (os/cutefish/settings built in $BUILD) as
# nexiloop-settings: it diverts Cutefish's /usr/bin/cutefish-settings and installs the fork
# in its place, so the About page and help text carry the nexiloop name.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/settings}"
OUT="${OUT:-/workspace/infi-ai-debs}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
root=$(mktemp -d); trap 'rm -rf "$root"' EXIT
install -Dm755 "$BUILD/cutefish-settings" "$root/usr/bin/cutefish-settings"
# The About page's logo.
# The About page's logo: the nL monogram on a rounded black tile, readable in light and dark.
install -d "$root/usr/share/cutefish-settings/images"
sed 's|<rect width="160" height="160" fill="#000000"/>|<rect width="160" height="160" rx="36" fill="#000000"/>|' \
  "$(dirname "$0")/../os/nexiloop/branding/logo/nl-logo-dark.svg" > "$root/usr/share/cutefish-settings/images/logo.svg"
grep -q 'rx="36"' "$root/usr/share/cutefish-settings/images/logo.svg"
# The icon of the fork's own page, which the stock package does not carry.
install -Dm644 "$(dirname "$0")/../os/cutefish/settings/src/images/sidebar/dark/extras.svg" "$root/usr/share/cutefish-settings/images/sidebar/dark/extras.svg"
strip --strip-unneeded "$root/usr/bin/cutefish-settings"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-settings
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-settings, $(cd "$BUILD" && dpkg-shlibdeps -O -e cutefish-settings 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Section: utils
Priority: optional
Description: nexiloop fork of cutefish-settings (nexiloop name on the About page)
 Built from os/cutefish/settings on the nexiloop branch. Diverts the stock binary.
CTL
cat > "$root/DEBIAN/preinst" <<'S'
#!/bin/sh
set -e
dpkg-divert --package nexiloop-settings --add --rename --divert /usr/bin/cutefish-settings.cutefish /usr/bin/cutefish-settings
dpkg-divert --package nexiloop-settings --add --rename --divert /usr/share/cutefish-settings/images/logo.svg.cutefish /usr/share/cutefish-settings/images/logo.svg
S
cat > "$root/DEBIAN/postrm" <<'S'
#!/bin/sh
set -e
if [ "$1" = remove ] || [ "$1" = purge ]; then
  dpkg-divert --package nexiloop-settings --remove --rename --divert /usr/bin/cutefish-settings.cutefish /usr/bin/cutefish-settings
  dpkg-divert --package nexiloop-settings --remove --rename --divert /usr/share/cutefish-settings/images/logo.svg.cutefish /usr/share/cutefish-settings/images/logo.svg
fi
S
chmod 755 "$root/DEBIAN/preinst" "$root/DEBIAN/postrm"
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-settings_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-settings_${VER}_${ARCH}.deb"
