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
  mapfile -t dirs < <(cd "$REPO" && find os/nexiloop os/cutefish/computer-use apps third-party -maxdepth 3 -name control -path '*/debian/control' -print0 2>/dev/null | xargs -0 -n1 dirname | xargs -n1 dirname | sort)
else
  dirs=("$@")
fi
for d in "${dirs[@]}"; do
  name=$(basename "$d")
  echo "== $d"
  rm -rf "${BUILD:?}/${name:?}"; mkdir -p "$BUILD/$name"
  rsync -a --exclude target --exclude .git "$REPO/$d/" "$BUILD/$name/src/"
  ( cd "$BUILD/$name/src" && dpkg-buildpackage -us -uc -b > "$BUILD/$name/build.log" 2>&1 ) || { echo "FAILED: $d (see $BUILD/$name/build.log)"; tail -20 "$BUILD/$name/build.log"; exit 1; }
  cp "$BUILD/$name"/*.deb "$OUT/"
done
ls -1 "$OUT"
