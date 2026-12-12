#!/usr/bin/env bash
# Preserve the distribution's library paths, CMake exports and package relationships.
set -Eeuo pipefail
BUILD="${BUILD:-/workspace/infi-ai-build/toolkit}"
OUT="${OUT:-/workspace/infi-ai-debs}"
ARCH="${ARCH:-$(dpkg --print-architecture)}"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
version=$(dpkg-query -W -f='${Version}' cutefish-toolkit)
(cd "$work" && dpkg-repack cutefish-toolkit)
dpkg-deb -R "$work"/cutefish-toolkit_*.deb "$work/root"
DESTDIR="$work/stage" cmake --install "$BUILD" --prefix /usr >/dev/null
symbols() {
  nm -D --defined-only "$1" | awk '$2=="T" {print $3}' | LC_ALL=C sort
}
for name in libcutefish-toolkit libcutefish-toolkit-base; do
  lib=$(find "$work/root/usr/lib" -name "$name.so.1.0" -type f)
  fork=$(find "$work/stage/usr/lib" -name "$name.so.1.0" -type f)
  test -f "$lib" && test -f "$fork" || exit 1
  symbols "$lib" > "$work/stock"
  symbols "$fork" > "$work/fork"
  LC_ALL=C comm -23 "$work/stock" "$work/fork" > "$work/missing"
  if [ -s "$work/missing" ]; then
    echo "The toolkit fork lacks exports used by the stock desktop:" >&2
    c++filt < "$work/missing" >&2
    exit 1
  fi
  install -m644 "$fork" "$lib"
  strip --strip-unneeded "$lib"
done
cp -a "$work/stage/usr/include/." "$work/root/usr/include/"
version="${version%+nexiloop1}+nexiloop1"
sed -i "s/^Version:.*/Version: $version/" "$work/root/DEBIAN/control"
(cd "$work/root" && find . -type f ! -path './DEBIAN/*' -printf '%P\0' | xargs -0 md5sum > DEBIAN/md5sums)
mkdir -p "$OUT"
dpkg-deb --root-owner-group -Zzstd -b "$work/root" "$OUT/cutefish-toolkit_${version}_${ARCH}.deb"
