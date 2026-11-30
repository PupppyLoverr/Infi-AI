#!/usr/bin/env bash
# Build our 5 forked Cutefish Debian 13 packages (cutefish-toolkit,
# cutefish-compositor, cutefish-dm, cutefish-installer, cutefish-filemanager)
# with epoch 2:1.0+nexiloop1-1 so they cleanly override upstream nightlies in
# live-build, then build nexiloop-setup and nexiloop-ask linked directly against
# our newly built Cutefish::Toolkit!
#
# Usage: os/nexiloop/packaging/build-forked-debs.sh [OUT_DEBS_DIR] [OUT_GUI_BINS_DIR] [SKIA_CACHE_DIR]
set -Eeuo pipefail

root="$(cd "$(dirname "$0")/../../.." && pwd)"
out_debs="${1:-$root/out-debs}"
out_gui="${2:-$root/out-gui-bins}"
skia_cache="${3:-/skia-cache}"
arch="$(dpkg --print-architecture)"

mkdir -p "$out_debs" "$out_gui" "$skia_cache"
export DEBIAN_FRONTEND=noninteractive
export CCACHE_DIR="${CCACHE_DIR:-/ccache}"
mkdir -p "$CCACHE_DIR"

# 1. Enable Cutefish trixie-nightly repo for unmodified sibling deps (e.g. cutefish-framework).
apt-get update -qq
apt-get install -y -qq --no-install-recommends \
  apt-transport-https build-essential ca-certificates ccache clang cmake curl \
  debhelper devscripts equivs generate-ninja git libwayland-bin ninja-build \
  pkg-config python3 xz-utils >/dev/null
update-ccache-symlinks || true

install -Dm644 "$root/os/cutefish/packaging/iso/config/archives/cutefish.key" \
  /etc/apt/trusted.gpg.d/cutefish.asc
echo "deb https://download.cutefish.org/debian trixie-nightly main" \
  > /etc/apt/sources.list.d/cutefish.list
apt-get update -qq

export PATH="/usr/lib/ccache:$PATH"
export CMAKE_C_COMPILER_LAUNCHER=ccache
export CMAKE_CXX_COMPILER_LAUNCHER=ccache
export DEB_BUILD_OPTIONS="nocheck parallel=$(nproc)"
git config --global --add safe.directory "*"

# 2. Fetch or reuse pinned Skia revision (no bin/fetch-gn needed; we symlink system /usr/bin/gn).
SKIA_URL=https://skia.googlesource.com/skia
SKIA_BRANCH=chrome/m156
SKIA_REVISION=ea1e651d7a105f5ca327dfd65d28957957279e2e

if [[ ! -d "$skia_cache/skia/.git" ]]; then
  git clone --quiet --filter=blob:none --no-checkout --depth 1 \
    --branch "$SKIA_BRANCH" "$SKIA_URL" "$skia_cache/skia"
fi
pushd "$skia_cache/skia" >/dev/null
if [[ "$(git rev-parse --verify --quiet HEAD)" != "$SKIA_REVISION" ]]; then
  git fetch --quiet --filter=blob:none --depth 1 origin "$SKIA_REVISION"
fi
git sparse-checkout set --cone bin build_overrides experimental/ffmpeg gn include modules src third_party
git checkout --quiet --detach "$SKIA_REVISION"
popd >/dev/null

work="/tmp/nxp-debbuild"
rm -rf "$work"
mkdir -p "$work"

build_pkg() {
  local src_rel="$1"
  local deb_dir_name="$2"
  local pkg_name="$3"

  echo "================================================================"
  echo "Building forked Debian package: $pkg_name ($arch) from $src_rel"
  echo "================================================================"

  local stage="$work/$deb_dir_name"
  rm -rf "$stage"
  mkdir -p "$stage"
  cp -a "$root/$src_rel/." "$stage/"
  rm -rf "$stage/debian"
  cp -a "$root/os/cutefish/packaging/debian/$deb_dir_name/debian" "$stage/debian"

  # Native 3.0 format avoids needing upstream .orig tarballs for our forked monorepo trees.
  mkdir -p "$stage/debian/source"
  echo "3.0 (native)" > "$stage/debian/source/format"

  # Prepend epoch 2: changelog entry so dpkg & live-build strictly prefer our forked .debs.
  local src_pkg
  src_pkg="$(awk '/^Source:/ { print $2; exit }' "$stage/debian/control")"
  local old_log
  old_log="$(cat "$stage/debian/changelog")"
  cat > "$stage/debian/changelog" <<EOF
${src_pkg} (2:1.0+nexiloop1) trixie; urgency=medium

  * nexiloopOS 1.0 Debian 13 + Cutefish fork build (${arch}).

 -- nexiloopOS Builders <builders@nexiloop.local>  Mon, 30 Nov 2026 12:00:00 +1100

${old_log}
EOF

  if [[ "$deb_dir_name" == "cutefish-toolkit" ]]; then
    mkdir -p "$stage/third_party"
    rm -rf "$stage/third_party/skia"
    ln -s "$skia_cache/skia" "$stage/third_party/skia"
    mkdir -p "$skia_cache/skia/bin"
    ln -sf /usr/bin/gn "$skia_cache/skia/bin/gn"
  fi

  pushd "$stage" >/dev/null
  mk-build-deps -i -r -t "apt-get -y -qq --no-install-recommends" debian/control >/dev/null
  dpkg-buildpackage -us -uc -b "-j$(nproc)"
  popd >/dev/null

  # Collect built non-dbgsym .debs and install immediately so downstream forks build against them.
  local built=()
  for f in "$work"/*.deb; do
    [[ -f "$f" ]] || continue
    case "$(basename "$f")" in
      *-dbgsym_*|*-build-deps_*) rm -f "$f" ;;
      *)
        cp -f "$f" "$out_debs/"
        built+=("$out_debs/$(basename "$f")")
        rm -f "$f"
        ;;
    esac
  done
  if (( ${#built[@]} == 0 )); then
    echo "ERROR: No .deb produced for $pkg_name" >&2
    exit 1
  fi
  echo "Installing freshly built: ${built[*]}"
  apt-get install -y -qq --allow-downgrades "${built[@]}" >/dev/null
}

# Build in strict dependency order: toolkit first, then compositor, dm, installer, filemanager.
build_pkg "os/cutefish/toolkit"     "cutefish-toolkit"    "cutefish-toolkit"
build_pkg "os/cutefish/compositor"  "cutefish-compositor" "cutefish-compositor"
build_pkg "os/cutefish/dm"          "cutefish-dm"         "cutefish-dm"
build_pkg "os/cutefish/installer"   "cutefish-installer"  "cutefish-installer"
build_pkg "os/cutefish/filemanager" "filemanager"         "cutefish-filemanager"

echo "================================================================"
echo "Building GUI nexiloop-setup & nexiloop-ask against Cutefish::Toolkit"
echo "================================================================"
cmake -S "$root/os/nexiloop/setup" -B /tmp/b-setup-gui -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/b-setup-gui
grep -q "NEXILOOP_HAS_CUTEFISH_TOOLKIT" /tmp/b-setup-gui/build.ninja
install -Dm755 /tmp/b-setup-gui/nexiloop-setup "$out_gui/nexiloop-setup"

cmake -S "$root/os/nexiloop/ask-browser" -B /tmp/b-ask-gui -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/b-ask-gui
grep -q "NEXILOOP_HAS_CUTEFISH_TOOLKIT" /tmp/b-ask-gui/build.ninja
install -Dm755 /tmp/b-ask-gui/nexiloop-ask "$out_gui/nexiloop-ask"

echo "=== Built forked Debian packages ==="
ls -lh "$out_debs/"
echo "=== Built Cutefish::Toolkit GUI binaries ==="
ls -lh "$out_gui/"
ccache -s || true
