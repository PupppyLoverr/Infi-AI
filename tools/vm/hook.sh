#!/bin/bash
# Root-side per-boot hook & watchdog for CI runs (applies runtime config without
# invalidating the cached base.qcow2 image).
# CRITICAL: install hyprland.lua & hypr-local.lua FIRST (no network calls before
# this!) so autologin on tty1 never races ahead of config placement.
H=http://10.0.2.2:8088
up() { [ -f "$1" ] && curl -fsS -T "$1" "$H/$2" >/dev/null 2>&1; }

U=/home/solyra
ln -sf /usr/share/zoneinfo/Australia/Melbourne /etc/localtime

# 1. Place Hyprland 0.57 Lua config, scenario hook, wallpaper, fonts, and Finder immediately
install -Dm644 -o solyra -g solyra /opt/solyra/hypr/hyprland.lua $U/.config/hypr/hyprland.lua
printf 'hl.on("hyprland.start", function() hl.exec_cmd("bash /opt/solyra/scenario.sh > /tmp/scenario.log 2>&1") end)\n' > $U/.config/solyra/hypr-local.lua
chown solyra:solyra $U/.config/solyra/hypr-local.lua
echo '[ "$(tty)" = /dev/tty1 ] && exec $(command -v start-hyprland || echo Hyprland) > /tmp/hypr.log 2>&1' > $U/.bash_profile
chown solyra:solyra $U/.bash_profile

[ -f /opt/solyra/wallpaper.jpg ] && install -Dm644 -o solyra -g solyra /opt/solyra/wallpaper.jpg $U/.config/solyra/wallpaper.jpg
[ -d /opt/solyra/wallpapers ] && { mkdir -p /usr/share/backgrounds/solyra; cp /opt/solyra/wallpapers/* /usr/share/backgrounds/solyra/; }
[ -d /opt/solyra/fonts ] && { mkdir -p /usr/share/fonts/TTF /etc/fonts/conf.d; cp /opt/solyra/fonts/Geist*.ttf /usr/share/fonts/TTF/; cp /opt/solyra/fonts/60-solyra-geist.conf /etc/fonts/conf.d/; }
[ -f /opt/solyra/lib/cupertino/cupertino-settings ] && install -Dm755 /opt/solyra/lib/cupertino/cupertino-settings /usr/lib/solyra/cupertino/cupertino-settings
[ -f /opt/solyra/lib/cupertino/cupertino-files ] && {
  install -Dm755 /opt/solyra/lib/cupertino/cupertino-files /usr/lib/solyra/cupertino/cupertino-files
  mkdir -p /usr/share/solyra/cupertino/assets /usr/share/solyra/cupertino/theme /usr/share/dbus-1/services
  cp -r /opt/solyra/share/cupertino/assets/. /usr/share/solyra/cupertino/assets/
  cp -r /opt/solyra/share/cupertino/theme/. /usr/share/solyra/cupertino/theme/
  [ -f /opt/solyra/share/dbus-1/services/org.cupertino.Files.FileManager1.service ] && cp /opt/solyra/share/dbus-1/services/org.cupertino.Files.FileManager1.service /usr/share/dbus-1/services/
}

# 2. Seed full XDG user directories and OpenCode MCP config so Finder and OpenCode work out of the box
mkdir -p $U/Desktop $U/Documents $U/Downloads $U/Pictures $U/Music $U/Videos $U/.config $U/.config/opencode
[ -f /opt/solyra/opencode.json ] && install -Dm644 -o solyra -g solyra /opt/solyra/opencode.json $U/.config/opencode/opencode.json
cat > $U/.config/user-dirs.dirs <<'XDG'
XDG_DESKTOP_DIR="$HOME/Desktop"
XDG_DOWNLOAD_DIR="$HOME/Downloads"
XDG_DOCUMENTS_DIR="$HOME/Documents"
XDG_MUSIC_DIR="$HOME/Music"
XDG_PICTURES_DIR="$HOME/Pictures"
XDG_VIDEOS_DIR="$HOME/Videos"
XDG
chown -R solyra:solyra $U/Desktop $U/Documents $U/Downloads $U/Pictures $U/Music $U/Videos $U/.config/user-dirs.dirs

# 3. Install uinput udev rule for solyra-control pointer injection
if [ -f /opt/solyra/udev/80-uinput-solyra.rules ]; then
  install -Dm644 /opt/solyra/udev/80-uinput-solyra.rules /etc/udev/rules.d/80-uinput-solyra.rules
  modprobe uinput 2>/dev/null || true
  udevadm control --reload-rules 2>/dev/null || true
  udevadm trigger --name-match=uinput 2>/dev/null || true
fi

fc-cache /usr/share/fonts/TTF >/dev/null 2>&1 || true
[ -d /opt/solyra/skins ] && { mkdir -p /usr/share/solyra/skins; cp -r /opt/solyra/skins/. /usr/share/solyra/skins/; }

# 4. Install lightweight ydotool in the background (never blocks tty1 Hyprland boot!)
(
  if ! command -v ydotool >/dev/null 2>&1; then
    pacman -Sy --noconfirm --needed ydotool >/dev/null 2>&1 || true
  fi
  # Agent Desktop input (virtual keyboard/pointer inside the nested session).
  pacman -S --noconfirm --needed wtype wlrctl >/dev/null 2>&1 || true
  if command -v ydotoold >/dev/null 2>&1; then
    input_gid=$(getent group input | cut -d: -f3 || echo 0)
    systemd-run --unit=solyra-ydotoold --no-block ydotoold --socket-path=/run/ydotoold.socket --socket-perm=0660 --socket-own="0:${input_gid}" >/dev/null 2>&1 || true
  fi
) &

Hyprland --verify-config -c $U/.config/hypr/hyprland.lua > /tmp/hypr-verify.txt 2>&1
up /tmp/hypr-verify.txt hypr-verify.txt
{
  echo "=== Hyprland --version"; Hyprland --version 2>&1 | head -5
  echo "=== Hyprland --help"; Hyprland --help 2>&1 | head -40
} > /tmp/hypr-info.txt 2>&1
up /tmp/hypr-info.txt hypr-info.txt

sleep 150
if [ ! -f /tmp/01-desktop-idle-notch.png ]; then
  echo "=== solyra hook: no session after 150 s ==="
  ls -la /tmp
  tail -60 /tmp/hypr.log 2>/dev/null
  journalctl -b --no-pager -p warning | tail -60 > /tmp/journal.txt; cat /tmp/journal.txt
  ls -la /dev/dri 2>&1
  up /tmp/hypr.log log-hypr.log; up /tmp/qs.log log-qs.log; up /tmp/journal.txt journal.txt
  for f in /home/solyra/.local/share/hyprland/hyprland.log /run/user/*/hypr/*/hyprland.log; do up "$f" hyprland-full.log; done
  up $U/.config/hypr/hyprland.lua generated-hyprland.lua
  sync; poweroff
fi
# Hard stop: never run past 14 minutes.
sleep 690; [ -f /tmp/solyra-done ] || { up /tmp/qs.log log-qs.log; up /tmp/hypr.log log-hypr.log; up /tmp/scenario.log log-scenario.log; up /tmp/assertions.txt assertions.txt; sync; poweroff; }
