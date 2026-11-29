#!/bin/bash
# Build the Solyra Live ISO (archiso): releng profile + Solyra packages +
# airootfs overlay + consolidated shell, Terminal, Cupertino Finder, Geist
# fonts, 4K wallpapers, and Btrfs/Snapper disk installer (`solyra-install`).
# Usage: iso/build.sh <solyra-term binary> <out dir> [cupertino-files binary] [solyra-settings binary]
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
term=$1
out=$2
files=${3:-"$repo/third-party/cupertino/target/release/cupertino-files"}
settings=${4:-"$repo/apps/target/release/solyra-settings"}

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
prof=$work/profile

pacman -Sy --noconfirm --needed archiso >/dev/null
cp -r /usr/share/archiso/configs/releng "$prof"
# The installed system is this same image, so leave out the releng live
# medium's rescue/server tools (nexiloopOS uses none of them); keep everything
# boot, accessibility (brltty, espeakup), root's shell and the live installer need.
releng_drop="clonezilla partclone partimage fsarchiver irssi lynx mc nmap openconnect openvpn vpnc pptpclient xl2tpd ppp wvdial darkhttpd tcpdump testdisk ddrescue sequoia-sq openpgp-card-tools nbd open-iscsi nfs-utils cloud-init livecd-sounds b43-fwcutter bcachefs-tools nilfs-utils jfsutils hyperv virtualbox-guest-utils-nox kitty-terminfo rxvt-unicode-terminfo ghostty-terminfo kmscon-terminfo lftp ldns ndisc6 dnsmasq bind usbmuxd irssi wvdial"
for p in $releng_drop; do sed -i "/^${p}$/d" "$prof/packages.x86_64"; done
grep -v -e '^#' -e '^$' "$repo/iso/packages.solyra" >> "$prof/packages.x86_64"
# No docs, man pages or translations other than English in the image.
sed -i '/^\[options\]/a NoExtract = usr/share/doc/* usr/share/man/* usr/share/info/* usr/share/gtk-doc/* usr/share/help/*\nNoExtract = usr/share/locale/* !usr/share/locale/en* !usr/share/locale/locale.alias usr/share/qt6/translations/*' "$prof/pacman.conf"
cp -r "$repo/iso/airootfs/." "$prof/airootfs/"

# Keep /usr/share/solyra/packages.solyra identical to iso/packages.solyra
install -Dm644 "$repo/iso/packages.solyra" "$prof/airootfs/usr/share/solyra/packages.solyra"

# greetd owns tty1: drop releng's root autologin there.
rm -f "$prof/airootfs/etc/systemd/system/getty@tty1.service.d/autologin.conf"

# Default timezone: Australia/Melbourne (AEST/AEDT).
ln -sf /usr/share/zoneinfo/Australia/Melbourne "$prof/airootfs/etc/localtime"

# Terminal (solyra-term)
install -Dm755 "$term" "$prof/airootfs/usr/local/bin/solyra-term"
install -Dm644 /dev/stdin "$prof/airootfs/usr/share/applications/solyra-term.desktop" <<'D'
[Desktop Entry]
Name=Terminal
Comment=Solyra Terminal
Exec=solyra-term
Icon=utilities-terminal
Type=Application
Categories=System;TerminalEmulator;
StartupWMClass=solyra-term
D

# Finder (cupertino-files + solyra-files wrapper + assets/theme/DBus/desktop)
if [ -x "$files" ]; then
  install -Dm755 "$files" "$prof/airootfs/usr/lib/solyra/cupertino/cupertino-files"
  install -Dm755 "$repo/pkg/solyra-files/solyra-files" "$prof/airootfs/usr/local/bin/solyra-files"
  mkdir -p "$prof/airootfs/usr/share/solyra/cupertino/assets" "$prof/airootfs/usr/share/solyra/cupertino/theme" "$prof/airootfs/usr/share/dbus-1/services"
  cp -r "$repo/third-party/cupertino/data/assets/." "$prof/airootfs/usr/share/solyra/cupertino/assets/"
  cp -r "$repo/third-party/cupertino/data/theme/." "$prof/airootfs/usr/share/solyra/cupertino/theme/"
  install -Dm644 "$repo/third-party/cupertino/crates/cupertino-files/data/applications/cupertino-files.desktop" "$prof/airootfs/usr/share/applications/solyra-files.desktop"
  install -Dm644 "$repo/third-party/cupertino/crates/cupertino-files/data/dbus-1/services/org.cupertino.Files.FileManager1.service" "$prof/airootfs/usr/share/dbus-1/services/org.cupertino.Files.FileManager1.service"
fi

# System Settings: Cupertino's Settings app (+ nexiloop-settingsd bridge to
# the shell); the previous zgx Settings stays as Classic Settings.
csettings="$(dirname "$files")/cupertino-settings"
settingsd="$(dirname "$files")/nexiloop-settingsd"
if [ -x "$csettings" ]; then
  install -Dm755 "$csettings" "$prof/airootfs/usr/lib/solyra/cupertino/cupertino-settings"
  install -Dm755 "$repo/pkg/solyra-files/solyra-settings" "$prof/airootfs/usr/local/bin/solyra-settings"
  [ -x "$settingsd" ] && install -Dm755 "$settingsd" "$prof/airootfs/usr/local/bin/nexiloop-settingsd"
  [ -x "$(dirname "$files")/nexiloop-vpointer" ] && install -Dm755 "$(dirname "$files")/nexiloop-vpointer" "$prof/airootfs/usr/local/bin/nexiloop-vpointer"
  install -Dm644 /dev/stdin "$prof/airootfs/usr/share/applications/solyra-settings.desktop" <<'D'
[Desktop Entry]
Name=System Settings
Comment=Appearance, Desktop & Dock, Wi-Fi, Bluetooth, Sound, Displays and more
Exec=solyra-settings
Icon=preferences-system
Type=Application
Categories=Settings;System;
StartupWMClass=cupertino-settings
D
  if [ -x "$settings" ]; then
    install -Dm755 "$settings" "$prof/airootfs/usr/local/bin/solyra-settings-classic"
    install -Dm644 /dev/stdin "$prof/airootfs/usr/share/applications/solyra-settings-classic.desktop" <<'D'
[Desktop Entry]
Name=Classic Settings
Comment=The previous settings app (materials, notch, AI agents)
Exec=solyra-settings-classic
Icon=preferences-system
Type=Application
Categories=Settings;System;
StartupWMClass=solyra-settings
D
  fi
elif [ -x "$settings" ]; then
  install -Dm755 "$settings" "$prof/airootfs/usr/local/bin/solyra-settings"
  install -Dm644 /dev/stdin "$prof/airootfs/usr/share/applications/solyra-settings.desktop" <<'D'
[Desktop Entry]
Name=System Settings
Comment=Configure Solyra appearance, Dock, Control Center, Notch, and AI agents
Exec=solyra-settings
Icon=preferences-system
Type=Application
Categories=Settings;System;
StartupWMClass=solyra-settings
D
fi

# OpenCode CLI + default Solyra MCP integration (solyra-control --mcp)
oc_home="$work/oc-home"
mkdir -p "$oc_home"
if HOME="$oc_home" curl -fsSL https://opencode.ai/install | HOME="$oc_home" bash -s -- --no-modify-path >/dev/null 2>&1; then
  if [ -x "$oc_home/.opencode/bin/opencode" ]; then
    install -Dm755 "$oc_home/.opencode/bin/opencode" "$prof/airootfs/usr/local/bin/opencode"
  fi
fi
install -Dm644 /dev/stdin "$prof/airootfs/etc/skel/.config/opencode/opencode.json" <<'OC'
{
  "$schema": "https://opencode.ai/config.json",
  "mcp": {
    "solyra-control": {
      "type": "local",
      "command": ["solyra-control", "--mcp"],
      "enabled": true
    }
  }
}
OC

# Ask browser (thisisask.com) as the default browser, when a Linux build is found.
if python3 "$repo/tools/vm/fetch-ask.py" "$work/ask" >/dev/null 2>&1; then
  ask_file=$(python3 -c "import json;d=json.load(open('$work/ask/ask.json'));print((d.get('found') or {}).get('file',''))")
  ask_kind=$(python3 -c "import json;d=json.load(open('$work/ask/ask.json'));print((d.get('found') or {}).get('kind',''))")
  if [ "$ask_kind" = appimage ] && [ -f "$work/ask/$ask_file" ]; then
    install -Dm755 "$work/ask/$ask_file" "$prof/airootfs/opt/ask/Ask.AppImage"
    printf '#!/bin/sh\nAPPIMAGE_EXTRACT_AND_RUN=1 exec /opt/ask/Ask.AppImage "$@"\n' | install -Dm755 /dev/stdin "$prof/airootfs/usr/local/bin/ask"
    printf '[Desktop Entry]\nName=Ask\nComment=Ask web browser\nExec=ask %%u\nIcon=web-browser\nType=Application\nCategories=Network;WebBrowser;\nMimeType=text/html;x-scheme-handler/http;x-scheme-handler/https;\nStartupWMClass=ask\n' | install -Dm644 /dev/stdin "$prof/airootfs/usr/share/applications/ask.desktop"
    printf '[Default Applications]\ntext/html=ask.desktop\nx-scheme-handler/http=ask.desktop\nx-scheme-handler/https=ask.desktop\n' | install -Dm644 /dev/stdin "$prof/airootfs/etc/xdg/mimeapps.list"
  fi
  install -Dm644 "$work/ask/ask.json" "$out/ask.json" 2>/dev/null || true
fi

# First-run Setup's root helper (nexiloop-setup-apply, from crates/solyra-setup-core).
sa="$repo/crates/solyra-setup-core/target/release/solyra-setup-apply"
[ -x "$sa" ] || (cd "$repo/crates/solyra-setup-core" && cargo build --release >/dev/null)
install -Dm755 "$sa" "$prof/airootfs/usr/local/bin/nexiloop-setup-apply"

# Traffic-light window buttons for GTK 3/4 apps
for v in gtk-3.0 gtk-4.0; do
  install -Dm644 "$repo/assets/gtk/$v/gtk.css" "$prof/airootfs/etc/skel/.config/$v/gtk.css"
  install -Dm644 "$repo/assets/gtk/$v/settings.ini" "$prof/airootfs/etc/skel/.config/$v/settings.ini"
done
printf 'user-db:user\nsystem-db:local\n' | install -Dm644 /dev/stdin "$prof/airootfs/etc/dconf/profile/user"
install -Dm644 /dev/stdin "$prof/airootfs/etc/dconf/db/local.d/00-nexiloop" <<'DC'
[org/gnome/desktop/wm/preferences]
button-layout='close,minimize,maximize:'
[org/gnome/desktop/interface]
font-name='Inter 10'
color-scheme='prefer-dark'
DC

# Geist typography & fontconfig
mkdir -p "$prof/airootfs/usr/share/fonts/TTF" "$prof/airootfs/etc/fonts/conf.d"
cp "$repo"/assets/fonts/geist/Geist*.ttf "$prof/airootfs/usr/share/fonts/TTF/"
cp "$repo/assets/fonts/60-solyra-geist.conf" "$prof/airootfs/etc/fonts/conf.d/60-solyra-geist.conf"

# Shell, Hyprland 0.57 Lua config, 4K wallpapers, and seeded XDG user dirs
mkdir -p "$prof/airootfs/etc/skel/.config/quickshell" \
  "$prof/airootfs/etc/skel/.config/hypr" \
  "$prof/airootfs/etc/skel/.config/solyra" \
  "$prof/airootfs/usr/share/backgrounds/solyra" \
  "$prof/airootfs/etc/skel/Desktop" \
  "$prof/airootfs/etc/skel/Documents" \
  "$prof/airootfs/etc/skel/Downloads" \
  "$prof/airootfs/etc/skel/Pictures" \
  "$prof/airootfs/etc/skel/Music" \
  "$prof/airootfs/etc/skel/Videos"
cp -r "$repo/shell/qs/." "$prof/airootfs/etc/skel/.config/quickshell/"
cp "$repo/shell/hypr/hyprland.lua" "$prof/airootfs/etc/skel/.config/hypr/hyprland.lua"
cp "$repo"/assets/wallpapers/*-4k.jpg "$repo/assets/wallpapers/galaxy-1920x1080.png" "$repo/assets/wallpapers/solyra-dusk-1920x1200.png" "$prof/airootfs/usr/share/backgrounds/solyra/"
cp "$repo/assets/wallpapers/macos27-golden-gate-4k.jpg" "$prof/airootfs/etc/skel/.config/solyra/wallpaper.jpg"
cp "$repo/assets/wallpapers/solyra-dusk-1920x1200.png" "$prof/airootfs/etc/skel/.config/solyra/wallpaper.png"
: > "$prof/airootfs/etc/skel/.config/solyra/hypr-local.lua"

# Branding & file permissions
# shellcheck disable=SC2016
sed -i 's/^iso_name=.*/iso_name="nexiloopOS"/; s/^iso_label=.*/iso_label="NEXILOOP_$(date --date="@${SOURCE_DATE_EPOCH:-$(date +%s)}" +%Y%m)"/; s/^iso_publisher=.*/iso_publisher="nexiloopOS"/; s/^iso_application=.*/iso_application="nexiloopOS Live"/' "$prof/profiledef.sh"
# Name the system nexiloopOS.
install -Dm644 /dev/stdin "$prof/airootfs/usr/share/nexiloop/os-release" <<'OSR'
NAME="nexiloopOS"
PRETTY_NAME="nexiloopOS"
ID=nexiloop
ID_LIKE=arch
BUILD_ID=rolling
ANSI_COLOR="38;2;245;245;247"
HOME_URL="https://github.com/PupppyLoverr/Infi-AI"
LOGO=nexiloop
OSR
# The filesystem package owns /etc/os-release; point it at ours at boot.
printf 'L+ /etc/os-release - - - - /usr/share/nexiloop/os-release\n' | install -Dm644 /dev/stdin "$prof/airootfs/etc/tmpfiles.d/nexiloop-os-release.conf"
install -Dm644 "$repo/assets/brand/nl-logo.svg" "$prof/airootfs/usr/share/pixmaps/nexiloop.svg"
for s in 16 24 32 48 64 128 256 512; do install -Dm644 "$repo/assets/brand/nl-icon-$s.png" "$prof/airootfs/usr/share/icons/hicolor/${s}x${s}/apps/nexiloop.png"; done
printf 'nexiloop\n' > "$prof/airootfs/etc/hostname"
grep -q 'solyra-install' "$prof/profiledef.sh" || sed -i 's|^file_permissions=(|file_permissions=(\n  ["/usr/local/bin/solyra-install"]="0:0:755"\n  ["/usr/local/bin/solyra-live-session"]="0:0:755"\n  ["/usr/local/bin/solyra-app"]="0:0:755"\n  ["/usr/local/bin/solyra-control"]="0:0:755"\n  ["/usr/local/bin/solyra-files"]="0:0:755"\n  ["/usr/lib/solyra/cupertino/cupertino-files"]="0:0:755"\n  ["/usr/local/bin/solyra-term"]="0:0:755"|' "$prof/profiledef.sh"
if [ -x "$prof/airootfs/usr/local/bin/solyra-settings" ]; then
  sed -i 's|^file_permissions=(|file_permissions=(\n  ["/usr/local/bin/solyra-settings"]="0:0:755"|' "$prof/profiledef.sh"
fi
if [ -x "$prof/airootfs/usr/local/bin/opencode" ]; then
  sed -i 's|^file_permissions=(|file_permissions=(\n  ["/usr/local/bin/opencode"]="0:0:755"|' "$prof/profiledef.sh"
fi

mkarchiso -v -w "$work/w" -o "$out" "$prof" 2>&1 | tail -20
ls -lh "$out"
