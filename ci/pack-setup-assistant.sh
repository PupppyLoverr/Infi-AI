#!/usr/bin/env bash
# Packages the nexiloop Setup Assistant (os/cutefish/installer/setup, built in $BUILD against the
# installed Cutefish toolkit) as nexiloop-setup-assistant.
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD:-/workspace/infi-ai-build/installer}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
S="$REPO/os/cutefish/installer/setup"
install -Dm755 "$BUILD/setup/nexiloop-setup-assistant" "$root/usr/bin/nexiloop-setup-assistant"
install -Dm755 "$S/nexiloop-setup-helper" "$root/usr/libexec/nexiloop-setup-helper"
install -Dm644 "$S/nexiloop-setup-assistant.desktop" "$root/etc/xdg/autostart/nexiloop-setup-assistant.desktop"
# Launchpad item for the optional Notes; the nexiloop-notes package replaces it with the real one.
install -Dm644 "$S/nexiloop-notes-install.desktop" "$root/usr/share/applications/nexiloop-notes.desktop"
install -Dm644 "$S/org.nexiloop.setup-helper.policy" "$root/usr/share/polkit-1/actions/org.nexiloop.setup-helper.policy"
install -d "$root/usr/share/nexiloop/setup-browsers"
install -m644 "$S"/data/browsers/*.svg "$root/usr/share/nexiloop/setup-browsers/"
install -Dm644 "$S/nexiloop-pending-browsers.service" "$root/usr/lib/systemd/system/nexiloop-pending-browsers.service"
mkdir -p "$root/DEBIAN"
deps=$(cd "$BUILD" && mkdir -p debian && touch debian/control && dpkg-shlibdeps -O -e setup/nexiloop-setup-assistant 2>/dev/null | sed 's/^shlibs:Depends=//')
# No cutefish-installer here: the installer purges itself from the target, and apt would take
# the Setup Assistant with it (it then never ran on an installed disk).
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-setup-assistant
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: nexiloop-branding, pkexec, curl, libnotify-bin, xz-utils, $deps
Recommends: flatpak, gpg
Section: x11
Priority: optional
Description: nexiloopOS Setup Assistant (16 first-run pages)
 Built from the Cutefish installer fork; runs once after installation.
CTL
mkdir -p "$OUT"; rm -f "$OUT"/nexiloop-setup-assistant_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-setup-assistant_${VER}_${ARCH}.deb"
