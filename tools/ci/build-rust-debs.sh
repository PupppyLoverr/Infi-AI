#!/usr/bin/env bash
# Builds the Rust and data packages (os/nexiloop, os/nexiloop/branding, apps/terminal,
# third-party/cupertino, apps/nexiloop-notes when present) in a debian:trixie container
# (debs.yml, job "rust"). The toolchain and target directories live in the checkout so the
# workflow can cache them: .cargo-home, .rustup-home, .rust-build/target-<package>.
#   tools/ci/build-rust-debs.sh OUTDIR [package-dir ...]
set -Eeuo pipefail
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$(mkdir -p "${1:?OUTDIR}" && cd "$1" && pwd)"; shift
cd "$REPO"
tools/ci/ci-apt.sh build-essential debhelper dpkg-dev fakeroot pkg-config clang python3 python3-pil \
  libdbus-1-dev libxkbcommon-dev libwayland-dev libudev-dev libfontconfig-dev libfreetype-dev \
  libwebkit2gtk-4.1-dev libgtk-3-dev libvulkan-dev libxkbcommon-x11-dev libxcb1-dev gcc-mingw-w64-x86-64 file

export CARGO_HOME="$REPO/.cargo-home" RUSTUP_HOME="$REPO/.rustup-home"
mkdir -p "$CARGO_HOME"; ln -sfn "$CARGO_HOME" "$HOME/.cargo"
if ! "$CARGO_HOME/bin/rustup" default 1.100.1 >/dev/null 2>&1; then
  curl -sSf https://sh.rustup.rs | sh -s -- -y --no-modify-path --profile minimal --default-toolchain 1.100.1
fi
export PATH="$CARGO_HOME/bin:$PATH"
rustc --version

if (( $# == 0 )); then
  mapfile -t dirs < <(find os/nexiloop apps third-party -maxdepth 3 -path '*/debian/control' 2>/dev/null \
    | xargs -n1 dirname | xargs -n1 dirname | sort)
else
  dirs=("$@")
fi
OPTIONAL="nexiloop-notes remote"
OPTOUT="$(dirname "$OUT")/optional-debs"; mkdir -p "$OPTOUT"
summary="$REPO/out/rust-test-summary.md"; mkdir -p "$(dirname "$summary")"
echo "### Rust packages ($(dpkg --print-architecture))" > "$summary"
B="$REPO/.rust-build"
for d in "${dirs[@]}"; do
  name=$(echo "$d" | tr '/' '-')
  echo "== $d"
  rm -rf "$B/src-$name"; mkdir -p "$B/src-$name"
  rsync -a --exclude target --exclude .git "$d/" "$B/src-$name/src/"
  # -d: the toolchain comes from rustup, not the cargo package the control file allows.
  if ( cd "$B/src-$name/src" && CARGO_TARGET_DIR="$B/target-$name" dpkg-buildpackage -d -us -uc -b > "$B/src-$name/build.log" 2>&1 ); then
    echo "- $d: **pass** ($(grep -ho 'test result: ok. [0-9]* passed' "$B/src-$name/build.log" | awk '{s+=$4} END {print s+0}') tests)" >> "$summary"
  else
    echo "- $d: **FAIL**" >> "$summary"; tail -80 "$B/src-$name/build.log"; exit 1
  fi
  # Optional components (offered after setup, not on the image) go to a folder of their own,
  # under a fixed name, for the nexiloop-optional release.
  if [[ " $OPTIONAL " == *" $(basename "$d") "* ]]; then
    for deb in "$B/src-$name"/*.deb; do
      cp "$deb" "$OPTOUT/$(dpkg-deb -f "$deb" Package)_$(dpkg-deb -f "$deb" Architecture).deb"
    done
  else
    cp "$B/src-$name"/*.deb "$OUT/"
  fi
done

# cutefish-computer-use (the agents' desktop tools, island and Agent Desktop included): its
# debian/ lives in os/cutefish/packaging and it builds offline against Debian's librust-*-dev.
if (( $# == 0 )); then
  ctl=os/cutefish/packaging/debian/cutefish-computer-use/debian/control
  mapfile -t rustdeps < <(sed -n '/^Build-Depends:/,/^[A-Z]/p' "$ctl" | grep -o 'librust-[a-z0-9-]*-dev' | sort -u)
  tools/ci/ci-apt.sh "${rustdeps[@]}"
  S="$B/src-cutefish-computer-use/src"; rm -rf "$S"; mkdir -p "$S"
  rsync -a --exclude target --exclude Cargo.lock os/cutefish/computer-use/ "$S/"
  cp -a "$(dirname "$ctl")" "$S/debian"
  if ( cd "$S" && CARGO_TARGET_DIR="$B/target-computer-use" dpkg-buildpackage -d -us -uc -b > "$S/../build.log" 2>&1 ); then
    echo "- os/cutefish/computer-use: **pass** ($(grep -ho 'test result: ok. [0-9]* passed' "$S/../build.log" | awk '{s+=$4} END {print s+0}') tests)" >> "$summary"
  else
    echo "- os/cutefish/computer-use: **FAIL**" >> "$summary"; tail -80 "$S/../build.log"; exit 1
  fi
  cp "$B/src-cutefish-computer-use"/*.deb "$OUT/"
fi
ls -l "$OUT"
