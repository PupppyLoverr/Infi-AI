# Solyra OS Consolidation — Complete Ingestion Ledger

Every discrete item (table row, finding, bullet, bug, recommendation, acceptance criterion, risk, screenshot row, and unverified note) from **File A** (`comparative_audit_report.md`) and **File F** (`final_four_branch_consolidation_decision.md`) is assigned a stable ID below. Every ID must appear in `docs/consolidation/traceability.md`.

---

## 1. File A (`comparative_audit_report.md`) Ledger Items

### Section A — Executive Summary (`A-A-01` .. `A-A-08`, count = 8)
- `A-A-01`: Preservation disclosure — 4 original remote branches untouched at recorded SHAs (`9553c431`, `9c5d88a4`, `47b099ca`, `5d6a59b3`, companion `87c24600`); 11 paused files on `consolidation/best-of-all-four`.
- `A-A-02`: Discovery 1 — Branch B and Branch C have 100% byte-identical application code & 68 VM screenshots; B adds only 3 plan docs, 3 user refs (incl. 37.25 MB PNG), and 3,386 vendored `refs-research/` files.
- `A-A-03`: Discovery 2 — P0 full-height translucent glass pillar corrupting 6 VM shots (`23b`, `17`, `17b`, `17d`, `17e`, `17f`) after layout switch (`Dock.qml` anchor conflict).
- `A-A-04`: Discovery 3 — Finder visual regression in B/C (`cupertino-files` white, zero traffic lights) vs A (`apps/solyra-files`). *(Conflict C1 -> superseded by F-1-02 / F-5A.)*
- `A-A-05`: Discovery 4 — Broken Hyprland 0.57 dispatchers, stubs, and safety hazards (`AppSwitcher`, `SessionAgent`, `ScreenshotTool`, `Dock` Taskbar, `Island` Spotlight overlap, duplicate `ClipHistory`, `StorageCleanerWidget` unconfirmed `rm -rf`, mock `UsageWidget`, Terminal Agent ignored pickers).
- `A-A-06`: Discovery 5 — Multi-branch wins: C superset base, A Finder/GlassWindow/hygiene/4 tools, D AirPods HUD/Dock magnification/low RAM/`solyra-app`/Lock Mode 1 header.
- `A-A-07`: Discovery 6 — `README.md` outdated across all 4 branches (claims Fedora bootc + niri + Thunar + Fuzzel + swaylock).
- `A-A-08`: Strongest overall direction — Branch C foundation + P0/P1 fixes + targeted A & D ports.

### Section B — Branch-by-Branch Analysis (`A-B-01` .. `A-B-05`, count = 5)
- `A-B-01`: Runtime metrics baseline table across A, A_ci, B, C, D (`report.txt` + `log-qs.log`). *(Conflict C2 -> controlled benchmark in F-9.)*
- `A-B-02`: Branch A (`origin/main`) analysis — modular shell, native Finder, per-card `GlassWindow`, `!spotlightOpen`, `bright < 0`, 4 power tools (`inotifywait` Downloads, `tesseract` OCR, `satty` Markup, Capture Area), cleanest 11-line log; lacks Droppy/Lock/App installer.
- `A-B-03`: Branch B (`origin/devin-28/11/26`) analysis — identical code to C; 3,386 `refs-research/` bloat + 37.25 MB PNG; only `docs/plans/plan.md` notes potentially useful.
- `A-B-04`: Branch C (`origin/devin/1795794769-macos27-droppy-unified`) analysis — 0 commits behind `main`, full Droppy + Cupertino CC + 4-stage Lock + 4K optical suite + Agent Terminal + warm CI; P0/P1 regressions listed.
- `A-B-05`: Branch D (`origin/antigravity/macos27-droppy-liquid-glass`) analysis — 48 commits behind `main`; wins concave AirPods HUD (`07e`), active Dock magnification (`15e`), lowest idle RAM, `solyra-app` 6 packages + Flatpak `XDG_DATA_DIRS`, Lock Mode 1 header (`16a`), `references/README.md`; lacks transparent bar, StatusMenus, notification suppression.

### Section C — Complete Screenshot & Visual-Reference Audit (`A-C1-01` .. `A-C4-09`, count = 41)
- **C.1 Boot & Bring-Up (2):**
  - `A-C1-01`: `docs/shots/iso/boot-{60s,150s,240s}.jpg` — retain C ISO boot, reject D Hyprland config banner.
  - `A-C1-02`: `docs/shots/vm/display-{90s,200s}.jpg` — retain C visual boot + A_ci startup speed.
- **C.2 Desktop, Top Bar, Idle Notch & Island (`A-C2-01` .. `A-C2-17`, count = 17):**
  - `A-C2-01`: `01-desktop-idle-notch.jpg` — adapt C Golden Gate desktop + A top-bar shadow polish.
  - `A-C2-02`: `02-notch-live-activity.jpg` — retain C (`Island.qml`).
  - `A-C2-03`: `03-island-media.jpg` & `03b-island-media-queue.jpg` — retain C/D `MediaView.qml` + `LyricsService.qml`.
  - `A-C2-04`: `04-island-clipboard.jpg` — improve `ClipView.qml` (wire expand button, single `ClipHistory`).
  - `A-C2-05`: `05-island-shelf.jpg` & `05b-island-shelf-compressed-toast.jpg` — improve `ShelfModel.qml` (fix `72x72` EXIF JPEG dimensions & `4->6` badge count).
  - `A-C2-06`: `06-island-tools.jpg` — adapt A's OCR/Markup/Capture Area into C's Tools grid.
  - `A-C2-07`: `06a-island-calendar.jpg` & `06b-island-notchface.jpg` — improve `CalendarGlance.qml` (wire expand button).
  - `A-C2-08`: `06c-island-widgets-3col.jpg` & `06d-island-widgets-customizer.jpg` — retain `WidgetsDashboard.qml`.
  - `A-C2-09`: `06e-island-pomodoro.jpg` — retain `PomodoroWidget.qml`.
  - `A-C2-10`: `06f-island-storage-cleaner.jpg` — improve `StorageCleanerWidget.qml` (mandatory confirmation + Trash, no unconfirmed `rm -rf`).
  - `A-C2-11`: `06g-island-audio-mixer.jpg` — retain `AudioMixerWidget.qml`.
  - `A-C2-12`: `06h-island-ai-usage.jpg` — improve `UsageWidget.qml` (honest unconfigured/local state, remove fake 59%/6%, wire `compactMode`).
  - `A-C2-13`: `07-hud-volume.jpg` — retain C volume HUD.
  - `A-C2-14`: `07b-tracked-downloads-on-shelf.jpg` — adapt A's `inotifywait` Tracked Downloads watcher.
  - `A-C2-15`: `07c-tri-island-three-activities.jpg` & `07f-tri-island-hover-peek.jpg` — retain C/D Tri-Island + hover peek.
  - `A-C2-16`: `07d-recording-activity.jpg` — retain C recording activity.
  - `A-C2-17`: `07e-hud-airpods-battery-ring.jpg` & `07g-reply-from-island.jpg` — adapt D's flush concave-ear AirPods HUD (`07e`); retain Reply (`07g`).
- **C.3 Spotlight, CC, Notifications, Windowing & Panels (`A-C3-01` .. `A-C3-13`, count = 13):**
  - `A-C3-01`: `08-spotlight.jpg` & `08b-spotlight-results.jpg` — adapt A's `!shell.spotlightOpen` Island-hide rule.
  - `A-C3-02`: `09-control-center.jpg` — improve C's `ControlCenter.qml` (icon, Escape, `bright < 0` hide, contrast scrims). *(Conflict C4 -> keep single PanelWindow per F-6.)*
  - `A-C3-03`: `10-notification.jpg` & `10b-notification-center.jpg` — retain A/C `Notifications.qml` & `NotificationCenter.qml`.
  - `A-C3-04`: `11-snap-layouts.jpg` & `12b-mission-control.jpg` — retain C.
  - `A-C3-05`: `12-terminal.jpg` & `23b-terminal-agent.jpg` — improve `apps/terminal` (wire CLI args, cancel child, `-DNDEBUG`) + fix Dock pillar.
  - `A-C3-06`: `14-glass-tinted.jpg` & `15-glass-clear.jpg` — improve Clear mode legibility in `Theme.qml`/`Glass.qml`.
  - `A-C3-07`: `15b-finder.jpg` & `22b-finder-list.jpg` — *(Conflict C1: A recommended rejecting `cupertino-files`; superseded by F-5A KEEP+FIX `cupertino-files`.)*
  - `A-C3-08`: `15c-dock-minimized.jpg`, `15d-dock-downloads-stack.jpg`, `15e-dock-magnified-hover.jpg` — adapt D's active magnification + caret tooltip defaults.
  - `A-C3-09`: `16a..16d` Lock Screen — retain C's 4-page `Lock.qml` + adapt D's Mode 1 single-line Vision Clock Depth header (`16a`).
  - `A-C3-10`: `17`, `17b`, `17d`, `17e`, `17f` web playback — retain lyrics/queue pipeline + fix P0 Dock pillar.
  - `A-C3-11`: `18-wifi-menu.jpg` & `18b-focus-menu.jpg` — retain A/C status menus.
  - `A-C3-12`: `19a..19g` 4K glass optical suite & `21b-cc-wifi-detail.jpg` & `21c-cc-edit.jpg` — retain suite + fix bright-wallpaper contrast + fix `19f` edge hairline.
  - `A-C3-13`: `24a-logout-panel.jpg`, `24b-switcher.jpg`, `24c-screenshot-tool.jpg`, `26a-layout-unity.jpg`, `26b-layout-taskbar.jpg` — fix Hyprland 0.57 dispatchers, Window capture, Taskbar methods/clipping/clock, Unity divider, pillar bug.
- **C.4 Design References & Assets (`A-C4-01` .. `A-C4-09`, count = 9):**
  - `A-C4-01`: `docs/ref/terminal-*.png` (5 files) — retain as design spec.
  - `A-C4-02`: `docs/reference/ref-*.png` (7 files) — retain as design spec.
  - `A-C4-03`: `references/00..31` (32 Droppy/macOS refs) — retain with `references/README.md`.
  - `A-C4-04`: `references/{cupertino,xnu}/*` (8 files) — retain lightweight JPEGs.
  - `A-C4-05`: Branch B `references/user-attachments/*` (3 files) — optionally adapt 2 small PNGs (<=1 MB), strictly reject 37.25 MB `golden-gate-original.png`.
  - `A-C4-06`: Branch D `demo/` gallery (43 duplicates) — adapt convention if updated cleanly; do not bloat blindly.
  - `A-C4-07`: `assets/wallpapers/` (32 files) — retain B/C 32-wallpaper set + verify 23 previously unopened PNGs.
  - `A-C4-08`: Branch B `refs-research/` (3,386 files) — reject completely.
  - `A-C4-09`: `README.md` — rewrite for actual Arch + Hyprland 0.57 + Quickshell stack.

### Section D — 15-Dimension Comparison Matrix (`A-D-01` .. `A-D-15`, count = 15)
- `A-D-01`: Architecture & maintainability (A:8, B:4, C:7, D:6)
- `A-D-02`: Core functionality & completeness (A:6, B:7, C:8, D:7)
- `A-D-03`: UI/UX quality (A:7, B:6, C:7, D:7)
- `A-D-04`: Navigation & information architecture (A:8, B:6, C:6, D:6)
- `A-D-05`: Component design & reuse (A:8, B:6, C:6, D:6)
- `A-D-06`: Interactions & keyboard behavior (A:7, B:5, C:5, D:6)
- `A-D-07`: Animations & transitions (A:7, B:7, C:7, D:8)
- `A-D-08`: Liquid Glass implementation (A:8, B:7, C:7, D:7)
- `A-D-09`: Droppy-inspired functionality (A:4, B:8, C:8, D:8)
- `A-D-10`: Accessibility (A:6, B:4, C:4, D:5)
- `A-D-11`: Performance (A:7/A_ci:8, B:5, C:5, D:8) *(Conflict C2)*
- `A-D-12`: Reliability & error handling (A:8, B:4, C:4, D:7)
- `A-D-13`: Security & data safety (A:7, B:4, C:4, D:5)
- `A-D-14`: Testing & build health (A:8, B:6, C:7, D:7)
- `A-D-15`: Platform compatibility (A:7, B:6, C:6, D:8)

### Section E — Best-of-Each-Branch Breakdown (`A-E-01` .. `A-E-16`, count = 16)
- `A-E-01` Top Menu Bar & Status Popovers (A/C)
- `A-E-02` Spotlight Search & Overlap Hygiene (A)
- `A-E-03` Finder / File Manager (A -> superseded by C1 / F-5A)
- `A-E-04` Dynamic Island Tools & Tracked Downloads (A)
- `A-E-05` Droppy Core Suite (C/D)
- `A-E-06` AirPods Battery Ring HUD (D)
- `A-E-07` Dock Magnification, Caret Tooltip & Stability (D)
- `A-E-08` Control Center Feature Depth & Edit Mode (C + A fixes)
- `A-E-09` Notification Center & Suppression (A/C)
- `A-E-10` Lock Screen Overall & Swipe-Up Sign-In (C + D Mode 1)
- `A-E-11` Terminal & AI Agent Composer (C)
- `A-E-12` Desktop Utilities (C, needs backend fixes)
- `A-E-13` Universal Linux App Installer `solyra-app` & Packaging (D)
- `A-E-14` Typography, Icons & 4K Wallpapers (C)
- `A-E-15` Runtime Memory Efficiency & CI Speed (D / C / A_ci)
- `A-E-16` Design Docs & Plan History (B `plan.md` / D `references/README.md`)

### Section F — Recommended Main Branch (`A-F-01` .. `A-F-05`, count = 5)
- `A-F-01`: Base recommendation = Branch C (`47b099ca`), 0 behind `main`, zero B bloat.
- `A-F-02`: Unchanged C foundation components.
- `A-F-03`: Targeted C bug fixes (items 1–6) + A adaptations (1–4, #1 superseded by C1) + D adaptations (1–5) + B notes only.
- `A-F-04`: Integration risks (Wayland layer re-anchoring, RAM budget, Hyprland 0.57 Lua dispatchers, CI visual blind spot).
- `A-F-05`: Rationale rejecting A, B, D as primary base.

### Section G — Missing Evidence & Outstanding Work (`A-G-01` .. `A-G-04`, count = 4)
- `A-G-01`: Verified findings summary.
- `A-G-02`: Provisional conclusions (RAM root cause, `apps/solyra-files` build).
- `A-G-03`: Unverified items — live `getdroppy.app`, secondary apps (`solyra-settings`, `solyra-browse`, `solyra-setup`, `third-party/cupertino` internals), 23 static wallpapers, 3,386 `refs-research/`, hardware GPU/BT/PAM/HiDPI/a11y.
- `A-G-04`: Work not yet performed (consolidation edits, CI run, visual re-audit).

**File A Grand Total = 8 + 5 + 41 + 15 + 16 + 5 + 4 = 94 items.**

---

## 2. File F (`final_four_branch_consolidation_decision.md`) Ledger Items

### Section 1 — Executive Verdict (`F-1-01` .. `F-1-04`, count = 4)
- `F-1-01`: Main foundation confirmed = Branch C (`47b099ca`), 0 code diff vs B.
- `F-1-02`: Finder verdict reversed = KEEP `cupertino-files` (B/C) + FIX Hyprland integration.
- `F-1-03`: Terminal confirmed = KEEP `apps/terminal` (B/C) + FIX CLI flags/cancel/`-DNDEBUG`; memory gap explained as uncontrolled end-of-scenario measure (~53 MiB actual RSS delta).
- `F-1-04`: Consolidated build direction (C base + B/C Finder/Terminal/CC + A & D ports).

### Section 2 — Main Branch Decision & Source-of-Truth (`F-2-01` .. `F-2-05`, count = 5)
- `F-2-01`: Verified exact SHAs of all 4 protected refs + `A_ci` + local branch `consolidation/best-of-all-four`.
- `F-2-02`: Exact B vs C equivalence verification (0 runtime code diffs; 3 plan docs + 3 attachments + 3,386 `refs-research/`).
- `F-2-03`: Source-of-truth allocation (Keep C, Port A, Port D, Port B notes, Reject bloat/regressions).
- `F-2-04`: Mandatory fixes before first consolidation build succeeds.
- `F-2-05`: Decisions needing runtime verification (multi-layout windows, `cupertino-files` CSD/dark/tests, controlled idle RAM).

### Section 3 — Master Branch-Comparison Table (`F-3-01` .. `F-3-26`, count = 26)
- `F-3-01` Overall implementation completeness (`FIX`)
- `F-3-02` UI/UX quality & consistency (`MERGE`)
- `F-3-03` Overall visual polish (`FIX`)
- `F-3-04` macOS-inspired design quality (`MERGE`)
- `F-3-05` Liquid Glass material, blur, contrast (`FIX`)
- `F-3-06` Window management & desktop shell stability (`FIX`)
- `F-3-07` Dock appearance, magnification, tooltips (`PORT`)
- `F-3-08` Dynamic Island geometry, animations, overlaps (`MERGE`)
- `F-3-09` Control Panel design, nav, functionality (`KEEP`+`FIX`)
- `F-3-10` Finder appearance, nav, controls, reliability (`KEEP`+`FIX`)
- `F-3-11` Terminal appearance, usability, integration (`KEEP`+`FIX`)
- `F-3-12` Taskbar & top-bar functionality (`KEEP`+`FIX`)
- `F-3-13` Spotlight & app launching (`KEEP`+`PORT`)
- `F-3-14` App Switcher & Session Agent (`FIX`)
- `F-3-15` Lock screen & login experience (`MERGE`)
- `F-3-16` Widgets & clipboard history (`FIX`)
- `F-3-17` Screenshots, OCR, image markup & utilities (`MERGE`+`FIX`)
- `F-3-18` AirPods & battery HUD (`PORT`)
- `F-3-19` Installer, packages, Flatpak & compatibility (`PORT`)
- `F-3-20` Performance, idle RAM & resources (`VERIFY`)
- `F-3-21` Accessibility & keyboard navigation (`FIX`+`VERIFY`)
- `F-3-22` Security, data integrity & command safety (`FIX`)
- `F-3-23` Automated tests, CI, build health & maintainability (`MERGE`+`FIX`)
- `F-3-24` Unique features worth preserving (`MERGE`)
- `F-3-25` Known bugs & regressions (`FIX`)
- `F-3-26` Missing or unverified functionality (`VERIFY`)

### Section 4 — Feature-by-Feature Merge Plan (`F-4-01` .. `F-4-21`, count = 21)
- `F-4-01` Dock (macOS / Unity / Taskbar / Minimal)
- `F-4-02` Dynamic Island (core + overlap + Tri-Island + Reply)
- `F-4-03` AirPods & Battery HUD
- `F-4-04` Control Panel (`ControlCenter.qml`)
- `F-4-05` Finder (`solyra-files` / `cupertino-files`)
- `F-4-06` Terminal (`solyra-term`)
- `F-4-07` Top Menu Bar & Status Menus
- `F-4-08` Spotlight & Search
- `F-4-09` App Switcher (`Alt+Tab`)
- `F-4-10` Session Agent (Logout / Restart / Shutdown)
- `F-4-11` Lock Screen (`Lock.qml`)
- `F-4-12` Clipboard History (`ClipHistory` / `ClipView`)
- `F-4-13` File Shelf, Tracked Downloads & Floating Basket
- `F-4-14` Widgets (3-Col, Pomodoro, Cleaner, Mixer, AI Usage, Calendar)
- `F-4-15` Screenshot Tool, OCR (`tesseract`) & Markup (`satty`)
- `F-4-16` Notifications & Notification Center
- `F-4-17` Installer (`solyra-app`) & Package Dependencies
- `F-4-18` Hyprland 0.57 Integration (`hyprland.lua`)
- `F-4-19` Solyra Control Utility (`solyra-control`)
- `F-4-20` OsdOverlay, DesktopWidgets, Snap Layouts & Mission Control
- `F-4-21` Wallpapers, Typography, Icons & Docs (`README.md`)

### Section 5 — Finder & Terminal Special Decisions (`F-5-01` .. `F-5-02`, count = 2)
- `F-5-01`: Finder KEEP FROM B/C (`cupertino-files`) + dark sync + fallback CSD traffic lights + seeded XDG dirs + CI `cargo test` + dormant `apps/solyra-files`.
- `F-5-02`: Terminal KEEP FROM B/C (`apps/terminal`) + wire `model`/`effort`/`auto` via argv + `agent_stop` child kill & generation guard + `LUAU_CXXFLAGS=-DNDEBUG`.

### Section 6 — Control Panel Decision (`F-6-01`, count = 1)
- `F-6-01`: Control Panel KEEP FROM C (`ControlCenter.qml`, 912 LOC) + Escape + keyboard backlight icon + A's `bright < 0` hide + bright-wallpaper WCAG scrims + `19f` hairline fix.

### Section 7 — Complete Prioritised Bug & Risk Register (`F-7-BUG-01` .. `F-7-BUG-22`, count = 22)
- `F-7-BUG-01` (P0) `StorageCleanerWidget.qml:122` unconfirmed `rm -rf "$1"`
- `F-7-BUG-02` (P0) `Dock.qml` full-height glass pillar after layout switch
- `F-7-BUG-03` (P0) `ScreenshotTool.qml` path interpolation, overlay timing, Window stub, `Super+Shift+5` bind
- `F-7-BUG-04` (P0) `solyra-control` `/tmp` socket, unvalidated IPC, legacy focus, `desktop_click` no-op, local CRLF shebang
- `F-7-BUG-05` (P1) Taskbar nonexistent methods, right-edge clipping, frozen clock
- `F-7-BUG-06` (P1) Dynamic Island overlaps Spotlight search capsule
- `F-7-BUG-07` (P1) `AppSwitcher` & `SessionAgent` broken Hyprland 0.57 dispatchers, inert controls, unbound `Alt+Tab`
- `F-7-BUG-08` (P1) Duplicate `ClipHistory` daemons racing on `clipboard.json`
- `F-7-BUG-09` (P1) `cupertino-files` missing dark mode, traffic lights, sidebar XDG dirs, disabled `check()` tests
- `F-7-BUG-10` (P1) Missing `solyra-app` runtime packages & Flatpak `XDG_DATA_DIRS`
- `F-7-BUG-11` (P1) Bright-wallpaper WCAG contrast collapse & missing Escape in Control Center
- `F-7-BUG-12` (P1) Terminal Agent ignores `model`/`effort`/`auto` & Stop doesn't cancel child
- `F-7-BUG-13` (P2) Dropped A tools (Tracked Downloads, OCR, Markup, Capture Area)
- `F-7-BUG-14` (P2) `UsageWidget.qml` fake 59%/6% defaults & inert `compactMode`
- `F-7-BUG-15` (P2) `ShelfModel.qml` EXIF `72x72` JPEG dimensions & compressed badge jump
- `F-7-BUG-16` (P2) Inert expand buttons in `ClipView.qml` & `CalendarGlance.qml`
- `F-7-BUG-17` (P2) Regressed AirPods HUD floating pill (`07e`) & disabled Dock magnification (`15e`)
- `F-7-BUG-18` (P2) Unity vertical divider gap (`26a`) & dead 0% Display slider in VM (`09`)
- `F-7-BUG-19` (P3) Wrong `"apps"` icon on Keyboard Backlight tile (`ControlCenter.qml:619`)
- `F-7-BUG-20` (P3) Vertical hairline on Control Center left edge (`19f`)
- `F-7-BUG-21` (P3) Luau built without `-DNDEBUG`
- `F-7-BUG-22` (P3) Outdated `README.md` & Branch B repository bloat

### Section 8 — UI/UX Winners & Shared Design Token Contract (`F-8-01` .. `F-8-08`, count = 8)
- `F-8-01` Category-by-category UI/UX winners (12 categories)
- `F-8-02` Typography contract (Geist / Geist Mono, weights, tabular numerals)
- `F-8-03` Concentric corner radii (`24px` windows, `22-24px` panels, `20px` dock, `14-16px` tiles, full pill)
- `F-8-04` 8px spacing grid + integer coordinates on 64/76 CC grid
- `F-8-05` 3 Liquid Glass tiers (`obsidian`, `module`, `elevated`) + >=4.5:1 WCAG AA contrast
- `F-8-06` Top bar `Shadowed {}` legibility & native app traffic-light window controls
- `F-8-07` Motion physics (`4.6/0.44` Dock spring, `1.0` CC damping, `220ms OutCubic`, `!Theme.reduceMotion`)
- `F-8-08` Keyboard & click-outside dismissal contract (`Escape` on every overlay)

### Section 9 — Performance & Memory Analysis (`F-9-01` .. `F-9-03`, count = 3)
- `F-9-01` Preliminary status of 508 MB `free -m` gap (~53 MiB actual RSS delta)
- `F-9-02` Reproducible controlled idle (90s) + post-workload recovery (30s) benchmark procedure
- `F-9-03` Quality-preserving optimizations (single `ClipHistory`, unmapped inactive Dock layouts, lazy `Loader`s, wallpaper `sourceSize`, Luau `-DNDEBUG`)

### Section 10 — Existing Local Diff Findings (`F-10-01` .. `F-10-12`, count = 12)
- `F-10-01` CRITICAL CRLF warning on 5 files including `#!/usr/bin/env python3` in `solyra-control`
- `F-10-02` `iso/packages.solyra` (+6)
- `F-10-03` `shell/qs/Bar.qml`
- `F-10-04` `shell/qs/shell.qml`
- `F-10-05` `shell/qs/Island.qml`
- `F-10-06` `shell/hypr/hyprland.lua`
- `F-10-07` `shell/qs/Dock.qml`
- `F-10-08` `shell/qs/DockItem.qml`
- `F-10-09` `shell/qs/AppSwitcher.qml`
- `F-10-10` `shell/qs/SessionAgent.qml` (needs `reopen-windows.json` startup consumer)
- `F-10-11` `shell/qs/ScreenshotTool.qml`
- `F-10-12` `iso/airootfs/usr/local/bin/solyra-control` (needs LF + real click backend)

### Section 11 — Phased Roadmap & Definition of Done (`F-11-01` .. `F-11-10`, count = 10)
- `F-11-01` .. `F-11-09`: Phases 1 through 9
- `F-11-10`: Explicit 6-point Definition of Done

### Section 12 — Final Approval Checklist (`F-12-01` .. `F-12-08`, count = 8)
- `F-12-01` .. `F-12-08`: Owner decisions D1–D8 (all locked by Master Prompt §0)

**File F Grand Total = 4 + 5 + 26 + 21 + 2 + 1 + 22 + 8 + 3 + 12 + 10 + 8 = 122 items.**

---

## 3. Summary Totals & Self-Check

| Source | Section Count | Grand Total IDs | Self-Check |
|---|---:|---:|---|
| File A (`comparative_audit_report.md`) | 7 sections (A–G) | **94** | 8+5+(2+17+13+9)+15+16+5+4 = **94** (verified exact) |
| File F (`final_four_branch_consolidation_decision.md`) | 12 sections (1–12) | **122** | 4+5+26+21+2+1+22+8+3+12+10+8 = **122** (verified exact) |
| **Combined Ledger Total** | **19 sections** | **216** | All 216 IDs tracked in `docs/consolidation/traceability.md` |

---

## 4. Resolved Conflicts Between File A, File F, and Phase 0 Source Inspection

| Conflict | Topic | Earlier Statement | Winning / Verified Resolution |
|---|---|---|---|
| **C1** | Finder | A-A-04 / A-C3-07 / A-E-03: reject `cupertino-files`, restore `apps/solyra-files` | **F-1-02 / F-5-01 / D2 wins:** KEEP + FIX `cupertino-files`; keep `apps/solyra-files` dormant & tested in CI. |
| **C2** | Idle RAM | A-B-01 / A-D-11: C is "+508 MB heavier" P1 | **F-1-03 / F-9-01 wins:** Preliminary uncontrolled snapshot; real RSS delta is ~53 MiB. Run controlled benchmark. |
| **C3** | Severities | A rated Island/Spotlight & `solyra-app` deps as P0 | **F-7-BUG-06 / F-7-BUG-10 wins:** Rated P1; both fixed before completion. |
| **C4** | CC Architecture | A suggested borrowing A's per-card `GlassWindow` lensing | **F-6-01 / D4 wins:** Keep C's single `PanelWindow` + animated `detailView`; achieve A's legibility via adaptive scrims & `bright < 0` hide. |
| **C5** | Local Diff | A noted 11 paused files only | **F-10-01..12 wins:** Full line-by-line triage including critical CRLF fix and missing consumers. |
| **C6** | Terminal | A said "Improve C's" | **F-5-02 / D3 wins:** Explicit KEEP FROM B/C + exact CLI argv, cancellation, and `-DNDEBUG` spec. |
| **C7** *(New, discovered in Phase 0)* | `cupertino-files` Dark Mode mechanism | F-5-01 & F-7-BUG-09 assumed `appearance.conf` (`$CUPERTINO_APPEARANCE_CONFIG`) had a `dark` key | **Source verified:** `cupertino-defaults/src/appearance.rs` has `auto/accent/highlight/...` but NO `dark` key; `SystemAppearance.dark` comes from `WaylandWindowSystem::appearance()` which returns `None` without `cupertino_app_effects_v1`. **Resolution:** Add Solyra dark-mode fallback in `cupertino-kit/src/start.rs` reading `$CUPERTINO_APPEARANCE` (`dark`/`light`) AND live-watching `~/.config/solyra/look.json` (`"dark"`), plus configure `pkg/solyra-files/solyra-files` wrapper cleanly! |
