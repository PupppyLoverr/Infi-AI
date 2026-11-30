## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: live user's processes 472 MB PSS (budget 200 MB: MISS); all userspace 549 MB; `free` used 802 MB

| MB | process |
|---:|---|
| 202 | cutefish-compos |
| 96 | cutefish-instal |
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
| 0 | head |

**apps**: live user's processes 1216 MB PSS (budget 1024 MB: MISS); all userspace 1352 MB; `free` used 1540 MB

| MB | process |
|---:|---|
| 266 | cutefish-compos |
| 103 | cutefish-clock |
| 96 | cutefish-filema |
| 85 | cutefish-instal |
| 85 | cutefish-calend |
| 84 | cutefish-system |
| 78 | cutefish-settin |
| 73 | cutefish-disk-u |
| 70 | packagekitd |
| 65 | cutefish-termin |
| 63 | cutefish-text-e |
| 57 | cutefish-calcul |
| 48 | cutefish-previe |
| 28 | cutefish-servic |
| 26 | cutefish-polkit |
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
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 2 | bash |
| 1 | systemd-timesyn |
| 1 | sh |

Root file system: 3104 MB

### virgl

No probe output (the boot did not reach the desktop).

