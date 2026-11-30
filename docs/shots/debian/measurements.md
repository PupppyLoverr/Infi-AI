## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 241 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 333 MB; `free` used 633 MB

| MB | process |
|---:|---|
| 234 | cutefish-compos |
| 24 | packagekitd |
| 11 | systemd |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | dbus-daemon |
| 2 | cutefish-dm-hel |
| 2 | cutefish-dm |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | cron |
| 0 | awk |

**apps**: session 984 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1076 MB; `free` used 1343 MB

| MB | process |
|---:|---|
| 222 | cutefish-compos |
| 108 | cutefish-clock |
| 103 | cutefish-filema |
| 94 | cutefish-text-e |
| 86 | cutefish-system |
| 82 | cutefish-calend |
| 78 | cutefish-settin |
| 73 | cutefish-disk-u |
| 59 | cutefish-calcul |
| 50 | cutefish-previe |
| 23 | packagekitd |
| 13 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | nexiloop-settin |
| 2 | dbus-daemon |
| 1 | systemd-timesyn |
| 1 | sh |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | cutefish-dm-hel |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | head |

Root file system: 3190 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1247 greeter tty1 no -
session: 4 103 cutefish-greeter - 1252 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 992 avahi-daemon: running [nexiloop.local]
ps: root 1059 /usr/bin/cutefish-dm
ps: root 1247 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1252 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1254 (sd-pam)
ps: cutefish-gr+ 1274 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1275 /usr/bin/cutefish-compositor --login
ps: root 1294 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1360 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
dm: warning: Cannot switch to the session on VT 2 - ending it
dm: pam_unix(cutefish-dm-greeter:session): session opened for user cutefish-greeter(uid=103) by cutefish-greeter(uid=0)
user: Created slice session.slice - User Core Session Slice.
user: Started wireplumber.service - Multimedia Service Session Manager.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.session: Session started cutefish-filemanager PID 1185
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: cutefish.session: cutefish-filemanager exited: 15 (crashed)
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: Stopped wireplumber.service - Multimedia Service Session Manager.
user: Removed slice session.slice - User Core Session Slice.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
sys: [ 3.748150] nexiloop kernel: devtmpfs: initialized
sys: [ 9.318319] nexiloop live-config[655]: cutefish-dm keyboard-configuration policykit util-linux login.
sys: [ 9.528671] nexiloop systemd[1]: Starting systemd-logind.service - User Login Management...
sys: [ 9.548532] nexiloop seatd[998]: 00:00:00.000 [INFO] [seatd/seat.c:48] Created VT-bound seat seat0
sys: [ 9.704823] nexiloop systemd-logind[999]: New seat seat0.
sys: [ 9.711986] nexiloop systemd-logind[999]: Watching system buttons on /dev/input/event1 (Power Button)
sys: [ 9.712307] nexiloop systemd-logind[999]: Watching system buttons on /dev/input/event0 (AT Translated Set 2 keyboard)
sys: [ 9.712647] nexiloop systemd[1]: Started systemd-logind.service - User Login Management.
sys: [ 10.132285] nexiloop systemd[1]: Started cutefish-dm.service - Cutefish Display Manager.
sys: [ 10.314350] nexiloop cutefish-dm-helper[1067]: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
sys: [ 10.328557] nexiloop systemd-logind[999]: New session 1 of user nexiloop.
sys: [ 10.426328] nexiloop systemd-logind[999]: New session 2 of user nexiloop.
sys: [ 10.897446] nexiloop cutefish-dm-helper[1067]: gkr-pam: couldn't unlock the login keyring.
sys: [ 10.902589] nexiloop cutefish-dm-helper[1067]: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
sys: [ 11.761542] nexiloop seatd[998]: 00:00:02.212 [INFO] [seatd/seat.c:239] Added client 1 to seat0
sys: [ 11.761542] nexiloop seatd[998]: 00:00:02.212 [INFO] [seatd/seat.c:563] Opened client 1 on seat0
sys: [ 11.761608] nexiloop cutefish-compositor[1134]: cutefish.session: Seat: seat0
sys: [ 14.584620] nexiloop cutefish-compositor[1134]: cutefish.input: libinput opened on seat seat0
sys: [ 20.903743] nexiloop cutefish-dm[1059]: warning: Cannot switch to the session on VT 2 - ending it
sys: [ 22.129001] nexiloop seatd[998]: 00:00:12.580 [INFO] [seatd/seat.c:158] No clients on seat0 to activate
sys: [ 22.134737] nexiloop seatd[998]: 00:00:12.586 [INFO] [seatd/seat.c:290] Removed client 1 from seat0
sys: [ 22.229419] nexiloop cutefish-dm-helper[1067]: pam_unix(cutefish-dm:session): session closed for user nexiloop
sys: [ 22.234506] nexiloop systemd-logind[999]: Session 1 logged out. Waiting for processes to exit.
sys: [ 22.236055] nexiloop systemd-logind[999]: Removed session 1.
sys: [ 22.247324] nexiloop cutefish-dm-helper[1247]: pam_unix(cutefish-dm-greeter:session): session opened for user cutefish-greeter(uid=103) by cutefish-greeter(uid=0)
sys: [ 22.257280] nexiloop systemd-logind[999]: New session 3 of user cutefish-greeter.
sys: [ 22.341679] nexiloop systemd-logind[999]: New session 4 of user cutefish-greeter.
sys: [ 22.507792] nexiloop cutefish-dm[1275]: cutefish.wayland: Listening on Wayland socket wayland-0
sys: [ 22.508161] nexiloop cutefish-dm[1275]: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/103/cutefish-xwayland-gNXLMZ/Xauthority
sys: [ 22.508161] nexiloop cutefish-dm[1275]: cutefish.session: warning: libseat: [libseat/backend/seatd.c:66] Could not connect to socket /run/seatd.sock: Permission denied
sys: [ 22.511270] nexiloop cutefish-dm[1275]: cutefish.session: Seat enabled
sys: [ 22.511270] nexiloop cutefish-dm[1275]: cutefish.session: Seat: seat0
sys: [ 22.512606] nexiloop cutefish-dm[1275]: cutefish.drm: DRM device: /dev/dri/card0
sys: [ 22.516284] nexiloop cutefish-dm[1275]: cutefish.drm: DRM driver: virtio_gpu
sys: [ 22.516284] nexiloop cutefish-dm[1275]: cutefish.drm: Atomic modesetting: yes
sys: [ 22.550933] nexiloop cutefish-dm[1275]: cutefish.drm: Connector: Virtual-1
sys: [ 22.550933] nexiloop cutefish-dm[1275]: cutefish.drm: Mode: 1280x800@75
sys: [ 22.589250] nexiloop cutefish-dm[1275]: cutefish.render: EGL vendor: Mesa Project
sys: [ 22.589360] nexiloop cutefish-dm[1275]: cutefish.render: EGL version: 1.5
sys: [ 22.589546] nexiloop cutefish-dm[1275]: cutefish.render: EGL can import 52 DMA-BUF formats
sys: [ 22.591692] nexiloop cutefish-dm[1275]: cutefish.render: GLES renderer: llvmpipe (LLVM 19.1.7, 256 bits)
sys: [ 22.591781] nexiloop cutefish-dm[1275]: cutefish.render: GLES version: OpenGL ES 3.2 Mesa 25.0.7-2+deb13u1
sys: [ 22.934942] nexiloop cutefish-dm[1275]: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
sys: [ 22.961710] nexiloop cutefish-dm[1275]: cutefish.input: libinput opened on seat seat0
sys: [ 22.962703] nexiloop cutefish-dm[1275]: cutefish.wayland: cutefish-compositor started, WAYLAND_DISPLAY=wayland-0
sys: [ 23.063840] nexiloop cutefish-dm[1275]: cutefish.drm: Connector: Virtual-1
sys: [ 23.063840] nexiloop cutefish-dm[1275]: cutefish.drm: Mode: 1280x800@75
sys: [ 23.063961] nexiloop cutefish-dm[1275]: Output scheduling "Virtual-1" duration-ms 512 process-CPU-ms 551.145 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 11 coalesced 10 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 10 1 0
sys: [ 23.068991] nexiloop cutefish-dm[1275]: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
sys: [ 23.074118] nexiloop cutefish-dm[1275]: cutefish.drm: Scanout transfer for Virtual-1 direct
sys: [ 23.074206] nexiloop cutefish-dm[1275]: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
sys: [ 26.437443] nexiloop cutefish-dm[1275]: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
sys: [ 32.529459] nexiloop systemd-logind[999]: Removed session 2.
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

**idle**: session 149 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: PASS); all userspace 241 MB; `free` used 555 MB

| MB | process |
|---:|---|
| 141 | cutefish-compos |
| 24 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | dbus-daemon |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-dm-hel |
| 2 | cutefish-dm |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | cron |
| 0 | awk |

**apps**: session 484 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 576 MB; `free` used 904 MB

| MB | process |
|---:|---|
| 82 | cutefish-compos |
| 52 | cutefish-clock |
| 51 | cutefish-calend |
| 46 | cutefish-settin |
| 46 | cutefish-filema |
| 45 | cutefish-system |
| 39 | cutefish-text-e |
| 34 | cutefish-calcul |
| 31 | cutefish-disk-u |
| 28 | cutefish-previe |
| 23 | packagekitd |
| 13 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | dbus-daemon |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | nexiloop-settin |
| 1 | systemd-timesyn |
| 1 | sh |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | cutefish-dm-hel |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | head |

Root file system: 3189 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1282 greeter tty1 no -
session: 4 103 cutefish-greeter - 1287 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 991 avahi-daemon: running [nexiloop.local]
ps: root 1062 /usr/bin/cutefish-dm
ps: root 1282 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1287 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1289 (sd-pam)
ps: cutefish-gr+ 1310 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1311 /usr/bin/cutefish-compositor --login
ps: root 1323 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1388 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: clocksource: Long readout interval, skipping watchdog check: cs_nsec: 1296662829 wd_nsec: 1296662995
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
dm: warning: Cannot switch to the session on VT 2 - ending it
dm: pam_unix(cutefish-dm-greeter:session): session opened for user cutefish-greeter(uid=103) by cutefish-greeter(uid=0)
user: Created slice session.slice - User Core Session Slice.
user: Started wireplumber.service - Multimedia Service Session Manager.
user: GNOME_KEYRING_CONTROL=/run/user/1000/keyring
user: cutefish.wayland: Shell control channel listening on /run/user/1000/cutefish-0-shell.control
user: cutefish.session: Seat enabled
user: cutefish.session: Seat: seat0
user: cutefish.drm: DRM device: /dev/dri/card0
user: cutefish.drm: DRM driver: virtio_gpu
user: cutefish.drm: Atomic modesetting: yes
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.input: libinput opened on seat seat0
user: cutefish.drm: Connector: Virtual-1
user: cutefish.drm: Mode: 1280x800@75
user: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
user: cutefish.drm: Scanout transfer for Virtual-1 direct
user: cutefish.session: Session started cutefish-filemanager PID 1181
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: cutefish.drm: warning: No page flip event on Virtual-1 for frame 5 within 1000 ms; no longer waiting for it
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: libEGL warning: failed to open /dev/dri/renderD128: Permission denied
user: cutefish.session: cutefish-filemanager exited: 15 (crashed)
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: Stopped wireplumber.service - Multimedia Service Session Manager.
user: Removed slice session.slice - User Core Session Slice.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
sys: [ 4.114803] nexiloop kernel: devtmpfs: initialized
sys: [ 9.693899] nexiloop live-config[659]: cutefish-dm keyboard-configuration policykit util-linux login.
sys: [ 9.763214] nexiloop systemd[1]: Starting systemd-logind.service - User Login Management...
sys: [ 9.781465] nexiloop seatd[997]: 00:00:00.000 [INFO] [seatd/seat.c:48] Created VT-bound seat seat0
sys: [ 9.954216] nexiloop systemd-logind[998]: New seat seat0.
sys: [ 9.967970] nexiloop systemd-logind[998]: Watching system buttons on /dev/input/event1 (Power Button)
sys: [ 9.968080] nexiloop systemd-logind[998]: Watching system buttons on /dev/input/event0 (AT Translated Set 2 keyboard)
sys: [ 9.968410] nexiloop systemd[1]: Started systemd-logind.service - User Login Management.
sys: [ 10.352914] nexiloop systemd[1]: Started cutefish-dm.service - Cutefish Display Manager.
sys: [ 10.549037] nexiloop cutefish-dm-helper[1070]: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
sys: [ 10.564081] nexiloop systemd-logind[998]: New session 1 of user nexiloop.
sys: [ 10.666252] nexiloop systemd-logind[998]: New session 2 of user nexiloop.
sys: [ 11.076142] nexiloop cutefish-dm-helper[1070]: gkr-pam: couldn't unlock the login keyring.
sys: [ 11.088233] nexiloop cutefish-dm-helper[1070]: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
sys: [ 11.973385] nexiloop seatd[997]: 00:00:02.191 [INFO] [seatd/seat.c:239] Added client 1 to seat0
sys: [ 11.973385] nexiloop seatd[997]: 00:00:02.191 [INFO] [seatd/seat.c:563] Opened client 1 on seat0
sys: [ 11.973440] nexiloop cutefish-compositor[1137]: cutefish.session: Seat: seat0
sys: [ 14.892706] nexiloop cutefish-compositor[1137]: cutefish.input: libinput opened on seat seat0
sys: [ 23.637634] nexiloop cutefish-dm[1062]: warning: Cannot switch to the session on VT 2 - ending it
sys: [ 24.148518] nexiloop seatd[997]: 00:00:14.367 [INFO] [seatd/seat.c:158] No clients on seat0 to activate
sys: [ 24.152164] nexiloop seatd[997]: 00:00:14.368 [INFO] [seatd/seat.c:290] Removed client 1 from seat0
sys: [ 24.268624] nexiloop cutefish-dm-helper[1070]: pam_unix(cutefish-dm:session): session closed for user nexiloop
sys: [ 24.273861] nexiloop systemd-logind[998]: Session 1 logged out. Waiting for processes to exit.
sys: [ 24.275960] nexiloop systemd-logind[998]: Removed session 1.
sys: [ 24.290229] nexiloop cutefish-dm-helper[1282]: pam_unix(cutefish-dm-greeter:session): session opened for user cutefish-greeter(uid=103) by cutefish-greeter(uid=0)
sys: [ 24.304219] nexiloop systemd-logind[998]: New session 3 of user cutefish-greeter.
sys: [ 24.361667] nexiloop systemd-logind[998]: New session 4 of user cutefish-greeter.
sys: [ 24.552845] nexiloop cutefish-dm[1311]: cutefish.wayland: Listening on Wayland socket wayland-0
sys: [ 24.553231] nexiloop cutefish-dm[1311]: Xwayland on demand: DISPLAY=:0 XAUTHORITY=/run/user/103/cutefish-xwayland-ZTffdS/Xauthority
sys: [ 24.553231] nexiloop cutefish-dm[1311]: cutefish.session: warning: libseat: [libseat/backend/seatd.c:66] Could not connect to socket /run/seatd.sock: Permission denied
sys: [ 24.557920] nexiloop cutefish-dm[1311]: cutefish.session: Seat enabled
sys: [ 24.557920] nexiloop cutefish-dm[1311]: cutefish.session: Seat: seat0
sys: [ 24.560074] nexiloop cutefish-dm[1311]: cutefish.drm: DRM device: /dev/dri/card0
sys: [ 24.560074] nexiloop cutefish-dm[1311]: cutefish.drm: DRM driver: virtio_gpu
sys: [ 24.560074] nexiloop cutefish-dm[1311]: cutefish.drm: Atomic modesetting: yes
sys: [ 24.594834] nexiloop cutefish-dm[1311]: cutefish.drm: Connector: Virtual-1
sys: [ 24.594946] nexiloop cutefish-dm[1311]: cutefish.drm: Mode: 1280x800@75
sys: [ 24.599470] nexiloop cutefish-dm[1311]: cutefish.render: EGL vendor: Mesa Project
sys: [ 24.599564] nexiloop cutefish-dm[1311]: cutefish.render: EGL version: 1.5
sys: [ 24.599747] nexiloop cutefish-dm[1311]: cutefish.render: EGL can import 48 DMA-BUF formats
sys: [ 24.602185] nexiloop cutefish-dm[1311]: cutefish.render: GLES renderer: virgl (LLVMPIPE (LLVM 20.1.2, 256 bits))
sys: [ 24.602278] nexiloop cutefish-dm[1311]: cutefish.render: GLES version: OpenGL ES 3.2 Mesa 25.0.7-2+deb13u1
sys: [ 25.002655] nexiloop cutefish-dm[1311]: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
sys: [ 25.088671] nexiloop cutefish-dm[1311]: cutefish.input: libinput opened on seat seat0
sys: [ 25.090216] nexiloop cutefish-dm[1311]: cutefish.wayland: cutefish-compositor started, WAYLAND_DISPLAY=wayland-0
sys: [ 25.190819] nexiloop cutefish-dm[1311]: cutefish.drm: Connector: Virtual-1
sys: [ 25.190819] nexiloop cutefish-dm[1311]: cutefish.drm: Mode: 1280x800@75
sys: [ 25.190966] nexiloop cutefish-dm[1311]: Output scheduling "Virtual-1" duration-ms 595 process-CPU-ms 682.215 refresh-Hz 74.9938 pacing-Hz 74.9938 period-ns 13334427 renders 0 KMS-commits 0 normal-commits 0 unique-completions 0 missed-slots 0 late-demand 0 requests 17 coalesced 16 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 0 draw-budget-ms 4.44481 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 0 0 16 1 0
sys: [ 25.236457] nexiloop cutefish-dm[1311]: cutefish.drm: Render target initialized for Virtual-1: 0 overlay planes, hardware cursor available
sys: [ 25.239485] nexiloop cutefish-dm[1311]: cutefish.drm: Scanout transfer for Virtual-1 direct
sys: [ 25.239485] nexiloop cutefish-dm[1311]: cutefish.compositor: Display recovery round 1 [Virtual-1=1280x800@74994:107300:1728:828:10]: passed
sys: [ 26.493640] nexiloop cutefish-dm[1311]: cutefish.drm: Virtual-1 has no vblank; pacing at 60 Hz instead of the mode's 74.99384952585436
sys: [ 34.653488] nexiloop systemd-logind[998]: Removed session 2.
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

