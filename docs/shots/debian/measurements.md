## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 241 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 333 MB; `free` used 638 MB

| MB | process |
|---:|---|
| 233 | cutefish-compos |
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

**apps**: session 931 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1023 MB; `free` used 1311 MB

| MB | process |
|---:|---|
| 218 | cutefish-compos |
| 106 | cutefish-clock |
| 86 | cutefish-system |
| 82 | cutefish-calend |
| 78 | cutefish-settin |
| 77 | cutefish-filema |
| 74 | cutefish-disk-u |
| 71 | cutefish-text-e |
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
session: 3 103 cutefish-greeter seat0 1316 greeter tty1 no -
session: 4 103 cutefish-greeter - 1320 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1018 avahi-daemon: running [nexiloop.local]
ps: root 1088 /usr/bin/cutefish-dm
ps: root 1316 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1320 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1322 (sd-pam)
ps: cutefish-gr+ 1342 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1343 /usr/bin/cutefish-compositor --login
ps: root 1362 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1427 /bin/bash /usr/local/sbin/nexiloop-probe
journal: RETBleed: WARNING: Spectre v2 mitigation leaves CPU vulnerable to RETBleed attacks, data leaks possible!
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
```
</details>

### virgl

**idle**: session 150 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: PASS); all userspace 242 MB; `free` used 557 MB

| MB | process |
|---:|---|
| 142 | cutefish-compos |
| 25 | packagekitd |
| 11 | systemd |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | ModemManager |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | upowerd |
| 3 | polkitd |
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

**apps**: session 483 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 575 MB; `free` used 874 MB

| MB | process |
|---:|---|
| 82 | cutefish-compos |
| 52 | cutefish-clock |
| 51 | cutefish-calend |
| 46 | cutefish-system |
| 46 | cutefish-settin |
| 45 | cutefish-filema |
| 40 | cutefish-text-e |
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

Root file system: 3189 MB

<details><summary>Session diagnostics</summary>

```
session: 3 103 cutefish-greeter seat0 1320 greeter tty1 no -
session: 4 103 cutefish-greeter - 1325 manager-early - no -
session 3: Name=cutefish-greeter Type=wayland Class=greeter State=active LockedHint=no
session 4: Name=cutefish-greeter Type=unspecified Class=manager-early State=active LockedHint=no
ps: avahi 1027 avahi-daemon: running [nexiloop.local]
ps: root 1097 /usr/bin/cutefish-dm
ps: root 1320 /usr/libexec/cutefish-dm-helper
ps: cutefish-gr+ 1325 /usr/lib/systemd/systemd --user
ps: cutefish-gr+ 1327 (sd-pam)
ps: cutefish-gr+ 1347 /usr/bin/dbus-daemon --session --address=systemd: --nofork --nopidfile --systemd-activation --syslog-only
ps: cutefish-gr+ 1348 /usr/bin/cutefish-compositor --login
ps: root 1359 /bin/bash /usr/local/sbin/nexiloop-probe
ps: root 1424 /bin/bash /usr/local/sbin/nexiloop-probe
journal: RETBleed: WARNING: Spectre v2 mitigation leaves CPU vulnerable to RETBleed attacks, data leaks possible!
journal: acpi PNP0A03:00: fail to add MMCONFIG information, can't access extended configuration space under this bridge
journal: The group `powerdev' does not exist.
journal: The group `scanner' does not exist.
journal: The group `debian-tor' does not exist.
journal: gkr-pam: couldn't unlock the login keyring.
journal: clocksource: Long readout interval, skipping watchdog check: cs_nsec: 1016415431 wd_nsec: 1016414936
```
</details>

