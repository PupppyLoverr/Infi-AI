#!/bin/bash
# Builds nexiloopOS's Rust programs as Debian packages, inside debian:trixie:
#   nexiloop-terminal   nexiloop Terminal (Rust + zgx + Luau)
# Usage (repository root): tools/ci/build-rust-debs.sh OUTDIR
# CARGO_HOME and the target directory stay in the repository so CI can cache
# them; a warm rebuild only relinks what changed.
set -euo pipefail
out="$(realpath -m "${1:-out/rust-debs}")"
root="$(pwd)"
mkdir -p "$out"
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential ca-certificates curl git pkg-config cmake clang \
    libwayland-dev libxkbcommon-dev libfontconfig-dev libdbus-1-dev libegl-dev libgl-dev dpkg-dev >/dev/null
export CARGO_HOME="$root/.cargo-home" RUSTUP_HOME="$root/.rustup-home"
if [ ! -x "$CARGO_HOME/bin/cargo" ]; then
    curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --profile minimal --default-toolchain stable --no-modify-path
fi
export PATH="$CARGO_HOME/bin:$PATH"
rustup update -q stable >/dev/null 2>&1 || true
arch="$(dpkg --print-architecture)"
version="1.0~git$(git -C "$root" log -1 --format=%cd --date=format:%Y%m%d%H%M%S -- apps/terminal)"

# --- nexiloop Terminal ---------------------------------------------------
(cd apps/terminal && LUAU_CXXFLAGS=-DNDEBUG cargo build --locked --release)
pkg="$(mktemp -d)/nexiloop-terminal"
install -Dm755 apps/terminal/target/release/solyra-term "$pkg/usr/bin/nexiloop-terminal"
install -Dm644 shell/qs/apps/terminal.png "$pkg/usr/share/icons/hicolor/256x256/apps/nexiloop-terminal.png"
install -Dm644 /dev/stdin "$pkg/usr/share/applications/nexiloop-terminal.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=nexiloop Terminal
GenericName=Terminal
Comment=Terminal with tabs, split panes, a command panel and agents
Exec=nexiloop-terminal
Icon=nexiloop-terminal
Categories=System;TerminalEmulator;
Keywords=shell;prompt;command;agent;
StartupWMClass=solyra-term
DESKTOP
install -Dm644 apps/terminal/LICENSE-MIT "$pkg/usr/share/doc/nexiloop-terminal/LICENSE-MIT"
# Shared-library dependencies, as dpkg-shlibdeps reads them from the binary.
shl="$(mktemp -d)"; mkdir -p "$shl/debian"
printf 'Source: nexiloop-terminal\n\nPackage: nexiloop-terminal\nArchitecture: any\n' > "$shl/debian/control"
depends="$(cd "$shl" && dpkg-shlibdeps -O "$pkg/usr/bin/nexiloop-terminal" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
mkdir -p "$pkg/DEBIAN"
cat > "$pkg/DEBIAN/control" <<CONTROL
Package: nexiloop-terminal
Version: $version
Architecture: $arch
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: ${depends:-libc6}
Recommends: fonts-noto-mono
Section: x11
Priority: optional
Homepage: https://github.com/PupppyLoverr/Infi-AI
Description: nexiloop Terminal
 nexiloopOS's terminal, on zgx (Rust, wgpu) with a Luau interface: tabs,
 split panes, a command panel and a sidebar for coding agents. It wears the
 compositor's glass through ext-background-effect-v1.
CONTROL
dpkg-deb --root-owner-group -Zxz --build "$pkg" "$out/nexiloop-terminal_${version}_${arch}.deb" >/dev/null
ls -l "$out"
