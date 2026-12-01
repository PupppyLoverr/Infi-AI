#!/usr/bin/env bash
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
OUT="$REPO/os/nexiloop/packaging/out/debian"
VERSION="1.0-1"
WORK="$REPO/os/nexiloop/packaging/out/nexiloop-apps"
mkdir -p "$OUT"
rm -rf "$WORK"
mkdir -p "$WORK/pkg/DEBIAN" "$WORK/pkg/usr/bin" "$WORK/pkg/usr/share/applications" "$WORK/pkg/usr/lib/systemd/system/multi-user.target.wants" "$WORK/pkg/usr/lib/systemd/user" "$WORK/pkg/usr/lib/systemd/user/graphical-session.target.wants" "$WORK/pkg/usr/share/doc/nexiloop-apps"
missing=0
for b in solyra-settings solyra-browse solyra-setup solyra-setup-apply; do
  if [[ -x "$REPO/apps/target/release/$b" ]]; then install -m0755 "$REPO/apps/target/release/$b" "$WORK/pkg/usr/bin/"; else echo "missing $b"; missing=1; fi
done
if [[ -x "$REPO/apps/terminal/target/release/solyra-term" ]]; then install -m0755 "$REPO/apps/terminal/target/release/solyra-term" "$WORK/pkg/usr/bin/"; else echo missing solyra-term; missing=1; fi
[[ $missing == 0 ]]
ln -s solyra-term "$WORK/pkg/usr/bin/nexiloop-terminal"
ln -s solyra-settings "$WORK/pkg/usr/bin/nexiloop-settings"
ln -s solyra-browse "$WORK/pkg/usr/bin/nexiloop-ask"
ln -s solyra-setup "$WORK/pkg/usr/bin/nexiloop-setup"
cat > "$WORK/pkg/usr/share/applications/nexiloop-terminal.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=nexiloop Terminal
Comment=Terminal with panes, command panel and agent mode
Exec=nexiloop-terminal
Icon=utilities-terminal
Categories=System;TerminalEmulator;
Keywords=terminal;shell;
DESKTOP
cat > "$WORK/pkg/usr/share/applications/nexiloop-settings.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Settings
Comment=Appearance, desktop, sound, network and default apps
Exec=nexiloop-settings
Icon=preferences-system
Categories=Settings;
DESKTOP
cat > "$WORK/pkg/usr/share/applications/nexiloop-ask.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Ask
Comment=Ask browser and lightweight web client
Exec=nexiloop-ask
Icon=web-browser
Categories=Network;WebBrowser;
DESKTOP
cat > "$WORK/pkg/usr/share/applications/nexiloop-setup.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Setup Assistant
Comment=First-run account and desktop setup
Exec=nexiloop-setup
Icon=preferences-system
Categories=Settings;
NoDisplay=true
DESKTOP
install -m0644 "$REPO/base/systemd/solyra-setup-apply.service" "$WORK/pkg/usr/lib/systemd/system/nexiloop-setup-apply.service"
sed -i 's/solyra-setup-apply/solyra-setup-apply/g' "$WORK/pkg/usr/lib/systemd/system/nexiloop-setup-apply.service"
install -m0644 "$REPO/base/systemd/solyra-setup-apply.path" "$WORK/pkg/usr/lib/systemd/system/nexiloop-setup-apply.path"
sed -i 's/solyra-setup-apply/solyra-setup-apply/g; s/solyra-setup-apply.service/nexiloop-setup-apply.service/g' "$WORK/pkg/usr/lib/systemd/system/nexiloop-setup-apply.path"
ln -s ../nexiloop-setup-apply.path "$WORK/pkg/usr/lib/systemd/system/multi-user.target.wants/nexiloop-setup-apply.path"
cat > "$WORK/pkg/usr/lib/systemd/user/nexiloop-setup.service" <<'SERVICE'
[Unit]
Description=nexiloopOS first-boot Setup Assistant
ConditionPathExists=!/var/lib/solyra/setup-done
After=graphical-session.target

[Service]
Type=oneshot
ExecStart=/usr/bin/nexiloop-setup

[Install]
WantedBy=graphical-session.target
SERVICE
ln -s ../nexiloop-setup.service "$WORK/pkg/usr/lib/systemd/user/graphical-session.target.wants/nexiloop-setup.service"
cat > "$WORK/pkg/DEBIAN/control" <<CONTROL
Package: nexiloop-apps
Version: $VERSION
Section: utils
Priority: optional
Architecture: amd64
Maintainer: nexiloopOS contributors <hello.woozlit@gmail.com>
Depends: libwebkit2gtk-4.1-0, libgtk-3-0, libxkbcommon0, libwayland-client0, libegl1, libvulkan1
Description: nexiloopOS Rust applications
 Installs the nexiloop Terminal, Settings, Ask browser and Setup Assistant,
 together with the unprivileged first-boot setup helper.
CONTROL
cat > "$WORK/pkg/usr/share/doc/nexiloop-apps/changelog" <<'CHANGELOG'
nexiloop-apps (1.0-1) unstable; urgency=medium

  * Initial Rust application package.

 -- nexiloopOS contributors <hello.woozlit@gmail.com>  Tue, 01 Dec 2026 00:00:00 +0000
CHANGELOG
gzip -9n "$WORK/pkg/usr/share/doc/nexiloop-apps/changelog"
find "$WORK/pkg" -type d -exec chmod 0755 {} \;
dpkg-deb --root-owner-group --build "$WORK/pkg" "$OUT/nexiloop-apps_${VERSION}_amd64.deb"
echo "$OUT/nexiloop-apps_${VERSION}_amd64.deb"
