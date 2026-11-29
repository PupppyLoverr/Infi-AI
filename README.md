# Solyra OS

A lightweight Arch-based Linux desktop environment combining **macOS 27 Golden Gate** visual craft, **Cupertino** Control Center & Finder fidelity, **xnulinux**-inspired restrained Dock & Top Bar geometry, and **Droppy** Dynamic Island productivity — built to stay under 3–4 GB installed and run smoothly on ordinary PCs.

## Architecture

- **Base OS**: Arch Linux live/install ISO (`iso/packages.solyra`, `iso/airootfs/`).
- **Compositor**: Hyprland 0.57 with Lua configuration (`shell/hypr/hyprland.lua`) and Liquid Glass backdrop lensing.
- **Desktop Shell**: Quickshell / Qt6 QML (`shell/qs/`):
  - **Top Bar (`Bar.qml`)**: Transparent 28px menu bar with bold active app name, shadowed text over bright wallpapers, Spotlight search, Control Center toggle, and clock.
  - **Dock (`Dock.qml`, `DockItem.qml`)**: Anchor-immutable layout windows for `macos` (default), `unity`, `taskbar`, and `minimal`, with spring-damped magnification and caret tooltips.
  - **Control Center (`ControlCenter.qml`)**: Cupertino 308px grid with Wi-Fi, Bluetooth, Microphone, Now Playing, round quick toggles, Focus, adaptive Display/Sound pill sliders, detail panels, Escape/click-outside dismissal, and persisted Edit Controls.
  - **Dynamic Island (`Island.qml`)**: Floating top-gap idle and expanded Notch with Media (Lyrics + Playing Next), File Tray (`ShelfModel.qml` + `inotifywait` Tracked Downloads), Rich Clipboard (`ClipHistory.qml`, `ClipView.qml`), Calendar Glance (`CalendarGlance.qml`), Audio Mixer, Pomodoro, Storage Cleaner (Trash-first with confirmation), Honest AI Usage (`UsageWidget.qml`), Tools (Screenshot, Markup via `satty`, Capture Area, OCR via `tesseract`), and concave-ear AirPods HUD.
  - **Lock Screen (`Lock.qml`)**: 3 Droppy music modes (`Full Art & Depth`, `Live Lyrics`, `Playing Next`) with swipe-up Sign-In page and power controls.
  - **Desktop Utilities**: Spotlight (`Spotlight.qml`), App Switcher (`AppSwitcher.qml`), Session Agent (`SessionAgent.qml`), Screenshot Tool (`ScreenshotTool.qml`), and OSD (`OsdOverlay.qml`).
- **Finder (`solyra-files`)**: Vendored upstream Cupertino Files (`third-party/cupertino/`, GPL-3.0-or-later / MPL-2.0) with dark-mode theme sync (`CUPERTINO_APPEARANCE`), fallback macOS traffic-light CSD for non-Cupertino Wayland compositors, and XDG user directory seeding.
- **Terminal + Agent Mode (`solyra-term`)**: Single Rust + Luau (`zgx`) application (`apps/terminal/`) combining split-pane tabbed terminal mode and in-place Agent Mode (`claude`/`codex` argv dispatch with model/effort/auto forwarding, live cancellation via `agent_stop`, and stale-generation suppression).
- **Agent Desktop Control (`solyra-control`)**: Local desktop automation & MCP stdio server (`iso/airootfs/usr/local/bin/solyra-control`) bound to a private `0700`/`0600` `$XDG_RUNTIME_DIR` socket with strict input validation, Hyprland 0.57 Lua dispatchers, and `ydotool` pointer synthesis.
- **Typography & Icons**: Bundled OFL **Geist** & **Geist Mono** (`assets/fonts/`) and Solar Pro SVG icons (`shell/qs/icons/`).
- **App Compatibility**: Flatpak (`XDG_DATA_DIRS` exported), `xdg-desktop-portal-gtk`, `podman`, `distrobox`, `fuse2`, and `fuse3`.

## Repository Layout

```
shell/                 — Hyprland 0.57 Lua config & Quickshell QML desktop shell
apps/                  — First-party Rust/Luau apps (solyra-term, solyra-settings, dormant fallback solyra-files)
third-party/cupertino/ — Vendored Cupertino Files & toolkit crates (GPL-3.0-or-later / MPL-2.0)
pkg/                   — Arch PKGBUILDs (solyra-shell, solyra-files, solyra-term, solyra-settings)
iso/                   — Archiso profile, package list (packages.solyra), and airootfs tools (solyra-control)
assets/                — Geist fonts and 4K wallpapers (macOS 27 Golden Gate default)
references/            — Visual reference packs (Golden Gate, Cupertino, xnu, Droppy, Terminal)
tools/ci/              — Static gates (no-stubs, LF, Hyprland dispatchers, unit tests, contrast checks)
docs/                  — Architecture notes, consolidation ledger/traceability, and live VM screenshots
```

## Verification & Budgets

- **Installed disk budget**: `< 3–4 GB` (verified in `solyra-vm` CI).
- **Memory**: Hardware-GPU idle RAM target is `150–200 MB` (note: headless GitHub Actions QEMU/KVM runners render via software `llvmpipe`, so CI VM RAM measurements report software-rendered RSS separately from hardware-GPU targets).
- **Local checks**:
  ```sh
  bash tools/ci/no-stubs.sh
  bash tools/ci/check-lf.sh
  bash tools/ci/check-dispatchers.sh
  python3 -m unittest -v tools/ci/test_solyra_control.py
  ```
- **CI workflows**: `.github/workflows/vm.yml` builds all packages, runs `cargo test` (`solyra-term` with `LUAU_CXXFLAGS=-DNDEBUG` and `cupertino-files`), boots the full Arch QEMU/KVM desktop, and captures live screenshots across every surface.
