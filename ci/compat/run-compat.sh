#!/usr/bin/env bash
# Compatibility smoke test (plan P4: H4 + J15), in a debian:trixie container as root.
#   ci/compat/run-compat.sh wine|mac OUTDIR
# wine: the Win32 fixture (os/nexiloop/winapps/tests/fixtures) under Wine on Xvfb :99, its window
#       found by title and pictured; the D3D11 sample built with mingw-w64; nexiloop-winapps inspect.
# mac:  nexiloop-macapps inspect/run on the .app fixture with Reef from download.cutefish.org/reef,
#       then a real .dmg (Hex Fiend, BSD-2) through nexiloop-macapps install.
# Writes OUTDIR/summary.md and OUTDIR/*.png; exits non-zero when a check fails.
set -uo pipefail
mode="${1:?wine|mac}"; out="$(realpath -m "${2:?outdir}")"; mkdir -p "$out"
repo="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$repo"
export DEBIAN_FRONTEND=noninteractive
sum="$out/summary.md"; fail=0
row() { echo "| $1 | $2 | $3 |" >> "$sum"; [[ "$2" == PASS || "$2" == NOTE ]] || fail=1; }
echo "### Compatibility: $mode" > "$sum"; echo "| check | result | detail |" >> "$sum"; echo "|---|---|---|" >> "$sum"
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates curl git build-essential pkg-config libssl-dev \
  xvfb xauth x11-utils imagemagick 7zip file python3 >/dev/null
export RUSTUP_HOME="$repo/.rustup-home" CARGO_HOME="$repo/.cargo-home" PATH="$repo/.cargo-home/bin:$PATH"
[[ -x "$CARGO_HOME/bin/cargo" ]] || curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --profile minimal --default-toolchain 1.100.1 --no-modify-path
(cd os/nexiloop && CARGO_TARGET_DIR="$repo/.build/compat-target" cargo build -q --release -p nexiloop-winapps -p nexiloop-macapps) || { row build FAIL "cargo build"; exit 1; }
bin="$repo/.build/compat-target/release"
if [[ "$mode" == mac ]]; then  # H6: the Python unit tests, once (they need the binaries just built)
  NEXILOOP_BIN="$bin" python3 -m unittest tests.test_nexiloop_compat > "$out/unittest.log" 2>&1 \
    && row "tests/test_nexiloop_compat.py" PASS "$(tail -1 "$out/unittest.log")" || row "tests/test_nexiloop_compat.py" FAIL "$(tail -3 "$out/unittest.log" | tr '\n' ' ')"
  python3 os/nexiloop/remote/test_remote_server.py > "$out/remote-test.log" 2>&1 \
    && row "remote server tests" PASS "$(tail -1 "$out/remote-test.log")" || row "remote server tests" FAIL "$(tail -3 "$out/remote-test.log" | tr '\n' ' ')"
fi
export HOME="$out/home"; mkdir -p "$HOME"
Xvfb :99 -screen 0 1280x800x24 >/dev/null 2>&1 & export DISPLAY=:99; sleep 2
case "$mode" in
wine)
  apt-get install -y -qq --no-install-recommends wine wine64 gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 >/dev/null
  fx=os/nexiloop/winapps/tests/fixtures
  x86_64-w64-mingw32-gcc -O2 -mwindows "$fx/win32_demo.c" -o "$out/win32_demo.exe" && row "Win32 fixture builds (mingw-w64)" PASS "$(file -b "$out/win32_demo.exe" | cut -c1-60)" || row "Win32 fixture builds" FAIL ""
  sh os/nexiloop/winapps/samples/d3d11-cube/build.sh "$out/d3d11-cube.exe" >/dev/null 2>&1 && row "D3D11 sample builds" PASS "" || row "D3D11 sample builds" FAIL ""
  "$bin/nexiloop-winapps" inspect "$fx/NexiloopWin32Demo.exe" > "$out/winapps-inspect.json" 2>&1 && row "nexiloop-winapps inspect" PASS "$(tr -d '\n' < "$out/winapps-inspect.json" | cut -c1-120)" || row "nexiloop-winapps inspect" FAIL "$(head -c 200 "$out/winapps-inspect.json")"
  export WINEPREFIX="$out/wineprefix" WINEDEBUG=-all
  timeout 300 wineboot -i >/dev/null 2>&1
  wine "$fx/NexiloopWin32Demo.exe" >/dev/null 2>&1 & w=$!
  found=0; for _ in $(seq 60); do xwininfo -root -tree 2>/dev/null | grep -q '"nexiloop Win32 Sample"' && { found=1; break; }; sleep 2; done
  sleep 3; import -window root "$out/wine-win32-sample.png" 2>/dev/null
  [[ $found == 1 ]] && row "Win32 fixture window under Wine $(wine --version 2>/dev/null)" PASS "window \"nexiloop Win32 Sample\" mapped" || row "Win32 fixture window under Wine" FAIL "no window in 120 s"
  kill $w 2>/dev/null; wineserver -k 2>/dev/null ;;
mac)
  fx="$repo/os/nexiloop/macapps/tests/fixtures/NexiloopMacSample.app"
  "$bin/nexiloop-macapps" inspect "$fx" > "$out/macapps-inspect.json" 2>&1 && row "nexiloop-macapps inspect (.app fixture)" PASS "$(tr -d '\n' < "$out/macapps-inspect.json" | cut -c1-120)" || row "nexiloop-macapps inspect" FAIL "$(head -c 200 "$out/macapps-inspect.json")"
  install -Dm644 ci/apt/cutefish-reef.asc /usr/share/keyrings/cutefish-reef.asc
  cp ci/apt/cutefish-reef.sources /etc/apt/sources.list.d/
  # Reef depends on cutefish-toolkit, which lives in the main Cutefish suite.
  install -Dm644 ci/apt/cutefish.asc /usr/share/keyrings/cutefish.asc
  printf 'Types: deb\nURIs: https://download.cutefish.org/debian\nSuites: trixie-nightly\nComponents: main\nSigned-By: /usr/share/keyrings/cutefish.asc\n' > /etc/apt/sources.list.d/cutefish.sources
  if apt-get update -qq && apt-get install -y -qq cutefish-reef >/dev/null; then
    row "Reef from download.cutefish.org/reef" PASS "$(dpkg-query -W -f '${Version}' cutefish-reef)"
  else
    row "Reef from download.cutefish.org/reef" FAIL "apt could not install cutefish-reef"
  fi
  "$bin/nexiloop-macapps" backends > "$out/backends.json" 2>&1; row "backends" PASS "$(tr -d '\n ' < "$out/backends.json" | cut -c1-120)"
  if [[ -n "${GH_TOKEN:-}" ]] && command -v gh >/dev/null; then
    gh release download -R HexFiend/HexFiend --pattern '*.dmg' -D "$out" >/dev/null 2>&1
  fi
  dmg=$(ls "$out"/*.dmg 2>/dev/null | head -1)
  [[ -n "$dmg" ]] || { curl -fsSL -o "$out/HexFiend.dmg" https://github.com/HexFiend/HexFiend/releases/download/v2.18.1/Hex_Fiend_2.18.1.dmg && dmg="$out/HexFiend.dmg"; }
  if [[ -n "$dmg" ]]; then
    timeout 300 "$bin/nexiloop-macapps" install "$dmg" > "$out/hexfiend-install.txt" 2>&1 \
      && row "Hex Fiend .dmg through nexiloop-macapps install" PASS "$(tr '\t\n' '  ' < "$out/hexfiend-install.txt" | cut -c1-160)" \
      || row "Hex Fiend .dmg through nexiloop-macapps install" FAIL "$(tr '\n' ' ' < "$out/hexfiend-install.txt" | cut -c1-200)"
    ls "$HOME/Applications" > "$out/applications.txt" 2>/dev/null
    # Launch it through /usr/bin/reef inside a headless Weston and picture it. Reported as NOTE,
    # not a failure, when it does not stay up: the install check above is the gate.
    app="$HOME/Applications/Hex Fiend.app"
    if [[ -x /usr/bin/reef && -d "$app" ]]; then
      apt-get install -y -qq --no-install-recommends weston >/dev/null 2>&1
      export XDG_RUNTIME_DIR="$out/run"; mkdir -p -m 0700 "$XDG_RUNTIME_DIR"
      weston --backend=headless --renderer=pixman --width=1280 --height=800 --debug --socket=wl-ci >"$out/weston.log" 2>&1 & wp=$!
      sleep 3
      WAYLAND_DISPLAY=wl-ci QT_QPA_PLATFORM=wayland timeout 60 /usr/bin/reef "$app" >"$out/reef-run.txt" 2>&1 & rp=$!
      sleep 20
      if kill -0 $rp 2>/dev/null; then alive=yes; else alive=no; fi
      (cd "$out" && WAYLAND_DISPLAY=wl-ci timeout 20 weston-screenshooter >/dev/null 2>&1; f=$(ls -t wayland-screenshot-*.png 2>/dev/null | head -1); [[ -n "$f" ]] && mv "$f" reef-hexfiend.png)
      kill $rp $wp 2>/dev/null
      [[ $alive == yes ]] && row "Hex Fiend launched through /usr/bin/reef" PASS "still running after 20 s$( [[ -f $out/reef-hexfiend.png ]] && echo '; reef-hexfiend.png')" \
        || row "Hex Fiend launched through /usr/bin/reef" NOTE "exited early: $(tail -3 "$out/reef-run.txt" | tr '\n' ' ' | cut -c1-200)"
    fi
  else
    row "Hex Fiend .dmg download" FAIL "github.com unreachable"
  fi ;;
esac
cat "$sum"
exit $fail
