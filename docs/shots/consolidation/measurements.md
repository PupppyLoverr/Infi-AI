## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 422 MB PSS (live user's processes, less the live-only installer's 97 MB) (budget 200 MB: MISS); all userspace 593 MB; `free` used 807 MB

| MB | process |
|---:|---|
| 243 | cutefish-compos |
| 97 | cutefish-instal |
| 61 | cutefish-filema |
| 37 | cutefish-servic |
| 34 | cutefish-polkit |
| 11 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 7 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 3 | cutefish-sessio |
| 3 | cutefish-clock- |
| 3 | cutefish-calend |
| 3 | cutefish-apprun |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | nexiloop-settin |
| 2 | cutefish-dm-hel |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | at-spi-bus-laun |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | rtkit-daemon |
| 0 | mpris-proxy |

**apps**: session 1250 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1312 MB; `free` used 1540 MB

| MB | process |
|---:|---|
| 413 | cutefish-compos |
| 97 | nexiloop-termin |
| 97 | cutefish-clock |
| 70 | cutefish-system |
| 69 | cutefish-calend |
| 60 | cutefish-text-e |
| 60 | cutefish-disk-u |
| 59 | cutefish-filema |
| 56 | cupertino-setti |
| 55 | cutefish-termin |
| 49 | cutefish-servic |
| 47 | cutefish-calcul |
| 46 | cutefish-polkit |
| 12 | cutefish-mountd |
| 11 | systemd |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 7 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | systemd-journal |
| 4 | systemd-udevd |
| 4 | dbus-daemon |
| 4 | bash |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-dm-hel |
| 2 | cutefish-apprun |
| 1 | xdg-document-po |
| 1 | systemd-timesyn |

Desktop reached 7.45 s after the kernel started.

Root file system used: 76,124,160 B = 0.076 GB (decimal; budget 2.000 GB: PASS)

<details><summary>40 largest installed packages</summary>

| MB | package |
|---:|---|
| 124 | cutefish-webkit |
| 123 | libllvm19 |
| 111 | firmware-iwlwifi |
| 106 | linux-image-6.12.118+deb13-amd64 |
| 89 | firmware-amd-graphics |
| 45 | nexiloop-terminal |
| 41 | fonts-noto-core |
| 40 | mesa-libgallium |
| 36 | libicu76 |
| 30 | cupertino-settings |
| 30 | libgtk-3-common |
| 28 | firmware-intel-graphics |
| 26 | libflite1 |
| 26 | libz3-4 |
| 25 | samba-libs |
| 22 | iso-codes |
| 21 | intel-microcode |
| 20 | fonts-inter |
| 18 | firmware-realtek |
| 18 | coreutils |
| 17 | intel-media-va-driver |
| 17 | grub-common |
| 16 | libx265-215 |
| 16 | libavcodec61 |
| 16 | libcodec2-1.2 |
| 15 | libgtk-4-common |
| 15 | locales |
| 13 | libavfilter10 |
| 13 | firmware-intel-misc |
| 13 | adwaita-icon-theme |
| 12 | libc6 |
| 11 | libqt6gui6 |
| 10 | libgtk-4-1 |
| 10 | fcitx5-data |
| 10 | cutefish-toolkit |
| 10 | fonts-noto-color-emoji |
| 10 | cutefish-compositor |
| 10 | nexiloop-branding |
| 9 | udev |
| 9 | libmagic-mgc |
</details>

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexi seat0 1075 user tty2 no -
session: 2 1000 nexi - 1079 manager - no -
user: State=active
user: Sessions=2 1
libseat: seatd=unknown ok not-installed
zram-wait: 59ms dev-zram0.swap; 43ms systemd-zram-setup@zram0.service;
ps: avahi 1006 avahi-daemon: running [nexiloop.local]
ps: root 1070 /usr/bin/cutefish-dm
ps: root 1075 /usr/libexec/cutefish-dm-helper
ps: nexi 1124 /usr/bin/cutefish-session
ps: nexi 1142 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-ae0lS1/ready.json
ps: root 1155 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1188 cutefish-appruntime
ps: nexi 1189 cutefish-services
ps: nexi 1225 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1226 cutefish-polkit-agent
ps: nexi 1255 cutefish-calendar-reminders
ps: nexi 1257 cutefish-clock-alarms
ps: nexi 1259 cutefish-installer --autostart
ps: nexi 1263 /usr/bin/nexiloop-settingsd
ps: root 1355 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: The CPPC feature is supported but currently disabled by the BIOS.
journal: Please enable it if your BIOS has the CPPC option.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: Detected unsafe path transition /var/lib (owned by 1001) → /var/lib/dbus (owned by root) during canonicalization of var/lib/dbus.
journal: Detected unsafe path transition /etc (owned by 1001) → /etc/polkit-1 (owned by root) during canonicalization of etc/polkit-1.
journal: Detected unsafe path transition /var/lib (owned by 1001) → /var/lib/systemd (owned by root) during canonicalization of var/lib/systemd.
journal: Detected unsafe path transition /var/lib (owned by 1001) → /var/lib/systemd (owned by root) during canonicalization of var/lib/systemd.
journal: Detected unsafe path transition /var/lib (owned by 1001) → /var/lib/systemd (owned by root) during canonicalization of var/lib/systemd.
journal: Detected unsafe path transition /var/lib (owned by 1001) → /var/lib/systemd (owned by root) during canonicalization of var/lib/systemd.
journal: Detected unsafe path transition /var/log (owned by 1001) → /var/log/journal (owned by root) during canonicalization of var/log/journal/3e3882a4163443eea78e58225520a56d.
journal: Detected unsafe path transition /var/log (owned by 1001) → /var/log/journal (owned by root) during canonicalization of var/log/journal/3e3882a4163443eea78e58225520a56d.
journal: Detected unsafe path transition /var/log (owned by 1001) → /var/log/journal (owned by root) during canonicalization of var/log/journal/3e3882a4163443eea78e58225520a56d.
journal: Detected unsafe path transition /var/log (owned by 1001) → /var/log/journal (owned by root) during canonicalization of var/log/journal/3e3882a4163443eea78e58225520a56d/system.journal.
journal: Detected unsafe path transition /var/log (owned by 1001) → /var/log/journal (owned by root) during canonicalization of var/log/journal/3e3882a4163443eea78e58225520a56d/system.journal.
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
journal: spa.bluez5: BlueZ system service is not available
divert: diversion of /usr/share/backgrounds/cutefishos/default.jpg to /usr/share/backgrounds/cutefishos/default.jpg.cutefish by nexiloop-branding
divert: diversion of /etc/lsb-release to /etc/lsb-release.debian by nexiloop-branding
divert: diversion of /usr/bin/cutefish-compositor to /usr/bin/cutefish-compositor.cutefish by nexiloop-compositor
divert: diversion of /usr/bin/cutefish-filemanager to /usr/bin/cutefish-filemanager.cutefish by nexiloop-filemanager
divert: diversion of /usr/share/applications/cutefish-reef.desktop to /usr/share/nexiloop/macapps/cutefish-reef.desktop.diverted by nexiloop-macapps
divert: diversion of /usr/lib/os-release to /usr/lib/os-release.debian by nexiloop-branding
pkg: cupertino-settings 1.0~20261202.1
pkg: cutefish-calculator 1.0~git20261129143701.a9e2b18-1+ci20261202145712
pkg: cutefish-calendar 1.0~git20261129143701.06ea29d-1+ci20261202145712
pkg: cutefish-clock 1.0~git20261129143701.b7344db-1+ci20261202145712
pkg: cutefish-compositor 1.0~git20261202044134.13e23ea-1+ci20261202145712
pkg: cutefish-computer-use 1.0-1+nexiloop1
pkg: cutefish-computer-use-dbgsym 1.0-1+nexiloop1
pkg: cutefish-core 1.0~git20261130051624.77e8490-1+ci20261202145712
pkg: cutefish-desktop 1.0+git20261202024809.98b06e6+ci20261202145712
pkg: cutefish-disk-utility 1.0~git20261129143701.8ee5676-1+ci20261202145712
pkg: cutefish-dm 1.0~git20261129143701.36abaf4-1+ci20261202145712
pkg: cutefish-filemanager 1.0~git20261201065118.ba47a02-1+ci20261202145712
pkg: cutefish-framework 1.0~git20261129151902.c738f9b-1+ci20261202145712
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261202145712
pkg: cutefish-installer 1.0~git20261202033415.0e0d182-1+ci20261202145712
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261202145712
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261202145712
pkg: cutefish-qt-plugins 1.0~git20261101125043.8d79992-1+ci20261202145712
pkg: cutefish-reef
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261202145712
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261202145712
pkg: cutefish-terminal 1.0~git20261130051700.58a2ab6-1+ci20261202145712
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261202145712
pkg: cutefish-toolkit 1.0~git20261202041822.8c0cd54-1+ci20261202145712+nexiloop1
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261202145712
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261202145712
pkg: cutefish-webkit 2.54.2~git20261128121802.64dc904-1+ci20261128143603
pkg: nexiloop-ask 1.0~202612041456
pkg: nexiloop-branding 1.0~20261203
pkg: nexiloop-compositor 1.0~202612041456
pkg: nexiloop-filemanager 1.0~202612041456
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612041456
pkg: nexiloop-terminal 1.0~20261203
pkg: nexiloop-winapps 1.0~20261203.2
lock: Mounted run-lock.mount - Legacy Locks Directory /run/lock.
lock: input: Power Button as /devices/LNXSYSTM:00/LNXPWRBN:00/input/input4
lock: ACPI: button: Power Button [PWRF]
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started fstrim.timer - Discard unused filesystem blocks once a week.
lock: The group `powerdev' does not exist.
lock: Starting polkit.service - Authorization Manager...
lock: dbus[1008]: Unknown group "power" in message bus configuration file
lock: Watching system buttons on /dev/input/event3 (Power Button)
lock: Started polkit.service - Authorization Manager.
lock: gkr-pam: couldn't unlock the login keyring.
lock: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-nz2bQ8/Xauthority
lock: Starting power-profiles-daemon.service - Power Profiles daemon...
lock: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
lock: Started power-profiles-daemon.service - Power Profiles daemon.
lock: [system] Activating via systemd: service name='org.freedesktop.UPower' unit='upower.service' requested by ':1.24' (uid=1000 pid=1142 comm="/usr/bin/cutefish-compositor --socket cutefish-0 -")
lock: Starting upower.service - Daemon for power management...
lock: [system] Successfully activated service 'org.freedesktop.UPower'
lock: Started upower.service - Daemon for power management.
lock: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
lock: Registered Authentication Agent for unix-session:1 (system bus name :1.36 [cutefish-polkit-agent], object path /org/cutefish/PolicyKit1/AuthenticationAgent, locale en_US.UTF-8)
lock: Initial clock synchronization to Fri 2026-12-04 22:06:10.908461 UTC.
lock: uid 1000 is trying to obtain org.freedesktop.packagekit.system-sources-refresh auth (only_trusted:0)
lock: uid 1000 obtained auth for org.freedesktop.packagekit.system-sources-refresh
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started run-p4487-i4787.service - [systemd-run] /usr/bin/cupertino-settings --pane lock-screen.
lock: Started run-p4955-i5255.service - [systemd-run] /usr/bin/cutefish-clock.
lock: Started run-p5381-i5681.service - [systemd-run] /usr/bin/cutefish-clock.
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
```
</details>

