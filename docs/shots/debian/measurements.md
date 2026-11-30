## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 242 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 334 MB; `free` used 634 MB

| MB | process |
|---:|---|
| 234 | cutefish-compos |
| 24 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | upowerd |
| 3 | polkitd |
| 3 | cutefish-dm-hel |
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

**apps**: session 928 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1020 MB; `free` used 1271 MB

| MB | process |
|---:|---|
| 221 | cutefish-compos |
| 105 | cutefish-clock |
| 85 | cutefish-system |
| 83 | cutefish-calend |
| 78 | cutefish-settin |
| 76 | cutefish-filema |
| 73 | cutefish-disk-u |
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
| 3 | upowerd |
| 3 | polkitd |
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
session: 3 103 cutefish-greeter seat0 1318 greeter tty1 no -
session: 4 103 cutefish-greeter - 1323 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1023 avahi-daemon: running [nexiloop.local]
ps: root 1092 /usr/bin/cutefish-dm
ps: root 1318 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1323 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1325 (sd-pam)
ps: cutefish-gr+ 1345 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1346 /usr/bin/cutefish-compositor --login
ps: root 1365 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1430 /bin/bash /usr/local/sbin/nexiloop-probe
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
user: Output scheduling "Virtual-1" duration-ms 6993 process-CPU-ms 7000.26 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 35 KMS-commits 34 normal-commits 34 unique-completions 33 missed-slots 10 late-demand 0 requests 245 coalesced 240 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18571 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 187 57 0
user: Output scheduling "Virtual-1" duration-ms 6994 process-CPU-ms 7001.67 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 35 KMS-commits 34 normal-commits 34 unique-completions 33 missed-slots 10 late-demand 0 requests 245 coalesced 240 failures 0 stale-completions 0 skipped 0 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18571 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 187 57 0
user: Activating special unit exit.target...
user: Stopped target default.target - Main User Target.
user: Stopping filter-chain.service - PipeWire filter chain daemon...
user: Stopping gnome-keyring-daemon.service - GNOME Keyring daemon...
user: Stopping mpris-proxy.service - Bluetooth mpris proxy...
user: Stopping pipewire-pulse.service - PipeWire PulseAudio...
user: Stopped filter-chain.service - PipeWire filter chain daemon.
user: Stopped gnome-keyring-daemon.service - GNOME Keyring daemon.
user: Stopped mpris-proxy.service - Bluetooth mpris proxy.
user: Stopping dbus.service - D-Bus User Message Bus...
user: Stopped pipewire-pulse.service - PipeWire PulseAudio.
user: Stopping wireplumber.service - Multimedia Service Session Manager...
user: wireplumber: stopped by signal: Terminated
user: m-dbus-connection: <WpDBusConnection:0x555efe67ba20> DBus connection closed: Underlying GIOStream returned 0 bytes on an async read
user: m-dbus-connection: <WpDBusConnection:0x555efe67ba20> Trying to reconnect after core sync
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
user: app.slice: Consumed 691ms CPU time, 87.7M memory peak.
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
pkg: cutefish-compositor 1.0~git20261129171524.bebbcf1-1+ci20261129171749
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

No probe output (the boot did not reach the desktop).

