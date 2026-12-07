#!/usr/bin/env bash
# Prepares a clean Debian 13 (debian:trixie container or runner) to build the forks and the Rust
# packages: the Cutefish APT suites, every Build-Depends of the Cutefish packaging, the libraries the
# nexiloop forks add, and (with --rust) rustup. Runs as root or with sudo. Used by .github/workflows.
set -Eeuo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
S=(); (( EUID == 0 )) || S=(sudo)
export DEBIAN_FRONTEND=noninteractive
"${S[@]}" apt-get update -qq
"${S[@]}" apt-get install -y -qq --no-install-recommends ca-certificates curl gnupg git >/dev/null
"${S[@]}" install -Dm644 "$here/apt/cutefish.asc" /etc/apt/keyrings/cutefish.asc
"${S[@]}" install -Dm644 "$here/apt/cutefish-reef.asc" /usr/share/keyrings/cutefish-reef.asc
echo 'deb [signed-by=/etc/apt/keyrings/cutefish.asc] https://download.cutefish.org/debian trixie-nightly main' | "${S[@]}" tee /etc/apt/sources.list.d/cutefish.list >/dev/null
"${S[@]}" apt-get update -qq
pk="$here/../os/cutefish/packaging/debian"
ours=("$here/../os/nexiloop/debian/control" "$here/../apps/terminal/debian/control" "$here/../third-party/cupertino/debian/control" "$here/../os/nexiloop/branding/debian/control" "$here/../os/nexiloop/window-controls/debian/control" "$here/../apps/nexiloop-notes/debian/control")
deps=$(for c in "$pk"/*/debian/control "${ours[@]}"; do [ -f "$c" ] || continue
  awk '/^Build-Depends:/{f=1;sub(/^Build-Depends:/,"")} f&&/^[A-Z][A-Za-z-]*:/&&!/^Build-Depends:/{f=0} f' "$c"
done | tr ',' '\n' | sed 's/([^)]*)//g; s/\[[^]]*\]//g; s/<[^>]*>//g; s/|.*//' | awk '{print $1}' | grep -v '^$' | grep -vE '^(cutefish|cargo$|rustc$|rustup$|debhelper-compat$)' | sort -u)
avail=$(apt-cache pkgnames | sort -u)
deps=$(comm -12 <(echo "$deps" | tr ' ' '\n' | sort -u) <(echo "$avail"))
"${S[@]}" apt-get install -y -qq --no-install-recommends \
  build-essential cmake ninja-build pkg-config clang lld rsync ccache python3 python3-pil file \
  debhelper devscripts dpkg-dev fakeroot zstd xz-utils \
  cutefish-toolkit cutefish-framework cutefish-ghostty-vt-dev cutefish-webkit cutefish-compositor \
  libdbus-1-dev libxkbcommon-dev libwayland-dev wayland-protocols libfontconfig-dev libfreetype-dev \
  libudev-dev libinput-dev libpipewire-0.3-dev libclang-dev libasound2-dev libpulse-dev libseat-dev \
  libgbm-dev libssl-dev libwebp-dev libtiff-dev libheif-dev libjxl-dev libdrm-dev libegl-dev libgles-dev \
  libsystemd-dev libicu-dev libpng-dev libexpat1-dev libharfbuzz-dev libpam0g-dev \
  libweston-14-dev libseccomp-dev libcairo2-dev weston xvfb xauth dbus dbus-x11 libgtest-dev libgmock-dev locales tzdata \
  gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 attr \
  xwayland sound-theme-freedesktop python3-gi gir1.2-gtk-3.0 gtk-3-examples adwaita-icon-theme \
  fonts-inter fonts-dejavu-core fonts-noto-cjk fonts-noto-color-emoji cutefish-icon-theme \
  $deps >/dev/null
if [[ "${1:-}" == --rust ]] && ! command -v cargo >/dev/null; then
  curl -sSf https://sh.rustup.rs | sh -s -- -y -q --profile minimal --default-toolchain 1.100.1
fi
echo "deps ready"
