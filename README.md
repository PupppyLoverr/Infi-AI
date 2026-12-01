# Solyra OS

A modern, macOS 27 Golden Gate + Droppy inspired Linux desktop operating system built on **Arch Linux**, **Hyprland 0.57 (Lua)**, **Quickshell (Qt 6 / QML)**, and native **Rust** desktop apps (`cupertino-files` Finder and `zgx` Luau Terminal).

## Architecture & Current Stack

| Layer | Implementation | Location |
|---|---|---|
| Base OS & Live ISO | Arch Linux + `archiso` releng + Btrfs/Snapper installer (`solyra-install`) | `iso/`, `iso/packages.solyra`, `pkg/` |
| Compositor & Glass Blur | Hyprland 0.57.2 (Lua config, acrylic curved-edge lensing, spring curves) | `shell/hypr/hyprland.lua` |
| Desktop Shell | Quickshell 0.3.2 (Qt 6 / QML) — Menu Bar, Dynamic Island, Dock, Control Center, Spotlight, Lock Screen, Notifications, Mission Control, Snap Layouts, App Switcher, Session Agent, Screenshot Tool | `shell/qs/` |
| Finder (File Manager) | Cupertino Files (`cupertino-files`) with Hyprland fallback CSD macOS traffic lights, live `look.json` Dark/Light sync, Icon/List/Column/Gallery views, and `solyra-term` integration | `third-party/cupertino/`, `pkg/solyra-files/` |
| Terminal & AI Agent | `solyra-term` (`zgx` Rust + Luau) with split panes, session daemon, plugins, and in-place Agent Mode (`claude`/`codex` CLI argv wiring & cancellation) | `apps/terminal/`, `pkg/solyra-term/` |
| Universal App Installer | `solyra-app` (Flathub Flatpak, Arch `pacman`, Distrobox containers, AppImage desktop registration) | `iso/airootfs/usr/local/bin/solyra-app` |
| Desktop Automation / MCP | `solyra-control` (sandboxed socket IPC + MCP server + `ydotool` pointer injection + `hl.dsp.*` Lua dispatch) | `iso/airootfs/usr/local/bin/solyra-control` |

> **Legacy / secondary apps:** `apps/solyra-files` (classic zgx file manager), `apps/solyra-term` (`solyra-term-classic`), `apps/solyra-settings`, `apps/solyra-browse`, and `apps/solyra-setup` remain in-tree for reference/fallback (`solyra-settings` and `solyra-setup` target earlier `shell.conf` / experimental OOBE flows and are not the primary Hyprland shell path).

## Desktop Highlights

- **Unified Liquid Glass Material (`shell/qs/Glass.qml`):** 5-tier adaptive scrim & specular edge system (`obsidian`, `module`, `elevated`, `dock`, `frosted`, `smoke`) engineered for >= 4.5:1 WCAG AA contrast across dark and bright 4K wallpapers.
- **Droppy Dynamic Island (`shell/qs/Island.qml`):** Floating idle/expanded notch with top gap (`notch-floating-gap-ref`), flush concave-ear AirPods battery-ring HUD, Tri-Island live activities + 2-row hover peek, inline Reply-from-Island, Media + LRCLIB synced lyrics + Playing Next queue, 6-action File Tray + Floating Basket + `inotifywait` Tracked Downloads, Rich Clipboard (Text/Link/Color/Video + expand), 2-Column Calendar Glance (with inline event creator + expand), 3-Column Widgets Dashboard + Customizer, Pomodoro dial, confirmation-gated Trash Storage Cleaner, PipeWire per-app Audio Mixer, honest AI Usage rings/compact bars, Notchface, and Tools (`Screenshot`, `Markup` via `satty`, `Capture Area`, `Text from Screen` OCR via `tesseract`, `Record` via `wf-recorder`, Termi-Notch, Quick Note).
- **Cupertino Control Center (`shell/qs/ControlCenter.qml`):** Floating tiles, inline Wi-Fi/Bluetooth/Display/Sound detail views, live Edit Mode, keyboard `Escape` dismissal, adaptive Display hiding when no hardware backlight is present, and custom `keyboard.svg` backlight control.
- **Multi-Layout Dock (`shell/qs/Dock.qml`):** Three lazy-loaded anchor-immutable layouts (`macos`, `taskbar`, `unity`, plus `minimal` autohide), active Gaussian spring magnification with glass caret tooltips, Downloads 3×2 glass stack popover, and minimized window restore.
- **4-Stage Ambient Lock Screen (`shell/qs/Lock.qml`):** Full Art & Vision Clock Depth (single-line header), Live Synced Lyrics, Playing Next Queue, and Swipe-Up PAM Sign-In.

## Install & Test Solyra OS on Your Device

### Option 1: Bootable Live ISO & Disk Installer (Recommended)
1. Download the `solyra-iso` artifact from the latest green **solyra-iso** GitHub Actions run (or build locally in an Arch Linux container via `iso/build.sh`).
2. Flash the `.iso` to a USB drive:
   - **Windows:** Use [Rufus](https://rufus.ie/) (DD mode) or [balenaEtcher](https://etcher.balena.io/).
   - **Linux / macOS:** `sudo dd if=solyra-*.iso of=/dev/sdX bs=4M status=progress oflag=sync`
3. Boot from USB (UEFI, Secure Boot disabled) — Solyra boots directly into the live Hyprland desktop (user `solyra`, password `solyra`).
4. To install permanently to disk with Btrfs + Snapper rollback snapshots, open Terminal (`Super+Return`) and run:
   ```bash
   sudo solyra-install
   ```

### Option 2: Install onto an Existing Arch Linux System
Run the automated Arch installer script from this repository:
```bash
bash tools/install-solyra.sh
```
This installs the Arch packages from `iso/packages.solyra`, builds/installs `solyra-shell`, `solyra-files` (`cupertino-files`), and `solyra-term`, configures `/etc/udev/rules.d/80-uinput-solyra.rules` + XDG user directories, and places the Hyprland + Quickshell configs into `~/.config/`.

## Key Shortcuts

| Shortcut | Action |
|---|---|
| `Super + Space` | Spotlight Search |
| `Super + C` | Control Center |
| `Super + N` | Dynamic Island |
| `Super + Return` | Terminal (`solyra-term`) |
| `Super + E` | Finder (`solyra-files`) |
| `Super + Z` | Snap Layouts |
| `Super + Up` / `F3` | Mission Control |
| `Alt + Tab` | Application Switcher |
| `Super + Shift + 5` | Screenshot & Recording Tool |
| `Super + Shift + R` | Toggle Screen Recording |
| `Super + ,` | Notification Center |
| `Super + L` | Lock Screen |

## Verification & CI

- **`.github/workflows/vm.yml` (`solyra-vm`):** QML syntax gate (`tools/qmlcheck.sh`), zero-stub & LF hygiene gate (`tools/ci/no-stubs.sh`), `shellcheck`, Python unit tests (`tests/test_solyra_control.py`), Rust release build & unit tests (`solyra-term`, `cupertino-files`, `cupertino-ui-controls`, `cupertino-kit`, `solyra-term-classic`, `solyra-files`), Arch `makepkg` packages, QEMU/KVM full desktop visual & behavioral suite (`tools/vm/scenario.sh`), controlled clean-idle vs post-workload RAM benchmark, WCAG contrast check (`tools/vm/contrast_check.py`), and published screenshots in `docs/shots/vm/`.
- **`.github/workflows/iso.yml` (`solyra-iso`):** Builds the complete < 3 GB bootable Arch ISO with `solyra-term`, `cupertino-files`, `solyra-shell`, Geist fonts, 4K wallpapers, and `solyra-install`, boots it in QEMU/KVM, captures boot proof shots in `docs/shots/iso/`, and uploads the downloadable `.iso` artifact.
