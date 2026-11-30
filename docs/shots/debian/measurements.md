## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 241 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 333 MB; `free` used 636 MB

| MB | process |
|---:|---|
| 233 | cutefish-compos |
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
| 0 | head |
| 0 | cron |
| 0 | awk |

**apps**: session 960 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1053 MB; `free` used 1308 MB

| MB | process |
|---:|---|
| 219 | cutefish-compos |
| 106 | cutefish-clock |
| 94 | cutefish-text-e |
| 91 | cutefish-settin |
| 85 | cutefish-system |
| 82 | cutefish-calend |
| 74 | cutefish-filema |
| 73 | cutefish-disk-u |
| 60 | cutefish-calcul |
| 50 | cutefish-previe |
| 23 | packagekitd |
| 13 | cutefish-mountd |
| 11 | systemd |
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
| 2 | nexiloop-probe |
| 2 | dbus-daemon |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | cutefish-dm-hel |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | sh |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | head |
| 0 | cron |

Root file system: 3111 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1308 greeter tty1 no -
session: 4 103 cutefish-greeter - 1313 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1016 avahi-daemon: running [nexiloop.local]
ps: root 1085 /usr/bin/cutefish-dm
ps: root 1308 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1313 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1315 (sd-pam)
ps: cutefish-gr+ 1335 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1336 /usr/bin/cutefish-compositor --login
ps: root 1355 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1420 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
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
user: cutefish.session: cutefish-filemanager exited: 15 (crashed)
user: cutefish.wayland: Trusted shell client disconnected
user: cutefish.wayland: Shutting down
user: Output scheduling "Virtual-1" duration-ms 7092 process-CPU-ms 7091.94 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 32 KMS-commits 31 normal-commits 31 unique-completions 30 missed-slots 19 late-demand 0 requests 259 coalesced 255 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18550 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 199 59 0
user: Output scheduling "Virtual-1" duration-ms 7094 process-CPU-ms 7093.95 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 32 KMS-commits 31 normal-commits 31 unique-completions 30 missed-slots 19 late-demand 0 requests 259 coalesced 255 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18550 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 199 59 0
user: Activating special unit exit.target...
user: Stopped target default.target - Main User Target.
user: Stopping filter-chain.service - PipeWire filter chain daemon...
user: Stopping gnome-keyring-daemon.service - GNOME Keyring daemon...
user: Stopping mpris-proxy.service - Bluetooth mpris proxy...
user: Stopping pipewire-pulse.service - PipeWire PulseAudio...
user: Stopped filter-chain.service - PipeWire filter chain daemon.
user: Stopped pipewire-pulse.service - PipeWire PulseAudio.
user: Stopped gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: Stopped mpris-proxy.service - Bluetooth mpris proxy.
user: wireplumber: stopped by signal: Terminated
user: Stopping dbus.service - D-Bus User Message Bus...
user: wireplumber: disconnected from pipewire
user: Stopped dbus.service - D-Bus User Message Bus.
user: Stopped wireplumber.service - Multimedia Service Session Manager.
user: Stopping pipewire.service - PipeWire Multimedia Service...
user: Stopped pipewire.service - PipeWire Multimedia Service.
user: Removed slice session.slice - User Core Session Slice.
user: Stopped target basic.target - Basic System.
user: Stopped target paths.target - Paths.
user: Stopped target sockets.target - Sockets.
user: Stopped target timers.target - Timers.
user: Closed dbus.socket - D-Bus User Message Bus Socket.
user: Closed dirmngr.socket - GnuPG network certificate management daemon.
user: Closed gcr-ssh-agent.socket - GCR ssh-agent wrapper.
user: Closed gnome-keyring-daemon.socket - GNOME Keyring daemon.
user: Closed gpg-agent-browser.socket - GnuPG cryptographic agent and passphrase cache (access for web browsers).
user: Closed gpg-agent-extra.socket - GnuPG cryptographic agent and passphrase cache (restricted).
user: Stopping gpg-agent-ssh.socket - GnuPG cryptographic agent (ssh-agent emulation)...
user: Stopping gpg-agent.socket - GnuPG cryptographic agent and passphrase cache...
user: Closed keyboxd.socket - GnuPG public key management service.
user: Closed pipewire-pulse.socket - PipeWire PulseAudio.
user: Closed pipewire.socket - PipeWire Multimedia System Sockets.
user: Closed pk-debconf-helper.socket - debconf communication socket.
user: Stopping ssh-agent.socket - OpenSSH Agent socket...
user: Closed gpg-agent-ssh.socket - GnuPG cryptographic agent (ssh-agent emulation).
user: Closed gpg-agent.socket - GnuPG cryptographic agent and passphrase cache.
user: Closed ssh-agent.socket - OpenSSH Agent socket.
user: Removed slice app.slice - User Application Slice.
user: app.slice: Consumed 675ms CPU time, 87.7M memory peak.
user: Reached target shutdown.target - Shutdown.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261129143701.a9e2b18-1+ci20261129171749
pkg: cutefish-calendar 1.0~git20261129143701.06ea29d-1+ci20261129171749
pkg: cutefish-clock 1.0~git20261129143701.b7344db-1+ci20261129171749
pkg: cutefish-compositor 1.0~git20261130061507.a8cc67f-1
pkg: cutefish-computer-use 1.0~git20261114043322.785bf14-1+ci20261129171749
pkg: cutefish-core 1.0~git20261130025351.00d77d2-1
pkg: cutefish-desktop 1.0+git20261130025126.b067dbf
pkg: cutefish-disk-utility 1.0~git20261129143701.8ee5676-1+ci20261129171749
pkg: cutefish-dm 1.0~git20261130025351.00d77d2-1
pkg: cutefish-filemanager 1.0~git20261130025351.00d77d2-1
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261130025351.00d77d2-1
pkg: cutefish-installer 1.0~git20261130031547.df6eabb-1
pkg: cutefish-plymouth-theme 1.0~git20261130032835.5e14188-1
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
```
</details>

### virgl

**idle**: session 151 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: PASS); all userspace 243 MB; `free` used 569 MB

| MB | process |
|---:|---|
| 142 | cutefish-compos |
| 24 | packagekitd |
| 11 | systemd |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | cutefish-dm-hel |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | dbus-daemon |
| 2 | cutefish-dm |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | head |
| 0 | cron |
| 0 | awk |

**apps**: session 482 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 574 MB; `free` used 899 MB

| MB | process |
|---:|---|
| 81 | cutefish-compos |
| 52 | cutefish-clock |
| 52 | cutefish-calend |
| 47 | cutefish-settin |
| 46 | cutefish-filema |
| 45 | cutefish-system |
| 40 | cutefish-text-e |
| 35 | cutefish-calcul |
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
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | dbus-daemon |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | cutefish-dm-hel |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | accounts-daemon |
| 0 | sh |
| 0 | seatd |
| 0 | rtkit-daemon |
| 0 | cron |

Root file system: 3110 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1303 greeter tty1 no -
session: 4 103 cutefish-greeter - 1308 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1014 avahi-daemon: running [nexiloop.local]
ps: root 1088 /usr/bin/cutefish-dm
ps: root 1303 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1308 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1310 (sd-pam)
ps: cutefish-gr+ 1330 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1331 /usr/bin/cutefish-compositor --login
ps: root 1342 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1407 /bin/bash /usr/local/sbin/nexiloop-probe
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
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
user: cutefish.wayland: Shutting down
user: Output scheduling "Virtual-1" duration-ms 7248 process-CPU-ms 4116.39 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 50 KMS-commits 49 normal-commits 49 unique-completions 48 missed-slots 21 late-demand 0 requests 297 coalesced 289 failures 0 stale-completions 0 skipped 3 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 19166 draw-budget-ms 16.6667 slowest-draw-ms 824.112 reasons startup/resume/scene/surface/decoration 1 0 226 70 0
user: Output scheduling "Virtual-1" duration-ms 7254 process-CPU-ms 4122.31 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 50 KMS-commits 49 normal-commits 49 unique-completions 48 missed-slots 21 late-demand 0 requests 297 coalesced 289 failures 0 stale-completions 0 skipped 3 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 19166 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 226 70 0
user: Activating special unit exit.target...
user: Stopped target default.target - Main User Target.
user: Stopping filter-chain.service - PipeWire filter chain daemon...
user: Stopping gnome-keyring-daemon.service - GNOME Keyring daemon...
user: Stopping mpris-proxy.service - Bluetooth mpris proxy...
user: Stopping pipewire-pulse.service - PipeWire PulseAudio...
user: Stopped filter-chain.service - PipeWire filter chain daemon.
user: Stopped pipewire-pulse.service - PipeWire PulseAudio.
user: Stopped gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Stopped mpris-proxy.service - Bluetooth mpris proxy.
user: m-dbus-connection: <WpDBusConnection:0x5619fdbac840> DBus connection closed: Underlying GIOStream returned 0 bytes on an async read
user: Stopping dbus.service - D-Bus User Message Bus...
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: m-dbus-connection: <WpDBusConnection:0x5619fdbac840> Trying to reconnect after core sync
user: wireplumber: stopped by signal: Terminated
user: Stopped dbus.service - D-Bus User Message Bus.
user: wireplumber: disconnected from pipewire
user: Stopped wireplumber.service - Multimedia Service Session Manager.
user: Stopping pipewire.service - PipeWire Multimedia Service...
user: Stopped pipewire.service - PipeWire Multimedia Service.
user: Removed slice session.slice - User Core Session Slice.
user: Stopped target basic.target - Basic System.
user: Stopped target paths.target - Paths.
user: Stopped target sockets.target - Sockets.
user: Stopped target timers.target - Timers.
user: Closed dbus.socket - D-Bus User Message Bus Socket.
user: Closed dirmngr.socket - GnuPG network certificate management daemon.
user: Closed gcr-ssh-agent.socket - GCR ssh-agent wrapper.
user: Closed gnome-keyring-daemon.socket - GNOME Keyring daemon.
user: Closed gpg-agent-browser.socket - GnuPG cryptographic agent and passphrase cache (access for web browsers).
user: Closed gpg-agent-extra.socket - GnuPG cryptographic agent and passphrase cache (restricted).
user: Stopping gpg-agent-ssh.socket - GnuPG cryptographic agent (ssh-agent emulation)...
user: Stopping gpg-agent.socket - GnuPG cryptographic agent and passphrase cache...
user: Closed keyboxd.socket - GnuPG public key management service.
user: Closed pipewire-pulse.socket - PipeWire PulseAudio.
user: Closed pipewire.socket - PipeWire Multimedia System Sockets.
user: Closed pk-debconf-helper.socket - debconf communication socket.
user: Stopping ssh-agent.socket - OpenSSH Agent socket...
user: Closed gpg-agent-ssh.socket - GnuPG cryptographic agent (ssh-agent emulation).
user: Closed gpg-agent.socket - GnuPG cryptographic agent and passphrase cache.
user: Closed ssh-agent.socket - OpenSSH Agent socket.
user: Removed slice app.slice - User Application Slice.
user: app.slice: Consumed 999ms CPU time, 94.3M memory peak.
user: Reached target shutdown.target - Shutdown.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261129143701.a9e2b18-1+ci20261129171749
pkg: cutefish-calendar 1.0~git20261129143701.06ea29d-1+ci20261129171749
pkg: cutefish-clock 1.0~git20261129143701.b7344db-1+ci20261129171749
pkg: cutefish-compositor 1.0~git20261130061507.a8cc67f-1
pkg: cutefish-computer-use 1.0~git20261114043322.785bf14-1+ci20261129171749
pkg: cutefish-core 1.0~git20261130025351.00d77d2-1
pkg: cutefish-desktop 1.0+git20261130025126.b067dbf
pkg: cutefish-disk-utility 1.0~git20261129143701.8ee5676-1+ci20261129171749
pkg: cutefish-dm 1.0~git20261130025351.00d77d2-1
pkg: cutefish-filemanager 1.0~git20261130025351.00d77d2-1
pkg: cutefish-framework 1.0~git20261130025351.00d77d2-1
pkg: cutefish-icon-theme 1.0~git20261130025351.00d77d2-1
pkg: cutefish-installer 1.0~git20261130031547.df6eabb-1
pkg: cutefish-plymouth-theme 1.0~git20261130032835.5e14188-1
pkg: cutefish-preview 1.0~git20261129143701.4973417-1+ci20261129171749
pkg: cutefish-qt-plugins 1.0~git20261130025351.00d77d2-1
pkg: cutefish-settings 1.0~git20261129152409.e0ce505-1+ci20261129171749
pkg: cutefish-system-monitor 1.0~git20261129143701.c7a537f-1+ci20261129171749
pkg: cutefish-terminal 1.0~git20261129143701.ce7eeab-1+ci20261129171749
pkg: cutefish-text-editor 1.0~git20261129143701.82f8b81-1+ci20261129171749
pkg: cutefish-toolkit 1.0~git20261130025351.00d77d2-1
pkg: cutefish-video-player 1.0~git20261129143701.b31015e-1+ci20261129171749
pkg: cutefish-wallpapers 1.0~git20261130025351.00d77d2-1
```
</details>

