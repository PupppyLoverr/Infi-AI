## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 240 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 332 MB; `free` used 642 MB

| MB | process |
|---:|---|
| 232 | cutefish-compos |
| 25 | packagekitd |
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
| 0 | head |
| 0 | cron |
| 0 | awk |

**apps**: session 931 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 1023 MB; `free` used 1289 MB

| MB | process |
|---:|---|
| 219 | cutefish-compos |
| 106 | cutefish-clock |
| 85 | cutefish-system |
| 82 | cutefish-calend |
| 81 | cutefish-settin |
| 76 | cutefish-text-e |
| 74 | cutefish-filema |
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

### virgl

**idle**: session 150 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: PASS); all userspace 242 MB; `free` used 553 MB

| MB | process |
|---:|---|
| 142 | cutefish-compos |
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
| 0 | head |
| 0 | cron |
| 0 | awk |

**apps**: session 482 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: PASS); all userspace 575 MB; `free` used 889 MB

| MB | process |
|---:|---|
| 81 | cutefish-compos |
| 52 | cutefish-clock |
| 52 | cutefish-calend |
| 47 | cutefish-settin |
| 46 | cutefish-system |
| 45 | cutefish-filema |
| 39 | cutefish-text-e |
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
| 3 | upowerd |
| 3 | polkitd |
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

Root file system: 3110 MB

