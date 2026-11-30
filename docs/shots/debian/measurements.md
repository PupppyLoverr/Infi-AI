## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 242 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 335 MB; `free` used 648 MB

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
| 3 | dbus-daemon |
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
| 0 | head |
| 0 | cron |
| 0 | awk |

**apps**: session 971 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1064 MB; `free` used 1323 MB

| MB | process |
|---:|---|
| 221 | cutefish-compos |
| 106 | cutefish-clock |
| 95 | cutefish-filema |
| 90 | cutefish-text-e |
| 85 | cutefish-system |
| 84 | cutefish-calend |
| 78 | cutefish-settin |
| 74 | cutefish-disk-u |
| 59 | cutefish-calcul |
| 49 | cutefish-previe |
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
| 3 | dbus-daemon |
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

Root file system: 3190 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1317 greeter tty1 no -
session: 4 103 cutefish-greeter - 1321 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1019 avahi-daemon: running [nexiloop.local]
ps: root 1089 /usr/bin/cutefish-dm
ps: root 1317 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1321 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1323 (sd-pam)
ps: cutefish-gr+ 1343 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1344 /usr/bin/cutefish-compositor --login
ps: root 1363 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1429 /bin/bash /usr/local/sbin/nexiloop-probe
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
dm.conf: [Autologin]
dm.conf: User=nexiloop
dm.conf: Relogin=true
sessions: cutefish-wayland.desktop
pkg: cutefish-calculator 1.0~git20261130025351.00d77d2-1
pkg: cutefish-calendar 1.0~git20261130025351.00d77d2-1
pkg: cutefish-clock 1.0~git20261130025351.00d77d2-1
pkg: cutefish-compositor 1.0~git20261130033056.402e802-1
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

