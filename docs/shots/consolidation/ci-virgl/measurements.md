## nexiloopOS on Debian 13 + Cutefish: measurements

### virgl

**idle**: session 271 MB PSS (live user's processes, less the live-only installer's 65 MB) (budget 200 MB: MISS); all userspace 411 MB; `free` used 670 MB

| MB | process |
|---:|---|
| 132 | cutefish-compos |
| 65 | cutefish-instal |
| 34 | cutefish-filema |
| 28 | cutefish-servic |
| 26 | cutefish-polkit |
| 11 | packagekitd |
| 10 | systemd |
| 9 | wireplumber |
| 9 | NetworkManager |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | systemd-journal |
| 4 | systemd-udevd |
| 4 | dbus-daemon |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 3 | cutefish-sessio |
| 3 | cutefish-clock- |
| 3 | cutefish-calend |
| 3 | cutefish-apprun |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | nexiloop-settin |
| 2 | cutefish-dm-hel |
| 1 | systemd-timesyn |
| 1 | power-profiles- |
| 1 | cutefish-dm |
| 1 | avahi-daemon |
| 1 | at-spi-bus-laun |
| 1 | accounts-daemon |
| 0 | sort |
| 0 | sleep |
| 0 | rtkit-daemon |
| 0 | nexiloop-probe |

**apps**: session 620 MB PSS (live user's processes, less the live-only installer's 54 MB) (budget 1024 MB: PASS); all userspace 767 MB; `free` used 1087 MB

| MB | process |
|---:|---|
| 10 | OPENED |
| 128 | cutefish-compos |
| 58 | cupertino-setti |
| 54 | cutefish-instal |
| 51 | cutefish-calend |
| 50 | cutefish-clock |
| 49 | cutefish-filema |
| 43 | cutefish-system |
| 39 | cutefish-disk-u |
| 35 | cutefish-text-e |
| 32 | cutefish-calcul |
| 25 | packagekitd |
| 24 | cutefish-previe |
| 21 | cutefish-servic |
| 18 | cutefish-polkit |
| 12 | cutefish-mountd |
| 11 | systemd |
| 9 | wireplumber |
| 8 | NetworkManager |
| 6 | xdg-desktop-por |
| 6 | udisksd |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | systemd-journal |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | dbus-daemon |
| 3 | wpa_supplicant |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | cutefish-sessio |
| 2 | cutefish-clock- |
| 2 | cutefish-apprun |
| 1 | xdg-document-po |
| 1 | systemd-timesyn |

**Installed size** (sum of Installed-Size): 2055 MiB = 2.15 GB decimal (budget 2.0 GB: MISS); live root used 36 MB

<details><summary>40 largest packages (MiB)</summary>

- 124 cutefish-webkit
- 123 libllvm19
- 111 firmware-iwlwifi
- 106 linux-image-6.12.117+deb13-amd64
- 89 firmware-amd-graphics
- 45 nexiloop-terminal
- 41 fonts-noto-core
- 40 mesa-libgallium
- 36 libicu76
- 30 cupertino-settings
- 30 libgtk-3-common
- 28 firmware-intel-graphics
- 26 libflite1
- 26 libz3-4
- 25 samba-libs
- 22 iso-codes
- 21 intel-microcode
- 20 fonts-inter
- 18 firmware-realtek
- 18 coreutils
- 17 intel-media-va-driver
- 17 grub-common
- 16 libx265-215
- 16 libavcodec61
- 16 libcodec2-1.2
- 15 libgtk-4-common
- 15 locales
- 13 libavfilter10
- 13 firmware-intel-misc
- 13 adwaita-icon-theme
- 12 libc6
- 11 libqt6gui6
- 10 libgtk-4-1
- 10 fcitx5-data
- 10 cutefish-toolkit
- 10 fonts-noto-color-emoji
- 10 cutefish-compositor
- 10 nexiloop-branding
- 9 udev
- 9 libmagic-mgc
</details>

**boot**: blame: 2.951s live-config.service; blame: 1.304s ldconfig.service; blame: 766ms dev-sr0.device; blame: 658ms plymouth-quit-wait.service; blame: 395ms dev-loop0.device; blame: 249ms NetworkManager.service; blame: 213ms plymouth-start.service; blame: 191ms accounts-daemon.service (zram wait: no)

**seat**: seatd: unknown ok not-installed; session 1 user=nexi seat=seat0 vt=2 type=wayland; session 2 user=nexi seat=- vt=0 type=unspecified; LIBSEAT_BACKEND=

**divert**: diversion of /usr/share/backgrounds/cutefishos/default.jpg to /usr/share/backgrounds/cutefishos/default.jpg.cutefish by nexiloop-branding; diversion of /usr/bin/cutefish-installer to /usr/bin/cutefish-installer.cutefish by nexiloop-installer; diversion of /etc/lsb-release to /etc/lsb-release.debian by nexiloop-branding; diversion of /usr/bin/cutefish-compositor to /usr/bin/cutefish-compositor.cutefish by nexiloop-compositor; diversion of /usr/bin/cutefish-filemanager to /usr/bin/cutefish-filemanager.cutefish by nexiloop-filemanager; diversion of /usr/bin/cutefish-computer-use to /usr/bin/cutefish-computer-use.cutefish by nexiloop-computer-use; diversion of /usr/share/applications/cutefish-reef.desktop to /usr/share/nexiloop/macapps/cutefish-reef.desktop.diverted by nexiloop-macapps; diversion of /usr/libexec/cutefish-installer-service to /usr/libexec/cutefish-installer-service.cutefish by nexiloop-installer; diversion of /usr/lib/os-release to /usr/lib/os-release.debian by nexiloop-branding

**render**: virtio-pci

