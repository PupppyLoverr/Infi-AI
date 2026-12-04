#!/usr/bin/env bash
# Repacks Cutefish's cutefish-toolkit package with the nexiloop toolkit library (os/cutefish/toolkit
# built in $BUILD): the stock .deb from download.cutefish.org with libcutefish-toolkit.so.1.0
# replaced and "+nexiloopN" added to its version. The fork keeps the class layout (ABI-safe), so the
# stock packages built against the stock toolkit keep working.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/toolkit}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
REV="${REV:-nexiloop3}"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
# The stock package, straight from the repository index (independent of the host's apt lists).
REPO_URL="${CUTEFISH_APT:-https://download.cutefish.org/debian}"
path=$(curl -fsSL "$REPO_URL/dists/trixie-nightly/main/binary-$ARCH/Packages.xz" | xz -dc \
  | awk '/^Package: /{p=$2} p=="cutefish-toolkit" && /^Filename: /{print $2; exit}')
[[ -n "$path" ]] || { echo "cutefish-toolkit not in the $ARCH index" >&2; exit 1; }
curl -fsSL -o "$work/$(basename "$path")" "$REPO_URL/$path"
deb=$(ls "$work"/cutefish-toolkit_*.deb)
dpkg-deb -R "$deb" "$work/root"
lib=$(cd "$work/root" && find . -name 'libcutefish-toolkit.so.1.0' | head -1)
[[ -n "$lib" ]] || { echo "stock deb has no libcutefish-toolkit.so.1.0" >&2; exit 1; }
install -m644 "$BUILD/src/libcutefish-toolkit.so.1.0" "$work/root/$lib"
strip --strip-unneeded "$work/root/$lib"
ver="$(dpkg-deb -f "$deb" Version)+$REV"
sed -i "s/^Version: .*/Version: $ver/" "$work/root/DEBIAN/control"
( cd "$work/root" && find . -type f ! -path './DEBIAN/*' -printf '%P\0' | xargs -0 md5sum > DEBIAN/md5sums )
mkdir -p "$OUT"; rm -f "$OUT"/cutefish-toolkit_*.deb
dpkg-deb --root-owner-group -Zzstd -b "$work/root" "$OUT/cutefish-toolkit_${ver}_${ARCH}.deb" >/dev/null
echo "built cutefish-toolkit $ver"
