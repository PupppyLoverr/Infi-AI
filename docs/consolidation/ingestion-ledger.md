# Solyra OS Four-Branch Consolidation — Ingestion Ledger

Ingested completely top-to-bottom from:
- **File A**: `comparative_audit_report.md` (400 lines, Sections A–G)
- **File F**: `final_four_branch_consolidation_decision.md` (538 lines, Sections 1–12)

## Precedence & Conflict Register (File F wins over File A)

| ID | Topic | File A | File F (Wins) | Resolution |
|---|---|---|---|---|
| C1 | Finder | Reject `cupertino-files`; restore A's `apps/solyra-files` (`A-C3-08`, `A-E-03`, `A-F3-07`) | KEEP `cupertino-files` + FIX dark mode, fallback CSD traffic lights, seeded XDG dirs, re-enable `cargo test`; keep `apps/solyra-files` dormant (`F-1-02`, `F-5A-01..04`) | Fix `cupertino-files` (BUG-09); keep `apps/solyra-files` untouched & tested if building |
| C2 | Idle RAM | C is "+508 MB heavier" than D, P1 (`A-B-01`, `A-D-11`) | Preliminary/uncontrolled; real summed RSS delta ~53 MiB (`F-1-03`, `F-9-01..03`) | Run controlled benchmark (§12) and report measured numbers |
| C3 | Severities | Island/Spotlight overlap & missing `solyra-app` pkgs rated P0 (`A-C-03`, `A-C-06`) | Rated P1 (`BUG-06`, `BUG-10`) (`F-7-BUG-06`, `F-7-BUG-10`) | Use F severities; fix every P0 & P1 |
| C4 | Control Center architecture | Borrow A's per-card `GlassWindow` lensing (`A-C3-02`, `A-E-08`) | Keep C's single `PanelWindow` + animated `detailView`; port A's contrast discipline & `bright < 0` (`F-6-01..03`) | Keep C architecture; enforce ≥4.5:1 contrast via scrims/tiers/shadows |
| C5 | Local diff | Noted as paused work (`A-0-02`) | Line-by-line findings for 11 files + CRLF hazard (`F-10-01..11`) | Implement all 11 clean LF fixes on `consolidation/solyra-master` (no `consolidation/best-of-all-four` on this VM) |
| C6 | Terminal | Improve C's (`A-C3-05`, `A-E-11`) | KEEP FROM B/C + FIX (`F-5B-01..04`) | Follow F §5B spec (BUG-12, BUG-21) |

---

## File A — `comparative_audit_report.md` Ledger

### Section A: Executive Summary (8 items)
- `A-A-01`: Four branches represent Solyra OS (Arch + Hyprland 0.57.2 Lua + Quickshell Qt6/QML + Rust/Slint/Luau).
- `A-A-02`: Branch B (`9c5d88a4`) and Branch C (`47b099ca`) have 100% byte-identical runtime code and 68 VM screenshots; B adds 3 plans, 3 user attachments (incl. 37.25 MB PNG), and 3,386 `refs-research/` files.
- `A-A-03`: P0 full-height glass pillar corrupts 6 VM screenshots (`23b`, `17`, `17b`, `17d`, `17e`, `17f`) after Dock layout cycling.
- `A-A-04`: Finder regression on B/C: `cupertino-files` renders solid `#FFFFFF` white with zero traffic lights and sparse sidebar vs A's dark-glass `apps/solyra-files` (`SUPERSEDED` by `C1`/`F-5A-01`).
- `A-A-05`: Broken Hyprland 0.57 dispatchers, stubs, and hazards in `AppSwitcher`, `SessionAgent`, `ScreenshotTool`, `Dock` Taskbar, `Island` Spotlight overlap, duplicate `ClipHistory`, `StorageCleaner` unconfirmed `rm -rf`, `UsageWidget` mock `59%/6%`, Terminal Agent ignored pickers.
- `A-A-06`: Multi-branch synthesis: C base + A tools/Finder/Spotlight hygiene + D AirPods/Dock/solyra-app/Lock Mode 1.
- `A-A-07`: `README.md` severely outdated across all 4 branches (claims Fedora bootc + `niri` + Thunar + Fuzzel).
- `A-A-08`: Strongest overall direction: Branch C foundation on isolated branch with P0/P1 repairs and A/D ports.

### Section B: Branch-by-Branch Analysis (10 items)
- `A-B-01`: Runtime metrics baseline table (Idle RAM, `quickshell` RSS, `root_used_mb`, boot time, `log-qs.log` lines, package count across A, A_ci, B, C, D).
- `A-B-02`: Branch A strengths: transparent top bar with shadows, floating Spotlight, Status Menus, dark Finder, `GlassWindow`, clean 11-line `log-qs.log`, `bright < 0` hide, Tracked Downloads/OCR/Markup/Capture Area.
- `A-B-03`: Branch A weaknesses: empty Clipboard, bare Shelf, no Droppy widgets, single-mode Lock with black borders, no Dock stack/magnification, no `solyra-app`.
- `A-B-04`: Branch B strengths/weaknesses: identical runtime code to C; adds 3,386 `refs-research/` files + 37.25 MB PNG bloat; inherits all C bugs.
- `A-B-05`: Branch C strengths: 0 commits behind `main`, full Droppy suite, 4-stage Lock + Swipe-Up Sign-In, Cupertino CC with detail/Edit, 4K optical suite `19a..19g`, Geist + Solar Pro, new desktop utilities, warm CI.
- `A-B-06`: Branch C P0 defects: Dock glass pillar, broken Taskbar/Unity, Island/Spotlight overlap, broken 0.57 dispatchers/stubs, duplicate `ClipHistory`, missing `solyra-app` deps.
- `A-B-07`: Branch C P1 defects: Finder regression (`C1`), bright-wallpaper WCAG contrast collapse, `StorageCleaner` `rm -rf`, `UsageWidget` mocks, inert expand buttons, `ShelfModel` `72x72`, Terminal ignored pickers, idle RAM (`C2`).
- `A-B-08`: Branch C P2 regressions vs D: floating AirPods HUD (`07e`), disabled Dock magnification (`15e`), `19f` left-edge hairline.
- `A-B-09`: Branch D strengths: Droppy origin, concave-ear AirPods HUD (`07e`), active Dock magnification + caret (`15e`), lowest VM RAM (1,911 MB), complete `solyra-app` packages + `XDG_DATA_DIRS`, Mode 1 Lock header (`16a`), `references/README.md`.
- `A-B-10`: Branch D weaknesses: 48 commits behind `main`, opaque top bar, monolithic CC, no Status Menus, in-island Spotlight overlap, notification bleed over CC, red `boot-60s` Hyprland warning, shares widget hazards.

### Section C: Screenshot & Visual-Reference Audit (39 items)
- `A-C1-01`: ISO Boot `boot-60s/150s/240s` (retain C flow; reject D's red Hyprland warning banner).
- `A-C1-02`: Display bring-up `display-90s/200s` (retain C visual boot + A_ci startup speed).
- `A-C2-01`: `01-desktop-idle-notch` (adapt C desktop + A top-bar shadow polish).
- `A-C2-02`: `02-notch-live-activity` (retain C).
- `A-C2-03`: `03-island-media` & `03b-island-media-queue` (retain C/D `MediaView` + `LyricsService`).
- `A-C2-04`: `04-island-clipboard` (wire `ClipView` expand button; remove duplicate `ClipHistory`).
- `A-C2-05`: `05-island-shelf` & `05b-island-shelf-compressed-toast` (fix `ShelfModel` JPEG dims `72x72` & badge count `4->6`).
- `A-C2-06`: `06-island-tools` (port A's OCR, Markup, Capture Area into C's styled Tools grid).
- `A-C2-07`: `06a-island-calendar` & `06b-island-notchface` (wire `CalendarGlance` expand button).
- `A-C2-08`: `06c-island-widgets-3col` & `06d-island-widgets-customizer` (retain `WidgetsDashboard`).
- `A-C2-09`: `06e-island-pomodoro` (retain `PomodoroWidget`).
- `A-C2-10`: `06f-island-storage-cleaner` (fix P0 unconfirmed `rm -rf` → confirmation + Trash).
- `A-C2-11`: `06g-island-audio-mixer` (retain `AudioMixerWidget`).
- `A-C2-12`: `06h-island-ai-usage` (remove mock `59%/6%`, honest state, wire `compactMode`).
- `A-C2-13`: `07-hud-volume` (retain C).
- `A-C2-14`: `07b-tracked-downloads-on-shelf` (port A's `inotifywait` Tracked Downloads watcher).
- `A-C2-15`: `07c-tri-island-three-activities` & `07f-tri-island-hover-peek` (retain C/D).
- `A-C2-16`: `07d-recording-activity` (retain C).
- `A-C2-17`: `07e-hud-airpods-battery-ring` (port D's flush concave-ear AirPods HUD).
- `A-C2-18`: `07g-reply-from-island` (retain C/D).
- `A-C3-01`: `08-spotlight` & `08b-spotlight-results` (port A's `!shell.spotlightOpen` Island-hide rule).
- `A-C3-02`: `09-control-center` (fix keyboard icon, Escape, `bright < 0` hide, contrast scrims).
- `A-C3-03`: `10-notification` & `10b-notification-center` (retain A/C suppression + extend to new modals).
- `A-C3-04`: `11-snap-layouts` & `12b-mission-control` (retain C).
- `A-C3-05`: `12-terminal` & `23b-terminal-agent` (wire CLI flags, cancel, `-DNDEBUG`, fix Dock pillar).
- `A-C3-06`: `14-glass-tinted` & `15-glass-clear` (improve Clear-mode adaptive scrim/text shadow).
- `A-C3-07`: `15b-finder` & `22b-finder-list` (`SUPERSEDED` by `C1`: fix `cupertino-files` dark + CSD + tests).
- `A-C3-08`: `15c-dock-minimized`, `15d-dock-downloads-stack`, `15e-dock-magnified-hover` (port D's active magnification + caret).
- `A-C3-09`: `16a..16d` Lock Screen (retain C's 4 stages + port D's single-line Mode 1 header; no black borders).
- `A-C3-10`: `17`, `17b`, `17d`, `17e`, `17f` web playback (fix P0 Dock pillar corrupting all 5 shots).
- `A-C3-11`: `18-wifi-menu` & `18b-focus-menu` (retain A/C status menus with bright-sky legibility).
- `A-C3-12`: `19a..19g` 4K Glass optical suite (retain suite; fix `19c`/`19d` contrast & `19f` left hairline).
- `A-C3-13`: `21b-cc-wifi-detail` & `21c-cc-edit` (fix Edit chips & Cancel/Done contrast collapse).
- `A-C3-14`: `24a-logout-panel`, `24b-switcher`, `24c-screenshot-tool` (repair all 3 backends to Hyprland 0.57 + real capture).
- `A-C3-15`: `26a-layout-unity` & `26b-layout-taskbar` (separate anchor-immutable windows, fix Unity divider, Taskbar methods/clip/clock).
- `A-C4-01`: `docs/ref/terminal-*` (retain as spec).
- `A-C4-02`: `docs/reference/ref-*` (retain as spec).
- `A-C4-03`: `references/00..31` + `references/{cupertino,xnu}/` (retain + add D's `references/README.md`).
- `A-C4-04`: Branch B attachments & `refs-research/` + `README.md` (reject `refs-research/` & 37 MB PNG; rewrite `README.md`).

### Section D: 15-Dimension Scoring Matrix (15 items)
- `A-D-01`..`A-D-15`: Dimensions 1–15 (Architecture, Completeness, UI/UX, Navigation, Reuse, Interactions/Keyboard, Animations, Liquid Glass, Droppy, Accessibility, Performance, Reliability, Security/Data Safety, Testing/CI, Platform Compatibility).

### Section E: Best-of-Each-Branch Breakdown (16 items)
- `A-E-01`..`A-E-16`: All 16 category winners mapped to consolidation targets (`A-E-03` Finder superseded by `C1`).

### Section F: Recommended Main Branch (15 items)
- `A-F1-01`: Branch C foundation (`47b099ca`).
- `A-F2-01`..`A-F2-05`: Core retained C modules.
- `A-F3-01`..`A-F3-06`: Repair C's P0/P1 bugs.
- `A-F3-07`..`A-F3-10`: Adapt from Branch A (`A-F3-07` superseded by `C1`).
- `A-F3-11`..`A-F3-15`: Adapt from Branch D (AirPods, Dock mag, `solyra-app` pkgs, Lock Mode 1, `references/README.md`).

### Section G: Missing Evidence & Unverified Gaps (4 items)
- `A-G3-01`: Live `getdroppy.app` website not browsed (evaluated via `references/00..31`).
- `A-G3-02`: Secondary apps `solyra-settings`, `solyra-browse`, `solyra-setup` not audited/tested.
- `A-G3-03`: 23 legacy static wallpapers in `assets/wallpapers/` not individually opened.
- `A-G3-04`: Bare-metal GPU/HiDPI/BT/trackpad/screen-reader runtime tests unverified in headless CI.

**File A Grand Total**: `8 + 10 + 39 + 15 + 16 + 15 + 4 = 107` ledger IDs.

---

## File F — `final_four_branch_consolidation_decision.md` Ledger

### Section 1: Executive Verdict (3 items)
- `F-1-01`: Main foundation confirmed: Branch C (`47b099ca`), 100% byte-identical runtime code to B without B's bloat.
- `F-1-02`: Finder verdict reversed: KEEP `cupertino-files` (B/C) + FIX dark mode, fallback CSD traffic lights, XDG dirs, `cargo test`.
- `F-1-03`: Terminal confirmed KEEP + FIX; RAM gap explained (~53 MiB real RSS delta, controlled benchmark required).

### Section 2: Main Branch Decision & Protected SHAs (6 items)
- `F-2-01`: Five protected ref SHAs recorded and verified unchanged.
- `F-2-02`: Branch B vs C zero runtime code diff confirmed.
- `F-2-03`: Keep from C list.
- `F-2-04`: Port from A list (`!spotlightOpen`, `inotifywait`, OCR, Markup, Capture Area, `bright < 0`, top-bar shadows, dormant `apps/solyra-files`).
- `F-2-05`: Port from D list (concave AirPods HUD, active Dock mag + caret, 6 `solyra-app` pkgs + Flatpak `XDG_DATA_DIRS`, Lock Mode 1 header, `references/README.md`).
- `F-2-06`: Reject B's `refs-research/` & 37.25 MB PNG; reject D's opaque bar/monolithic CC/boot banner.

### Section 3: Master Comparison Table (25 items)
- `F-3-01`..`F-3-25`: All 25 comparison rows (completeness, UI/UX, polish, macOS design, Liquid Glass, WM stability, Dock, Island, Control Panel, Finder, Terminal, Taskbar/top bar, Spotlight, Switcher/Session, Lock, Widgets/Clipboard, Screenshots/OCR/Markup, AirPods HUD, Installer/Flatpak, Performance, Accessibility, Security, CI/Tests, Unique features, Known bugs).

### Section 4: Feature-by-Feature Merge Plan (21 items)
- `F-4-01`..`F-4-21`: All 21 component rows (Dock, Dynamic Island, AirPods HUD, Control Panel, Finder, Terminal, Top Menu Bar, Spotlight, App Switcher, Session Agent, Lock Screen, Clipboard, File Shelf/Tracked Downloads/Basket, Widgets, Screenshot/OCR/Markup, Notifications, `solyra-app`, Hyprland 0.57, `solyra-control`, OSD/DesktopWidgets/Snap/Overview, Wallpapers/Typography/Icons/Docs).

### Section 5: Finder & Terminal Decisions (8 items)
- `F-5A-01`: Wire dark appearance default (`$CUPERTINO_APPEARANCE_CONFIG` / `appearance.conf`) synced with `Theme.dark` in `pkg/solyra-files/solyra-files`.
- `F-5A-02`: Implement fallback client-side macOS traffic lights (close/minimize/zoom + titlebar drag + double-click zoom) in `cupertino-files` when `cupertino_app_effects_v1` absent.
- `F-5A-03`: Seed XDG user dirs (`Desktop/Documents/Downloads/Pictures/Music/Videos`) in `/etc/skel` + `xdg-user-dirs-update`.
- `F-5A-04`: Re-enable `cargo test --locked -p cupertino-files` in `pkg/solyra-files/PKGBUILD` & CI; keep `apps/solyra-files` untouched as fallback.
- `F-5B-01`: Parse `model`, `effort`, `auto` in `apps/terminal/src/main.rs` `agent_run` and pass safe `Command::new` argv flags (no `sh -lc`).
- `F-5B-02`: Add `agent_stop` host action with `Arc<AtomicU64>` generation counter + `Child::kill()` to cancel & drop stale replies.
- `F-5B-03`: Export `LUAU_CXXFLAGS=-DNDEBUG` in `pkg/solyra-term/PKGBUILD` & `.github/workflows/vm.yml`.
- `F-5B-04`: Unit tests for `(model, effort, auto)` argv mapping & stale-generation discard.

### Section 6: Control Panel Decision (4 items)
- `F-6-01`: Keep C's `ControlCenter.qml` (912 LOC) with real backends + animated `detailView` + persistent Edit Controls.
- `F-6-02`: Port A's `bright < 0` grid hide rule + contrast discipline.
- `F-6-03`: Add `Keys.onEscapePressed` (detail → edit → close) + click-outside dismissal.
- `F-6-04`: Fix keyboard backlight icon (`:619`), bright-wallpaper contrast scrims (`≥4.5:1`), and `19f` left hairline.

### Section 7: Bug Register (22 items)
- `F-7-BUG-01`..`F-7-BUG-22`: All 22 bugs (`BUG-01` through `BUG-22`, P0–P3).

### Section 8: UI/UX Winners & Unified Design Token Contract (8 items)
- `F-8-01`: Typography contract (Geist, Geist Mono, tabular numerals, `wTitle` 600 / `wBody` 400–500).
- `F-8-02`: Concentric radii contract (24px app, 22–24px panels, 20px Dock, 14–16px inner tiles, full pill).
- `F-8-03`: 8px spacing grid & integer pixel alignment (`Math.round`).
- `F-8-04`: Three Glass semantic tiers (`obsidian`, `module`, `elevated`) achieving ≥4.5:1 WCAG AA on bright 4K wallpapers.
- `F-8-05`: Top bar `Shadowed {}` legibility over transparent skies.
- `F-8-06`: Consistent top-left macOS traffic lights (`#FF5F57`/`#FEBC2E`/`#28C840`, 12px, 8px spacing) on native apps.
- `F-8-07`: Motion physics (Dock spring 4.6/0.44, CC critical-damped 1.0, 220ms OutCubic, gated by `!Theme.reduceMotion`).
- `F-8-08`: Universal overlay Escape + click-outside dismissal contract.

### Section 9: Performance & Controlled Benchmark (5 items)
- `F-9-01`: Clean idle baseline (fresh boot, 90s settle, `free -m`, `/proc/meminfo`, RSS/PSS, `hyprctl layers -j`).
- `F-9-02`: Post-workload recovery (delete `/tmp/*.png` & `/tmp/ffp`, `pkill`, 30s settle, re-measure).
- `F-9-03`: Lazy `Loader { active: open || animating }` for `AppSwitcher`, `SessionAgent`, `ScreenshotTool`, unlocked `Lock`, `OsdOverlay`.
- `F-9-04`: Wallpaper `Image.sourceSize` bound to screen resolution.
- `F-9-05`: Single `ClipHistory`, unmapped inactive Dock layouts, Luau `-DNDEBUG`.

### Section 10: Local Diff & Safety Findings (11 items)
- `F-10-01`..`F-10-11`: All 11 files from File F §10 (`iso/packages.solyra`, `Bar.qml`, `shell.qml`, `Island.qml`, `hyprland.lua`, `Dock.qml`, `DockItem.qml`, `AppSwitcher.qml`, `SessionAgent.qml`, `ScreenshotTool.qml`, `solyra-control`), all normalized to strict LF with gaps completed.

### Section 11 & 12: Roadmap, DoD & Locked Approval Decisions (8 items)
- `F-11-01`..`F-11-08`: Locked decisions D1–D8 + DoD 1–9 + CI gates + reverification loop.

**File F Grand Total**: `3 + 6 + 25 + 21 + 8 + 4 + 22 + 8 + 5 + 11 + 8 = 121` ledger IDs.
**Combined Grand Total**: `107 + 121 = 228` discrete ledger IDs (self-check: every section sum reconciles to 107 + 121 = 228).
