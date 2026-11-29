#!/bin/bash
# Install Solyra OS desktop (Hyprland 0.57 + Quickshell + Cupertino Finder +
# Solyra Terminal + solyra-app + solyra-control) onto an existing Arch Linux machine.
# Safe & idempotent: backs up existing ~/.config/{hypr,quickshell,solyra} first.
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
if ! command -v pacman >/dev/null 2>&1; then
  echo "Error: tools/install-solyra.sh requires Arch Linux (pacman). On Windows/macOS, flash the solyra-iso artifact to USB instead." >&2
  exit 1
fi

echo "==> Installing Arch packages from iso/packages.solyra..."
mapfile -t pkgs < <(grep -v -e '^#' -e '^$' -e '^archinstall$' "$repo/iso/packages.solyra")
sudo pacman -Sy --noconfirm --needed base-devel rust git pkgconf cmake clang "${pkgs[@]}"

echo "==> Building solyra-term (release, LUAU_CXXFLAGS=-DNDEBUG)..."
(cd "$repo/apps/terminal" && LUAU_CXXFLAGS="-DNDEBUG" cargo build --locked --release)

echo "==> Building Cupertino Finder (cupertino-files --features app)..."
(cd "$repo/third-party/cupertino" && cargo build --locked --release -p cupertino-files --features app)

echo "==> Installing Solyra packages via makepkg (reusing built binaries)..."
for p in solyra-term solyra-files solyra-shell; do
  (cd "$repo/pkg/$p" && SOLYRA_REPO="$repo" SOLYRA_PREBUILT=1 makepkg -f --nodeps --nocheck --noconfirm)
done
sudo pacman -U --noconfirm "$repo"/pkg/*/*.pkg.tar.zst

echo "==> Installing udev rule and enabling services..."
sudo install -Dm644 "$repo/iso/airootfs/etc/udev/rules.d/80-uinput-solyra.rules" /etc/udev/rules.d/80-uinput-solyra.rules
sudo udevadm control --reload-rules && sudo udevadm trigger --name-match=uinput 2>/dev/null || true
sudo usermod -aG input,video "$USER" 2>/dev/null || true
sudo systemctl enable --now NetworkManager bluetooth upower power-profiles-daemon 2>/dev/null || true

echo "==> Configuring ~/.config/{hypr,quickshell,solyra} and XDG directories..."
stamp=$(date +%Y%m%d-%H%M%S)
for d in "$HOME/.config/hypr" "$HOME/.config/quickshell" "$HOME/.config/solyra"; do
  if [ -d "$d" ] && [ ! -e "${d}.bak-${stamp}" ]; then
    cp -a "$d" "${d}.bak-${stamp}"
  fi
done
mkdir -p "$HOME/.config/hypr" "$HOME/.config/quickshell" "$HOME/.config/solyra" \
  "$HOME/Desktop" "$HOME/Documents" "$HOME/Downloads" "$HOME/Pictures" "$HOME/Music" "$HOME/Videos"
cp -r "$repo/shell/qs/." "$HOME/.config/quickshell/"
cp "$repo/shell/hypr/hyprland.lua" "$HOME/.config/hypr/hyprland.lua"
cp "$repo/assets/wallpapers/macos27-golden-gate-4k.jpg" "$HOME/.config/solyra/wallpaper.jpg"
cp "$repo/assets/wallpapers/solyra-dusk-1920x1200.png" "$HOME/.config/solyra/wallpaper.png"
[ -f "$HOME/.config/solyra/hypr-local.lua" ] || : > "$HOME/.config/solyra/hypr-local.lua"
xdg-user-dirs-update 2>/dev/null || true
fc-cache -f /usr/share/fonts/TTF >/dev/null 2>&1 || true

echo ""
echo "Solyra OS desktop installed! Log out and start Hyprland (start-hyprland), or reboot."
