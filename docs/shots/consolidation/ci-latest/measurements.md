## nexiloopOS on Debian 13 + Cutefish: measurements

### llvmpipe

**idle**: session 410 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 200 MB: MISS); all userspace 504 MB; `free` used 990 MB

| MB | process |
|---:|---|
| 260 | cutefish-compos |
| 86 | cutefish-filema |
| 11 | systemd |
| 11 | store |
| 10 | packagekitd |
| 9 | wireplumber |
| 9 | NetworkManager |
| 9 | cutefish-servic |
| 6 | pipewire |
| 6 | ModemManager |
| 5 | https |
| 5 | http |
| 5 | cutefish-polkit |
| 4 | systemd-udevd |
| 3 | systemd-journal |
| 3 | polkitd |
| 3 | gnome-keyring-d |
| 3 | dbus-daemon |
| 3 | cutefish-sessio |
| 3 | cutefish-clock- |
| 3 | cutefish-calend |
| 3 | cutefish-apprun |
| 3 | apt-get |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | sudo |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | nexiloop-settin |
| 2 | cutefish-dm-hel |
| 1 | systemd-timesyn |
| 1 | systemd-oomd |
| 1 | sqv |
| 1 | power-profiles- |
| 1 | nexiloop-probe |
| 1 | cutefish-dm |
| 1 | accounts-daemon |
| 0 | timeout |

**apps**: session 1271 MB PSS (live user's processes, less the live-only installer's 0 MB) (budget 1024 MB: MISS); all userspace 1336 MB; `free` used 1845 MB

| MB | process |
|---:|---|
| 10 | OPENED |
| 478 | cutefish-compos |
| 108 | cutefish-clock |
| 88 | nexiloop-termin |
| 82 | cutefish-system |
| 80 | cutefish-calend |
| 70 | cutefish-disk-u |
| 60 | cupertino-setti |
| 58 | cutefish-filema |
| 53 | cutefish-text-e |
| 47 | cutefish-previe |
| 45 | cutefish-calcul |
| 16 | python3 |
| 12 | cutefish-mountd |
| 11 | systemd |
| 9 | wireplumber |
| 8 | NetworkManager |
| 7 | xdg-desktop-por |
| 7 | pipewire |
| 7 | cutefish-servic |
| 6 | udisksd |
| 6 | ModemManager |
| 5 | runuser |
| 4 | systemd-udevd |
| 4 | systemd-journal |
| 4 | cutefish-polkit |
| 3 | polkitd |
| 3 | nexiloop-settin |
| 3 | gnome-keyring-d |
| 3 | dbus-daemon |
| 2 | upowerd |
| 2 | systemd-logind |
| 2 | (sd-pam) |
| 2 | pipewire-pulse |
| 2 | cutefish-sessio |
| 2 | cutefish-apprun |
| 2 | bash |
| 1 | xdg-document-po |
| 1 | systemd-timesyn |

**Installed size** (sum of Installed-Size): 2321 MiB = 2.43 GB decimal (budget 2.0 GB: MISS); live root used 89 MB

<details><summary>40 largest packages (MiB)</summary>

- 124 cutefish-webkit
- 123 libllvm19
- 111 firmware-iwlwifi
- 108 nexiloop-notes
- 106 linux-image-6.12.122+deb13-amd64
- 89 firmware-amd-graphics
- 79 mesa-vulkan-drivers
- 45 nexiloop-terminal
- 41 fonts-noto-core
- 40 mesa-libgallium
- 36 libicu76
- 30 cupertino-settings
- 30 libgtk-3-common
- 28 libperl5.40
- 28 firmware-intel-graphics
- 26 libflite1
- 26 libz3-4
- 25 samba-libs
- 22 iso-codes
- 21 intel-microcode
- 20 fonts-inter
- 19 perl-modules-5.40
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
- 11 cutefish-toolkit
- 11 libqt6gui6
- 10 libgtk-4-1
- 10 fcitx5-data
- 10 fonts-noto-color-emoji
</details>

**boot**: blame: 2.478s live-config.service; blame: 1.070s ldconfig.service; blame: 736ms plymouth-quit-wait.service; blame: 533ms dev-sr0.device; blame: 236ms plymouth-start.service; blame: 229ms dev-loop0.device; blame: 176ms user@1000.service; blame: 170ms NetworkManager.service (zram wait: no)

**seat**: seatd: unknown ok not-installed; session 1 user=nexi seat=seat0 vt=2 type=wayland; session 2 user=nexi seat=- vt=0 type=unspecified; LIBSEAT_BACKEND=

**divert**: diversion of /etc/issue.net to /etc/issue.net.debian by nexiloop-branding; diversion of /etc/xdg/autostart/cutefish-installer.desktop to /etc/xdg/autostart/cutefish-installer.desktop.cutefish by nexiloop-installer; diversion of /usr/share/backgrounds/cutefishos/default.jpg to /usr/share/backgrounds/cutefishos/default.jpg.cutefish by nexiloop-branding; diversion of /usr/bin/cutefish-installer to /usr/bin/cutefish-installer.cutefish by nexiloop-installer; diversion of /etc/lsb-release to /etc/lsb-release.debian by nexiloop-branding; diversion of /usr/bin/cutefish-compositor to /usr/bin/cutefish-compositor.cutefish by nexiloop-compositor; diversion of /usr/bin/cutefish-filemanager to /usr/bin/cutefish-filemanager.cutefish by nexiloop-filemanager; diversion of /usr/bin/cutefish-computer-use to /usr/bin/cutefish-computer-use.cutefish by nexiloop-computer-use; diversion of /usr/share/applications/cutefish-installer.desktop to /usr/share/applications/cutefish-installer.desktop.cutefish by nexiloop-installer; local diversion of /usr/share/wayland-sessions/cutefish-wayland.desktop to /usr/share/wayland-sessions/cutefish-wayland.desktop.cutefish; diversion of /usr/share/applications/cutefish-reef.desktop to /usr/share/nexiloop/macapps/cutefish-reef.desktop.diverted by nexiloop-macapps; diversion of /usr/libexec/cutefish-installer-service to /usr/libexec/cutefish-installer-service.cutefish by nexiloop-installer; diversion of /etc/issue to /etc/issue.debian by nexiloop-branding; diversion of /usr/lib/os-release to /usr/lib/os-release.debian by cutefish-release; diversion of /usr/share/cutefish/fastfetch/logo.txt to /usr/share/cutefish/fastfetch/logo.txt.cutefish by nexiloop-branding

**render**: virtio-pci

