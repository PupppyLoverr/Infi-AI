#!/usr/bin/env bash
# Builds the nexiloop .debs out of tree: each package directory under
# os/nexiloop (and the Rust apps that carry a debian/ dir) is copied to
# $BUILD/<name> and built with dpkg-buildpackage; the .debs land in $OUT.
#   os/nexiloop/build-debs.sh [package-dir ...]
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${BUILD:-/workspace/infi-ai-build/pkg}"
OUT="${OUT:-/workspace/infi-ai-debs}"
mkdir -p "$BUILD" "$OUT"
if (( $# == 0 )); then
  mapfile -t dirs < <(cd "$REPO" && find os/nexiloop apps third-party -maxdepth 3 -name control -path '*/debian/control' 2>/dev/null | xargs -n1 dirname | xargs -n1 dirname | sort)
else
  dirs=("$@")
fi
for d in "${dirs[@]}"; do
  name=$(basename "$d")
  echo "== $d"
  # The copy keeps its target/ between runs (CI caches it), everything else is refreshed.
  mkdir -p "$BUILD/$name"; rm -f "$BUILD/$name"/*.deb "$BUILD/$name"/*.changes "$BUILD/$name"/*.buildinfo
  rsync -a --delete --exclude target --exclude .git "$REPO/$d/" "$BUILD/$name/src/"
  # DPKG_BP_EXTRA=-d skips the Build-Depends check where Rust comes from rustup, not a package.
  ( cd "$BUILD/$name/src" && dpkg-buildpackage -us -uc -b ${DPKG_BP_EXTRA:-} > "$BUILD/$name/build.log" 2>&1 ) || { echo "FAILED: $d (see $BUILD/$name/build.log)"; tail -20 "$BUILD/$name/build.log"; exit 1; }
  cp "$BUILD/$name"/*.deb "$OUT/"
done
ls -1 "$OUT"
