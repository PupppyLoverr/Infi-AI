## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 391 MB PSS (live user's processes, less the live-only installer's 97 MB) (budget 200 MB: MISS); all userspace 574 MB; `free` used 837 MB

| MB | process |
|---:|---|
| 214 | cutefish-compos |
| 97 | cutefish-instal |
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

**apps**: session 1421 MB PSS (live user's processes, less the live-only installer's 99 MB) (budget 1024 MB: MISS); all userspace 1617 MB; `free` used 1890 MB

| MB | process |
|---:|---|
| 331 | cutefish-compos |
| 118 | cutefish-filema |
| 116 | cutefish-termin |
| 103 | cutefish-clock |
| 99 | cutefish-instal |
| 83 | cutefish-system |
| 82 | cutefish-calend |
| 79 | cupertino-setti |
| 73 | nexiloop-notes |
| 73 | cutefish-settin |
| 71 | cutefish-disk-u |
| 65 | cutefish-text-e |
| 56 | cutefish-calcul |
| 47 | cutefish-previe |
| 28 | packagekitd |
| 27 | cutefish-servic |
| 25 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 7 | runuser |
| 6 | xdg-desktop-por |
| 6 | wireplumber |
| 6 | udisksd |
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
| 2 | nexiloop-probe |

Root file system: 3201 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1082 user tty2 no -
session: 2 1000 nexiloop - 1086 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1006 avahi-daemon: running [nexiloop.local]
ps: root 1078 /usr/bin/cutefish-dm
ps: root 1082 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1086 /usr/lib/systemd/systemd --user
ps: nexiloop 1088 (sd-pam)
ps: nexiloop 1110 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1111 /usr/bin/pipewire
ps: nexiloop 1112 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1114 /usr/bin/wireplumber
ps: nexiloop 1115 /usr/bin/pipewire-pulse
ps: nexiloop 1116 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1117 /usr/bin/mpris-proxy
ps: nexiloop 1128 /usr/bin/cutefish-session
ps: nexiloop 1151 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-IErhYJ/ready.json
ps: root 1163 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1180 cutefish-appruntime
ps: nexiloop 1181 cutefish-services
ps: nexiloop 1217 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1218 cutefish-polkit-agent
ps: nexiloop 1236 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1238 cutefish-calendar-reminders
ps: nexiloop 1240 cutefish-clock-alarms
ps: nexiloop 1243 cutefish-installer --autostart
ps: nexiloop 1245 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1247 nexiloop-settingsd
ps: root 1329 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: The CPPC feature is supported but currently disabled by the BIOS.
journal: Please enable it if your BIOS has the CPPC option.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: /usr/lib/systemd/user-environment-generators/60-nexiloop-software-qt failed with exit status 1, ignoring.
journal: gkr-pam: couldn't unlock the login keyring.
journal: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
journal: spa.bluez5: BlueZ system service is not available
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
user: /usr/lib/systemd/user-environment-generators/60-nexiloop-software-qt failed with exit status 1, ignoring.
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
sys: [ 2.774449] nexiloop kernel: devtmpfs: initialized
sys: [ 6.678182] nexiloop live-config[672]: cutefish-dm keyboard-configuration policykit util-linux login.
sys: [ 6.734246] nexiloop systemd[1]: Starting systemd-logind.service - User Login Management...
sys: [ 6.858427] nexiloop systemd-logind[1012]: New seat seat0.
sys: [ 6.860631] nexiloop systemd-logind[1012]: Watching system buttons on /dev/input/event1 (Power Button)
sys: [ 6.860679] nexiloop systemd-logind[1012]: Watching system buttons on /dev/input/event0 (AT Translated Set 2 keyboard)
sys: [ 6.860897] nexiloop systemd[1]: Started systemd-logind.service - User Login Management.
sys: [ 7.058887] nexiloop systemd[1]: Started cutefish-dm.service - Cutefish Display Manager.
sys: [ 7.121300] nexiloop cutefish-dm-helper[1082]: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
sys: [ 7.132180] nexiloop systemd-logind[1012]: New session 1 of user nexiloop.
sys: [ 7.214802] nexiloop systemd-logind[1012]: New session 2 of user nexiloop.
sys: [ 7.418118] nexiloop cutefish-dm-helper[1082]: gkr-pam: couldn't unlock the login keyring.
sys: [ 7.419711] nexiloop cutefish-dm-helper[1082]: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
sys: [ 7.748115] nexiloop cutefish-compositor[1151]: cutefish.session: Seat: seat0
sys: [ 8.500672] nexiloop cutefish-compositor[1151]: cutefish.input: libinput opened on seat seat0
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261130025351.00d77d2-1
pkg: cutefish-calendar 1.0~git20261130025351.00d77d2-1
pkg: cutefish-clock 1.0~git20261130025351.00d77d2-1
pkg: cutefish-compositor 1.0~git20261130113336.1e57253-1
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

