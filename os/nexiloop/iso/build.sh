#!/usr/bin/env bash
# Build the nexiloopOS Debian 13 (trixie) Live & Install ISO on amd64 or arm64.
# Uses Cutefish's live-build profile (os/cutefish/packaging/iso) with nexiloopOS
# branding, local forked .deb overrides, nexiloop-remote PWA, OpenCode MCP wiring,
# Mac/Windows app handlers, and trimmed package set (<= 2 GB budget).
# Usage: os/nexiloop/iso/build.sh [NAME] [WORKDIR] [LOCAL_DEBS_DIR]
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
arch="$(dpkg --print-architecture)"
name="${1:-nexiloopOS-1.0-debian13-${arch}}"
work="${2:-$here/work}"
debs_dir="${3:-$root/os/nexiloop/apt/debs}"

mkdir -p "$work"
# Preserve live-build's APT cache across warm CI runs.
find "$work" -mindepth 1 -maxdepth 1 ! -name cache -exec rm -rf {} +
cp -a "$root/os/cutefish/packaging/iso/." "$work/"
cp -a "$here/config/." "$work/config/"

# Drop heavy/duplicate defaults to meet the <= 2 GB ISO budget.
if [[ -f "$here/remove.list" ]]; then
  while IFS= read -r pkg; do
    [[ -z "$pkg" || "$pkg" == \#* ]] && continue
    sed -i "/^${pkg}\$/d" "$work"/config/package-lists/*.list.chroot
  done < "$here/remove.list"
fi

# Stage nexiloopOS branding, greetings, Forest scene, wallpapers, remote PWA, and tools.
inc="$work/config/includes.chroot"
install -d \
  "$inc/usr/share/nexiloop/branding" \
  "$inc/usr/share/nexiloop/skins/forest" \
  "$inc/usr/share/nexiloop/remote/www" \
  "$inc/usr/share/backgrounds/nexiloop" \
  "$inc/usr/share/plymouth/themes/nexiloop-logo" \
  "$inc/usr/local/bin" \
  "$inc/etc/skel/.config/opencode" \
  "$inc/etc/systemd/user" \
  "$inc/etc/systemd/user/default.target.wants"

install -Dm644 "$root/os/nexiloop/branding/os-release" "$inc/usr/share/nexiloop/branding/os-release"
install -Dm644 "$root/os/nexiloop/branding/greetings.json" "$inc/usr/share/nexiloop/branding/greetings.json"
install -Dm644 "$root/os/nexiloop/branding/skins/forest/scene.json" "$inc/usr/share/nexiloop/skins/forest/scene.json"
install -Dm644 "$root/os/nexiloop/branding/plymouth/nexiloop-logo.plymouth" "$inc/usr/share/plymouth/themes/nexiloop-logo/nexiloop-logo.plymouth"
install -Dm644 "$root/os/nexiloop/branding/plymouth/nexiloop-logo.script" "$inc/usr/share/plymouth/themes/nexiloop-logo/nexiloop-logo.script"
if [[ -f "$root/os/cutefish/plymouth-theme/cutefish-logo/logo.png" ]]; then
  install -Dm644 "$root/os/cutefish/plymouth-theme/cutefish-logo/logo.png" "$inc/usr/share/plymouth/themes/nexiloop-logo/logo.png"
fi

# Original nexiloopOS wallpapers (zero Apple/pearOS assets).
for wp in macos27-golden-gate-4k.jpg forest-1920x1080.png solyra-dusk-1920x1200.png cupertino-lake-4k.jpg; do
  if [[ -f "$root/assets/wallpapers/$wp" ]]; then
    install -Dm644 "$root/assets/wallpapers/$wp" "$inc/usr/share/backgrounds/nexiloop/$wp"
  fi
done

# Universal mobile/browser remote desktop companion (iPhone, iPad, Android, Windows, macOS, Linux).
install -Dm755 "$root/os/nexiloop/remote/nexiloop-remote-server" "$inc/usr/local/bin/nexiloop-remote-server"
cp -a "$root/os/nexiloop/remote/www/." "$inc/usr/share/nexiloop/remote/www/"
install -Dm644 "$root/os/nexiloop/remote/nexiloop-remote.service" "$inc/etc/systemd/user/nexiloop-remote.service"
ln -sf ../nexiloop-remote.service "$inc/etc/systemd/user/default.target.wants/nexiloop-remote.service"

# Cupertino-to-Cutefish Settings bridge daemon (Decision D6).
install -Dm644 "$root/os/nexiloop/settingsd/nexiloop-settingsd.service" "$inc/etc/systemd/user/nexiloop-settingsd.service"
ln -sf ../nexiloop-settingsd.service "$inc/etc/systemd/user/default.target.wants/nexiloop-settingsd.service"

# Mac (.dmg/.app/.pkg) and Windows (.exe/.msi) compatibility layers.
install -d "$inc/usr/share/nexiloop/macapps" "$inc/usr/share/nexiloop/winapps" "$inc/usr/local/share/applications"
install -Dm755 "$root/os/nexiloop/macapps/nexiloop-macapps" "$inc/usr/local/bin/nexiloop-macapps"
install -Dm644 "$root/os/nexiloop/macapps/catalogue.json" "$inc/usr/share/nexiloop/macapps/catalogue.json"
install -Dm755 "$root/os/nexiloop/winapps/nexiloop-winapps" "$inc/usr/local/bin/nexiloop-winapps"
install -Dm644 "$root/os/nexiloop/winapps/catalogue.json" "$inc/usr/share/nexiloop/winapps/catalogue.json"

# Decision D5: Cutefish Terminal ships as "Terminal (Basic)" via /usr/local/share/applications shadow.
if [[ -f "$root/os/cutefish/terminal/cutefish-terminal.desktop" ]]; then
  install -Dm644 "$root/os/cutefish/terminal/cutefish-terminal.desktop" "$inc/usr/local/share/applications/cutefish-terminal.desktop"
fi
install -Dm644 "$root/os/nexiloop/setup/nexiloop-setup.desktop" "$inc/usr/local/share/applications/nexiloop-setup.desktop"
install -Dm644 "$root/os/nexiloop/ask-browser/nexiloop-ask.desktop" "$inc/usr/local/share/applications/nexiloop-ask.desktop"
if [[ -f "$root/os/nexiloop/branding/icons/web-browser.svg" ]]; then
  install -Dm644 "$root/os/nexiloop/branding/icons/web-browser.svg" "$inc/usr/share/pixmaps/web-browser.svg"
  install -Dm644 "$root/os/nexiloop/branding/icons/web-browser.svg" "$inc/usr/share/icons/hicolor/scalable/apps/web-browser.svg"
fi

# Stage compiled native binaries from CI (cutefish-computer-use fork, nexiloop-settingsd,
# cupertino-settings, nexiloop-terminal [solyra-term], nexiloop-setup, nexiloop-ask).
bins_dir="${NEXILOOP_BINS_DIR:-$root/os/nexiloop/bins}"
if [[ -d "$bins_dir" ]]; then
  [ -x "$bins_dir/cutefish-computer-use" ] && install -Dm755 "$bins_dir/cutefish-computer-use" "$inc/usr/local/bin/cutefish-computer-use"
  [ -x "$bins_dir/nexiloop-settingsd" ]    && install -Dm755 "$bins_dir/nexiloop-settingsd"    "$inc/usr/local/bin/nexiloop-settingsd"
  [ -x "$bins_dir/nexiloop-setup" ]        && install -Dm755 "$bins_dir/nexiloop-setup"        "$inc/usr/local/bin/nexiloop-setup"
  [ -x "$bins_dir/nexiloop-ask" ]          && install -Dm755 "$bins_dir/nexiloop-ask"          "$inc/usr/local/bin/nexiloop-ask"

  if [ -x "$bins_dir/solyra-term" ]; then
    install -Dm755 "$bins_dir/solyra-term" "$inc/usr/local/bin/nexiloop-terminal"
    ln -sf nexiloop-terminal "$inc/usr/local/bin/solyra-term"
    cat > "$inc/usr/local/share/applications/nexiloop-terminal.desktop" <<'DT'
[Desktop Entry]
Name=Terminal
Comment=nexiloop Terminal (zgx + Luau, splits, agent sidebar, glass)
Exec=nexiloop-terminal
Icon=utilities-terminal
Type=Application
Categories=System;TerminalEmulator;
StartupWMClass=solyra-term
DT
  fi

  if [ -x "$bins_dir/cupertino-settings" ]; then
    install -Dm755 "$bins_dir/cupertino-settings" "$inc/usr/lib/nexiloop/cupertino/cupertino-settings"
    install -Dm755 "$root/os/nexiloop/settingsd/nexiloop-settings" "$inc/usr/local/bin/nexiloop-settings"
    ln -sf nexiloop-settings "$inc/usr/local/bin/solyra-settings"
    install -d "$inc/usr/share/nexiloop/cupertino/assets" "$inc/usr/share/nexiloop/cupertino/theme"
    cp -a "$root/third-party/cupertino/data/assets/." "$inc/usr/share/nexiloop/cupertino/assets/"
    cp -a "$root/third-party/cupertino/data/theme/." "$inc/usr/share/nexiloop/cupertino/theme/"
    cat > "$inc/usr/local/share/applications/nexiloop-settings.desktop" <<'DS'
[Desktop Entry]
Name=System Settings
Comment=Appearance, Desktop & Dock, Wi-Fi, Bluetooth, Sound, Displays, Mac & Windows Apps
Exec=nexiloop-settings
Icon=preferences-system
Type=Application
Categories=Settings;System;
StartupWMClass=cupertino-settings
DS
    cat > "$inc/usr/local/share/applications/cutefish-settings.desktop" <<'DCS'
[Desktop Entry]
Name=Cutefish Settings
Exec=cutefish-settings
Type=Application
NoDisplay=true
DCS
  fi
fi

# Default OpenCode MCP configuration wired to cutefish-computer-use (+ nexiloop tools).
cat > "$inc/etc/skel/.config/opencode/opencode.json" <<'OC'
{
  "$schema": "https://opencode.ai/config.json",
  "mcp": {
    "nexiloop-desktop": {
      "type": "local",
      "command": ["cutefish-computer-use"],
      "enabled": true
    }
  }
}
OC

# Stage any built local forked .deb packages into live-build's packages.chroot/.
if [[ -d "$debs_dir" ]] && compgen -G "$debs_dir/*.deb" >/dev/null; then
  mkdir -p "$work/config/packages.chroot"
  cp -a "$debs_dir"/*.deb "$work/config/packages.chroot/"
  echo "Staged $(ls -1 "$work/config/packages.chroot"/*.deb | wc -l) local nexiloop .deb packages."
fi

# Live user and hostname branding + zstd squashfs (replace live-build's default -comp xz cleanly so mksquashfs never gets conflicting -comp flags).
sed -i 's/username=cutefish hostname=cutefish/username=nexiloop hostname=nexiloop/' "$work/build.sh"
unset MKSQUASHFS_OPTIONS
if [[ -f /usr/lib/live/build/binary_rootfs ]] && grep -q -- '-comp xz' /usr/lib/live/build/binary_rootfs; then
  sed -i 's/-comp xz/-comp zstd -Xcompression-level 15/g' /usr/lib/live/build/binary_rootfs
fi

# Ensure executable permissions survive cross-OS checkouts.
chmod +x "$work/build.sh" "$work"/config/hooks/normal/*.hook.* 2>/dev/null || true
chmod +x "$inc/usr/local/sbin/nexiloop-probe" "$inc/usr/lib/live/config/"* 2>/dev/null || true

cd "$work"
bash ./build.sh "$name"
ls -lh "$name.iso"
