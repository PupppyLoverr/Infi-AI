## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 424 MB PSS (live user's processes, less the live-only installer's 96 MB) (budget 200 MB: MISS); all userspace 594 MB; `free` used 821 MB

| MB | process |
|---:|---|
| 249 | cutefish-compos |
| 96 | cutefish-instal |
| 58 | cutefish-filema |
| 36 | cutefish-servic |
| 33 | cutefish-polkit |
| 11 | systemd |
| 11 | packagekitd |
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

**apps**: session 1709 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1771 MB; `free` used 1960 MB

| MB | process |
|---:|---|
| 441 | cutefish-compos |
| 237 | CutefishWebProc |
| 160 | hi-fi |
| 97 | nexiloop-termin |
| 97 | cutefish-clock |
| 70 | cutefish-system |
| 68 | cutefish-calend |
| 61 | cutefish-disk-u |
| 60 | cutefish-filema |
| 57 | cutefish-text-e |
| 55 | cutefish-termin |
| 52 | cupertino-setti |
| 48 | cutefish-servic |
| 46 | cutefish-calcul |
| 45 | cutefish-polkit |
| 42 | CutefishNetwork |
| 12 | cutefish-mountd |
| 11 | systemd |
| 8 | NetworkManager |
| 7 | pipewire |
| 6 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | ModemManager |
| 5 | dbus-daemon |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | bash |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | wpa_supplicant |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-dm-hel |
| 2 | cutefish-apprun |

Desktop reached 6.36 s after the kernel started.

Root file system used: 81,711,104 B = 0.082 GB (decimal; budget 2.000 GB: PASS)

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
session: 1 1000 nexi seat0 1068 user tty2 no -
session: 2 1000 nexi - 1072 manager - no -
user: State=active
user: Sessions=2 1
libseat: seatd=unknown ok not-installed
zram-wait: 72ms dev-zram0.swap; 57ms systemd-zram-setup@zram0.service;
ps: avahi 1000 avahi-daemon: running [nexiloop.local]
ps: root 1060 /usr/bin/cutefish-dm
ps: root 1068 /usr/libexec/cutefish-dm-helper
ps: nexi 1117 /usr/bin/cutefish-session
ps: nexi 1135 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-qPPOdL/ready.json
ps: root 1147 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1180 cutefish-appruntime
ps: nexi 1181 cutefish-services
ps: nexi 1218 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1220 cutefish-polkit-agent
ps: nexi 1235 cutefish-calendar-reminders
ps: nexi 1236 cutefish-clock-alarms
ps: nexi 1240 cutefish-installer --autostart
ps: nexi 1248 /usr/bin/nexiloop-settingsd
ps: root 1351 /bin/bash /usr/local/sbin/nexiloop-probe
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
pkg: nexiloop-compositor 1.0~202612061123
pkg: nexiloop-filemanager 1.0~202612061123
pkg: nexiloop-intelligence 1.0~20261203.2
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612061123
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
lock: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-oDlt3G/Xauthority
lock: Starting power-profiles-daemon.service - Power Profiles daemon...
lock: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
lock: Started power-profiles-daemon.service - Power Profiles daemon.
lock: [system] Activating via systemd: service name='org.freedesktop.UPower' unit='upower.service' requested by ':1.24' (uid=1000 pid=1135 comm="/usr/bin/cutefish-compositor --socket cutefish-0 -")
lock: Starting upower.service - Daemon for power management...
lock: [system] Successfully activated service 'org.freedesktop.UPower'
lock: Started upower.service - Daemon for power management.
lock: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
lock: Registered Authentication Agent for unix-session:1 (system bus name :1.36 [cutefish-polkit-agent], object path /org/cutefish/PolicyKit1/AuthenticationAgent, locale en_US.UTF-8)
lock: Initial clock synchronization to Sun 2026-12-06 13:06:13.487578 UTC.
lock: uid 1000 is trying to obtain org.freedesktop.packagekit.system-sources-refresh auth (only_trusted:0)
lock: uid 1000 obtained auth for org.freedesktop.packagekit.system-sources-refresh
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started run-p5132-i5432.service - [systemd-run] /usr/bin/cupertino-settings --pane lock-screen.
lock: Started run-p5601-i5901.service - [systemd-run] /usr/bin/cutefish-clock.
lock: Started run-p5992-i6292.service - [systemd-run] /usr/bin/cutefish-clock.
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
```
</details>

**nL Intelligence**: off: 0 processes (PASS); on and idle: 4 MB PSS (budget 30 MB: PASS); after use: 5 MB; turned off again: 0 processes (PASS); package 5 MB installed

- selftest: `selftest: ok (19 capabilities, 28 canvas types)`
- status: `{ "busy": null, "context": 4096, "effort": "off", "enabled": true, "handoff": null, "harness": "", "harness_name": "", "loaded": null, "model": "", "ram_budget": 2686124032, "utilities": [ { "id": "di`
- zero-model-ask: `[canvas util-storage · Storage · live]Here's storage (live).`

**Hi-Fi memory** (five light pages from five local sites; the whole browser's PSS, as Hi-Fi reports it):

- one-active: 298 MB (live=1 processes=8 tabs=5; budget 100 MB with 1 live: MISS)
- all-live: 591 MB (live=5 processes=32 tabs=5; budget 250 MB with 5 live: MISS)

<details><summary>Hi-Fi one-active: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 146.6 | CutefishWebProc | 1 |
| 122.9 | hi-fi | 1 |
| 26.8 | CutefishNetwork | 1 |
| 0.6 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 83.7 | CutefishWebProc | `[anon]` |
| 43.2 | hi-fi | `[heap]` |
| 39.7 | hi-fi | `[anon]` |
| 27.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 14.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 13.8 | hi-fi | `/usr/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.5 | CutefishNetwork | `[anon]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 7.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.9 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 3.3 | hi-fi | `/memfd:mesa-shared (deleted)` |
| 2.7 | hi-fi | `/usr/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 2.7 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 1.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.3 | CutefishWebProc | `/memfd:WebKitSharedMemory (deleted)` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.5 | CutefishNetwork | `[heap]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
</details>

<details><summary>Hi-Fi all-live: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 447.2 | CutefishWebProc | 5 |
| 113.4 | hi-fi | 1 |
| 24.9 | CutefishNetwork | 1 |
| 2.9 | xdg-dbus-proxy | 5 |
| 2.8 | bwrap | 20 |

| MB | process | mapping |
|---:|---|---|
| 84.5 | CutefishWebProc | `[anon]` |
| 49.6 | hi-fi | `[anon]` |
| 40.1 | CutefishWebProc | `[anon]` |
| 39.8 | CutefishWebProc | `[anon]` |
| 39.5 | CutefishWebProc | `[anon]` |
| 39.4 | CutefishWebProc | `[anon]` |
| 30.1 | hi-fi | `[heap]` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.6 | CutefishNetwork | `[anon]` |
| 12.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.3 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 11.1 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 10.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 10.5 | hi-fi | `/usr/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 10.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 10.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 10.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 6.2 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 5.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 3.3 | hi-fi | `/memfd:mesa-shared (deleted)` |
| 2.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 2.2 | hi-fi | `/usr/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 1.9 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
</details>

**Notch media viewer** (5 of 5 checks pass, each read back from the player over MPRIS):

- real recording: Chopin- Nocturne op. 37 no. 1.ogg | CC0 https://upload.wikimedia.org/wikipedia/commons/6/6d/Chopin-_Nocturne_op._37_no._1.ogg?utm_source=commons.wikimedia.org&utm_campaign=imageinfo&utm_content=original
- now playing: Chopin - Nocturne g-Moll | - | 320 s | art no
- before clicks: status s "Playing", position 87s
- previous click: 25s -> 30s, Chopin - Nocturne g-Moll
- next click (one track queued): status s "Playing", Chopin - Nocturne g-Moll
- real recording: Chopin- Nocturne op. 37 no. 1.ogg | CC0 https://upload.wikimedia.org/wikipedia/commons/6/6d/Chopin-_Nocturne_op._37_no._1.ogg?utm_source=commons.wikimedia.org&utm_campaign=imageinfo&utm_content=original
- PASS: pause click -> s "Paused"
- PASS: position holds while paused: 90s -> 90s
- PASS: play click -> s "Playing"
- PASS: scrubber click at 70%: 92s -> 226s of 320 s
- PASS: scrubber click at 10%: 226s -> 25s

