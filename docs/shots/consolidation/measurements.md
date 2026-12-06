## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 363 MB PSS (live user's processes, less the live-only installer's 28 MB) (budget 200 MB: MISS); all userspace 466 MB; `free` used 682 MB

| MB | process |
|---:|---|
| 288 | cutefish-compos |
| 28 | cutefish-instal |
| 14 | cutefish-filema |
| 11 | systemd |
| 11 | packagekitd |
| 9 | NetworkManager |
| 8 | cutefish-servic |
| 7 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 6 | cutefish-polkit |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 3 | dbus-daemon |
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

**apps**: session 1250 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1312 MB; `free` used 1452 MB

| MB | process |
|---:|---|
| 446 | cutefish-compos |
| 357 | CutefishWebProc |
| 110 | nexiloop-termin |
| 66 | cupertino-setti |
| 54 | hi-fi |
| 39 | CutefishNetwork |
| 18 | cutefish-calend |
| 13 | cutefish-clock |
| 12 | cutefish-termin |
| 12 | cutefish-system |
| 12 | cutefish-mountd |
| 12 | cutefish-filema |
| 11 | systemd |
| 10 | cutefish-disk-u |
| 9 | cutefish-text-e |
| 8 | NetworkManager |
| 7 | cutefish-servic |
| 6 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | cutefish-polkit |
| 5 | cutefish-calcul |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 4 | bash |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | wpa_supplicant |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-dm-hel |

Desktop reached 7.25 s after the kernel started.

Root file system used: 80,613,376 B = 0.081 GB (decimal; budget 2.000 GB: PASS)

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
zram-wait: 92ms dev-zram0.swap; 62ms systemd-zram-setup@zram0.service;
ps: avahi 1000 avahi-daemon: running [nexiloop.local]
ps: root 1065 /usr/bin/cutefish-dm
ps: root 1069 /usr/libexec/cutefish-dm-helper
ps: nexi 1116 /usr/bin/cutefish-session
ps: nexi 1136 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-NwyEAF/ready.json
ps: root 1148 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1181 cutefish-appruntime
ps: nexi 1182 cutefish-services
ps: nexi 1218 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1220 cutefish-polkit-agent
ps: nexi 1243 cutefish-calendar-reminders
ps: nexi 1244 cutefish-clock-alarms
ps: nexi 1246 cutefish-installer --autostart
ps: nexi 1257 /usr/bin/nexiloop-settingsd
ps: root 1303 /bin/bash /usr/local/sbin/nexiloop-probe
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
pkg: cutefish-calculator 1.0~git20261203201656.e863c4f-1+ci20261206084517
pkg: cutefish-calendar 1.0~git20261203201659.b57b824-1+ci20261206084517
pkg: cutefish-clock 1.0~git20261206025246.52549a9-1+ci20261206084517
pkg: cutefish-compositor 1.0~git20261204140646.0c964ce-1+ci20261206084517
pkg: cutefish-computer-use 1.0-1+nexiloop1
pkg: cutefish-computer-use-dbgsym 1.0-1+nexiloop1
pkg: cutefish-core 1.0~git20261203201910.701303e-1+ci20261206084517
pkg: cutefish-desktop 1.0+git20261206084407.2a0515e+ci20261206084517
pkg: cutefish-disk-utility 1.0~git20261203201929.d0f7bfe-1+ci20261206084517
pkg: cutefish-dm 1.0~git20261203201918.8236a7e-1+ci20261206084517
pkg: cutefish-filemanager 1.0~git20261205004612.3cef140-1+ci20261206084517
pkg: cutefish-framework 1.0~git20261203201920.a8890fd-1+ci20261206084517
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261206084517
pkg: cutefish-installer 1.0~git20261206082110.00da985-1+ci20261206084517
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261206084517
pkg: cutefish-preview 1.0~git20261206024837.d2e9a35-1+ci20261206084517
pkg: cutefish-qt-plugins 1.0~git20261101125043.8d79992-1+ci20261206084517
pkg: cutefish-reef
pkg: cutefish-release 1.0+git20261206084407.2a0515e+ci20261206084517
pkg: cutefish-settings 1.0~git20261205011413.8ae1dab-1+ci20261206084517
pkg: cutefish-system-monitor 1.0~git20261203201940.1d8f7eb-1+ci20261206084517
pkg: cutefish-terminal 1.0~git20261203103805.cb93f8d-1+ci20261206084517
pkg: cutefish-text-editor 1.0~git20261205003909.e11715d-1+ci20261206084517
pkg: cutefish-toolkit 1.0~git20261205003909.b1e01a3-1+ci20261206084517+nexiloop1
pkg: cutefish-video-player 1.0~git20261203201948.09620b8-1+ci20261206084517
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261206084517
pkg: cutefish-webkit 2.54.2~git20261128121802.64dc904-1+ci20261206084517
pkg: nexiloop-ask 2.0
pkg: nexiloop-branding 1.0~20261203
pkg: nexiloop-compositor 1.0~202612061401
pkg: nexiloop-filemanager 1.0~202612061401
pkg: nexiloop-intelligence 1.0~20261203.2
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612061401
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
lock: dbus[1002]: Unknown group "power" in message bus configuration file
lock: Watching system buttons on /dev/input/event4 (Power Button)
lock: Started polkit.service - Authorization Manager.
lock: gkr-pam: couldn't unlock the login keyring.
lock: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-mmm5Dy/Xauthority
lock: Starting power-profiles-daemon.service - Power Profiles daemon...
lock: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
lock: Started power-profiles-daemon.service - Power Profiles daemon.
lock: [system] Activating via systemd: service name='org.freedesktop.UPower' unit='upower.service' requested by ':1.24' (uid=1000 pid=1136 comm="/usr/bin/cutefish-compositor --socket cutefish-0 -")
lock: Starting upower.service - Daemon for power management...
lock: [system] Successfully activated service 'org.freedesktop.UPower'
lock: Started upower.service - Daemon for power management.
lock: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
lock: Registered Authentication Agent for unix-session:1 (system bus name :1.36 [cutefish-polkit-agent], object path /org/cutefish/PolicyKit1/AuthenticationAgent, locale en_US.UTF-8)
lock: Initial clock synchronization to Sun 2026-12-06 14:31:12.716625 UTC.
lock: uid 1000 is trying to obtain org.freedesktop.packagekit.system-sources-refresh auth (only_trusted:0)
lock: uid 1000 obtained auth for org.freedesktop.packagekit.system-sources-refresh
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started run-p4650-i4950.service - [systemd-run] /usr/bin/cupertino-settings --pane lock-screen.
lock: Started run-p5087-i5387.service - [systemd-run] /usr/bin/cutefish-clock.
lock: Started run-p5286-i5586.service - [systemd-run] /usr/bin/cutefish-clock.
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
```
</details>

**nL Intelligence**: off: 0 processes (PASS); on and idle: 4 MB PSS (budget 30 MB: PASS); after use: 5 MB; turned off again: 0 processes (PASS); package 5 MB installed

- selftest: `selftest: ok (19 capabilities, 28 canvas types)`
- status: `{ "busy": null, "context": 4096, "effort": "off", "enabled": true, "handoff": null, "harness": "", "harness_name": "", "loaded": null, "model": "", "ram_budget": 2742108160, "utilities": [ { "id": "di`
- zero-model-ask: `[canvas util-storage · Storage · live]Here's storage (live).`

**Hi-Fi memory** (five light pages from five local sites; the whole browser's PSS, as Hi-Fi reports it):

- one-active: 234 MB (live=1 processes=8 tabs=5 pages=shared; budget 100 MB with 1 live: MISS)
- all-live: 265 MB (live=5 processes=8 tabs=5 pages=shared; budget 250 MB with 5 live: MISS)
- all-live-site: 532 MB (live=5 processes=32 tabs=5 pages=site; for comparison, not a gate)
- all-live-arenas: 269 MB (live=5 processes=8 tabs=5 pages=shared; for comparison, not a gate)

<details><summary>Hi-Fi one-active: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 158.4 | CutefishWebProc | 1 |
| 47.6 | hi-fi | 1 |
| 26.8 | CutefishNetwork | 1 |
| 0.6 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 45.3 | CutefishWebProc | `[anon malloc arena]` |
| 27.6 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 25.0 | CutefishWebProc | `[anon 1-64 MiB]` |
| 23.3 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 18.3 | hi-fi | `[anon 1-64 MiB]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 7.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 7.8 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.9 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 4.6 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.9 | CutefishWebProc | `[anon]` |
| 3.8 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.0 | hi-fi | `[anon]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 1.6 | hi-fi | `[heap]` |
| 1.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 0.9 | hi-fi | `[anon malloc arena]` |
| 0.9 | hi-fi | `/usr/bin/hi-fi` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.5 | CutefishNetwork | `[heap]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/librav1e.so.0.7.2` |
</details>

<details><summary>Hi-Fi all-live: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 189.3 | CutefishWebProc | 1 |
| 47.9 | hi-fi | 1 |
| 26.9 | CutefishNetwork | 1 |
| 0.6 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 77.5 | CutefishWebProc | `[anon malloc arena]` |
| 29.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 23.3 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 21.3 | CutefishWebProc | `[anon 1-64 MiB]` |
| 19.2 | hi-fi | `[anon 1-64 MiB]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 7.7 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.9 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 4.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.2 | CutefishWebProc | `[anon]` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 3.8 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 1.8 | hi-fi | `[heap]` |
| 1.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.4 | hi-fi | `[anon]` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 0.8 | hi-fi | `/usr/bin/hi-fi` |
| 0.8 | hi-fi | `[anon malloc arena]` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.5 | CutefishNetwork | `[heap]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libgnutls.so.30.40.3` |
</details>

<details><summary>Hi-Fi all-live-site: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 455.2 | CutefishWebProc | 5 |
| 46.3 | hi-fi | 1 |
| 24.6 | CutefishNetwork | 1 |
| 3.0 | xdg-dbus-proxy | 5 |
| 2.8 | bwrap | 20 |

| MB | process | mapping |
|---:|---|---|
| 47.2 | CutefishWebProc | `[anon malloc arena]` |
| 18.7 | hi-fi | `[anon 1-64 MiB]` |
| 18.2 | CutefishWebProc | `[anon malloc arena]` |
| 17.8 | CutefishWebProc | `[anon malloc arena]` |
| 17.5 | CutefishWebProc | `[anon malloc arena]` |
| 17.5 | CutefishWebProc | `[anon malloc arena]` |
| 15.4 | CutefishWebProc | `[anon 1-64 MiB]` |
| 14.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 14.0 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.1 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.1 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.6 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 11.3 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.7 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.4 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.4 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 6.2 | CutefishNetwork | `[anon 1-64 MiB]` |
| 6.2 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 5.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 4.6 | CutefishWebProc | `[anon]` |
</details>

<details><summary>Hi-Fi all-live-arenas: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 193.3 | CutefishWebProc | 1 |
| 47.7 | hi-fi | 1 |
| 26.7 | CutefishNetwork | 1 |
| 0.7 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 71.8 | CutefishWebProc | `[anon malloc arena]` |
| 29.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 29.1 | CutefishWebProc | `[anon 1-64 MiB]` |
| 23.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 18.9 | hi-fi | `[anon 1-64 MiB]` |
| 9.5 | CutefishWebProc | `[heap]` |
| 7.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 7.7 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.8 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 5.3 | CutefishWebProc | `[anon]` |
| 4.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.8 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.2 | hi-fi | `[heap]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 1.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 1.3 | hi-fi | `[anon]` |
| 0.9 | hi-fi | `/usr/bin/hi-fi` |
| 0.6 | CutefishNetwork | `[heap]` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/librav1e.so.0.7.2` |
</details>

**Notch media viewer** (5 of 5 checks pass, each read back from the player over MPRIS):

- real recording: Chopin- Nocturne op. 37 no. 1.ogg | CC0 https://upload.wikimedia.org/wikipedia/commons/6/6d/Chopin-_Nocturne_op._37_no._1.ogg?utm_source=commons.wikimedia.org&utm_campaign=imageinfo&utm_content=original
- now playing: Chopin - Nocturne g-Moll | - | 320 s | art no
- before clicks: status s "Playing", position 88s
- previous click: 25s -> 30s, Chopin - Nocturne g-Moll
- next click (one track queued): status s "Playing", Chopin - Nocturne g-Moll
- real recording: Chopin- Nocturne op. 37 no. 1.ogg | CC0 https://upload.wikimedia.org/wikipedia/commons/6/6d/Chopin-_Nocturne_op._37_no._1.ogg?utm_source=commons.wikimedia.org&utm_campaign=imageinfo&utm_content=original
- PASS: pause click -> s "Paused"
- PASS: position holds while paused: 90s -> 90s
- PASS: play click -> s "Playing"
- PASS: scrubber click at 70%: 93s -> 226s of 320 s
- PASS: scrubber click at 10%: 226s -> 25s

