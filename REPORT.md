# nexiloopOS on Debian 13 + Cutefish

Implementing agent: Grok 4.7.

Branch: `cursor/nexiloop-debian-cutefish-f1bb`, based on the verified handoff
`ed7fc99a2` which itself sits on `antigravity/macos27-droppy-liquid-glass`
(`5d6a59b36`). The handoff bundle required that commit, contained the 22
squashed Cutefish subtree imports it claimed, and was fetched as `handoff`
before this work continued. No other rewrite branch was merged.

The host used for builds is Ubuntu 24.04. Wayland 1.23.1 was built and
installed under `/usr/local` because the distro package is 1.22 and the
toolkit requires 1.23. libjxl 0.7 (four-argument ICC calls) is supported next
to libjxl 0.9+ (three-argument calls). PDFium was fetched but the framework
package used for the compositor was configured with `-DCUTEFISH_WITH_PDF=OFF`
so the session clients could install without the PDFium link.

## What was built and run

| Piece | Result |
|---|---|
| cutefish-toolkit (Skia included) | Release build installed to `/usr/local`. Gallery and demo ran on the compositor. |
| cutefish-framework clients | Built and installed. PDF wrapper not linked into this build. |
| cutefish-compositor | Release build installed. Ran with `--no-drm --no-xwayland`. Shell modules (island, stage strip, spotlight, snap layouts, tour) are linked in and constructed at startup. |
| calculator, clock, text editor, calendar, settings, system monitor, disk utility | Built, installed, and each drew a real frame on that compositor. |
| nexiloop setup assistant | Built against the toolkit and drew its first page on the compositor. |
| nexiloop settings, settingsd, wl-glass, macapps, winapps, setup helper | `cargo test` / `self-test` passed. Settings drew all 19 panes on Xvfb. |
| cutefish-computer-use | `cargo test`: 20 passed, including look/undo/scene and hide-refusal. |
| installer fast image copy | Standalone test copied 3 MiB with `copy_file_range` and checked the bytes. |
| branding deb | `nexiloop-branding_0.1.0_all.deb` and `nexiloop-desktop-tools_0.1.0_amd64.deb` built with `dpkg-deb`. |

Frames from compositor clients were read back from the Skia surface the app
had just drawn (`NEXILOOP_FRAME_DUMP`). Settings panes were also captured from
the Xvfb root window. Neither set is a mockup.

## §6 surface inventory

| Surface | Status | Evidence |
|---|---|---|
| Firmware / systemd-boot / live ISO | not done | No live-build ISO and no QEMU guest boot. `ci/vm/make-rootfs.sh` is still the handoff scaffold. This VM has no `/boot` kernel and no DRM device. |
| Plymouth nL splash | partial | Theme script and `.plymouth` file are in `os/nexiloop/branding/plymouth`. Not run under Plymouth. |
| Installer fast image copy | partial | `copyImageFile` is in the installer and tested on files. Not timed on a disk image inside a live session. |
| Setup assistant, 16 pages | partial | Toolkit app shows Hello and the other page strings, with Back/Continue. Screenshot is page 1. The helper records locale, name, user and zone (`self-test` passed). Not all 16 pages were captured. |
| 19 greetings | partial | The list is in `greetings.h` and `branding/greetings.txt`. Login draws the current one. Plymouth shows greeting 0 (`Welcome`) only. |
| Login / dm | partial | `cutefish-dm` was not rebuilt. Lock/login layout code is in the compositor auth view (compiled into the running compositor) and was not given its own frame dump. |
| Menu bar | partial | Height is 30 px. The user menu is labelled `nL` and contains About, Settings, Sleep, Restart, Shut down, Lock, Log out. Compiled and constructed. No composite menu-bar screenshot: headless mode does not scan out. |
| Dock | partial | Corner radius is 0.46 of the dock thickness. Glass rim follows the theme (1.4 px). Same scan-out gap. |
| Control Center | partial | Cutefish module is still the one that runs. Theme material is read from `services.conf`. Not opened in a screenshot. |
| Notch / Dynamic Island | partial | `shell/nexiloop/island.cpp` is a real shell window: idle pill, compact peek, and lazy pages (music, clipboard, shelf with drop, tools, calendar, face, widgets, pomodoro timer, storage via `statvfs`, ALSA cards, AI usage file, recording, reply, approval). `NEXILOOP_TOUR=1` walks them. No island screenshot without scan-out. |
| Spotlight | partial | Capsule with All/Apps/Files/Actions/Clipboard/Ask, key 1–6 and Tab, Ask launches `cutefish-webkit` or `xdg-open`. Same scan-out gap. |
| Notifications | partial | Cutefish notification module is unchanged and linked. Not screenshotted. |
| Lock screen layouts | partial | Classic, Depth, Lyrics, Playing Next, Editorial, Glance cycle from a button and are stored as `LockScreen/Layout`. Code compiled. No lock-screen frame. |
| Window management | partial | Snap layouts (halves, quarters, thirds, fill) apply through the existing snap events or `setBounds`. The green caption button calls the chooser. Stage strip lists normal windows, draws tilted cards, and activates on click. Overview, switcher and hot corners are the existing Cutefish ones. Not screenshotted. |
| Desktop wallpaper and widgets | partial | Default wallpaper is `/usr/share/backgrounds/nexiloop/sea-sunset.png` when that file is installed. The five user images are in `os/nexiloop/branding/wallpapers`. Widgets live in the island, not on the desktop. |
| Screenshot tool, OSD, power panel | partial | Existing Cutefish modules. Not screenshotted. |
| Cupertino Settings, 19 panes | done for the front end and the bridge | Rust settings window, one pane per spec row, writing Cutefish INI via settingsd. 19 framebuffer shots plus 19 Xvfb shots. It is this app, not a vendored copy of orafaelfragoso/cupertino. Cutefish Settings remains installed and was screenshotted separately. |
| Files | partial | Sidebar places for Mac Apps, Windows Apps and tag folders are written in `places.cpp`. The file manager package was not built (FUSE, SMB, MTP, LZFSE). Column and gallery views were not added. |
| nexiloop Terminal (zgx) | not done as a new build | `apps/terminal` is still the zgx terminal on this branch (`zgx@3218e80e`). It was not rebuilt here. `nexiloop-wl-glass` probes `cutefish_surface_blur_v1` and encodes the 1.4 px rim; it does not yet attach that blur to the zgx surface. |
| Terminal (Basic) | not done | Cutefish Terminal was imported and not built (`libghostty-vt` / Zig fetch). |
| Agent tools | partial | Tools are in the computer-use fork: look get/set, undo, skins, scene PNG (no code execution), ask/answer, hide/show with approval and critical-element refusal, agent desktop spawn of `cutefish-compositor --no-drm`. Unit tests passed. No agent-desktop screenshot. |
| Ask / WebKit | not done | WebKit was not imported. Ask falls back to `xdg-open`. |
| Preview, video player | not done | Not built. Preview needs the PDFium wrapper. |
| Mac apps | partial | Installer copies an `.app`, writes a desktop entry, offers a Linux build for known bundle ids, and otherwise records why Darling did not run it. `self-test` passed. No Darling binary and no sample GUI Mac app. |
| Windows apps | partial | One prefix per app, DXVK/VKD3D noted, catalogue for VS Code and Chrome. `self-test` passed. Wine was not installed, so no `.exe` window was screenshotted. |

## Screenshots

Compositor client frames (`artifacts/screenshots/`):

- `calculator.png`, `clock.png`, `text-editor.png`, `calendar.png`
- `settings.png` (Cutefish Settings)
- `system-monitor.png`, `disk-utility.png`
- `toolkit-gallery.png`, `toolkit-demo.png`
- `setup-assistant.png`

Rust settings, framebuffer and the Xvfb root for each pane:

- `settings-appearance`, `settings-dock`, `settings-control`, `settings-menu`,
  `settings-wallpaper`, `settings-displays`, `settings-wifi`, `settings-bluetooth`,
  `settings-sound`, `settings-battery`, `settings-accessibility`, `settings-lock`,
  `settings-notifications`, `settings-focus`, `settings-keyboard`, `settings-general`,
  `settings-mac`, `settings-windows`, `settings-defaults`
- each has `.png` and `-xvfb.png`

## Tests

- `cargo test` in `os/nexiloop`: settingsd round-trip (24 keys) and wl-glass fixed-point.
- `nexiloop-settings --self-test`, `nexiloop-settingsd self-test`, `nexiloop-macapps self-test`, `nexiloop-winapps self-test`, `nexiloop-setup-helper self-test`, `nexiloop-wl-glass self-test`.
- `cargo test` in `os/cutefish/computer-use`: 20 passed.
- `fastcopy_test`: 3 MiB image copy matched.

## Honest gaps

The shell features are in the compositor binary and the process starts, but this
machine has no DRM device, so the compositor cannot scan out the menu bar, dock,
island, lock screen or a wallpaper. Client windows were captured by reading the
GL surface they drew. A live ISO, QEMU install, Plymouth boot, Darling GUI,
Wine window, zgx terminal build, WebKit, Preview and the file manager package
are not done. The Arch/Hyprland tree was left in place because those gates are
not green.
