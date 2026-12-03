#!/bin/bash
# Builds nexiloopOS's Rust programs as Debian packages, inside debian:trixie:
#   nexiloop-terminal   nexiloop Terminal (Rust + zgx + Luau)
#   nexiloop-settings   Cupertino Settings + nexiloop-settingsd (its bridge to
#                       Cutefish's settings and nexiloop's look.conf)
# Usage (repository root): tools/ci/build-rust-debs.sh OUTDIR
# CARGO_HOME and the target directory stay in the repository so CI can cache
# them; a warm rebuild only relinks what changed.
set -euo pipefail
out="$(realpath -m "${1:-out/rust-debs}")"
root="$(pwd)"
mkdir -p "$out"
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential ca-certificates curl git pkg-config cmake clang libwayland-dev libxkbcommon-dev libxkbcommon-x11-dev libfontconfig-dev libdbus-1-dev libegl-dev libgl-dev dpkg-dev libvulkan-dev libx11-xcb-dev libxcb1-dev >/dev/null
git config --global --add safe.directory "*"
export RUSTUP_HOME="${RUSTUP_HOME:-$root/.rustup-home}"
export CARGO_HOME="${CARGO_HOME:-$root/.cargo-home}"
if [ ! -x "$root/.cargo-home/bin/cargo" ] && [ ! -x "$CARGO_HOME/bin/cargo" ]; then
    curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --profile minimal --default-toolchain stable --no-modify-path
fi
export PATH="$root/.cargo-home/bin:$CARGO_HOME/bin:$PATH"
rustup update -q stable >/dev/null 2>&1 || true
arch="$(dpkg --print-architecture)"
stamp() {
    git -C "$root" log -1 --format=%cd --date=format:%Y%m%d%H%M%S -- "$1" 2>/dev/null || date -u +%Y%m%d%H%M%S
}
version="1.0~git$(stamp apps/terminal)"

# --- nexiloop Terminal ---------------------------------------------------
tdir_term="${CARGO_TARGET_DIR_TERM:-${CARGO_TARGET_DIR:-$root/apps/terminal/target}}"
(cd apps/terminal && CARGO_TARGET_DIR="$tdir_term" LUAU_CXXFLAGS=-DNDEBUG cargo build --locked --release)
pkg="$(mktemp -d)/nexiloop-terminal"
install -Dm755 "$tdir_term/release/solyra-term" "$pkg/usr/bin/nexiloop-terminal"
install -Dm644 os/nexiloop/branding/icons/terminal.png "$pkg/usr/share/icons/hicolor/256x256/apps/nexiloop-terminal.png"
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

# --- System Settings (Cupertino) + bridge ----------------------------------
tdir_cup="${CARGO_TARGET_DIR_CUP:-${CARGO_TARGET_DIR:-$root/third-party/cupertino/target}}"
(cd third-party/cupertino && CARGO_TARGET_DIR="$tdir_cup" cargo build --locked --release -p cupertino-settings -p nexiloop-settingsd)
sversion="1.0~git$(stamp third-party/cupertino)"
pkg="$(mktemp -d)/nexiloop-settings"
install -Dm755 "$tdir_cup/release/cupertino-settings" "$pkg/usr/lib/nexiloop/cupertino/cupertino-settings"
install -Dm755 "$tdir_cup/release/nexiloop-settingsd" "$pkg/usr/bin/nexiloop-settingsd"
mkdir -p "$pkg/usr/share/nexiloop/cupertino"
cp -r third-party/cupertino/data/assets third-party/cupertino/data/theme "$pkg/usr/share/nexiloop/cupertino/"
install -Dm755 /dev/stdin "$pkg/usr/bin/cupertino-settings" <<'WRAPPER'
#!/bin/sh
# System Settings: Cupertino's Settings app; nexiloop-settingsd carries its
# choices to Cutefish's settings and nexiloop's look.conf.
: "${CUPERTINO_ASSET_SEARCH_PATH:=/usr/share/nexiloop/cupertino/assets/solyra:/usr/share/nexiloop/cupertino/assets/cupertino}"
: "${CUPERTINO_SPEC_DIR:=/usr/share/nexiloop/cupertino/theme}"
export CUPERTINO_ASSET_SEARCH_PATH CUPERTINO_SPEC_DIR
if [ -z "${CUPERTINO_APPEARANCE:-}" ]; then
  if gdbus call --session --dest org.cutefish.Services --object-path /org/cutefish/Services/Appearance \
       --method org.freedesktop.DBus.Properties.Get org.cutefish.Services.Appearance isDarkMode 2>/dev/null \
       | grep -q true; then
    CUPERTINO_APPEARANCE=dark
  else
    CUPERTINO_APPEARANCE=light
  fi
  export CUPERTINO_APPEARANCE
fi
if ! pgrep -u "$(id -u)" -x nexiloop-settingsd >/dev/null 2>&1; then
  nexiloop-settingsd >/dev/null 2>&1 &
fi
exec /usr/lib/nexiloop/cupertino/cupertino-settings "$@"
WRAPPER
install -Dm644 /dev/stdin "$pkg/usr/share/applications/nexiloop-settings.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=System Settings
Comment=Appearance, Desktop & Dock, Wi-Fi, Bluetooth, Sound, Displays and more
Exec=cupertino-settings
Icon=nexiloop-settings
Categories=Settings;System;
StartupWMClass=cupertino-settings
DESKTOP
install -Dm644 os/nexiloop/branding/icons/settings.png "$pkg/usr/share/icons/hicolor/256x256/apps/nexiloop-settings.png"
install -Dm644 /dev/stdin "$pkg/etc/xdg/autostart/nexiloop-settingsd.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=nexiloop settings bridge
Exec=nexiloop-settingsd
NoDisplay=true
OnlyShowIn=Cutefish;
DESKTOP
install -Dm644 third-party/cupertino/LICENSE "$pkg/usr/share/doc/nexiloop-settings/copyright"
depends="$(cd "$shl" && dpkg-shlibdeps -O "$pkg/usr/lib/nexiloop/cupertino/cupertino-settings" "$pkg/usr/bin/nexiloop-settingsd" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
mkdir -p "$pkg/DEBIAN"
cat > "$pkg/DEBIAN/control" <<CONTROL
Package: nexiloop-settings
Version: $sversion
Architecture: $arch
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: ${depends:-libc6}, libglib2.0-bin, procps
Section: x11
Priority: optional
Homepage: https://github.com/PupppyLoverr/Infi-AI
Description: nexiloopOS System Settings (Cupertino Settings)
 Cupertino's Settings app with nexiloop-settingsd, which writes its choices
 to Cutefish's settings (dock, menu bar, dark mode, accent, transparency)
 and to nexiloop's look.conf (materials), so the shell follows them live.
 Cutefish Settings stays installed as the fallback.
CONTROL
dpkg-deb --root-owner-group -Zxz --build "$pkg" "$out/nexiloop-settings_${sversion}_${arch}.deb" >/dev/null
ls -l "$out"

# --- nexiloop Notes (Markdown notepad, Rust + GPUI) ------------------------
# GPUI is the heaviest of the three and still young; when it does not build
# the terminal and Settings still ship, and the ISO simply omits the app.
tdir_notes="${CARGO_TARGET_DIR_NOTES:-${CARGO_TARGET_DIR:-$root/apps/nexiloop-notes/target}}"
if (cd apps/nexiloop-notes && CARGO_TARGET_DIR="$tdir_notes" cargo build --release); then
    nversion="1.0~git$(stamp apps/nexiloop-notes)"
    pkg="$(mktemp -d)/nexiloop-notes"
    install -Dm755 "$tdir_notes/release/nexiloop-notes" "$pkg/usr/bin/nexiloop-notes"
    install -Dm644 os/nexiloop/branding/icons/editor.png "$pkg/usr/share/icons/hicolor/256x256/apps/nexiloop-notes.png"
    install -Dm644 apps/nexiloop-notes/WELCOME.md "$pkg/usr/share/doc/nexiloop-notes/WELCOME.md"
    install -Dm644 /dev/stdin "$pkg/usr/share/applications/nexiloop-notes.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Notes
GenericName=Text Editor
Comment=Write Markdown, preview it and view images
Exec=nexiloop-notes %F
Icon=nexiloop-notes
MimeType=text/plain;text/markdown;
Categories=Utility;TextEditor;
StartupWMClass=nexiloop-notes
DESKTOP
    depends="$(cd "$shl" && dpkg-shlibdeps -O "$pkg/usr/bin/nexiloop-notes" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
    mkdir -p "$pkg/DEBIAN"
    cat > "$pkg/DEBIAN/control" <<CONTROL
Package: nexiloop-notes
Version: $nversion
Architecture: $arch
Maintainer: nexiloopOS <nexiloop@users.noreply.github.com>
Depends: ${depends:-libc6}
Recommends: fonts-inter
Section: editors
Priority: optional
Homepage: https://github.com/PupppyLoverr/Infi-AI
Description: nexiloop Notes
 A small Markdown notepad on GPUI (Rust): write the source, read the rendered
 preview, and view the images it points at. One window, no network.
CONTROL
    dpkg-deb --root-owner-group -Zxz --build "$pkg" "$out/nexiloop-notes_${nversion}_${arch}.deb" >/dev/null
else
    echo "nexiloop-notes did not build; continuing without it"
fi
