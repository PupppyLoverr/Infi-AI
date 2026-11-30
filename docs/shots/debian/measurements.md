## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 378 MB PSS (live user's processes, less the live-only installer's 96 MB) (budget 200 MB: MISS); all userspace 561 MB; `free` used 835 MB

| MB | process |
|---:|---|
| 203 | cutefish-compos |
| 96 | cutefish-instal |
| 60 | cutefish-filema |
| 36 | cutefish-servic |
| 34 | cutefish-polkit |
| 24 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 6 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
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

**apps**: session 1223 MB PSS (live user's processes, less the live-only installer's 104 MB) (budget 1024 MB: MISS); all userspace 1424 MB; `free` used 1713 MB

| MB | process |
|---:|---|
| 299 | cutefish-compos |
| 117 | cutefish-termin |
| 104 | cutefish-instal |
| 103 | cutefish-clock |
| 93 | cutefish-filema |
| 83 | cutefish-system |
| 83 | cutefish-calend |
| 76 | cutefish-settin |
| 71 | cutefish-disk-u |
| 65 | cutefish-text-e |
| 57 | cutefish-calcul |
| 47 | cutefish-previe |
| 41 | cutefish-servic |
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
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 1 | systemd-timesyn |
| 1 | sh |

Root file system: 3108 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1102 user tty2 no -
session: 2 1000 nexiloop - 1106 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1021 avahi-daemon: running [nexiloop.local]
ps: root 1094 /usr/bin/cutefish-dm
ps: root 1102 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1106 /usr/lib/systemd/systemd --user
ps: nexiloop 1108 (sd-pam)
ps: nexiloop 1128 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1129 /usr/bin/pipewire
ps: nexiloop 1130 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1132 /usr/bin/wireplumber
ps: nexiloop 1133 /usr/bin/pipewire-pulse
ps: nexiloop 1134 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1135 /usr/bin/mpris-proxy
ps: nexiloop 1147 /usr/bin/cutefish-session
ps: nexiloop 1169 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-rdEPa0/ready.json
ps: root 1181 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1199 cutefish-appruntime
ps: nexiloop 1200 cutefish-services
ps: nexiloop 1236 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1238 cutefish-polkit-agent
ps: nexiloop 1252 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1254 cutefish-calendar-reminders
ps: nexiloop 1255 cutefish-clock-alarms
ps: nexiloop 1260 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1262 cutefish-installer --autostart
ps: root 1342 /bin/bash /usr/local/sbin/nexiloop-probe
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
user: Startup finished in 174ms.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: wp-internal-comp-loader: Loading profile 'main'
user: wp-device: SPA handle 'api.libcamera.enum.manager' could not be loaded; is it installed?
user: s-monitors-libcamera: PipeWire's libcamera SPA plugin is missing or broken. Some camera types may not be supported.
user: cutefish.wayland: Listening on Wayland socket cutefish-0
user: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-8AmSGD/Xauthority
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
user: Output scheduling "Virtual-1" duration-ms 1072 process-CPU-ms 1110.7 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 52 coalesced 51 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 47 5 0
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
user: cutefish.session: Session started cutefish-filemanager PID 1236
user: Started app-cutefish-cutefish\x2dinstaller-1262.scope.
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
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261129171749
pkg: cutefish-installer 1.0~git20261129143701.509b8ef-1+ci20261129171749
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261129171749
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261129171749
```
</details>

### virgl

**idle**: session 232 MB PSS (live user's processes, less the live-only installer's 64 MB) (budget 200 MB: MISS); all userspace 384 MB; `free` used 690 MB

| MB | process |
|---:|---|
| 101 | cutefish-compos |
| 64 | cutefish-instal |
| 33 | cutefish-filema |
| 28 | cutefish-servic |
| 25 | cutefish-polkit |
| 24 | packagekitd |
| 11 | systemd |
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

**apps**: session 606 MB PSS (live user's processes, less the live-only installer's 52 MB) (budget 1024 MB: PASS); all userspace 755 MB; `free` used 1120 MB

| MB | process |
|---:|---|
| 94 | cutefish-compos |
| 63 | cutefish-termin |
| 52 | cutefish-instal |
| 50 | cutefish-clock |
| 50 | cutefish-calend |
| 43 | cutefish-system |
| 43 | cutefish-settin |
| 43 | cutefish-filema |
| 36 | cutefish-text-e |
| 31 | cutefish-calcul |
| 29 | cutefish-disk-u |
| 28 | packagekitd |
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
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 1 | systemd-timesyn |
| 1 | power-profiles- |

Root file system: 3107 MB

<details><summary>Session diagnostics</summary>

```
session: 1 1000 nexiloop seat0 1091 user tty2 no -
session: 2 1000 nexiloop - 1095 manager - no -
session 1: Name=nexiloop Type=wayland Class=user State=active LockedHint=no
session 2: Name=nexiloop Type=unspecified Class=manager State=active LockedHint=no
ps: avahi 1009 avahi-daemon: running [nexiloop.local]
ps: root 1083 /usr/bin/cutefish-dm
ps: root 1091 /usr/libexec/cutefish-dm-helper
ps: nexiloop 1095 /usr/lib/systemd/systemd --user
ps: nexiloop 1097 (sd-pam)
ps: nexiloop 1117 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: nexiloop 1118 /usr/bin/pipewire
ps: nexiloop 1119 /usr/bin/pipewire -c filter-chain.conf
ps: nexiloop 1120 /usr/bin/wireplumber
ps: nexiloop 1122 /usr/bin/pipewire-pulse
ps: nexiloop 1123 /usr/bin/gnome-keyring-daemon --foreground --components=pkcs11,secrets --control-directory=/run/user/1000/keyring
ps: nexiloop 1124 /usr/bin/mpris-proxy
ps: nexiloop 1138 /usr/bin/cutefish-session
ps: nexiloop 1158 /usr/bin/cutefish-compositor --socket cutefish-0 --ready-fd 3 --shell-control-socket /run/user/1000/cutefish-0-shell.control --xwayland-ready-file /run/user/1000/cutefish-session-x11-hUPbJ3/ready.json
ps: root 1171 /bin/bash /usr/local/sbin/nexiloop-probe
ps: nexiloop 1180 cutefish-appruntime
ps: nexiloop 1181 cutefish-services
ps: nexiloop 1218 cutefish-filemanager --daemon --desktop-socket 3
ps: nexiloop 1219 cutefish-polkit-agent
ps: nexiloop 1234 /usr/libexec/at-spi-bus-launcher --launch-immediately
ps: nexiloop 1236 cutefish-calendar-reminders
ps: nexiloop 1242 cutefish-clock-alarms
ps: nexiloop 1248 /usr/bin/dbus-daemon --config-file=/usr/share/defaults/at-spi2/accessibility.conf --nofork --print-address 11 --address=unix:path=/run/user/1000/at-spi/bus_0
ps: nexiloop 1249 cutefish-installer --autostart
ps: root 1286 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: default: Failed to get percentage from UPower: org.freedesktop.DBus.Error.NameHasNoOwner
journal: spa.bluez5: BlueZ system service is not available
journal: clocksource: Long readout interval, skipping watchdog check: cs_nsec: 1049464463 wd_nsec: 1049464438
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
user: Listening on gcr-ssh-agent.socket - GCR ssh-agent wrapper.
user: Listening on gpg-agent.socket - GnuPG cryptographic agent and passphrase cache.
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
user: Startup finished in 185ms.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: wp-internal-comp-loader: Loading profile 'main'
user: wp-device: SPA handle 'api.libcamera.enum.manager' could not be loaded; is it installed?
user: s-monitors-libcamera: PipeWire's libcamera SPA plugin is missing or broken. Some camera types may not be supported.
user: cutefish.wayland: Listening on Wayland socket cutefish-0
user: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/1000/cutefish-xwayland-vR9eC8/Xauthority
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
user: Output scheduling "Virtual-1" duration-ms 1173 process-CPU-ms 1548.76 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 52 coalesced 51 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 47 5 0
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
user: cutefish.session: Session started cutefish-filemanager PID 1218
user: cutefish.wayland: Trusted shell client adopted
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
user: Started app-cutefish-cutefish\x2dinstaller-1249.scope.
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
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261120125937.79e9253-1+ci20261129171749
pkg: cutefish-installer 1.0~git20261129143701.509b8ef-1+ci20261129171749
pkg: cutefish-plymouth-theme 1.0~git20261114134211.d7f6543-1+ci20261129171749
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261113042320.d0e37fb-1+ci20261129171749
```
</details>

