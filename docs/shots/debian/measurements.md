## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 240 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 332 MB; `free` used 618 MB

| MB | process |
|---:|---|
| 233 | cutefish-compos |
| 25 | packagekitd |
| 10 | systemd |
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

**apps**: session 934 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1026 MB; `free` used 1291 MB

| MB | process |
|---:|---|
| 219 | cutefish-compos |
| 111 | cutefish-clock |
| 85 | cutefish-system |
| 82 | cutefish-calend |
| 80 | cutefish-settin |
| 76 | cutefish-filema |
| 74 | cutefish-disk-u |
| 68 | cutefish-text-e |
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
session: 3 103 cutefish-greeter seat0 1301 greeter tty1 no -
session: 4 103 cutefish-greeter - 1306 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1006 avahi-daemon: running [nexiloop.local]
ps: root 1074 /usr/bin/cutefish-dm
ps: root 1301 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1306 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1308 (sd-pam)
ps: cutefish-gr+ 1328 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1329 /usr/bin/cutefish-compositor --login
ps: root 1348 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1413 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: The CPPC feature is supported but currently disabled by the BIOS.
journal: Please enable it if your BIOS has the CPPC option.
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
user: cutefish.wayland: Shutting down
user: Output scheduling "Virtual-1" duration-ms 7453 process-CPU-ms 6514.48 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 33 KMS-commits 32 normal-commits 32 unique-completions 31 missed-slots 19 late-demand 0 requests 260 coalesced 256 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18581 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 200 59 0
user: Output scheduling "Virtual-1" duration-ms 7455 process-CPU-ms 6516.37 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 33 KMS-commits 32 normal-commits 32 unique-completions 31 missed-slots 19 late-demand 0 requests 260 coalesced 256 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18581 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 200 59 0
user: Activating special unit exit.target...
user: Stopped target default.target - Main User Target.
user: Stopping filter-chain.service - PipeWire filter chain daemon...
user: Stopping gnome-keyring-daemon.service - GNOME Keyring daemon...
user: Stopping mpris-proxy.service - Bluetooth mpris proxy...
user: Stopping pipewire-pulse.service - PipeWire PulseAudio...
user: Stopped gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Stopped filter-chain.service - PipeWire filter chain daemon.
user: Stopped pipewire-pulse.service - PipeWire PulseAudio.
user: Stopped mpris-proxy.service - Bluetooth mpris proxy.
user: m-dbus-connection: <WpDBusConnection:0x555abf50a8a0> DBus connection closed: Underlying GIOStream returned 0 bytes on an async read
user: Stopping dbus.service - D-Bus User Message Bus...
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: Stopped dbus.service - D-Bus User Message Bus.
user: m-dbus-connection: <WpDBusConnection:0x555abf50a8a0> Trying to reconnect after core sync
user: wireplumber: stopped by signal: Terminated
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
user: app.slice: Consumed 696ms CPU time, 88.4M memory peak.
user: Reached target shutdown.target - Shutdown.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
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

**idle**: session 150 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: PASS); all userspace 242 MB; `free` used 574 MB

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

**apps**: session 488 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 579 MB; `free` used 916 MB

| MB | process |
|---:|---|
| 82 | cutefish-compos |
| 53 | cutefish-clock |
| 52 | cutefish-calend |
| 46 | cutefish-system |
| 46 | cutefish-settin |
| 46 | cutefish-filema |
| 40 | cutefish-text-e |
| 36 | cutefish-calcul |
| 31 | cutefish-disk-u |
| 28 | cutefish-previe |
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
| 0 | cron |

Root file system: 3189 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1311 greeter tty1 no -
session: 4 103 cutefish-greeter - 1316 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1020 avahi-daemon: running [nexiloop.local]
ps: root 1089 /usr/bin/cutefish-dm
ps: root 1311 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1316 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1318 (sd-pam)
ps: cutefish-gr+ 1338 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1339 /usr/bin/cutefish-compositor --login
ps: root 1350 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1416 /bin/bash /usr/local/sbin/nexiloop-probe
journal: Speculative Return Stack Overflow: IBPB-extending microcode not applied!
journal: Speculative Return Stack Overflow: WARNING: See https://kernel.org/doc/html/latest/admin-guide/hw-vuln/srso.html for mitigation options.
journal: amd_pstate: The CPPC feature is supported but currently disabled by the BIOS.
journal: Please enable it if your BIOS has the CPPC option.
journal: amd_pstate: the _CPC object is not present in SBIOS or ACPI disabled
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: clocksource: Long readout interval, skipping watchdog check: cs_nsec: 1032271343 wd_nsec: 1032271382
dm: Started cutefish-dm.service - Cutefish Display Manager.
dm: pam_unix(cutefish-dm:session): session opened for user nexiloop(uid=1000) by nexiloop(uid=0)
dm: gkr-pam: couldn't unlock the login keyring.
dm: pam_env(cutefish-dm:session): deprecated reading of user environment enabled
dm: warning: Cannot switch to the session on VT 2 - ending it
dm: pam_unix(cutefish-dm-greeter:session): session opened for user cutefish-greeter(uid=103) by cutefish-greeter(uid=0)
user: cutefish.session: cutefish-filemanager exited: 15 (crashed)
user: cutefish.wayland: Trusted shell client disconnected
user: cutefish.wayland: Shutting down
user: Output scheduling "Virtual-1" duration-ms 8892 process-CPU-ms 3377.16 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 54 KMS-commits 53 normal-commits 53 unique-completions 52 missed-slots 20 late-demand 0 requests 343 coalesced 335 failures 0 stale-completions 0 skipped 3 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 19810 draw-budget-ms 16.6667 slowest-draw-ms 665.725 reasons startup/resume/scene/surface/decoration 1 0 256 86 0
user: Output scheduling "Virtual-1" duration-ms 8893 process-CPU-ms 3378.14 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 54 KMS-commits 53 normal-commits 53 unique-completions 52 missed-slots 20 late-demand 0 requests 343 coalesced 335 failures 0 stale-completions 0 skipped 3 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 19810 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 256 86 0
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
user: Stopping dbus.service - D-Bus User Message Bus...
user: wireplumber: stopped by signal: Terminated
user: Stopping wireplumber.service - Multimedia Service Session Manager...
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
user: app.slice: Consumed 903ms CPU time, 92.9M memory peak.
user: Reached target shutdown.target - Shutdown.
user: Finished systemd-exit.service - Exit the Session.
user: Reached target exit.target - Exit the Session.
user: pam_unix(systemd-user:session): session closed for user nexiloop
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

