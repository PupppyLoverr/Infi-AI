## Notch & Lock (NOTCH-LOCK-MASTER-PLAN.md, phases 0–11)

Written 2026-12-03 23:05 AEDT; gates, shots and ISO refreshed 2026-12-04 (r0500 and r0530 rounds, see below). Branch `grok-master-rewrite`; T00 baseline is `08d227d9`. The notch work is 7357057a..HEAD (about 50 commits).
Each commit adds a "NOTCH" line to `progress.md`. Gates: `evidence/notch-gates.txt` and, for G2/G3/G4 after the 2026-12-04 round, `evidence/notch-gates-vm-r0530b.txt` and `-r0530c.txt` (earlier: `-r5b.txt`; before: `notch-gates-vm-before-r0500.txt`). Blockers and deviations: `BLOCKERS.md`.
Compares: `/workspace/infi-ai-screens/compare/INDEX.md`, with sheets `sheets/notch-compare-1.jpg` and `-2.jpg`.
All shots are real QMP screendumps of the TCG + llvmpipe scenario VM. No offscreen fixtures are presented as shots.

### Per phase
| Phase | Status | What landed | Shots |
|---|---|---|---|
| 0 Prep / tooling | done | `ci/compare-ref.py` (T01), Solar icons (T02, CC BY 4.0), VM-only fixtures (T03), `ci/vm/notch-scenarios.sh` (T04), `compare-all.py`, `make-compare-index.py` | — |
| 1 Platform | **deviated (F1)** | The island is drawn inside the compositor on its CPU raster path. There is no out-of-process `nexiloop-island` and no `cutefish_shell_v1` v2 shm window (BLOCKERS.md). D-Bus `org.nexiloop.Island` at `/Island`. | — |
| 2 Island core (N01–N11) | done | Spring morph; idle squircle / dot / hardware with ears; compact, tri-island and peek; tab pill; toast; recording. | `notch/N01-*`, `N05`, `N06`, `N07`, `N08`, `N10` |
| 3 Media (N12–N19) | done | Expanded Now Playing; lyrics (LRCLIB, cached), queue and output drawers; MPRIS shuffle, loop, seek and volume; lyrics card. | `N12`, `N14`, `N15`, `N16`, `N45` |
| 4 Activities / HUDs / reply / approvals | done | Volume/brightness HUD; AirPods ring (LRC test device); inline reply (`NotificationReplied`). Approvals answer by click only: `answerApproval` is not on the bus. | `N32`, `N33`, `N34`, `N41` |
| 5 Calendar / dashboard / weather / edit / Pomodoro | done | ICS calendar with quick add; dashboard with 3 places; Open-Meteo weather; edit mode with widget catalogue; Pomodoro (also on the lock). | `N20`, `N21`, `N22`, `N24`, `N25`, `N26` |
| 6 Shelf | done (island side) | `shelf.json`; previews; compress (zip) toast; clipboard. The Files "Drag and Collect" panel (W06) reads and writes the same `shelf.json`. | `N27`, `N28`, `N30` |
| 7 Remaining widgets | done | Notes, mixer, storage cleaner, AI usage (credential presence only; "Not signed in" here), tools, face, system, text capture (on-demand OCR), remover (on-demand segment under bwrap). | `N31`, `N35`–`N37`, `N39`, `N40`, `N42`–`N44` |
| 8 Lock screen (L01–L14) | done; see notes | Full-bleed art; controls; live lyrics; playing next (rows with no artist centre the title); layout pill; privacy switches; Pomodoro; media-off glance; no-music classic on the boats wallpaper. Ambient wash (L09) has no seams after 9b780f00. Depth (L03) needs the on-demand model; its cache now survives an unlock (ed7d7bf5). The locked display staying on (jiggle) is fixed in the scenario script. | `lock/L01*`, `L06`, `L07`, `L10`, `L13`, `L14*`; L09 wash: `screens-send/r2200/L09-wash-*.png` |
| 9 Settings (S01–S05) | done | Notch pane; Lock Screen music, layout and privacy; Dock layout picker with taskbar options; on-demand components with Install/Remove (pkexec). settingsd translates every §4.4 key (15 tests). | `distro/S01–S05` |
| 10 Windows 12 items | **done** | **W01–W03:** taskbar with Start → Launchpad, Task View, Search, apps with indicators, weather, stock and media widgets, tray and clock with a notification badge; **the clock capsule now opens the Notification Centre** (opened inside the press so the popup grab takes it). **W04/W05:** Files bottom tag chips (Work, Important, Project, Design, Family, Trips, Finance), a chip opens a "● Tag" tab listing the files with that `user.xdg.tags`; the Tags pill tags the selection. **W06:** "Drag and Collect" panel in Files (drop adds to `shelf.json`, × removes, Clear, click opens the folder), shown in the island shelf too. **W07:** snap assist: after a snap, the free half shows cards of the other windows with real per-window pictures (`grabWindowWithin`); a click snaps that window there. **W08:** light-mode audit of the desktop, island, taskbar, Files, Settings, Control Center and lock; one contrast fault fixed (desktop weather caption 3.6:1 → 5.8:1) and Files' list now ends above the tag bar. **W09:** big desktop clock, with a Settings switch. **W10:** Stage Manager strip re-shot with real per-window thumbnails. **W11:** boats wallpaper. | `distro/W01*`, `W02`, `W03*`, `W04`–`W10*`, `S06`, `S07`; also `screens-send/r0530/` |
| 11 Gates / ISO / final | done | Gates G1–G10 below; ISO rebuilt and boot-tested; compares INDEX and sheets; bundle, patches, split parts and zips refreshed. | `iso-notch/*` |

### Gates (details in `evidence/notch-gates.txt`)
| Gate | Result | Numbers |
|---|---|---|
| G1 Size | **pass** | New code in the image is 901 KB of objects plus 122 KB of icons, about 1.0 MB (target 4 MB). On-demand components are excluded: the segment model is 4.6 MB. |
| G2 RAM | **pass** (F1 budget, TCG) | Whole-compositor PSS under llvmpipe/TCG (F1). **Before (22:38):** idle 236.1 MB, peak 265.1 MB, **+29.0 MB**; collapse 263.7 MB. **r5b (01:06):** idle 250.3, peak 268.0, **+17.7 MB**. **r0530b (03:08, compositor 202612040305 with `EmbeddedGpu::freeResources()` live, `gpu_full_free=1`):** idle 245.1, media+lyrics 259.5, media+queue 261.4, **peak 262.2 MB (dashboard), +17.1 MB**; shelf 261.8; collapsed 264.1. **r0530c (03:36, final code, a session that had already shown the lock and Settings, so a higher base):** idle 275.3, peak 286.1 (**+10.9 MB**), collapsed 289.8. The toolkit deb with `freeResources` is installed and the session stayed up (no greeter): the full free runs on every collapse (`island-trim all=1 gpu_full_free=1`, notch pictures 0, pages 0), but it does **not** lower the PSS measurably here (collapsed ≥ peak in both runs): llvmpipe keeps the atlases in its own heap, so the 8.3 MB drop of r5b is not repeated. The budget (≤ 20 MB) passes in both runs; the gain claimed for `freeResources` is not shown. Evidence: `evidence/notch-gates-vm-r0530b.txt`, `-r0530c.txt`, `-r5b.txt`, `-before-r0500.txt`. |
| G3 Frame | **improved; fail under TCG** | Island CPU-raster paint, median ms. **Before:** idle 0.59, shelf 7.25, media 13.73, dashboard 74.68. **After r4 (00:16):** idle 0.78, shelf 7.61, media 14.87, **dashboard 13.25**. **r5b (01:06, a slower TCG run: shelf, unchanged code, took 2.4× longer):** idle 0.98, shelf 17.39, media 47.68, dashboard 38.65. Normalised to the shelf, the dashboard went from 10.3× to 1.7–2.2× the shelf cost. Ambient frames now repaint only live rects; calendar/queue/weather are no longer re-read per frame; text layouts are cached. Animating (morph) frames stay slow (140–420 ms) under TCG. Budget 8 ms needs a native/GPU run. |
| G4 Wake-ups | island **pass** | 3 island repaints in 60 s idle (r5b; before: 4; before 86b9aec9: 164). Whole-compositor CPU 27 % of one core under TCG, not judgeable. |
| G5 Visual | notes | 32 compares; 1 numeric pass (G6). The other 31 have written notes in INDEX.md: the refs are other wallpapers and other content. |
| G6 Dock frozen | **pass** | The dock band SSIM is 0.999. The dock sources diff only adds `taskbar/*`; the switch is in `compositor_shell.cpp`. |
| G7 Tests | pass\* | Compositor ctest 171/173: the 2 failures are pre-existing and in untouched code. cupertino tests 135 + 19 pass; settingsd 15 pass. |
| G8 Branding | **pass** | 0 drawn "nexiloop" strings; no fixtures in the deb. |
| G9 Security | **pass** (tokens by audit) | No `answerApproval` on the bus. `nexiloop-segment` runs under bwrap with no network and a read-only root. No token writes in the island's write paths; strace was not run. |
| G10 ISO | **pass** | 930,086,912 → 926,941,184 B (−3.1 MB; r0530 ISO, was 931,135,488 B at r0500). |

### ISO
**Final (r0530, built 03:47–03:52 AEDT, warm, 239 s):** `/workspace/infi-ai-iso/work/nexiloopos-debian-13-amd64-20261204.iso`, 926,941,184 B (884.0 MiB), sha256 `4c8acbb9771cda7e8341f5830a187697e7d08b573782fc90a0d71f3c101d592d` (`.iso.sha256` beside it).
It ships nexiloop-compositor 1.0~202612040330 (HEAD 59bc2c1d plus the lock-pool commit), cutefish-toolkit `…+nexiloop1` (with `EmbeddedGpu::freeResources`), nexiloop-filemanager 1.0~202612040302, cupertino-settings 1.0~20261204.4 and nexiloop-settingsd 1.0~20261204.1 (read back from the squashfs: the compositor binary is the 03:30 build, Settings the 02:55 one).
Squashfs check: `xorriso -find` shows exactly one `/live/filesystem.squashfs`; `build.sh` fails if it packs a snapshot copy.
Boot test (QEMU TCG, 4 GB, via its GRUB menu): live desktop with the installer's language page after about 4 min (frame `f0242`); moving the pointer over the island opens the time/date peek. Shots: `iso-notch/I06-iso0530-live-desktop.png`, `iso-notch/I05-iso0530-live-island-hover.png` (also in `screens-send/r0530/`). The weather widget shows "No forecast yet" there (no network fetch yet), as designed.
The r0500 ISO (931,135,488 B, sha256 `a4392f10…94ac4`) is kept at `/workspace/infi-ai-iso/nexiloopos-debian-13-amd64-20261204.r0500.iso`; the 23:01 ISO (`…-20261203.iso`) is beside the final one.
The lock was not shot on the live ISO (QMP key events did not reach it in earlier rounds); it was verified in the scenario VM (L01–L14 and the r0530 light lock and pool-release shots).

### 2026-12-04 round (G2/G3, L03, shots)
Commits d61abea7, 7f44102b, d15d4823, 95da76e8 (G2/G3), 79c79dec + 03d25907 (Skia free, reverted in the compositor), 2 L03 commits (the first clipped the cutout to a band and left a stripe; 49e4d56b draws the controls above it). NOTCH lines are in `progress.md`.
- Notch pictures: own 8 MB pool, lock 24 MB pool, decoded off the main loop at the codec's own scale, released 10 s after collapse. Hidden pages are dropped after 60 s (all of them at collapse).
- Ambient frames repaint only each page's live rects; calendar, queue and weather are cached; text layouts are an LRU.
- L03 (depth): the cutout covers the clock, and the controls, corners and menu are drawn above it (before, the subject hid the play button).
- New shots in `/workspace/infi-ai-screens-send/r0500/` (PNG, and JPG in `jpg/`): `L03-depth-occlusion.png` (depth cache warm), `L08-lock-pill-to-lyrics.png`, `L12-lock-privacy-hidden.png`. Copies are in `/workspace/infi-ai-screens/lock/`. Rejected L03 passes are in `notch-work/`.

### 2026-12-04 r0530 round (gap closing)
Commits (each with a NOTCH line in `progress.md`): files W04–W06; compositor W07 snap assist and the taskbar clock; lock picture pool freed 8 s after unlock; toolkit host `dlsym` for `EmbeddedGpu::freeResources` (no link-time dependency, so an older toolkit cannot drop the session to the greeter) plus the repacked `cutefish-toolkit …+nexiloop1` deb; Settings weather location and big clock switch (settingsd writes `~/.config/nexiloop/weather.conf` and `[Desktop] BigClock`; test `weather_place_and_big_clock`); the W08 light audit and its two fixes.
- Settings: **Notch > Weather > Location** (22 cities with coordinates; a pick writes `weather.conf` and starts `nexiloop-weather.service`) and **Desktop & Dock > Big clock on the desktop**. Pane search finds "weather" and "location".
- Lock pool: 8.4 MB while locked; `lock_pictures=0` in the next trim after unlock; the lock still renders and unlocks (`screens-send/r0530/L-lock-pool-still-works-after-release.png`).
- Tests: compositor 171/173 (`protocol_binding_test`, `notification_view_test` fail as before), cupertino-settings 21, cupertino-defaults 135, settingsd 16.
- Shots in `/workspace/infi-ai-screens-send/r0530/` (PNG, JPG in `jpg/`; copies in `screens/distro/` and `screens/lock/`): `W03-taskbar-clock-opens-nc`, `W04-files-tag-chips`, `W05-files-tag-tab`, `W06-files-collect`, `W06-collect-in-island`, `W07-snap-assist`, `W08-light-desktop-menubar-dock`, `W08-light-island`, `W08-light-taskbar`, `W08-light-files`, `W08-light-settings`, `W08-light-control-center`, `W08-light-lock`, `W08-desktop-widget-caption-after`, `W10-stage-manager-real-thumbs`, `S06-settings-weather-location`, `S07-settings-big-clock-switch`, `L-lock-pool-still-works-after-release`. W04–W06 were shot before the Files list was shortened above the tag bar (the bar is drawn over the last row there); `W08-light-files` shows the final layout.
- Not in a shot: picking a snap-assist card (the click was done but its frame was not captured cleanly), and `W08` shots with a text-contrast number other than the weather caption (the rest were checked by eye).

### 2026-12-04 notch UX round (14:00–14:45 AEDT)
Commits 62366b70 (data + tests), 6ddffd2e (island UI), 7eb6862c (VM plumbing + shots). Verified in a separate
headless scenario VM (2 vCPU, 3 GB, TCG, QMP `/workspace/notch-upg/vm/qmp.sock`) with the redeployed deb
`nexiloop-compositor 1.0~202612041422` (in `/workspace/notch-upg/debs/`; `/workspace/infi-ai-debs/` and the ISO are unchanged).
- **Up Next calendar** (calendar page and dashboard card): finished events are counted ("1 earlier event"),
  the event in progress fills to how far it has got and reads "Now · 40 min left", the next one "in 30 min · 14:34";
  titles are near-white on the tint (before: navy text on navy for past events). "No more events today" when all are over.
- **Hover states**: tabs of the pill, the close circle and every small pressable target in a page light up.
  The view never tracked hover before (`setTracksHover` was missing, so its `hoverMove` was dead code).
- **System page memory**: the ring was always 0 % and the line said "0 bytes of 6.2 GB" (a fraction drawn as bytes); now "799 MB of 3.1 GB memory in use", 26 %.
- **Peek glance**: the idle time/date peek shows the weather icon and temperature (and the battery under it on a laptop).
- **Cover tint**: compact, peek, Now Playing and dashboard equalisers take the album cover's accent (lifted to read on black); grey covers keep coral.
- **Labels**: shrink-to-fit before eliding ("Not signed in" in full, catalogue names); the edit tray shows "Playing"/"Capture" instead of "Now Pl…"/"Text Ca…".
- **Buttons**: Text Capture / Remover "Install" are filled accent capsules with white text and a spinner while installing.
- **Edit dashboard fix**: opened on a freshly made Home page it showed blank columns with no checks and Done would save an empty dashboard.
- **HUD glide**: a level change while the HUD shows springs to the new level. Not visible in the TCG VM (the island paints only a few frames a second there), so it is code- and reasoning-checked only.
- **Fewer ambient frames**: a running timer, countdown, charging or the idle clock peek repaint once a second instead of 30 Hz.
- "Zero KB" for empty cleaner rows (was "0 bytes").
- Tests: compositor ctest 171/173 (the same 2 pre-existing failures), island_data_test 15/15 (4 new/extended), cupertino-defaults 135 (with `--test-threads=1`; in parallel `config_paths` races on XDG_CONFIG_HOME, untouched code), cupertino-settings 21, settingsd 16.
- Shots: before/after pairs in `docs/shots/notch-upg/` (sheet: `notch-upg-before-after-sheet.jpg`); full frames in `/workspace/notch-upg/shots/{before,after}/`. Scenario: `ci/vm/notch-upg-scenarios.sh`.

### Known gaps
See BLOCKERS.md:
- F1, the island is in-process;
- the Phase 1 deviations;
- the TCG CPU;
- no text blur on the lock;
- OpenOn defaults to click;
- MotionArt defaults to off;
- G3 under TCG is still over 8 ms and noisy run to run; morph frames are 140–420 ms;
- `EmbeddedGpu::freeResources()` is called on collapse (toolkit deb `+nexiloop1`, session verified up) but does not lower the PSS under llvmpipe; the ~15 MB of Skia atlases stay;
- the weather place list is 22 fixed cities (no free-text search in Settings; `nexiloop-weather --search` is CLI);
- Files: the sidebar does not list the named tags; snap-assist card pictures arrive one by one (up to ~60 s each under TCG);
- the factory switch is not in dock.cpp;
- Stooq is unreachable from this network;
- QMP wheel scrolling did not move the Settings content, so S02 and S05 show the pane top only;
