## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 384 MB PSS (live user's processes, less the live-only installer's 97 MB) (budget 200 MB: MISS); all userspace 557 MB; `free` used 800 MB

| MB | process |
|---:|---|
| 209 | cutefish-compos |
| 97 | cutefish-instal |
| 60 | cutefish-filema |
| 36 | cutefish-servic |
| 34 | cutefish-polkit |
| 14 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 7 | wireplumber |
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
| 0 | cron |

**apps**: session 1149 MB PSS (live user's processes, less the live-only installer's 80 MB) (budget 1024 MB: MISS); all userspace 1364 MB; `free` used 1661 MB

| MB | process |
|---:|---|
| 264 | cutefish-compos |
| 105 | cutefish-clock |
| 97 | cutefish-filema |
| 84 | cutefish-system |
| 83 | cutefish-calend |
| 80 | cutefish-instal |
| 78 | cutefish-settin |
| 73 | cutefish-disk-u |
| 70 | packagekitd |
| 65 | cutefish-termin |
| 63 | cutefish-text-e |
| 57 | cutefish-calcul |
| 48 | cutefish-servic |
| 48 | cutefish-previe |
| 25 | cutefish-polkit |
| 12 | cutefish-mountd |
| 10 | systemd |
| 8 | NetworkManager |
| 7 | wireplumber |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | dbus-daemon |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 2 | wpa_supplicant |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 2 | bash |
| 1 | systemd-timesyn |
| 1 | sh |

Root file system: 3108 MB

### virgl

**idle**: session 230 MB PSS (live user's processes, less the live-only installer's 67 MB) (budget 200 MB: MISS); all userspace 374 MB; `free` used 665 MB

| MB | process |
|---:|---|
| 100 | cutefish-compos |
| 67 | cutefish-instal |
| 33 | cutefish-filema |
| 28 | cutefish-servic |
| 25 | cutefish-polkit |
| 14 | packagekitd |
| 10 | systemd |
| 9 | NetworkManager |
| 7 | wireplumber |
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

**apps**: session 580 MB PSS (live user's processes, less the live-only installer's 51 MB) (budget 1024 MB: PASS); all userspace 747 MB; `free` used 1038 MB

| MB | process |
|---:|---|
| 87 | cutefish-compos |
| 52 | cutefish-calend |
| 51 | cutefish-instal |
| 49 | packagekitd |
| 49 | cutefish-clock |
| 47 | cutefish-filema |
| 43 | cutefish-system |
| 43 | cutefish-settin |
| 38 | cutefish-termin |
| 36 | cutefish-text-e |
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
| 6 | pipewire |
| 6 | ModemManager |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 3 | dbus-daemon |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 2 | bash |
| 1 | systemd-timesyn |

Root file system: 3108 MB

