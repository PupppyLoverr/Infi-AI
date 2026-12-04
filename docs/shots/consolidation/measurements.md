## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 422 MB PSS (live user's processes, less the live-only installer's 97 MB) (budget 200 MB: MISS); all userspace 593 MB; `free` used 798 MB

| MB | process |
|---:|---|
| 244 | cutefish-compos |
| 97 | cutefish-instal |
| 60 | cutefish-filema |
| 37 | cutefish-servic |
| 34 | cutefish-polkit |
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

**apps**: session 1238 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1300 MB; `free` used 1508 MB

| MB | process |
|---:|---|
| 409 | cutefish-compos |
| 98 | nexiloop-termin |
| 96 | cutefish-clock |
| 71 | cutefish-system |
| 69 | cutefish-calend |
| 61 | cutefish-disk-u |
| 60 | cutefish-filema |
| 55 | cutefish-termin |
| 54 | cupertino-setti |
| 52 | cutefish-text-e |
| 48 | cutefish-servic |
| 46 | cutefish-polkit |
| 46 | cutefish-calcul |
| 13 | cutefish-mountd |
| 11 | systemd |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 7 | pipewire |
| 6 | wireplumber |
| 6 | udisksd |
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

Desktop reached 7.26 s after the kernel started.

Root file system used: 76,079,104 B = 0.076 GB (decimal; budget 2.000 GB: PASS)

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
zram-wait: 65ms dev-zram0.swap; 64ms systemd-zram-setup@zram0.service;
ps: avahi 1001 avahi-daemon: running [nexiloop.local]
ps: root 1065 /usr/bin/cutefish-dm
ps: root 1069 /usr/libexec/cutefish-dm-helper
ps: nexi 1114 /usr/bin/cutefish-session
ps: nexi 1136 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-mUYeoI/ready.json
ps: root 1149 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexi 1182 cutefish-appruntime
ps: nexi 1183 cutefish-services
ps: nexi 1221 cutefish-filemanager --daemon --desktop-socket 3
ps: nexi 1222 cutefish-polkit-agent
ps: nexi 1238 cutefish-calendar-reminders
ps: nexi 1242 cutefish-clock-alarms
ps: nexi 1244 cutefish-installer --autostart
ps: nexi 1250 /usr/bin/nexiloop-settingsd
ps: root 1360 /bin/bash /usr/local/sbin/nexiloop-probe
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
pkg: nexiloop-ask 1.0~202612041047
pkg: nexiloop-branding 1.0~20261203
pkg: nexiloop-compositor 1.0~202612041047
pkg: nexiloop-filemanager 1.0~202612041047
pkg: nexiloop-macapps 1.0~20261203.2
pkg: nexiloop-settingsd 1.0~20261203.2
pkg: nexiloop-setup-assistant 1.0~202612041047
pkg: nexiloop-terminal 1.0~20261203
pkg: nexiloop-winapps 1.0~20261203.2
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: Started run-p5383-i5683.service - [systemd-run] /usr/bin/cutefish-clock.
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: cutefish.compositor: Session state Locking
lock: cutefish.compositor: Session state Locked
lock: pam_unix(runuser:session): session closed for user nexi
lock: pam_unix(runuser:session): session opened for user nexi(uid=1000) by (uid=0)
lock: pam_unix(runuser:session): session closed for user nexi
```
</details>

