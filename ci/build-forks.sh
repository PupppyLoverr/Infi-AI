#!/usr/bin/env bash
# Builds, tests and packages the nexiloop C++ forks from source, against the Cutefish packages of
# download.cutefish.org (trixie-nightly): toolkit (repacked as cutefish-toolkit +nexiloopN),
# compositor, Files, Settings, the installer with the Setup Assistant, and Ask. Used by debs.yml and by hand.
#   ci/build-forks.sh [component ...]     components: toolkit compositor filemanager settings installer ask hifi
# Env: BUILD_ROOT (build trees, default .build), OUT (debs, default out/debs), VER, NO_TESTS=1.
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_ROOT="${BUILD_ROOT:-$REPO/.build}"; OUT="${OUT:-$REPO/out/debs}"
export ARCH="${ARCH:-$(dpkg --print-architecture)}" VER="${VER:-1.0~$(date -u +%Y%m%d%H%M)}" OUT
JOBS="${JOBS:-$(nproc)}"
mkdir -p "$BUILD_ROOT" "$OUT" "$REPO/out/test-logs"
comps=("$@"); (( ${#comps[@]} )) || comps=(toolkit compositor filemanager settings installer ask hifi store icons)
launcher=(); command -v ccache >/dev/null && launcher=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
cfg() { # name srcdir [cmake args]
  local n=$1 s=$2; shift 2
  cmake -S "$s" -B "$BUILD_ROOT/$n" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr "${launcher[@]}" "$@" >"$BUILD_ROOT/$n.cmake.log" 2>&1 \
    || { tail -40 "$BUILD_ROOT/$n.cmake.log"; return 1; }
}
bld() { local n=$1; shift; echo "::group::build $n"; ninja -C "$BUILD_ROOT/$n" -j"$JOBS" "$@"; echo "::endgroup::"; }
# ctest with an expected-fail list: any other failure fails the step; an expected failure that
# passes is reported (so the list can shrink).
tst() { # name [expected-fail regex] [gtest negative filter]
  local n=$1 xf=${2:-} gf=${3:-} log="$REPO/out/test-logs/$1-ctest.log"
  [[ -n "${NO_TESTS:-}" ]] && return 0
  echo "::group::test $n"
  ( cd "$BUILD_ROOT/$n" && env QT_QPA_PLATFORM=offscreen NEXILOOP_FULL_EFFECTS=1 NEXILOOP_DOCK_RESERVES=1 ${gf:+GTEST_FILTER="-$gf"} dbus-run-session -- ctest -j"$JOBS" --output-on-failure --timeout 120 ) >"$log" 2>&1 || true
  tail -5 "$log"; echo "::endgroup::"
  local failed; failed=$(sed -n 's/^[[:space:]]*[0-9]* - \([^ ]*\) (.*/\1/p' "$log" | sort -u)
  local bad=""; for t in $failed; do [[ -n "$xf" && "$t" =~ ^($xf)$ ]] || bad+="$t "; done
  for t in ${xf//|/ }; do grep -q "^[[:space:]]*[0-9]* - $t " "$log" || echo "note: expected-fail $t passed or did not run"; done
  grep -q 'tests passed' "$log" || { echo "ctest for $n did not run"; return 1; }
  [[ -z "$bad" ]] || { echo "UNEXPECTED FAILURES in $n: $bad"; return 1; }
  echo "$n tests OK (expected failures: ${failed:-none})"
}
for c in "${comps[@]}"; do case $c in
  toolkit)
    # A restored Skia cache can hold a source directory without its .git (saved by a cancelled run):
    # fetch-skia.sh then fails with "could not create work tree dir 'skia'". Start that one over.
    [[ -d "$REPO/os/cutefish/toolkit/third_party/skia/.git" ]] || rm -rf "$REPO/os/cutefish/toolkit/third_party/skia"
    "$REPO/os/cutefish/toolkit/scripts/fetch-skia.sh"
    cfg toolkit "$REPO/os/cutefish/toolkit"; bld toolkit cutefish-toolkit cutefish-toolkit-translations
    # Staged install: the repacked package takes our libraries and headers from it, and the other
    # forks build against it (INSTALL_TOOLKIT=1 copies it over /usr, as CI's throwaway container does).
    rm -rf "$BUILD_ROOT/toolkit-stage"; DESTDIR="$BUILD_ROOT/toolkit-stage" cmake --install "$BUILD_ROOT/toolkit" >/dev/null
    [[ "${INSTALL_TOOLKIT:-0}" == 1 ]] && cp -a "$BUILD_ROOT/toolkit-stage/." /
    BUILD="$BUILD_ROOT/toolkit" STAGE="$BUILD_ROOT/toolkit-stage" "$REPO/ci/pack-toolkit.sh" ;;
  compositor)
    cfg compositor "$REPO/os/cutefish/compositor" -DBUILD_TESTING=ON; bld compositor
    # The compositor's own CI runs its tests as a user; as root, a file the test writes is root's own, so
    # the window-debug input gate it expects closed is open.
    gskip=""; [[ $(id -u) == 0 ]] && gskip="WindowDebugServiceTest.OnARealSessionTakesInputOnlyWithRootsFile"
    # Known gap (docs/CONSOLIDATION.md, P5): on aarch64 llvmpipe one blur pixel of a partial repaint at scale 1.5
    # differs from the complete frame; x86-64 matches exactly.
    # Known gap (docs/CONSOLIDATION.md, P5): in the CI container these two place text 0.5 px and one 8 px row off
    # the expected layout; they pass on a Debian 13 desktop with the same fonts, locale and toolkit.
    gskip+="${gskip:+:}AuthUiTest.TheUnlockPromptSitsWhereThePasswordFieldWas:ControlCenterTest.TheDeviceUsersTileShowsWhoUsesTheCamera"
    [[ $(uname -m) == aarch64 ]] && gskip+="${gskip:+:}DamagePixels.ABlurOverChildrenBelowRedoneInPartMatchesTheCompleteFrame"
    tst compositor "${COMPOSITOR_XFAIL-}" "$gskip"
    BUILD="$BUILD_ROOT/compositor" TOOLKIT_BUILD="$BUILD_ROOT/toolkit" "$REPO/ci/pack-compositor.sh" ;;
  filemanager)
    cfg filemanager "$REPO/os/cutefish/filemanager" -DBUILD_TESTING=ON; bld filemanager
    # Upstream Cutefish cases that fail outside a full session (untouched subtree code; listed in
    # docs/CONSOLIDATION.md): the file-operations daemon over a private bus, numeric name sort.
    tst filemanager "" "${FILEMANAGER_GTEST_SKIP-FileOperationsDaemonTest.*:*.NamesSortNumerically}"
    BUILD="$BUILD_ROOT/filemanager" "$REPO/ci/pack-filemanager.sh" ;;
  settings)
    cfg settings "$REPO/os/cutefish/settings" -DBUILD_TESTING=ON; bld settings; tst settings
    pkg="$BUILD_ROOT/settings-deb"
    mkdir -p "$pkg/src"
    rsync -a --delete "$REPO/os/cutefish/settings/" "$pkg/src/"
    cp -a "$REPO/os/cutefish/packaging/debian/settings/debian" "$pkg/src/"
    (cd "$pkg/src"; dch --force-bad-version --newversion "${VER}+nexiloop1" --distribution trixie \
      'Build the nexiloopOS Settings fork.'; dpkg-buildpackage -b -us -uc)
    cp "$pkg/cutefish-settings_${VER}+nexiloop1_${ARCH}.deb" "$OUT/" ;;
  installer)
    cfg installer "$REPO/os/cutefish/installer" -DBUILD_TESTING=ON; bld installer; tst installer
    BUILD="$BUILD_ROOT/installer" "$REPO/ci/pack-setup-assistant.sh"
    BUILD="$BUILD_ROOT/installer" "$REPO/ci/pack-installer.sh" ;;
  ask)
    cfg ask "$REPO/os/nexiloop/ask" -DBUILD_TESTING=ON; bld ask; tst ask
    BUILD="$BUILD_ROOT/ask" "$REPO/ci/pack-ask.sh" ;;
  hifi)
    cfg hifi "$REPO/os/nexiloop/hifi" -DBUILD_TESTING=ON; bld hifi; tst hifi
    BUILD="$BUILD_ROOT/hifi" "$REPO/ci/pack-hifi.sh" ;;
  store)
    # New in this build: a failure here is a warning, so the rest of the image still ships.
    { cfg store "$REPO/os/nexiloop/store" -DBUILD_TESTING=OFF && ninja -C "$BUILD_ROOT/store" -j"$JOBS" \
      && BUILD="$BUILD_ROOT/store" "$REPO/ci/pack-store.sh"; } || echo "::warning::nexiloop-store (App Store) did not build" ;;
  icons)
    "$REPO/ci/pack-icons.sh" ;;
  *) echo "unknown component $c" >&2; exit 1 ;;
esac; done
ls -l "$OUT"
