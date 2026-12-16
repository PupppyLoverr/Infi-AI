## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 159 MB PSS (live user's processes, less the live-only installer's 27 MB) (budget 200 MB: PASS); all userspace 261 MB; `free` used 521 MB

| MB | process |
|---:|---|
| 83 | cutefish-compos |
| 27 | cutefish-instal |
| 14 | cutefish-filema |
| 11 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 8 | cutefish-servic |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 6 | cutefish-polkit |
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

**apps**: session 1007 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1068 MB; `free` used 1217 MB

| MB | process |
|---:|---|
| 374 | CutefishWebProc |
| 211 | cutefish-compos |
| 125 | nexiloop-termin |
| 54 | hi-fi |
| 40 | CutefishNetwork |
| 26 | cupertino-setti |
| 18 | cutefish-calend |
| 13 | cutefish-system |
| 12 | cutefish-termin |
| 12 | cutefish-mountd |
| 12 | cutefish-filema |
| 12 | cutefish-clock |
| 10 | systemd |
| 10 | cutefish-disk-u |
| 9 | cutefish-text-e |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 7 | cutefish-servic |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 6 | cutefish-calcul |
| 5 | systemd-journal |
| 5 | cutefish-polkit |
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

Desktop reached 6.64 s after the kernel started.

Root file system used: 76,189,696 B = 0.076 GB (decimal; budget 2.000 GB: PASS)

<details><summary>40 largest installed packages</summary>

| MB | package |
|---:|---|
| 124 | cutefish-webkit |
| 123 | libllvm19 |
| 111 | firmware-iwlwifi |
| 106 | linux-image-6.12.121+deb13-amd64 |
| 89 | firmware-amd-graphics |
| 45 | nexiloop-terminal |
| 41 | fonts-noto-core |
| 40 | mesa-libgallium |
| 36 | libicu76 |
| 30 | cupertino-settings |
| 30 | libgtk-3-common |
| 28 | libperl5.40 |
| 28 | firmware-intel-graphics |
| 26 | libflite1 |
| 26 | libz3-4 |
| 25 | samba-libs |
| 22 | iso-codes |
| 21 | intel-microcode |
| 20 | fonts-inter |
| 19 | perl-modules-5.40 |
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
</details>

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexi seat0 1063 user tty2 no -
session: 2 1000 nexi - 1067 manager - no -
user: State=active
user: Sessions=2 1
libseat: seatd=unknown ok not-installed
zram-wait: 38ms systemd-zram-setup@zram0.service; 27ms dev-zram0.swap;
ps: avahi 995 avahi-daemon: running [nexiloop.local]
ps: root 1059 /usr/bin/cutefish-dm
ps: root 1063 /usr/libexec/cutefish-dm-helper
ps: nexi 1108 /usr/bin/cutefish-session
ps: nexi 1130 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-CZ1FjQ/ready.json
ps: root 1144 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1146 cutefish-appruntime
ps: nexi 1147 cutefish-services
ps: nexi 1203 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1205 cutefish-polkit-agent
ps: nexi 1220 cutefish-calendar-reminders
ps: nexi 1221 cutefish-clock-alarms
ps: nexi 1225 cutefish-installer --autostart
ps: nexi 1236 /usr/bin/nexiloop-settingsd
ps: root 1286 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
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
pkg: cutefish-calculator 1.0~git20261213113829.2a4ddba-1+ci20261214072821
pkg: cutefish-calendar 1.0~git20261213113823.7c409af-1+ci20261214072821
pkg: cutefish-clock 1.0~git20261213113629.4967f5c-1+ci20261214072821
pkg: cutefish-compositor 1.0~git20261216073406.7ca4003-1+ci20261216082406
pkg: cutefish-computer-use 1.0-1+nexiloop1
pkg: cutefish-computer-use-dbgsym 1.0-1+nexiloop1
pkg: cutefish-core 1.0~git20261213113830.01afce8-1+ci20261214072821
pkg: cutefish-desktop 1.0+git20261206084407.2a0515e+ci20261206084517
pkg: cutefish-disk-utility 1.0~git20261213113634.f356130-1+ci20261214072821
pkg: cutefish-dm 1.0~git20261215065627.58d16c9-1+ci20261215134537
pkg: cutefish-filemanager 1.0~git20261214052410.cbbbbb9-1+ci20261214072821
pkg: cutefish-framework 1.0~git20261213113823.a05d32d-1+ci20261214072821
pkg: cutefish-icon-theme 1.0~git20261207031358.e8cd78d-1+ci20261208060012
pkg: cutefish-installer 1.0~git20261213113836.4edd57b-1+ci20261214072821
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261206084517
pkg: cutefish-preview 1.0~git20261213113838.7146fec-1+ci20261214072821
pkg: cutefish-qt-plugins 1.0~git20261210154534.cd204c6-1+ci20261211085900
pkg: cutefish-reef
pkg: cutefish-release 1.0+git20261206084407.2a0515e+ci20261206084517
pkg: cutefish-settings 1.0~git20261215064646.06c5dc9-1+ci20261215134537
pkg: cutefish-system-monitor 1.0~git20261213113830.5088a8b-1+ci20261214072821
pkg: cutefish-terminal 1.0~git20261213113837.86a9cc8-1+ci20261214072821
pkg: cutefish-text-editor 1.0~git20261213113830.485a615-1+ci20261214072821
pkg: cutefish-toolkit 1.0~git20261214061316.f1fefb9-1+ci20261214072821+nexiloop1
pkg: cutefish-video-player 1.0~git20261213113836.31db0c3-1+ci20261214072821
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261206084517
pkg: cutefish-webkit 2.54.2~git20261207111508.8094ce5-1+ci20261207214855
pkg: nexiloop-ask 2.0
pkg: nexiloop-branding 1.0~20261203
pkg: nexiloop-compositor 1.0~202612161137
pkg: nexiloop-filemanager 1.0~202612161137
pkg: nexiloop-intelligence 1.0~20261203.2
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612161137
pkg: nexiloop-terminal 1.0~20261203
pkg: nexiloop-winapps 1.0~20261203.2
input: N: Name="VirtualPS/2 VMware VMMouse" REL=103
input: N: Name="QEMU Virtio Tablet" REL=100
lock: Mounted run-lock.mount - Legacy Locks Directory /run/lock.
lock: input: Power Button as /devices/LNXSYSTM:00/LNXPWRBN:00/input/input5
lock: ACPI: button: Power Button [PWRF]
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: The group `powerdev' does not exist.
lock: Started fstrim.timer - Discard unused filesystem blocks once a week.
lock: Starting polkit.service - Authorization Manager...
lock: dbus[997]: Unknown group "power" in message bus configuration file
lock: Watching system buttons on /dev/input/event4 (Power Button)
lock: Started polkit.service - Authorization Manager.
lock: gkr-pam: couldn't unlock the login keyring.
lock: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-gMt47k/Xauthority
lock: Starting power-profiles-daemon.service - Power Profiles daemon...
lock: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
lock: Started power-profiles-daemon.service - Power Profiles daemon.
lock: [system] Activating via systemd: service name='org.freedesktop.UPower' unit='upower.service' requested by ':1.24' (uid=1000 pid=1130 comm="/usr/bin/cutefish-compositor --socket cutefish-0 -")
lock: Starting upower.service - Daemon for power management...
lock: [system] Successfully activated service 'org.freedesktop.UPower'
lock: Started upower.service - Daemon for power management.
lock: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
lock: Registered Authentication Agent for unix-session:1 (system bus name :1.34 [cutefish-polkit-agent], object path /org/cutefish/PolicyKit1/AuthenticationAgent, locale en_US.UTF-8)
lock: Initial clock synchronization to Wed 2026-12-16 12:28:04.460589 UTC.
lock: uid 1000 is trying to obtain org.freedesktop.packagekit.system-sources-refresh auth (only_trusted:0)
lock: uid 1000 obtained auth for org.freedesktop.packagekit.system-sources-refresh
lock: /usr/lib/tmpfiles.d/legacy.conf:14: Duplicate line for path "/run/lock", ignoring.
lock: Started run-p4297-i4597.service - [systemd-run] /usr/bin/cupertino-settings --pane lock-screen.
lock: Started run-p4605-i4905.service - [systemd-run] /usr/bin/cutefish-clock.
lock: Started run-p4798-i5098.service - [systemd-run] /usr/bin/cutefish-clock.
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
```
</details>

**nL Intelligence**: off: 0 processes (PASS); on and idle: 4 MB PSS (budget 30 MB: PASS); after use: 5 MB; turned off again: 0 processes (PASS); package 5 MB installed

- selftest: `selftest: ok (19 capabilities, 28 canvas types)`
- status: `{ "busy": null, "context": 4096, "effort": "off", "enabled": true, "handoff": null, "harness": "", "harness_name": "", "loaded": null, "model": "", "ram_budget": 2956722176, "utilities": [ { "id": "di`
- zero-model-ask: `[canvas util-storage · Storage · live]Here's storage (live).`

**Hi-Fi memory** (five light pages from five local sites; the whole browser's PSS, as Hi-Fi reports it):

- one-active: 236 MB (live=1 processes=8 tabs=5 pages=shared; budget 100 MB with 1 live: MISS)
- all-live: 283 MB (live=5 processes=8 tabs=5 pages=shared; budget 250 MB with 5 live: MISS)
- all-live-site: 534 MB (live=5 processes=32 tabs=5 pages=site; for comparison, not a gate)
- all-live-arenas: 278 MB (live=5 processes=8 tabs=5 pages=shared; for comparison, not a gate)

<details><summary>Hi-Fi one-active: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 160.8 | CutefishWebProc | 1 |
| 47.5 | hi-fi | 1 |
| 26.8 | CutefishNetwork | 1 |
| 0.7 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 47.4 | CutefishWebProc | `[anon malloc arena]` |
| 32.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 27.9 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 18.5 | hi-fi | `[anon 1-64 MiB]` |
| 13.1 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 7.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 7.8 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.8 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.8 | CutefishWebProc | `[anon]` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.8 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 1.6 | hi-fi | `[heap]` |
| 1.5 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.4 | hi-fi | `[anon]` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 1.1 | hi-fi | `[anon malloc arena]` |
| 0.8 | hi-fi | `/usr/bin/hi-fi` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.5 | CutefishNetwork | `[heap]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libgnutls.so.30.40.3` |
</details>

<details><summary>Hi-Fi all-live: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 206.9 | CutefishWebProc | 1 |
| 48.0 | hi-fi | 1 |
| 26.9 | CutefishNetwork | 1 |
| 0.7 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 75.0 | CutefishWebProc | `[anon malloc arena]` |
| 32.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 31.4 | CutefishWebProc | `[anon 1-64 MiB]` |
| 28.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 18.9 | hi-fi | `[anon 1-64 MiB]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 7.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 7.8 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.9 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.2 | CutefishWebProc | `[anon]` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.8 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 1.8 | hi-fi | `[heap]` |
| 1.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 1.3 | hi-fi | `[anon]` |
| 1.1 | hi-fi | `[anon malloc arena]` |
| 0.9 | hi-fi | `/usr/bin/hi-fi` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.5 | CutefishNetwork | `[heap]` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/librav1e.so.0.7.2` |
</details>

<details><summary>Hi-Fi all-live-site: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 460.0 | CutefishWebProc | 5 |
| 43.1 | hi-fi | 1 |
| 24.8 | CutefishNetwork | 1 |
| 2.9 | xdg-dbus-proxy | 5 |
| 2.8 | bwrap | 20 |

| MB | process | mapping |
|---:|---|---|
| 47.3 | CutefishWebProc | `[anon malloc arena]` |
| 17.9 | CutefishWebProc | `[anon malloc arena]` |
| 17.8 | CutefishWebProc | `[anon malloc arena]` |
| 17.8 | CutefishWebProc | `[anon malloc arena]` |
| 17.5 | CutefishWebProc | `[anon malloc arena]` |
| 16.2 | hi-fi | `[anon 1-64 MiB]` |
| 15.4 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.5 | CutefishWebProc | `[anon 1-64 MiB]` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 13.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 12.3 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.1 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 12.1 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 11.3 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.7 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.6 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.4 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.3 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 9.2 | CutefishWebProc | `[heap]` |
| 7.7 | CutefishNetwork | `[anon 1-64 MiB]` |
| 6.1 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 5.5 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 4.5 | CutefishWebProc | `[anon]` |
</details>

<details><summary>Hi-Fi all-live-arenas: where the memory is</summary>

| MB | process | count |
|---:|---|---:|
| 200.0 | CutefishWebProc | 1 |
| 47.9 | hi-fi | 1 |
| 28.7 | CutefishNetwork | 1 |
| 0.6 | xdg-dbus-proxy | 1 |
| 0.6 | bwrap | 4 |

| MB | process | mapping |
|---:|---|---|
| 57.3 | CutefishWebProc | `[anon malloc arena]` |
| 32.5 | CutefishWebProc | `/lib/x86_64-linux-gnu/libLLVM.so.19.1` |
| 29.0 | CutefishWebProc | `/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 23.9 | CutefishWebProc | `[anon 64 MiB-1 GiB]` |
| 18.8 | hi-fi | `[anon 1-64 MiB]` |
| 18.0 | CutefishWebProc | `[anon 1-64 MiB]` |
| 9.8 | CutefishNetwork | `[anon 1-64 MiB]` |
| 9.5 | CutefishWebProc | `[heap]` |
| 7.7 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 7.4 | CutefishWebProc | `[anon]` |
| 6.8 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcutefish-webkit.so.2.54.2` |
| 6.2 | CutefishWebProc | `/lib/x86_64-linux-gnu/libgallium-25.0.7-2+deb13u1.so` |
| 4.1 | CutefishWebProc | `[anon jit]` |
| 3.8 | hi-fi | `[anon 64 MiB-1 GiB]` |
| 2.0 | CutefishWebProc | `[anon reserved]` |
| 2.0 | hi-fi | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon jit]` |
| 2.0 | CutefishNetwork | `[anon 64 MiB-1 GiB]` |
| 1.9 | hi-fi | `[heap]` |
| 1.6 | hi-fi | `[anon]` |
| 1.6 | hi-fi | `/usr/lib/x86_64-linux-gnu/libcutefish-toolkit.so.1.0` |
| 1.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcrypto.so.3` |
| 1.3 | hi-fi | `/memfd:WebKitSharedMemory (deleted)` |
| 0.9 | hi-fi | `/usr/bin/hi-fi` |
| 0.8 | hi-fi | `[anon malloc arena]` |
| 0.6 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libsqlite3.so.0.8.6` |
| 0.6 | CutefishNetwork | `[heap]` |
| 0.5 | CutefishNetwork | `[anon]` |
| 0.4 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/libcurl.so.4.8.0` |
| 0.2 | CutefishNetwork | `/usr/lib/x86_64-linux-gnu/librav1e.so.0.7.2` |
</details>

**Notch media viewer** (5 of 5 checks pass, each read back from the player over MPRIS):

- real recording: Erik Satie - gymnopedies - la 1 ere. lent et douloureux.ogg | Public domain https://upload.wikimedia.org/wikipedia/commons/9/90/Erik_Satie_-_gymnopedies_-_la_1_ere._lent_et_douloureux.ogg?utm_source=commons.wikimedia.org&utm
- now playing: Erik Satie - gymnopedies - la 1 ere. lent et douloureux | - | 183 s | art no
- before clicks: status s "Playing", position 87s
- previous click: 15s -> 20s, Erik Satie - gymnopedies - la 1 ere. lent et douloureux
- next click (one track queued): status s "Playing", Erik Satie - gymnopedies - la 1 ere. lent et douloureux
- real recording: Chopin- Nocturne op. 37 no. 1.ogg | CC0 https://upload.wikimedia.org/wikipedia/commons/6/6d/Chopin-_Nocturne_op._37_no._1.ogg?utm_source=commons.wikimedia.org&utm_campaign=imageinfo&utm_content=original
- PASS: pause click -> s "Paused"
- PASS: position holds while paused: 90s -> 90s
- PASS: play click -> s "Playing"
- PASS: scrubber click at 70%: 93s -> 130s of 183 s
- PASS: scrubber click at 10%: 130s -> 15s

