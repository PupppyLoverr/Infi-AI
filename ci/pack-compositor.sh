#!/usr/bin/env bash
# Packages the nexiloop compositor fork (os/cutefish/compositor built in $BUILD) as
# nexiloop-compositor: it diverts Cutefish's /usr/bin/cutefish-compositor and installs the fork
# in its place, so cutefish-session starts the fork with no other change.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/compositor}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
VER="${VER:-1.0~$(date +%Y%m%d%H%M)}"
root=$(mktemp -d); chmod 755 "$root"; trap 'rm -rf "$root"' EXIT
install -Dm755 -s "$BUILD/cutefish-compositor" "$root/usr/bin/cutefish-compositor"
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
# The isolated Agent Desktop: a headless Weston in a bubblewrap sandbox (own user namespace, PID,
# IPC and network namespaces, seccomp, private /dev and /tmp, read-only /usr), shown to the user by
# a view-only viewer. docs/agent-desktop-isolation.md.
AD="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/agent-desktop"
L="$root/usr/lib/nexiloop/agent-desktop"
install -Dm755 "$AD/nexiloop-agent-desktop" "$root/usr/bin/nexiloop-agent-desktop"
install -Dm755 "$AD/nexiloop-agent-vm" "$root/usr/bin/nexiloop-agent-vm"
install -Dm644 "$AD/nexiloop-agent-desktop.desktop" "$root/usr/share/applications/nexiloop-agent-desktop.desktop"
# vouy (vo.uy) with only what the user granted: os/nexiloop/vouy/nexiloop-vouy.
VY="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/vouy"
install -Dm755 "$VY/nexiloop-vouy" "$root/usr/bin/nexiloop-vouy"
install -Dm644 "$VY/nexiloop-vouy.desktop" "$root/usr/share/applications/nexiloop-vouy.desktop"
# Omarchy-style extras: web apps and restore points before every update.
OM="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/omarchy"
install -Dm755 "$OM/nexiloop-webapp" "$root/usr/bin/nexiloop-webapp"
install -Dm755 "$OM/nexiloop-snapshot" "$root/usr/bin/nexiloop-snapshot"
install -Dm644 "$OM/80nexiloop-snapshot" "$root/etc/apt/apt.conf.d/80nexiloop-snapshot"
mkdir -p "$L"
install -m755 "$AD/agent-sandbox" "$AD/agent-session" "$AD/escape-test" "$AD/escape-probes.py" "$L/"
# Its agent input and picture: a Weston module (needs libweston-14-dev to build).
gcc -O2 -Wall -shared -fPIC -o "$L/agent-input.so" "$AD/agent-input.c" \
  $(pkg-config --cflags libweston-14 wayland-server xkbcommon) -lweston-14 -lwayland-server -lxkbcommon
strip --strip-unneeded "$L/agent-input.so"
# The sandbox's seccomp filter, generated here (needs libseccomp-dev) and shipped as BPF.
gen=$(mktemp -d)
gcc -O2 -Wall -o "$gen/agent-seccomp" "$AD/agent-seccomp.c" $(pkg-config --cflags --libs libseccomp)
"$gen/agent-seccomp" > "$L/agent-seccomp.bpf"
# The viewer (Wayland + cairo; needs libcairo2-dev and wayland-protocols).
P=$(pkg-config --variable=pkgdatadir wayland-protocols)
for x in stable/xdg-shell/xdg-shell unstable/xdg-decoration/xdg-decoration-unstable-v1; do
  wayland-scanner client-header "$P/$x.xml" "$gen/$(basename $x)-client-protocol.h"
  wayland-scanner private-code "$P/$x.xml" "$gen/$(basename $x)-protocol.c"
done
gcc -O2 -Wall -o "$L/nexiloop-agent-viewer" "$AD/agent-viewer.c" "$gen"/*-protocol.c -I"$gen" \
  $(pkg-config --cflags --libs wayland-client cairo)
strip "$L/nexiloop-agent-viewer"
rm -rf "$gen"
# A private copy of our toolkit library (os/cutefish/toolkit built in $TOOLKIT_BUILD), which also
# runs where the compositor has no fractional scaling, as in Weston. Only Agent Desktop apps load
# it; the system's library is untouched.
TOOLKIT_BUILD="${TOOLKIT_BUILD:-/workspace/infi-ai-build/toolkit}"
install -Dm644 "$TOOLKIT_BUILD/src/libcutefish-toolkit.so.1.0" "$L/lib/libcutefish-toolkit.so.1"
strip --strip-unneeded "$L/lib/libcutefish-toolkit.so.1"
# The notch: Solar icons (CC BY 4.0), the on-demand installer and the Remover helper.
ISL="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/island"
mkdir -p "$root/usr/share/nexiloop/island/icons/solar"
install -m644 "$ISL"/assets/icons/solar/*.svg "$root/usr/share/nexiloop/island/icons/solar/"
# Dove's K22 icons (Apache-2.0), under the Solar names, take precedence; Solar fills the gaps.
mkdir -p "$root/usr/share/nexiloop/island/icons/k22"
install -m644 "$ISL"/assets/icons/k22/*.svg "$root/usr/share/nexiloop/island/icons/k22/"
install -Dm644 "$ISL/../dove-icons/LICENSE-dove-apache-2.0.txt" "$root/usr/share/doc/nexiloop-compositor/LICENSE-dove-k22.txt"
install -Dm644 "$ISL/assets/icons/LICENSE-solar.txt" "$root/usr/share/doc/nexiloop-compositor/LICENSE-solar.txt"
install -Dm644 "$ISL/THIRD_PARTY_NOTICES.md" "$root/usr/share/doc/nexiloop-compositor/THIRD_PARTY_NOTICES.md"
install -Dm755 "$ISL/bin/ondemand-install" "$root/usr/lib/nexiloop/ondemand-install"
install -Dm755 "$ISL/bin/nexiloop-segment" "$root/usr/bin/nexiloop-segment"
mkdir -p "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CTL
Package: nexiloop-compositor
Version: $VER
Architecture: $ARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-compositor, $(cd "$BUILD" && dpkg-shlibdeps -O -e cutefish-compositor 2>/dev/null | sed 's/^shlibs:Depends=//' || echo libc6)
Recommends: weston, bubblewrap, passt, python3, qemu-system, qemu-utils, ovmf, swtpm, virt-viewer, netpbm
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
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/nexiloop-compositor_${VER}_${ARCH}.deb"
