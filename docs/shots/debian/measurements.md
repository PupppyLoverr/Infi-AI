## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 389 MB PSS (live user's processes, less the live-only installer's 96 MB) (budget 200 MB: MISS); all userspace 572 MB; `free` used 843 MB

| MB | process |
|---:|---|
| 211 | cutefish-compos |
| 96 | cutefish-instal |
| 60 | cutefish-filema |
| 36 | cutefish-servic |
| 34 | cutefish-polkit |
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

**apps**: session 1327 MB PSS (live user's processes, less the live-only installer's 104 MB) (budget 1024 MB: MISS); all userspace 1527 MB; `free` used 1803 MB

| MB | process |
|---:|---|
| 313 | cutefish-compos |
| 116 | cutefish-termin |
| 104 | cutefish-instal |
| 104 | cutefish-clock |
| 97 | cutefish-filema |
| 84 | cutefish-system |
| 83 | cutefish-calend |
| 83 | cupertino-setti |
| 73 | cutefish-settin |
| 71 | cutefish-disk-u |
| 66 | cutefish-text-e |
| 57 | cutefish-calcul |
| 47 | cutefish-previe |
| 34 | cutefish-servic |
| 28 | packagekitd |
| 25 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 6 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | runuser |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | bash |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |

Root file system: 3188 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1096 user tty2 no -
session: 2 1000 nexiloop - 1100 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1021 avahi-daemon: running [nexiloop.local]
ps: root 1088 /usr/bin/cutefish-dm
ps: root 1096 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1100 /usr/lib/systemd/systemd --user
ps: nexiloop 1102 (sd-pam)
ps: nexiloop 1122 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1123 /usr/bin/pipewire
ps: nexiloop 1124 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1126 /usr/bin/wireplumber
ps: nexiloop 1127 /usr/bin/pipewire-pulse
ps: nexiloop 1128 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1129 /usr/bin/mpris-proxy
ps: nexiloop 1141 /usr/bin/cutefish-session
ps: nexiloop 1163 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-Osqa4e/ready.json
ps: root 1175 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1192 cutefish-appruntime
ps: nexiloop 1193 cutefish-services
ps: nexiloop 1229 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1231 cutefish-polkit-agent
ps: nexiloop 1245 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1247 cutefish-calendar-reminders
ps: nexiloop 1249 cutefish-clock-alarms
ps: nexiloop 1253 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1255 cutefish-installer --autostart
ps: nexiloop 1256 nexiloop-settingsd
ps: root 1342 /bin/bash /usr/local/sbin/nexiloop-probe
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
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
user: Created slice session.slice - User Core Session Slice.
user: Started wireplumber.service - Multimedia Service Session Manager.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.session: Session started cutefish-filemanager PID 1229
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
user: libEGL warning: egl: failed to create dri2 screen
sys: [ 2.770311] nexiloop kernel: devtmpfs: initialized
sys: [ 6.433014] nexiloop live-config[689]: cutefish-dm keyboard-configuration policykit util-linux login.
sys: [ 6.985679] nexiloop systemd[1]: Starting systemd-logind.service - User Login Management...
sys: [ 7.115253] nexiloop systemd-logind[1027]: New seat seat0.
sys: [ 7.119275] nexiloop systemd-logind[1027]: Watching system buttons on /dev/input/event1 (Power Button)
sys: [ 7.119355] nexiloop systemd-logind[1027]: Watching system buttons on /dev/input/event0 (AT Translated Set 2 keyboard)
sys: [ 7.119538] nexiloop systemd[1]: Started systemd-logind.service - User Login Management.
sys: [ 7.409702] nexiloop systemd[1]: Started cutefish-dm.service - Cutefish Display Manager.
sys: [ 7.547205] nexiloop cutefish-dm-helper[1096]: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
sys: [ 7.557462] nexiloop systemd-logind[1027]: New session 1 of user nexiloop.
sys: [ 7.606716] nexiloop systemd-logind[1027]: New session 2 of user nexiloop.
sys: [ 7.880935] nexiloop cutefish-dm-helper[1096]: gkr-pam: couldn't unlock the login keyring.
sys: [ 7.886216] nexiloop cutefish-dm-helper[1096]: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
sys: [ 8.553284] nexiloop cutefish-compositor[1163]: cutefish.session: Seat: seat0
sys: [ 10.426144] nexiloop cutefish-compositor[1163]: cutefish.input: libinput opened on seat seat0
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261130025351.00d77d2-1
pkg: cutefish-calendar 1.0~git20261130025351.00d77d2-1
pkg: cutefish-clock 1.0~git20261130025351.00d77d2-1
pkg: cutefish-compositor 1.0~git20261130061507.a8cc67f-1
pkg: cutefish-computer-use 1.0~git20261130033056.402e802-1
pkg: cutefish-core 1.0~git20261130025351.00d77d2-1
pkg: cutefish-desktop 1.0+git20261130025126.b067dbf
pkg: cutefish-disk-utility 1.0~git20261130025351.00d77d2-1
pkg: cutefish-dm 1.0~git20261130025351.00d77d2-1
pkg: cutefish-filemanager 1.0~git20261130025351.00d77d2-1
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261130025351.00d77d2-1
pkg: cutefish-installer 1.0~git20261130031547.df6eabb-1
pkg: cutefish-plymouth-theme 1.0~git20261130032835.5e14188-1
pkg: cutefish-preview 1.0~git20261130025351.00d77d2-1
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261130025351.00d77d2-1
pkg: cutefish-system-monitor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-terminal 1.0~git20261130025351.00d77d2-1
pkg: cutefish-text-editor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261130025351.00d77d2-1
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
pkg: nexiloop-settings 1.0~git20261130033056
pkg: nexiloop-terminal 1.0~git20261129152402
pkg: nexiloop-winapps 1.0+git20261130032155.fb67297
```
</details>

### virgl

**idle**: session 231 MB PSS (live user's processes, less the live-only installer's 64 MB) (budget 200 MB: MISS); all userspace 382 MB; `free` used 689 MB

| MB | process |
|---:|---|
| 98 | cutefish-compos |
| 64 | cutefish-instal |
| 32 | cutefish-filema |
| 27 | cutefish-servic |
| 25 | cutefish-polkit |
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

**apps**: session 672 MB PSS (live user's processes, less the live-only installer's 52 MB) (budget 1024 MB: PASS); all userspace 820 MB; `free` used 1181 MB

| MB | process |
|---:|---|
| 93 | cutefish-compos |
| 63 | cutefish-termin |
| 57 | cupertino-setti |
| 52 | cutefish-instal |
| 49 | cutefish-clock |
| 49 | cutefish-calend |
| 46 | cutefish-filema |
| 43 | cutefish-system |
| 40 | cutefish-settin |
| 36 | cutefish-text-e |
| 31 | cutefish-calcul |
| 29 | cutefish-disk-u |
| 28 | packagekitd |
| 25 | cutefish-previe |
| 20 | cutefish-servic |
| 17 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 6 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | runuser |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | bash |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | wpa_supplicant |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |

Root file system: 3187 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1089 user tty2 no -
session: 2 1000 nexiloop - 1093 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1010 avahi-daemon: running [nexiloop.local]
ps: root 1081 /usr/bin/cutefish-dm
ps: root 1089 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1093 /usr/lib/systemd/systemd --user
ps: nexiloop 1095 (sd-pam)
ps: nexiloop 1115 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1116 /usr/bin/pipewire
ps: nexiloop 1118 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1119 /usr/bin/wireplumber
ps: nexiloop 1120 /usr/bin/pipewire-pulse
ps: nexiloop 1121 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1122 /usr/bin/mpris-proxy
ps: nexiloop 1136 /usr/bin/cutefish-session
ps: nexiloop 1156 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-pBwYaZ/ready.json
ps: root 1169 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1178 cutefish-appruntime
ps: nexiloop 1179 cutefish-services
ps: nexiloop 1217 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1218 cutefish-polkit-agent
ps: nexiloop 1234 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1236 cutefish-calendar-reminders
ps: nexiloop 1242 cutefish-clock-alarms
ps: nexiloop 1243 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1245 cutefish-installer --autostart
ps: nexiloop 1250 nexiloop-settingsd
ps: root 1291 /bin/bash /usr/local/sbin/nexiloop-probe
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
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
user: Created slice session.slice - User Core Session Slice.
user: Started wireplumber.service - Multimedia Service Session Manager.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.session: Session started cutefish-filemanager PID 1217
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
sys: [ 3.185577] nexiloop kernel: devtmpfs: initialized
sys: [ 6.978044] nexiloop live-config[677]: cutefish-dm keyboard-configuration policykit util-linux login.
sys: [ 7.411630] nexiloop systemd[1]: Starting systemd-logind.service - User Login Management...
sys: [ 7.560503] nexiloop systemd-logind[1016]: New seat seat0.
sys: [ 7.564262] nexiloop systemd-logind[1016]: Watching system buttons on /dev/input/event1 (Power Button)
sys: [ 7.564292] nexiloop systemd-logind[1016]: Watching system buttons on /dev/input/event0 (AT Translated Set 2 keyboard)
sys: [ 7.564512] nexiloop systemd[1]: Started systemd-logind.service - User Login Management.
sys: [ 7.864696] nexiloop systemd[1]: Started cutefish-dm.service - Cutefish Display Manager.
sys: [ 7.999565] nexiloop cutefish-dm-helper[1089]: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
sys: [ 8.009105] nexiloop systemd-logind[1016]: New session 1 of user nexiloop.
sys: [ 8.056709] nexiloop systemd-logind[1016]: New session 2 of user nexiloop.
sys: [ 8.334986] nexiloop cutefish-dm-helper[1089]: gkr-pam: couldn't unlock the login keyring.
sys: [ 8.339346] nexiloop cutefish-dm-helper[1089]: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
sys: [ 9.041588] nexiloop cutefish-compositor[1156]: cutefish.session: Seat: seat0
sys: [ 11.057465] nexiloop cutefish-compositor[1156]: cutefish.input: libinput opened on seat seat0
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261130025351.00d77d2-1
pkg: cutefish-calendar 1.0~git20261130025351.00d77d2-1
pkg: cutefish-clock 1.0~git20261130025351.00d77d2-1
pkg: cutefish-compositor 1.0~git20261130061507.a8cc67f-1
pkg: cutefish-computer-use 1.0~git20261130033056.402e802-1
pkg: cutefish-core 1.0~git20261130025351.00d77d2-1
pkg: cutefish-desktop 1.0+git20261130025126.b067dbf
pkg: cutefish-disk-utility 1.0~git20261130025351.00d77d2-1
pkg: cutefish-dm 1.0~git20261130025351.00d77d2-1
pkg: cutefish-filemanager 1.0~git20261130025351.00d77d2-1
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261130025351.00d77d2-1
pkg: cutefish-installer 1.0~git20261130031547.df6eabb-1
pkg: cutefish-plymouth-theme 1.0~git20261130032835.5e14188-1
pkg: cutefish-preview 1.0~git20261130025351.00d77d2-1
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261130025351.00d77d2-1
pkg: cutefish-system-monitor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-terminal 1.0~git20261130025351.00d77d2-1
pkg: cutefish-text-editor 1.0~git20261130025351.00d77d2-1
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261130025351.00d77d2-1
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
pkg: nexiloop-settings 1.0~git20261130033056
pkg: nexiloop-terminal 1.0~git20261129152402
pkg: nexiloop-winapps 1.0+git20261130032155.fb67297
```
</details>

