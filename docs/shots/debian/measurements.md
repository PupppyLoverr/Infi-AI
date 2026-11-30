## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 239 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 332 MB; `free` used 639 MB

| MB | process |
|---:|---|
| 231 | cutefish-compos |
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

**apps**: session 925 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1018 MB; `free` used 1293 MB

| MB | process |
|---:|---|
| 217 | cutefish-compos |
| 108 | cutefish-clock |
| 86 | cutefish-system |
| 82 | cutefish-calend |
| 81 | cutefish-settin |
| 74 | cutefish-filema |
| 73 | cutefish-disk-u |
| 68 | cutefish-text-e |
| 60 | cutefish-calcul |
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
| 2 | dbus-daemon |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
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
session: 3 103 cutefish-greeter seat0 1305 greeter tty1 no -
session: 4 103 cutefish-greeter - 1310 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1013 avahi-daemon: running [nexiloop.local]
ps: root 1082 /usr/bin/cutefish-dm
ps: root 1305 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1310 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1312 (sd-pam)
ps: cutefish-gr+ 1332 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1333 /usr/bin/cutefish-compositor --login
ps: root 1352 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1417 /bin/bash /usr/local/sbin/nexiloop-probe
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
user: cutefish.session: cutefish-filemanager exited: 15 (crashed)
user: cutefish.wayland: Trusted shell client disconnected
user: cutefish.wayland: Shutting down
user: Output scheduling "Virtual-1" duration-ms 7266 process-CPU-ms 7852.66 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 33 KMS-commits 32 normal-commits 32 unique-completions 31 missed-slots 23 late-demand 0 requests 287 coalesced 282 failures 0 stale-completions 0 skipped 1 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18869 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 214 72 0
user: Output scheduling "Virtual-1" duration-ms 7268 process-CPU-ms 7854.49 refresh-Hz 74.9938 pacing-Hz 60 period-ns 16666667 renders 33 KMS-commits 32 normal-commits 32 unique-completions 31 missed-slots 23 late-demand 0 requests 287 coalesced 282 failures 0 stale-completions 0 skipped 1 direct-scanout-frames 0 overlay-frames 0 plane-test-failures 0 scanout-import-failures 0 hardware-cursor true last-kernel-sequence 0 last-kernel-time-ms 18869 draw-budget-ms 5.55556 slowest-draw-ms 0 reasons startup/resume/scene/surface/decoration 1 0 214 72 0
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
user: app.slice: Consumed 805ms CPU time, 87.6M memory peak.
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

No probe output (the boot did not reach the desktop).

