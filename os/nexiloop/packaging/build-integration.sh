#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
OUT="$REPO/os/nexiloop/packaging/out/debian"
VERSION="1.0-1"
ARCH=all
WORK="$REPO/os/nexiloop/packaging/out/nexiloop-integration"
mkdir -p "$OUT"
rm -rf "$WORK"
mkdir -p "$WORK/pkg/DEBIAN" \
  "$WORK/pkg/usr/bin" \
  "$WORK/pkg/usr/lib/systemd/user/graphical-session.target.wants" \
  "$WORK/pkg/usr/share/dbus-1/services" \
  "$WORK/pkg/usr/share/nexiloop" \
  "$WORK/pkg/usr/share/doc/nexiloop-integration"

cargo build --release --locked --manifest-path "$REPO/os/nexiloop/settingsd/Cargo.toml"
install -m0755 "$REPO/os/nexiloop/settingsd/target/release/nexiloop-settingsd" "$WORK/pkg/usr/bin/"
install -m0755 "$REPO/os/nexiloop/macapps/nexiloop-macapps" "$WORK/pkg/usr/bin/"
install -m0755 "$REPO/os/nexiloop/winapps/nexiloop-winapps" "$WORK/pkg/usr/bin/"
install -m0644 "$ROOT/packaging/integration/systemd/nexiloop-settingsd.service" "$WORK/pkg/usr/lib/systemd/user/"
install -m0644 "$ROOT/packaging/integration/systemd/nexiloop-compat-scan.service" "$WORK/pkg/usr/lib/systemd/user/"
ln -s ../nexiloop-settingsd.service "$WORK/pkg/usr/lib/systemd/user/graphical-session.target.wants/nexiloop-settingsd.service"
ln -s ../nexiloop-compat-scan.service "$WORK/pkg/usr/lib/systemd/user/graphical-session.target.wants/nexiloop-compat-scan.service"
install -m0644 "$ROOT/packaging/integration/dbus/org.nexiloop.Settings.service" "$WORK/pkg/usr/share/dbus-1/services/"
install -m0644 "$REPO/os/nexiloop/branding/greetings.txt" "$WORK/pkg/usr/share/nexiloop/greetings.txt"
cat > "$WORK/pkg/DEBIAN/control" <<CONTROL
Package: nexiloop-integration
Version: $VERSION
Section: utils
Priority: optional
Architecture: $ARCH
Maintainer: nexiloopOS contributors <hello.woozlit@gmail.com>
Depends: python3, dbus
Description: nexiloopOS integration services for the Cutefish desktop
 Installs the nexiloop settings bridge, Mac and Windows application managers,
 and the user services that keep their Launchpad registrations current.
CONTROL
cat > "$WORK/pkg/usr/share/doc/nexiloop-integration/changelog" <<'CHANGELOG'
nexiloop-integration (1.0-1) unstable; urgency=medium

  * Initial monorepo integration package.

 -- nexiloopOS contributors <hello.woozlit@gmail.com>  Tue, 01 Dec 2026 00:00:00 +0000
CHANGELOG
gzip -9n "$WORK/pkg/usr/share/doc/nexiloop-integration/changelog"
find "$WORK/pkg" -type f -exec chmod 0644 {} \;
chmod 0755 "$WORK/pkg/usr/bin/"* 
find "$WORK/pkg" -type d -exec chmod 0755 {} \;
dpkg-deb --root-owner-group --build "$WORK/pkg" "$OUT/nexiloop-integration_${VERSION}_${ARCH}.deb"
echo "$OUT/nexiloop-integration_${VERSION}_${ARCH}.deb"
