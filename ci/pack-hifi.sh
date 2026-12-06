#!/usr/bin/env bash
# Packages Hi-Fi (os/nexiloop/hifi built in $BUILD) as hi-fi, with nexiloop-ask kept as a
# transitional name for one release (a link to hi-fi, and a package that pulls hi-fi in).
# Budget gate: the hi-fi package and the engine it runs on (cutefish-webkit) together download
# under HIFI_MAX_MB (50 MB); the build fails past it.
set -Eeuo pipefail
umask 022  # dpkg-deb refuses group- or world-writable control directories
BUILD="${BUILD:-/workspace/infi-ai-build/hifi}"
OUT="${OUT:-/workspace/infi-ai-debs}"
SRC="$(cd "$(dirname "$0")/.." && pwd)/os/nexiloop/hifi"
DEBARCH="${DEBARCH:-$(dpkg --print-architecture)}"
VER="${VER:-2.0~$(date +%Y%m%d%H%M)}"
MAX_MB="${HIFI_MAX_MB:-50}"
root=$(mktemp -d); trap 'rm -rf "$root" "${alias:-}"' EXIT
install -Dm755 "$BUILD/hi-fi" "$root/usr/bin/hi-fi"
strip --strip-unneeded "$root/usr/bin/hi-fi"
ln -s hi-fi "$root/usr/bin/nexiloop-ask"
install -Dm644 "$SRC/hi-fi.desktop" "$root/usr/share/applications/hi-fi.desktop"
install -Dm644 "$SRC/mimeapps.list" "$root/etc/xdg/mimeapps.list"
install -Dm644 "$SRC/data/hi-fi.svg" "$root/usr/share/icons/hicolor/scalable/apps/hi-fi.svg"
install -Dm644 "$SRC/data/hi-fi-agent.md" "$root/usr/share/hi-fi/skills/hi-fi-agent/SKILL.md"
install -Dm644 "$SRC/data/org.nexiloop.HiFi.service" "$root/usr/share/dbus-1/services/org.nexiloop.HiFi.service"
# The libraries it links (sqlite, the C++ runtime, …); dpkg-shlibdeps wants a debian/control to
# run in. The engine and toolkit are named above: their packages carry no shlibs file.
shl=$(mktemp -d); mkdir -p "$shl/debian"; : > "$shl/debian/control"
shlibs=$(cd "$shl" && dpkg-shlibdeps -O --ignore-missing-info -e "$root/usr/bin/hi-fi" 2>/dev/null | sed 's/^shlibs:Depends=//')
rm -rf "$shl"
if [[ -z "$shlibs" || "$shlibs" != *libsqlite3* ]]; then
    echo "hi-fi: could not work out the library dependencies (got: '${shlibs}')" >&2
    exit 1
fi
mkdir -p "$root/DEBIAN"
kb=$(du -sk --exclude=DEBIAN "$root" | cut -f1)
cat > "$root/DEBIAN/control" <<CTL
Package: hi-fi
Version: $VER
Architecture: $DEBARCH
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: cutefish-webkit, cutefish-toolkit, $shlibs
Recommends: nl-intelligenced
Provides: nexiloop-ask, www-browser
Replaces: nexiloop-ask (<< 2.0)
Breaks: nexiloop-ask (<< 2.0)
Installed-Size: $kb
Section: web
Priority: optional
Description: Hi-Fi, nexiloop's browser on WPE WebKit
 Spaces, pinned tabs in folders, tinted groups, split view, Peek, sleeping tabs and
 built-in blocking of ads and trackers; an agent sidebar and agent spaces driven
 through the hi-fi agent command, with approvals for payments, deletions and messages.
CTL
mkdir -p "$OUT"; rm -f "$OUT"/hi-fi_*.deb "$OUT"/nexiloop-ask_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$root" "$OUT/hi-fi_${VER}_${DEBARCH}.deb"

# The transitional package: installing or upgrading nexiloop-ask brings hi-fi. Its version is
# 2.0 exactly, so it is not one of the versions hi-fi Breaks (<< 2.0); "2.0~x" would sort below.
alias=$(mktemp -d); mkdir -p "$alias/DEBIAN"
cat > "$alias/DEBIAN/control" <<CTL
Package: nexiloop-ask
Version: 2.0
Architecture: all
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: hi-fi
Section: oldlibs
Priority: optional
Description: transitional package: Ask is now Hi-Fi
 This package can be removed.
CTL
dpkg-deb --root-owner-group -b "$alias" "$OUT/nexiloop-ask_2.0_all.deb"

# Size gate: what a user downloads for Hi-Fi, the hi-fi package plus its engine
# (cutefish-webkit), stays under HIFI_MAX_MB. The engine's own package is measured when it is in
# $OUT; otherwise its installed files are compressed the way a package is (xz) to measure them.
# The installed size is printed too: the engine alone is over 100 MB on disk.
hifi_bytes=$(stat -c %s "$OUT/hi-fi_${VER}_${DEBARCH}.deb")
engine_deb=$(ls "$OUT"/cutefish-webkit_*.deb 2>/dev/null | head -1 || true)
if [[ -n "$engine_deb" ]]; then
    engine_bytes=$(stat -c %s "$engine_deb")
else
    engine_bytes=$(dpkg -L cutefish-webkit 2>/dev/null | while read -r f; do if [[ -f "$f" && ! -L "$f" ]]; then echo "$f"; fi; done |
                   tar -cf - -T - 2>/dev/null | xz -T0 -6 -c | wc -c)
fi
engine_kb=$(dpkg-query -W -f='${Installed-Size}' cutefish-webkit 2>/dev/null || echo 0)
total_mb=$(( (hifi_bytes + engine_bytes + 1048575) / 1048576 ))
echo "hi-fi download: hi-fi $((hifi_bytes / 1024)) KiB + engine $((engine_bytes / 1024)) KiB = ${total_mb} MB (budget ${MAX_MB} MB)"
echo "hi-fi installed: hi-fi ${kb} KiB + engine ${engine_kb} KiB"
if (( total_mb > MAX_MB )); then
    echo "hi-fi: over the ${MAX_MB} MB download budget" >&2
    exit 1
fi
