## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 415 MB PSS (live user's processes, less the live-only installer's 95 MB) (budget 200 MB: MISS); all userspace 584 MB; `free` used 808 MB

| MB | process |
|---:|---|
| 238 | cutefish-compos |
| 95 | cutefish-instal |
| 58 | cutefish-filema |
| 36 | cutefish-servic |
| 34 | cutefish-polkit |
| 11 | systemd |
| 11 | packagekitd |
| 9 | NetworkManager |
| 6 | wireplumber |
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

**apps**: session 1286 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1349 MB; `free` used 1570 MB

| MB | process |
|---:|---|
| 418 | cutefish-compos |
| 98 | nexiloop-termin |
| 96 | cutefish-clock |
| 87 | cutefish-filema |
| 70 | cutefish-system |
| 69 | cutefish-calend |
| 63 | cutefish-disk-u |
| 60 | cutefish-termin |
| 56 | cutefish-text-e |
| 55 | cupertino-setti |
| 49 | cutefish-servic |
| 47 | cutefish-calcul |
| 46 | cutefish-polkit |
| 13 | cutefish-mountd |
| 11 | systemd |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 4 | bash |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 3 | cutefish-sessio |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-dm-hel |
| 2 | cutefish-apprun |
| 1 | xdg-permission- |
| 1 | xdg-document-po |
| 1 | systemd-timesyn |

Desktop reached 7.08 s after the kernel started.

Root file system used: 76,300,288 B = 0.076 GB (decimal; budget 2.000 GB: PASS)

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
session: 1 1000 nexi seat0 1069 user tty2 no -
session: 2 1000 nexi - 1073 manager - no -
user: State=active
user: Sessions=2 1
libseat: seatd=unknown ok not-installed
zram-wait: 67ms dev-zram0.swap; 43ms systemd-zram-setup@zram0.service;
ps: avahi 1001 avahi-daemon: running [nexiloop.local]
ps: root 1065 /usr/bin/cutefish-dm
ps: root 1069 /usr/libexec/cutefish-dm-helper
ps: nexi 1112 /usr/bin/cutefish-session
ps: nexi 1136 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-zpkHqh/ready.json
ps: root 1149 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1182 cutefish-appruntime
ps: nexi 1183 cutefish-services
ps: nexi 1220 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1222 cutefish-polkit-agent
ps: nexi 1239 cutefish-calendar-reminders
ps: nexi 1248 cutefish-clock-alarms
ps: nexi 1252 cutefish-installer --autostart
ps: nexi 1259 /usr/bin/nexiloop-settingsd
ps: root 1353 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: The CPPC feature is supported but currently disabled by the BIOS.
journal: Please enable it if your BIOS has the CPPC option.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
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
pkg: cupertino-settings 1.0~20261202.1
pkg: cutefish-calculator 1.0~git20261203201656.e863c4f-1+ci20261205015224
pkg: cutefish-calendar 1.0~git20261203201659.b57b824-1+ci20261205015224
pkg: cutefish-clock 1.0~git20261203201849.9827c72-1+ci20261205015224
pkg: cutefish-compositor 1.0~git20261205011254.70e167a-1+ci20261205015224
pkg: cutefish-computer-use 1.0-1+nexiloop1
pkg: cutefish-computer-use-dbgsym 1.0-1+nexiloop1
pkg: cutefish-core 1.0~git20261203201910.701303e-1+ci20261205015224
pkg: cutefish-desktop 1.0+git20261204224728.1d20f77+ci20261205015224
pkg: cutefish-disk-utility 1.0~git20261203201929.d0f7bfe-1+ci20261205015224
pkg: cutefish-dm 1.0~git20261203201918.8236a7e-1+ci20261205015224
pkg: cutefish-filemanager 1.0~git20261205004612.3cef140-1+ci20261205015224
pkg: cutefish-framework 1.0~git20261203201920.a8890fd-1+ci20261205015224
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261205015224
pkg: cutefish-installer 1.0~git20261203201923.e4eabee-1+ci20261205015224
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261205015224
pkg: cutefish-preview 1.0~git20261203201934.74e9ea9-1+ci20261205015224
pkg: cutefish-qt-plugins 1.0~git20261101125043.8d79992-1+ci20261205015224
pkg: cutefish-reef
pkg: cutefish-release 1.0+git20261204224728.1d20f77+ci20261205015224
pkg: cutefish-settings 1.0~git20261205011413.8ae1dab-1+ci20261205015224
pkg: cutefish-system-monitor 1.0~git20261203201940.1d8f7eb-1+ci20261205015224
pkg: cutefish-terminal 1.0~git20261203103805.cb93f8d-1+ci20261205015224
pkg: cutefish-text-editor 1.0~git20261205003909.e11715d-1+ci20261205015224
pkg: cutefish-toolkit 1.0~git20261205003909.b1e01a3-1+ci20261205004442+nexiloop1
pkg: cutefish-video-player 1.0~git20261203201948.09620b8-1+ci20261205015224
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261205015224
pkg: cutefish-webkit 2.54.2~git20261128121802.64dc904-1+ci20261128143603
pkg: nexiloop-ask 1.0~202612050159
pkg: nexiloop-branding 1.0~20261203
pkg: nexiloop-compositor 1.0~202612050159
pkg: nexiloop-filemanager 1.0~202612050159
pkg: nexiloop-intelligence 1.0~20261203.2
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612050159
pkg: nexiloop-terminal 1.0~20261203
pkg: nexiloop-winapps 1.0~20261203.2
input: N: Name="VirtualPS/2 VMware VMMouse" REL=103
input: N: Name="QEMU Virtio Tablet" REL=100
lock: Mounted run-lock.mount - Legacy Locks Directory /run/lock.
lock: input: Power Button as /devices/LNXSYSTM:00/LNXPWRBN:00/input/input5
lock: ACPI: button: Power Button [PWRF]
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started fstrim.timer - Discard unused filesystem blocks once a week.
lock: The group `powerdev' does not exist.
lock: Starting polkit.service - Authorization Manager...
lock: dbus[1003]: Unknown group "power" in message bus configuration file
lock: Watching system buttons on /dev/input/event4 (Power Button)
lock: Started polkit.service - Authorization Manager.
lock: gkr-pam: couldn't unlock the login keyring.
lock: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-bC717z/Xauthority
lock: Starting power-profiles-daemon.service - Power Profiles daemon...
lock: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
lock: Started power-profiles-daemon.service - Power Profiles daemon.
lock: [system] Activating via systemd: service name='org.freedesktop.UPower' unit='upower.service' requested by ':1.24' (uid=1000 pid=1136 comm="/usr/bin/cutefish-compositor --socket cutefish-0 -")
lock: Starting upower.service - Daemon for power management...
lock: [system] Successfully activated service 'org.freedesktop.UPower'
lock: Started upower.service - Daemon for power management.
lock: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
lock: Registered Authentication Agent for unix-session:1 (system bus name :1.36 [cutefish-polkit-agent], object path /org/cutefish/PolicyKit1/AuthenticationAgent, locale en_US.UTF-8)
lock: Initial clock synchronization to Sat 2026-12-05 04:51:36.303678 UTC.
lock: uid 1000 is trying to obtain org.freedesktop.packagekit.system-sources-refresh auth (only_trusted:0)
lock: uid 1000 obtained auth for org.freedesktop.packagekit.system-sources-refresh
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started run-p4816-i5116.service - [systemd-run] /usr/bin/cupertino-settings --pane lock-screen.
lock: Started run-p5281-i5581.service - [systemd-run] /usr/bin/cutefish-clock.
lock: Started run-p5709-i6009.service - [systemd-run] /usr/bin/cutefish-clock.
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
```
</details>

**nL Intelligence**: off: 0 processes (PASS); on and idle: 4 MB PSS (budget 30 MB: PASS); after use: 5 MB; turned off again: 0 processes (PASS); package 5 MB installed

- selftest: `selftest: ok (19 capabilities, 28 canvas types)`
- status: `{ "busy": null, "context": 4096, "effort": "off", "enabled": true, "handoff": null, "harness": "", "harness_name": "", "loaded": null, "model": "", "ram_budget": 2676436992, "utilities": [ { "id": "di`
- zero-model-ask: `[canvas util-storage · Storage · live]Here's storage (live).`

