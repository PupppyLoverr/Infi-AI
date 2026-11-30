## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 380 MB PSS (live user's processes, less the live-only installer's 97 MB) (budget 200 MB: MISS); all userspace 557 MB; `free` used 808 MB

| MB | process |
|---:|---|
| 207 | cutefish-compos |
| 97 | cutefish-instal |
| 58 | cutefish-filema |
| 36 | cutefish-servic |
| 34 | cutefish-polkit |
| 17 | packagekitd |
| 10 | systemd |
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
| 0 | head |

**apps**: session 1219 MB PSS (live user's processes, less the live-only installer's 104 MB) (budget 1024 MB: MISS); all userspace 1419 MB; `free` used 1710 MB

| MB | process |
|---:|---|
| 298 | cutefish-compos |
| 117 | cutefish-termin |
| 104 | cutefish-instal |
| 103 | cutefish-clock |
| 92 | cutefish-filema |
| 83 | cutefish-system |
| 83 | cutefish-calend |
| 76 | cutefish-settin |
| 71 | cutefish-disk-u |
| 66 | cutefish-text-e |
| 58 | cutefish-calcul |
| 47 | cutefish-previe |
| 37 | cutefish-servic |
| 28 | packagekitd |
| 25 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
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
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 1 | systemd-timesyn |

Root file system: 3108 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1095 user tty2 no -
session: 2 1000 nexiloop - 1099 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1016 avahi-daemon: running [nexiloop.local]
ps: root 1087 /usr/bin/cutefish-dm
ps: root 1095 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1099 /usr/lib/systemd/systemd --user
ps: nexiloop 1101 (sd-pam)
ps: nexiloop 1121 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1122 /usr/bin/pipewire
ps: nexiloop 1123 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1125 /usr/bin/wireplumber
ps: nexiloop 1126 /usr/bin/pipewire-pulse
ps: nexiloop 1127 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1128 /usr/bin/mpris-proxy
ps: nexiloop 1140 /usr/bin/cutefish-session
ps: nexiloop 1162 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-TpQtJL/ready.json
ps: root 1174 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1191 cutefish-appruntime
ps: nexiloop 1192 cutefish-services
ps: nexiloop 1230 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1232 cutefish-polkit-agent
ps: nexiloop 1246 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1248 cutefish-calendar-reminders
ps: nexiloop 1253 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1254 cutefish-clock-alarms
ps: nexiloop 1256 cutefish-installer --autostart
ps: root 1337 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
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
user: Started pipewire-pulse.service - PipeWire PulseAudio.
user: Started gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Started dbus.service - D-Bus User Message Bus.
user: Started mpris-proxy.service - Bluetooth mpris proxy.
user: Reached target default.target - Main User Target.
user: Startup finished in 150ms.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: wp-internal-comp-loader: Loading profile 'main'
user: wp-device: SPA handle 'api.libcamera.enum.manager' could not be loaded; is it installed?
user: s-monitors-libcamera: PipeWire's libcamera SPA plugin is missing or broken. Some camera types may not be supported.
user: cutefish.wayland: Listening on Wayland socket cutefish-0
user: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-MWFphi/Xauthority
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
user: spa.bluez5: BlueZ system service is not available
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.render: EGL vendor: Mesa Project
user: cutefish.render: EGL version: 1.5
user: cutefish.render: EGL can import 52 DMA-BUF formats
user: cutefish.render: GLES renderer: llvmpipe (LLVM 19.1.7, 256 bits)
user: cutefish.render: GLES version: OpenGL ES 3.2 Mesa 25.0.7-2+deb13u1
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.wayland: cutefish-compositor started, WAYLAND_DISPLAY=cutefish-0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: Output scheduling "Virtual-1" duration-ms 1056 process-CPU-ms 1103.79 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 52 coalesced 51 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 47 5 0
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
user: cutefish.session: Session started cutefish-filemanager PID 1230
user: Started app-cutefish-cutefish\x2dinstaller-1256.scope.
user: cutefish.wayland: Trusted shell client adopted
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
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261129143701.a9e2b18-1+ci20261129171749
pkg: cutefish-calendar 1.0~git20261129143701.06ea29d-1+ci20261129171749
pkg: cutefish-clock 1.0~git20261129143701.b7344db-1+ci20261129171749
pkg: cutefish-compositor 1.0~git20261129171524.bebbcf1-1+ci20261129171749
pkg: cutefish-computer-use 1.0~git20261114043322.785bf14-1+ci20261129171749
pkg: cutefish-core 1.0~git20261129143701.b3103fe-1+ci20261129171749
pkg: cutefish-desktop 1.0+git20261123161915.d699378+ci20261129171749
pkg: cutefish-disk-utility 1.0~git20261129143701.8ee5676-1+ci20261129171749
pkg: cutefish-dm 1.0~git20261129143701.36abaf4-1+ci20261129171749
pkg: cutefish-filemanager 1.0~git20261129151902.36a6b30-1+ci20261129171749
pkg: cutefish-framework 1.0~git20261129151902.c738f9b-1+ci20261129171749
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261129171749
pkg: cutefish-installer 1.0~git20261129143701.509b8ef-1+ci20261129171749
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261129171749
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261101125043.8d79992-1+ci20261129171749
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261129143701.9cb9896-1+ci20261129171749
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
```
</details>

### virgl

**idle**: session 233 MB PSS (live user's processes, less the live-only installer's 65 MB) (budget 200 MB: MISS); all userspace 378 MB; `free` used 674 MB

| MB | process |
|---:|---|
| 100 | cutefish-compos |
| 65 | cutefish-instal |
| 34 | cutefish-filema |
| 28 | cutefish-servic |
| 26 | cutefish-polkit |
| 17 | packagekitd |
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
| 0 | head |

**apps**: session 604 MB PSS (live user's processes, less the live-only installer's 52 MB) (budget 1024 MB: PASS); all userspace 758 MB; `free` used 1137 MB

| MB | process |
|---:|---|
| 93 | cutefish-compos |
| 64 | cutefish-termin |
| 52 | cutefish-instal |
| 49 | cutefish-clock |
| 49 | cutefish-calend |
| 43 | cutefish-filema |
| 42 | cutefish-settin |
| 41 | cutefish-system |
| 36 | cutefish-text-e |
| 35 | packagekitd |
| 32 | cutefish-calcul |
| 29 | cutefish-disk-u |
| 25 | cutefish-previe |
| 20 | cutefish-servic |
| 18 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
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
| 3 | gnome-keyring-d |
| 2 | wpa_supplicant |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 1 | systemd-timesyn |

Root file system: 3107 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1083 user tty2 no -
session: 2 1000 nexiloop - 1087 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1010 avahi-daemon: running [nexiloop.local]
ps: root 1075 /usr/bin/cutefish-dm
ps: root 1083 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1087 /usr/lib/systemd/systemd --user
ps: nexiloop 1089 (sd-pam)
ps: nexiloop 1109 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1110 /usr/bin/pipewire
ps: nexiloop 1111 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1112 /usr/bin/wireplumber
ps: nexiloop 1114 /usr/bin/pipewire-pulse
ps: nexiloop 1115 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1116 /usr/bin/mpris-proxy
ps: nexiloop 1129 /usr/bin/cutefish-session
ps: nexiloop 1150 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-RuuDuo/ready.json
ps: root 1163 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1172 cutefish-appruntime
ps: nexiloop 1173 cutefish-services
ps: nexiloop 1211 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1213 cutefish-polkit-agent
ps: nexiloop 1228 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1230 cutefish-calendar-reminders
ps: nexiloop 1241 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1242 cutefish-clock-alarms
ps: nexiloop 1245 cutefish-installer --autostart
ps: root 1281 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
journal: spa.bluez5: BlueZ system service is not available
journal: clocksource: Long readout interval, skipping watchdog check: cs_nsec: 1095614087 wd_nsec: 1095614199
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
user: Listening on gpg-agent.socket - GnuPG cryptographic agent and passphrase cache.
user: Listening on dbus.socket - D-Bus User Message Bus Socket.
user: Listening on ssh-agent.socket - OpenSSH Agent socket.
user: Listening on gpg-agent-ssh.socket - GnuPG cryptographic agent (ssh-agent emulation).
user: Reached target sockets.target - Sockets.
user: Reached target basic.target - Basic System.
user: Starting dbus.service - D-Bus User Message Bus...
user: Started pipewire.service - PipeWire Multimedia Service.
user: Started filter-chain.service - PipeWire filter chain daemon.
user: Started wireplumber.service - Multimedia Service Session Manager.
user: Started pipewire-pulse.service - PipeWire PulseAudio.
user: Started gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Started dbus.service - D-Bus User Message Bus.
user: Started mpris-proxy.service - Bluetooth mpris proxy.
user: Reached target default.target - Main User Target.
user: Startup finished in 182ms.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: wp-internal-comp-loader: Loading profile 'main'
user: wp-device: SPA handle 'api.libcamera.enum.manager' could not be loaded; is it installed?
user: s-monitors-libcamera: PipeWire's libcamera SPA plugin is missing or broken. Some camera types may not be supported.
user: cutefish.wayland: Listening on Wayland socket cutefish-0
user: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-cGxNs4/Xauthority
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
user: spa.bluez5: BlueZ system service is not available
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.render: EGL vendor: Mesa Project
user: cutefish.render: EGL version: 1.5
user: cutefish.render: EGL can import 48 DMA-BUF formats
user: cutefish.render: GLES renderer: virgl (LLVMPIPE (LLVM 20.1.2, 256 bits))
user: cutefish.render: GLES version: OpenGL ES 3.2 Mesa 25.0.7-2+deb13u1
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.wayland: cutefish-compositor started, WAYLAND_DISPLAY=cutefish-0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: Output scheduling "Virtual-1" duration-ms 1252 process-CPU-ms 1626.33 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 52 coalesced 51 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 47 5 0
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
user: cutefish.session: Session started cutefish-filemanager PID 1211
user: cutefish.wayland: Trusted shell client adopted
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
user: Started app-cutefish-cutefish\x2dinstaller-1245.scope.
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261129143701.a9e2b18-1+ci20261129171749
pkg: cutefish-calendar 1.0~git20261129143701.06ea29d-1+ci20261129171749
pkg: cutefish-clock 1.0~git20261129143701.b7344db-1+ci20261129171749
pkg: cutefish-compositor 1.0~git20261129171524.bebbcf1-1+ci20261129171749
pkg: cutefish-computer-use 1.0~git20261114043322.785bf14-1+ci20261129171749
pkg: cutefish-core 1.0~git20261129143701.b3103fe-1+ci20261129171749
pkg: cutefish-desktop 1.0+git20261123161915.d699378+ci20261129171749
pkg: cutefish-disk-utility 1.0~git20261129143701.8ee5676-1+ci20261129171749
pkg: cutefish-dm 1.0~git20261129143701.36abaf4-1+ci20261129171749
pkg: cutefish-filemanager 1.0~git20261129151902.36a6b30-1+ci20261129171749
pkg: cutefish-framework 1.0~git20261129151902.c738f9b-1+ci20261129171749
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261129171749
pkg: cutefish-installer 1.0~git20261129143701.509b8ef-1+ci20261129171749
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261129171749
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261101125043.8d79992-1+ci20261129171749
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261129143701.9cb9896-1+ci20261129171749
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
```
</details>

