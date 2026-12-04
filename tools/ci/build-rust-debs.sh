#!/bin/bash
# Builds nexiloopOS's Rust (and other debian/-carrying) packages on Debian 13, retargeted from the
# nexiloop-debian-cutefish branch to this tree's layout: every directory under os/nexiloop, apps and
# third-party with a debian/control (os/nexiloop/build-debs.sh), i.e. nexiloop-terminal,
# cupertino-settings, nexiloop-settingsd + macapps + winapps (os/nexiloop/debian), nexiloop-branding
# and nexiloop-window-controls. Run from the repository root after ci/ci-deps.sh --rust.
#   tools/ci/build-rust-debs.sh OUTDIR [package-dir ...]
# Rust comes from rustup (Debian's is too old); CARGO_HOME, RUSTUP_HOME and the build copies with
# their target/ stay in the repository so CI caches them.
set -euo pipefail
out="$(realpath -m "${1:-out/rust-debs}")"; shift || true
root="$(pwd)"
export RUSTUP_HOME="${RUSTUP_HOME:-$root/.rustup-home}" CARGO_HOME="${CARGO_HOME:-$root/.cargo-home}"
if [ ! -x "$CARGO_HOME/bin/cargo" ]; then
  curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --profile minimal --default-toolchain 1.100.1 --no-modify-path
fi
export PATH="$CARGO_HOME/bin:$PATH"
git config --global --add safe.directory "*" 2>/dev/null || true
cargo --version
BUILD="$root/.build/pkg" OUT="$out" DPKG_BP_EXTRA=-d os/nexiloop/build-debs.sh "$@"
ls -l "$out"
