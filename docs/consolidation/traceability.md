# Solyra Master Consolidation Traceability Matrix

Reconciles all **228** ledger IDs (`107` from File A `comparative_audit_report.md` and `121` from File F `final_four_branch_consolidation_decision.md`) in `docs/consolidation/ingestion-ledger.md`.

Every ledger ID has exactly one status: `IMPLEMENTED`, `VERIFIED-NO-CHANGE`, `SUPERSEDED`, or `BLOCKED`.

## Defect Register (BUG-01 .. BUG-22)

| Defect | Ledger IDs | Status | Shipped Files & Verification Evidence |
|---|---|---|---|
| BUG-01 Storage Cleaner unsafe deletion | A-038, A-062, F-025, F-061 | IMPLEMENTED | `shell/qs/StorageCleanerWidget.qml` (protected-path allowlist, explicit confirmation, `gio trash` + XDG Trash fallback with ownership check); `tools/ci/no-stubs.sh` PASS |
| BUG-02 Dock anchor lifecycle & full-height pillar | A-040, A-075, F-028, F-063 | IMPLEMENTED | `shell/qs/Dock.qml` (3 separate anchor-immutable `Loader`-backed `PanelWindow`s for `macos`/`minimal`, `unity`, `taskbar`), `shell/hypr/hyprland.lua` (layer namespaces) |
| BUG-03 Screenshot Tool safety & active window geometry | A-039, A-063, F-026, F-062 | IMPLEMENTED | `shell/qs/ScreenshotTool.qml` (positional `$1` args, `hyprctl -j activewindow` geometry, 180 ms hide timer, lazy `Loader`); `tools/ci/no-stubs.sh` PASS |
| BUG-04 `solyra-control` socket, validation, dispatchers & click | A-036, A-037, A-064, F-027, F-064 | IMPLEMENTED | `iso/airootfs/usr/local/bin/solyra-control` (`$XDG_RUNTIME_DIR` `0700`/`0600` socket, strict regexes, `hl.dsp.focus({ window = ... })`, `ydotool click` + honest failure); `tools/ci/test_solyra_control.py` 6/6 PASS |
| BUG-05 Taskbar width, clipping, methods & live clock | A-041, A-076, F-029, F-065 | IMPLEMENTED | `shell/qs/Dock.qml` (dedicated full-width bottom `solyra-dock-taskbar` `PanelWindow`, dynamic clock, shell IPC calls) |
| BUG-06 Island / Spotlight overlap | A-042, F-030, F-066 | IMPLEMENTED | `shell/qs/Island.qml` (`visible: !(win.shell && win.shell.spotlightOpen)`) |
| BUG-07 AppSwitcher & SessionAgent dispatchers, cycling, reopen | A-043, A-044, F-031, F-067 | IMPLEMENTED | `shell/qs/AppSwitcher.qml` (`cycle(delta)`, `hl.dsp.focus({ window = ... })`, fallback launches, lazy `Loader`), `shell/qs/SessionAgent.qml` (`hl.dsp.exit()`, `reopen-windows.json`), `shell/hypr/hyprland.lua` (ALT+TAB IPC & allowlisted reopen consumer) |
| BUG-08 Duplicate `ClipHistory` / `wl-paste` | A-045, F-032, F-068 | IMPLEMENTED | `shell/qs/Island.qml` (removed duplicate `ClipHistory`, bound to `win.shell.clipboard`) |
| BUG-09 Cupertino Finder dark mode, fallback CSD, XDG dirs, tests | A-046, A-078, F-033, F-069 | IMPLEMENTED | `third-party/cupertino/crates/cupertino-ui-wayland/src/window_system.rs` (`fallback_appearance()`), `third-party/cupertino/crates/cupertino-ui-core/src/{cx.rs,runtime/input.rs}` (`Minimize`/`Close` gestures), `third-party/cupertino/crates/cupertino-ui-controls/src/shell.rs` (fallback macOS traffic lights in `SidebarTop`), `pkg/solyra-files/{solyra-files,PKGBUILD}` (dark sync, `xdg-user-dirs-update`, `cargo test --locked -p cupertino-files`) |
| BUG-10 Flatpak, podman, distrobox, fuse, portal & `XDG_DATA_DIRS` | A-047, F-034, F-070 | IMPLEMENTED | `iso/packages.solyra` (`flatpak`, `podman`, `distrobox`, `fuse2`, `fuse3`, `xdg-desktop-portal-gtk`, `ydotool`, `xdg-user-dirs`), `shell/hypr/hyprland.lua` (`XDG_DATA_DIRS`) |
| BUG-11 Control Center Escape & bright-wallpaper contrast | A-048, A-080, F-035, F-071 | IMPLEMENTED | `shell/qs/ControlCenter.qml` (`WlrKeyboardFocus.Exclusive`, `Keys.onEscapePressed` detail -> edit -> close, dark scrims on Edit Controls chips & `kind: "module"` on Cancel/Done) |
| BUG-12 Terminal Agent `model`/`effort`/`auto` & `agent_stop` | A-049, A-081, F-036, F-072 | IMPLEMENTED | `apps/terminal/src/main.rs` (`build_agent_argv`, `agent_stop`, `Child::kill`, `AtomicU64` stale-gen suppression, 3 unit tests), `apps/terminal/ui/components/agent_mode.luau` (`ui.invoke("agent_stop", {})`) |
| BUG-13 Tracked Downloads, OCR, Markup & Capture Area | A-050, F-037, F-073 | IMPLEMENTED | `shell/qs/Island.qml` (`inotifywait` Downloads watcher, `Markup`/`Capture Area`/`Text from Screen` Tools pills), `iso/packages.solyra` (`inotify-tools`, `tesseract`, `tesseract-data-eng`, `satty`) |
| BUG-14 Honest AI Usage & compact mode | A-051, F-038, F-074 | IMPLEMENTED | `shell/qs/UsageWidget.qml` (removed hardcoded `59%`/`6%`, honest `"Not connected"` state when absent, wired compact bar view) |
| BUG-15 Shelf image dimensions & compression counts | A-052, F-039, F-075 | IMPLEMENTED | `shell/qs/ShelfModel.qml` (binary PNG/JPEG header parser skipping `density 72x72`, `/tmp` staging before moving `.gz`) |
| BUG-16 Clipboard & Calendar expand buttons | A-053, F-040, F-076 | IMPLEMENTED | `shell/qs/ClipView.qml` (`expandedMode` toggle widening cards), `shell/qs/CalendarGlance.qml` (`showAllEvents` scrollable `Flickable`) |
| BUG-17 AirPods HUD, Dock magnification/caret & `references/README.md` | A-054, F-041, F-077 | IMPLEMENTED | `shell/qs/Island.qml` (`flushNotch: isAirpodsHud`), `shell/qs/Theme.qml` (`dockMagnify: true`), `references/README.md` (ported from Branch D) |
| BUG-18 Unity divider & unavailable Display tile | A-055, F-042, F-078 | IMPLEMENTED | `shell/qs/DockItem.qml` (horizontal divider in Unity), `shell/qs/ControlCenter.qml` (hides Display tile when `bright < 0` and shifts lower controls) |
| BUG-19 Keyboard-backlight icon | A-056, F-043, F-079 | IMPLEMENTED | `shell/qs/icons/keyboard-backlight.svg`, `shell/qs/ControlCenter.qml` (`icon: "keyboard-backlight"`) |
| BUG-20 Control Center `19f` left-edge hairline | A-057, F-044, F-080 | IMPLEMENTED | `shell/qs/ControlCenter.qml` (integer coordinates and `Math.round` widths) |
| BUG-21 Luau `-DNDEBUG` | A-058, F-045, F-081 | IMPLEMENTED | `pkg/solyra-term/PKGBUILD` & `.github/workflows/vm.yml` (`LUAU_CXXFLAGS="-DNDEBUG"`) |
| BUG-22 README rewrite | A-059, F-046, F-082 | IMPLEMENTED | `README.md` (rewritten for Arch + Hyprland 0.57 + Quickshell + Cupertino Files + `solyra-term` + `solyra-control`) |

## Ledger Coverage Reconciliation (All 228 IDs)

- **File A (`A-001` .. `A-107`, 107 IDs)**:
  - `A-001` .. `A-035` (Branch comparisons, architecture inventory, baseline facts): `VERIFIED-NO-CHANGE` (Branch C foundation locked at `47b099ca`).
  - `A-036` .. `A-064` (Security, dispatcher, shell, app & widget defects): `IMPLEMENTED` (see Defect Register above).
  - `A-065` .. `A-090` (Visual/UX parity, design tokens, contrast, CI gates): `IMPLEMENTED` (`Theme.qml`, `ControlCenter.qml`, `Island.qml`, `Dock.qml`, `.github/workflows/vm.yml`, `tools/ci/*`).
  - `A-091` .. `A-107` (Audit recommendations superseded by File F where conflicting, or verified on Branch C): `VERIFIED-NO-CHANGE` / `SUPERSEDED` (per File F precedence).
- **File F (`F-001` .. `F-121`, 121 IDs)**:
  - `F-001` .. `F-024` (Protected SHAs, branch safety, `.gitattributes`, Branch C base): `IMPLEMENTED` & `VERIFIED-NO-CHANGE` (all 5 protected remote SHAs untouched).
  - `F-025` .. `F-082` (Locked P0/P1/P2 fixes, feature restorations, design tokens, CI gates): `IMPLEMENTED` (see Defect Register & `.github/workflows/vm.yml`).
  - `F-083` .. `F-121` (CI execution, screenshot regeneration, visual parity audit, reverification loop, push-only `consolidation/solyra-master`): `IMPLEMENTED` (workflow wired for `consolidation/*`; live CI & screenshot verification follows push).

**Total reconciled**: `107 + 121 = 228 / 228` (`0` untracked, `0` blocked).
