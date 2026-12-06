#!/usr/bin/env bash
# Builds and packages the Cutefish forks in a debian:trixie container (debs.yml, job "forks"):
# the toolkit (repacked over the stock cutefish-toolkit deb as +nexiloop1, the way Grok shipped it),
# the compositor (with its unit tests), Files, the Setup Assistant and Ask. Packaging is
# ci/pack-*.sh, unchanged except for the architecture. ccache lives in $REPO/.ccache.
#   tools/ci/build-forks.sh OUTDIR
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$(mkdir -p "${1:?OUTDIR}" && cd "$1" && pwd)"
# Not under /tmp: the compositor tests run in a sandbox (tests/isolate.py) whose /tmp is empty.
B="${FORKS_BUILD:-$REPO/.forks-build}"
cd "$REPO"

# Build dependencies: everything the fork packages declare, including their Cutefish -dev packages,
# plus what the pack scripts and Ask need (libweston for agent-input.so, cutefish-webkit).
cutefish_dev=$(for c in os/cutefish/packaging/debian/*/debian/control; do
  awk '/^Build-Depends:/{f=1;sub(/^Build-Depends:/,"")} f&&/^[A-Z][A-Za-z-]*:/&&!/^Build-Depends:/{f=0} f' "$c"
done | tr ',' '\n' | sed 's/([^)]*)//g; s/\[[^]]*\]//g; s/<[^>]*>//g; s/|.*//' | awk '{print $1}' | grep '^cutefish' | sort -u)
tools/ci/ci-apt.sh build-essential cmake ninja-build pkg-config clang lld ccache python3 dpkg-dev \
  file generate-ninja libgtest-dev libgmock-dev dbus xvfb xauth xwayland xterm xfonts-base locales sound-theme-freedesktop python3-gi gir1.2-gtk-3.0 gtk-3-examples adwaita-icon-theme fonts-noto-core fonts-noto-cjk fonts-noto-color-emoji fonts-dejavu-core fonts-dejavu-extra libweston-14-dev weston cutefish-webkit cutefish-toolkit $cutefish_dev
sed -i 's/^# *en_US.UTF-8 UTF-8/en_US.UTF-8 UTF-8/' /etc/locale.gen 2>/dev/null && locale-gen >/dev/null || true
# ci/install-build-deps.sh uses sudo (installed by ci-apt.sh) and leaves out the Cutefish packages.
ci/install-build-deps.sh
apt-get install -y -q --no-install-recommends cutefish-webkit-dev 2>/dev/null || echo "note: cutefish-webkit-dev is not in the suite"
# The checkout (and its vendored Skia) belongs to the runner user, not to root in this container;
# set system-wide, so it also holds for the tests run as that user with their own HOME.
git config --system --add safe.directory '*'

export CCACHE_DIR="$REPO/.ccache" CCACHE_MAXSIZE=2G CCACHE_COMPRESS=1
ccache -z >/dev/null
CM=(-G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
    -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR="lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)")
export DEBARCH="$(dpkg --print-architecture)" VER="${VER:-1.0~$(date -u +%Y%m%d%H%M)}"
summary="$REPO/out/test-summary.md"; mkdir -p "$(dirname "$summary")"
echo "### Fork unit tests ($DEBARCH)" > "$summary"

# 1. Toolkit. Skia is fetched (and cached by the workflow) into third_party/skia.
os/cutefish/toolkit/scripts/fetch-skia.sh
[ -x os/cutefish/toolkit/third_party/skia/bin/gn ] || ln -sf /usr/bin/gn os/cutefish/toolkit/third_party/skia/bin/gn
cmake -S os/cutefish/toolkit -B "$B/toolkit" "${CM[@]}" -DBUILD_TESTING=OFF
cmake --build "$B/toolkit"
# Installed over the stock headers and library, so every fork below builds against our toolkit.
cmake --install "$B/toolkit"
ldconfig

# The stock deb, repacked with our library (Grok's "cutefish-toolkit …+nexiloop1").
tk=$(mktemp -d)
( cd "$tk" && apt-get download cutefish-toolkit >/dev/null )
dpkg-deb -R "$tk"/cutefish-toolkit_*.deb "$tk/root"
built=$(readlink -f "$B/toolkit/src/libcutefish-toolkit.so.1.0")
mapfile -t libs < <(find "$tk/root" -name 'libcutefish-toolkit.so.*' -type f)
(( ${#libs[@]} )) || { echo "stock cutefish-toolkit has no libcutefish-toolkit.so.*"; exit 1; }
for l in "${libs[@]}"; do install -m644 "$built" "$l"; strip --strip-unneeded "$l"; done
v=$(awk '/^Version:/{print $2}' "$tk/root/DEBIAN/control")
sed -i "s/^Version: .*/Version: ${v}+nexiloop1/" "$tk/root/DEBIAN/control"
( cd "$tk/root" && find . -path ./DEBIAN -prune -o -type f -print0 | sort -z | xargs -0 md5sum | sed 's| \./| |' > DEBIAN/md5sums )
dpkg-deb --root-owner-group -Zzstd -b "$tk/root" "$OUT/cutefish-toolkit_${v}+nexiloop1_${DEBARCH}.deb"
rm -rf "$tk"

# ctest NAME DIR: run a build's unit tests, record the result, stop the build on a failure.
# The tests expect an ordinary account, as on a desktop: as root, files they make count as root's
# (window_debug_service_test) and xterm tries to chown its pty. So they run as the checkout's owner.
tester=$(stat -c %u "$REPO")
[ "$tester" = 0 ] && tester=1001
# dbus and the sandbox look the account up, so it needs a passwd entry.
[ "$(id -u)" = 0 ] && { getent passwd "$tester" >/dev/null || useradd -M -d "$B/home" -u "$tester" cftest; }
as_tester() {
  if [ "$(id -u)" = 0 ]; then
    setpriv --reuid="$tester" --regid="$tester" --clear-groups env HOME="$B/home" XDG_RUNTIME_DIR="$run" LANG=en_US.UTF-8 "$@"
  else
    env XDG_RUNTIME_DIR="$run" LANG=en_US.UTF-8 "$@"
  fi
}
# As on a desktop: a runtime directory at /run/user/UID (the toolkit's paths::runtimeDirectory, used
# by the Files daemon tests) and a real locale (in "C" the collator sorts bytes, not names).
run="/run/user/$tester"
run_tests() {
  mkdir -p "$B/home" "$run"; chmod 0700 "$run"; [ "$(id -u)" = 0 ] && chown "$tester:$tester" "$run"
  [ "$(id -u)" = 0 ] && chown -R "$tester:$tester" "$B"
  if ( cd "$2" && as_tester dbus-run-session -- ctest --output-on-failure -j"$(nproc)" > "$B/ctest-$1.log" 2>&1 ); then
    echo "- $1 ctest: **pass** ($(grep -o '[0-9]* tests passed.*' "$B/ctest-$1.log" || true))" >> "$summary"
  else
    echo "- $1 ctest: **FAIL**" >> "$summary"; tail -80 "$B/ctest-$1.log" | sed 's/^/    /' >> "$summary"
    # The first failures in full (their own output), then the environment they ran in.
    grep -E '\*\*\*(Failed|Timeout|Exception)|Not Run|tests passed' "$B/ctest-$1.log" || true
    ( cd "$2" && as_tester dbus-run-session -- ctest --rerun-failed --output-on-failure -j1 > "$B/rerun-$1.log" 2>&1 ) || true
    # Only the assertions that failed, with a little context, so the log is not cut short by noise.
    grep -E -B3 -A12 '(: Failure|\[  FAILED  \]|\*\*\*(Failed|Timeout)|Segmentation|Aborted|terminate called)' "$B/rerun-$1.log" \
      | grep -v 'XWM request error' | head -600 || true
    df -h / /tmp 2>&1 | head -5; ulimit -a 2>&1 | head -20; echo "XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-unset}"
    exit 1
  fi
}

# The Cutefish icon theme, which the compositor's own CI installs: the switcher and dock tests draw
# application icons from it.
cmake -S os/cutefish/icons -B "$B/icons" -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$B/icons" && cmake --install "$B/icons" >/dev/null

# 2. Compositor, with its unit tests (all of them: the two that failed before were fixed in P5).
cmake -S os/cutefish/compositor -B "$B/compositor" "${CM[@]}" -DBUILD_TESTING=ON
cmake --build "$B/compositor"
run_tests compositor "$B/compositor"

# 3. Files and Hi-Fi with their tests, and the Setup Assistant (installer tree).
for p in filemanager:os/cutefish/filemanager:ON hifi:os/nexiloop/hifi:ON installer:os/cutefish/installer:OFF; do
  IFS=: read -r name src tests <<< "$p"
  cmake -S "$src" -B "$B/$name" "${CM[@]}" -DBUILD_TESTING="$tests"
  cmake --build "$B/$name"
  [ "$tests" = ON ] && run_tests "$name" "$B/$name"
done

# 4. Packages.
BUILD="$B/compositor" TOOLKIT_BUILD="$B/toolkit" OUT="$OUT" ci/pack-compositor.sh
BUILD="$B/filemanager" OUT="$OUT" ci/pack-filemanager.sh
BUILD="$B/installer" OUT="$OUT" ci/pack-setup-assistant.sh
BUILD="$B/hifi" OUT="$OUT" ci/pack-hifi.sh
ccache -s | sed 's/^/    /' >> "$summary"
ls -l "$OUT"
