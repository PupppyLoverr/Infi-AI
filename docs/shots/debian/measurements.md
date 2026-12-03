## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 392 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 479 MB; `free` used 750 MB

| MB | process |
|---:|---|
| 207 | cutefish-compos |
| 62 | cutefish-filema |
| 39 | cutefish-servic |
| 37 | cutefish-polkit |
| 24 | packagekitd |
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
| 0 | cron |

**apps**: session 1053 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1119 MB; `free` used 1442 MB

| MB | process |
|---:|---|
| 273 | cutefish-compos |
| 96 | cutefish-clock |
| 69 | cutefish-system |
| 69 | cutefish-calend |
| 66 | cutefish-filema |
| 61 | cutefish-settin |
| 61 | cutefish-disk-u |
| 52 | cutefish-termin |
| 51 | cutefish-text-e |
| 48 | cutefish-servic |
| 46 | cutefish-polkit |
| 45 | cutefish-previe |
| 44 | cutefish-calcul |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | runuser |
| 6 | pipewire |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | nexiloop-settin |
| 4 | dbus-daemon |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-apprun |
| 2 | bash |
| 1 | xdg-document-po |
| 1 | systemd-timesyn |
| 1 | sh |

Root file system: 3195 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1067 user tty2 no -
session: 2 1000 nexiloop - 1071 manager - no -
ps: avahi 991 avahi-daemon: running [nexiloop.local]
ps: root 1063 /usr/bin/cutefish-dm
ps: root 1067 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1071 /usr/lib/systemd/systemd --user
ps: nexiloop 1073 (sd-pam)
ps: nexiloop 1093 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1094 /usr/bin/pipewire
ps: nexiloop 1095 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1097 /usr/bin/wireplumber
ps: nexiloop 1098 /usr/bin/pipewire-pulse
ps: nexiloop 1099 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1100 /usr/bin/mpris-proxy
ps: nexiloop 1112 /usr/bin/cutefish-session
ps: nexiloop 1134 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-XqVND0/ready.json
ps: root 1147 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1172 cutefish-appruntime
ps: nexiloop 1173 cutefish-services
ps: nexiloop 1221 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1222 cutefish-polkit-agent
ps: nexiloop 1237 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1241 cutefish-calendar-reminders
ps: nexiloop 1246 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1247 cutefish-clock-alarms
ps: nexiloop 1249 cutefish-installer --autostart
ps: nexiloop 1250 nexiloop-settingsd
ps: root 1576 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
journal: spa.bluez5: BlueZ system service is not available
pkg: cutefish-calculator 1.0~git20261130025351.00d77d2-1
pkg: cutefish-calendar 1.0~git20261130025351.00d77d2-1
pkg: cutefish-clock 1.0~git20261130025351.00d77d2-1
pkg: cutefish-compositor 1.0~git20261201073514.3038a38-1
pkg: cutefish-computer-use 1.0~git20261130033056.402e802-1
pkg: cutefish-core 1.0~git20261130025351.00d77d2-1
pkg: cutefish-desktop 1.0+git20261130025126.b067dbf
pkg: cutefish-disk-utility 1.0~git20261130025351.00d77d2-1
pkg: cutefish-dm 1.0~git20261130025351.00d77d2-1
pkg: cutefish-filemanager 1.0~git20261130112944.c50c4ab-1
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261130025351.00d77d2-1
pkg: cutefish-installer 1.0~git20261130031547.df6eabb-1
pkg: cutefish-plymouth-theme 1.0~git20261130032835.5e14188-1
pkg: cutefish-preview 1.0~git20261130025351.00d77d2-1
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261130025351.00d77d2-1
pkg: cutefish-system-monitor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-terminal 1.0~git20261130111815.5b3a89d-1
pkg: cutefish-text-editor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261130025351.00d77d2-1
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
pkg: nexiloop-notes 1.0~git20261201000410
pkg: nexiloop-settings 1.0~git20261130033056
pkg: nexiloop-terminal 1.0~git20261129152402
pkg: nexiloop-winapps 1.0+git20261130032155.fb67297
```
</details>

### virgl

No probe output (the boot did not reach the desktop).

