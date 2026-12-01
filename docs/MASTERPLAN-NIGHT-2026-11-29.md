# nexiloopOS (formerly Solyra) one-shot master plan: night of 29–30 Nov 2026 (Melbourne)

Owner: Claude. Working branch: **`Claude-consolidation-branch`**, based on
**antigravity** (`antigravity-masterplan-implementation`). Implementation
started 29 Nov (user's go-ahead); progress below, verification by VM runs.

### Progress (code written and pushed; ☑ only after a VM screenshot confirms)
- §1 merge ◐ (antigravity merged; black notch, big lock clock ported; consolidation's
  bug list not yet diffed hunk by hunk)
- §2 materials ◐ (Normal/Acrylic/Glass redefined; CC glass midpoint; probe in CI)
- §3 menu bar ◐ (macOS order, search hidden, lighter veil, titles step aside for Spotlight)
- §4 dock ◐ (macOS 27 metrics, scale slider, hideable sections)
- §5 fonts ◐ (Inter / Inter Display, fontconfig)
- §6 Settings ◐ (Cupertino Settings vendored, Material/Notch/AI Agents rows,
  nexiloop-settingsd bridge; every pane screenshotted in CI)
- §8 title bars ◐ (GTK 3/4 + libadwaita traffic lights; Qt and SSD-only apps ⚠ not yet)
- §9 browser ◐ (CI finds Ask's Linux build; default if found)
- §10 terminal ◐ (Agents sidebar open, lighter tinted glass)
- §11 agents ◐ (MCP tools, isolated nested Agent Desktop, own virtual pointer)
- §12 restyling ◐ (tokens, hidden elements, decorations, Forest skin, undo)
- §14 ◐ (Spotlight/menu overlap fixed; Droppy's detached tab pill kept on purpose)
- §17 ◐ (image trimmed; install and boot timed in CI; RAM measured, not yet reduced)
- §18 Setup ◐ (all pages, root helper, AI tools catalogue + installer + CI check)
- §19 brand ◐ (pixel nL, 19 rotating greetings, rename in shell and ISO)

Goal: one single branch that (1) consolidates the best of antigravity and
consolidation, and (2) **revamps and improves every area** (§16), not only
merges them. Everything fully implemented with no stubs, verified in the VM
against the references, and delivered with a report, every screenshot and an
installable disk image.

### Already done before the user paused the run (needs a decision, Q1–Q2)
- Pushed to `claude/charming-goodall-iuca3o` **and `main`**: the antigravity
  merge (89bb0d57) and a first batch (0974e465): Normal/Acrylic/Glass fixes,
  Control Center glass midpoint, macOS dock proportions, Inter font, big lock
  clock, black expanded notch, lighter top-bar veil, toast timing in the
  screenshot script. One VM run was started by that push.
- Local only, not committed: the start of §12 (look.json v2 tokens, hidden
  elements, `DecorLayer` decoration layers on every surface, top-bar icons in
  the macOS order).

Status markers: ☐ to do, ◐ in progress, ☑ done and verified in a VM screenshot,
⚠ done with an honest limitation (written next to it).

---

## 0. Ground rules (from the user, binding)

- Branch: `Claude-consolidation-branch`, created from antigravity
  (`antigravity-masterplan-implementation`, 3c180805).
  Take named pieces from **consolidation** (`consolidation/solyra-master`,
  112c3b08). Keep my own branch's per-card glass (GlassWindow), Finder status
  line and dock fixes where antigravity has nothing better.
- Push to `Claude-consolidation-branch` (and to `main` only if the user says
  so, Q1). Never force-push. Pull CI shot commits with fetch + merge first.
- No Apple, Microsoft or pearOS images or code in the repo. The user's photos
  stay in the private scratchpad. Cupertino (GPL-3) and other open-source code
  are fine with licence notices.
- No phone notifications. Times in Melbourne time.
- Commit trailers exactly as the user set; no model name, no email.

## 1. Merge (first, before any new feature)

1. ☐ Merge `antigravity-masterplan-implementation` into this branch. On
   conflicts in `shell/qs`, take antigravity's file, then re-apply from mine
   only: GlassWindow per-card lensing, Spotlight over the notch with toasts
   hidden while it is open, Finder "N items" status line.
2. ☐ From consolidation, port:
   - pure black expanded notch (`Island.qml`);
   - large macOS lock-screen clock with the date above (`Lock.qml`);
   - independent notch material setting;
   - backlight-only brightness (`brightnessctl` class filter);
   - Control Center left-edge shadow fix;
   - every BUG-01..BUG-22 fix from b87f3a63 not already present in
     antigravity (diff file by file, port the missing hunks).
3. ☐ Fix the stuck "Denied: Hide top bar" toast seen in antigravity 27h.
4. ☐ Keep: Control Center states that tell the truth (Wi-Fi Off /
   Unavailable when there is no radio). Consolidation's "Connected" with no
   Wi-Fi radio is wrong and is not ported.
5. ☐ Build gates green locally: `tools/qmlcheck.sh`, `cargo test` for the
   apps workspace, terminal, settings, files; then push and let CI run.

## 2. Materials: Normal, Acrylic, Glass

The user: Normal and Acrylic look "very weird"; Control Center Glass must sit
halfway between antigravity (too dark) and consolidation (too light).

Definitions (one shared table in `Theme.qml`, read by every surface):

| Mode | Look | Compositor | Body (dark) | Rim | Text |
|---|---|---|---|---|---|
| Normal | macOS with Reduce Transparency: calm, opaque, no blur | blur off for the namespace | `#1e1e20` at 0.97, light `#f5f5f7` 0.97 | 1 px white 8 % | ink on solid |
| Acrylic | frosted sidebar material: strong even blur, fine grain, colour taken from the wallpaper, no lens | blur on, lens off (variant 0), size 18, passes 3, vibrancy 0.2 | dark tint 0.55 + 2 % noise + wallpaper average colour at 12 % | 1 px white 12 % | vibrant |
| Glass | Liquid Glass: clear, lensed edges, specular rim | acrylic lens (refraction/bulb/clarity) per card surface | measured midpoint (below) | 1 px gradient, bright top and bottom | vibrant |

- ☐ Glass midpoint: sample the mean luminance of the same Control Center
  tile (Wi-Fi tile interior, Sound slider card) in antigravity 09 and
  consolidation 09 shots; set the Glass body alpha and tint so our tile's
  luminance is the average of the two (±3 %). A script
  `tools/vm/glass_probe.py` measures it in CI and writes the numbers into the
  report, so it is verified, not guessed.
- ☐ Normal never shows blur artefacts (blur disabled per namespace by
  `layer_rule` when the mode is Normal, applied live through `hyprctl`).
- ☐ Acrylic grain is a tiny tiled noise texture (generated, original), and the
  wallpaper colour comes from a 1×1 downscale of the current wallpaper.
- ☐ Each mode verified on 3 wallpapers (bright, dark, busy): 9 screenshots.

## 3. Menu bar exactly like macOS 27 (photos 1, 8, 9)

- ☐ No bar background and no divider on the desktop; a divider and a light
  material only when a window touches the top (already partly done; keep).
- ☐ Height 24 px at 1×. Apple logo-equivalent: our own original Solyra mark
  (not Apple's logo) at 14 px. App name bold, then menus regular, 13 px,
  spacing 18 px between titles, 10 px edge inset.
- ☐ Right side order as in the photos: battery (with charging bolt),
  Wi-Fi, Focus, Control Center, then date and time "Fri 27 Nov 6:01 pm"
  (`ddd d MMM  h:mm ap`).
- ☐ Status icons 16 px, monochrome, 0.92 white with soft shadow for
  legibility on bright wallpapers.
- ☐ Menus open as glass cards with 10 px radius, 22 px rows, 13 px text,
  hover highlight in accent blue with 5 px radius.

## 4. Dock exactly like macOS 27 (photos 1, 7, 8)

- ☐ Icon size scales with the screen: 3.2 % of screen width at 1× (≈ 41 px
  at 1280, 48 px at 1512, 61 px at 1920) with a Settings slider.
- ☐ Shelf: clear glass, height icon + 12 px, radius 18 px (continuous
  corners), 1 px rim, 4 px gap between icons, 6 px side padding, 6 px off the
  bottom edge. Barely-there tint exactly as in the photos.
- ☐ Sections: pinned apps | recent apps | Downloads stack and Trash, with
  thin 1 px dividers 60 % of the icon height.
- ☐ Running indicator: 4 px dot, 0.85 white, 3 px under the icon.
- ☐ Magnification off by default (Apple default), on in Settings; bounce on
  launch (2 bounces), minimise into the dock section.
- ☐ Tooltips: small glass capsule 6 px above the icon.

## 5. Fonts

Apple's own fonts (SF Pro) cannot be shipped. Closest open fonts:
- ☐ **Inter** (variable, OFL) for all UI text with `cv11` (single-storey a off)
  and SF-like tracking: −0.08 px at 13 px, −0.24 px at 15 px, display sizes use
  **Inter Display** optical cut. Numbers tabular in clocks.
- ☐ **Geist Mono** stays for terminal and code (OFL), or JetBrains Mono if
  the terminal references need it.
- ☐ One font token in `Theme.qml`, `solyra-ui` and the Settings app; GTK and Qt
  defaults set to Inter through fontconfig so third-party apps match.

## 6. Settings: Cupertino's Settings, adapted

Source: `orafaelfragoso/cupertino` `crates/cupertino-settings` (GPL-3,
~20k lines, built on CupertinoKit which we already vendor for Finder).

- ☐ Vendor `cupertino-settings` and its missing crates (`cupertino-radios`,
  `cupertino-displays`, `cupertino-keyboard` and anything else in its
  dependency closure) into `third-party/cupertino`, update `UPSTREAM.md`.
- ☐ Keep its look exactly: sidebar with coloured symbol tiles, search, panes,
  grouped cards, switches, sheets, navigation history.
- ☐ Adapt only its backends to Solyra:
  - Appearance / Desktop & Dock / Control Center / Notch / Lock Screen /
    Menu Bar panes write `~/.config/solyra/look.json` (the shell hot-reloads);
  - Wi-Fi through NetworkManager D-Bus, Bluetooth through BlueZ (already its
    own), Sound through PipeWire (`wpctl`), Displays through `hyprctl`,
    Battery through UPower (already its own), Keyboard through Hyprland input
    config, Wallpaper through our wallpaper store.
- ☐ Add Solyra panes in the same Cupertino style: Materials (Normal / Acrylic
  / Glass and per-surface overrides), AI & Agents (desktop control, isolated
  desktop, customisation history), Default Apps.
- ☐ Replace `apps/solyra-settings` (letter tiles) and the QML SettingsWindow
  as the Settings entry point; keep the old binary reachable for one release
  as "Classic Settings" so nothing is lost.
- ☐ CI: build, `--self-test`, screenshots of every pane.

## 7. Finder

- ☐ Keep antigravity's Finder (cupertino-files) with its sidebar (Desktop,
  Documents, Downloads, Trash) and icon/list/column/gallery views; add my
  "N items" status line and the 24 px window corners if missing.

## 8. Window title bars for every Linux app: macOS 27 traffic lights

- ☐ GTK 3/4 and libadwaita apps: ship a Solyra GTK theme layer
  (`gtk.css` for GTK 3 and GTK 4) that draws close/minimise/zoom as 12 px
  traffic-light circles on the left (`decoration-layout=close,minimize,maximize:`),
  title centred, 13 px Inter semibold, header bar in our material.
- ☐ Qt apps: same layout through a Kvantum theme and `QT_QPA_PLATFORMTHEME`.
- ☐ Apps that ask for server-side decorations: Hyprland `hyprbars` plugin
  with the same traffic lights (red/yellow/green, glyphs on hover), 30 px bar.
- ☐ Electron/Chromium apps (including the browser): force CSD through the GTK
  theme and `--enable-features=WaylandWindowDecorations`.
- ☐ Verify with screenshots: Firefox, a GTK 4 app, a Qt app, our apps.

## 9. Default browser: Ask (thisisask.com)

- ⚠ thisisask.com is blocked from this sandbox (proxy 403, DNS not found for
  the fetch tool), so the download URL is discovered inside CI, which has
  open internet: `tools/vm/fetch-ask.sh` loads the site, finds the Linux
  build (AppImage / .deb / .rpm / tarball), verifies it, and installs it as
  `ask-browser` with a `.desktop` file, then sets it as the default
  (`xdg-settings set default-web-browser`, `mimeapps.list`).
- ☐ If CI also cannot find a Linux build, Firefox stays the default and the
  report says so plainly, with the exact error, for the user to send the link.
- ☐ Dock and Spotlight show it as "Ask"; its title bar uses the traffic lights.

## 10. Terminal: one app, both recordings

- ☐ `apps/terminal` (Luau UI on zgx) is the only terminal. `solyra-term` and
  any second terminal entry are removed from the dock, Spotlight and
  `.desktop` files (binary kept only as a fallback launcher alias).
- ☐ Match `docs/ref/terminal-a_*.png` and `terminal-b_*.png` frame by frame:
  glass window, traffic lights, sidebar toggle, tab pills with pane glyph +
  title, `+`, split right/down, rounded pane cards, Agents sidebar; chat view
  for harness panes with `$cost`, `>_` toggle, bubbles, Thinking/Writing
  timers, composer with Auto/model/effort chips and round send/stop.
- ☐ Fix: real cancel, model/effort argv (antigravity), font, theme follows
  Light/Dark and material.
- ☐ CI screenshots: plain shell, split panes, Agents sidebar, chat view.

## 11. AI agents control the desktop

### 11a. Shared control API
- ☐ `solyra-mcp`: one MCP server (stdio and a Unix socket), installed for
  Claude Code, Codex, Gemini CLI and OpenCode automatically. Tools:
  `screenshot`, `list_windows`, `focus_window`, `launch_app`, `click`,
  `move_pointer`, `type_text`, `key`, `scroll`, `read_ui_tree`
  (AT-SPI where available), `run_shell` (sandboxed, with approval),
  `notify`, `ask_user` (question in the notch, answer returned).
- ☐ Every action that changes something goes through the existing approval
  flow in the notch (priority-5 approval), with "always allow for this
  session".

### 11b. Shared desktop vs isolated desktop
- ☐ **Shared**: the agent drives the user's own session (virtual pointer and
  keyboard through the Wayland protocols, not uinput, so it can be cut off).
- ☐ **Isolated**: a second, nested Hyprland instance ("Agent Desktop") with
  its own Wayland socket, own virtual input and own apps. The user keeps
  their cursor and keyboard; the agent never touches them. The Agent Desktop
  appears as a live thumbnail in the notch and as a normal window the user
  can open, watch, pause, take over or close.
- ☐ Chosen per task in the notch and in Settings → AI & Agents (default:
  ask). Verified in CI: an agent opens Terminal and types in the isolated
  desktop while the user's pointer position is unchanged (checked).

## 12. AI agents restyle the whole interface live, no rebuild

How it works (Quickshell reloads QML and JSON live, so no build is needed):

- ☐ **Look schema** `look.json` v2: every surface (top bar, notch, dock,
  Control Center, Notification Center, Spotlight, lock screen, snap layouts,
  Mission Control, desktop, Settings, Finder, Terminal, window title bars)
  exposes tokens: material, colours, radius, font, size, position, spacing,
  animation curves, visible elements, background layer.
- ☐ **Skins**: `~/.config/solyra/skins/<name>/` with `skin.json` (tokens) and
  optional decoration layers (`decor/<surface>.qml`), e.g. an animated forest
  of particles behind the notch or across all surfaces. Decorations run in a
  restricted QML context (no Process, no network, no file writes) and are
  drawn under the surface's content so they never block it.
- ☐ **Agent tools** in `solyra-mcp`: `get_look_schema`, `get_look`,
  `set_tokens(surface, tokens)`, `add_decoration(surface, qml)`,
  `hide_element` / `show_element`, `apply_skin`, `preview` (screenshot with
  the change), `undo`, `history`. Apps (Finder, Terminal, Settings) read the
  same tokens.
- ☐ **Critical elements cannot be removed**: the unlock path on the lock
  screen, the clock+Control Center access in the top bar, Spotlight's
  shortcut, the dock's app launching when the dock is the only launcher, the
  approval card in the notch, and window close buttons. The tool refuses
  with a reason.
- ☐ **Safety net**: every change is validated (`qmlformat` parse + a
  headless test load), snapshotted in `~/.local/share/solyra/look-history`,
  and auto-reverted if the shell fails to load within 5 s. "Undo last look
  change" is in the notch, Settings and Spotlight.
- ☐ Agents can ask the user questions in the notch before applying (e.g.
  "Every surface or just the notch?").
- ☐ CI proof: a scripted agent applies an "animated forest" skin to the notch
  only, then to every surface, then hides the dock's recent section, then
  undoes, with screenshots of each step.

## 13. Snapping, tiling, desktops, Mission Control

- ☐ Snap layouts and drag-to-snap keep working with the new materials; snap
  preview uses the active material.
- ☐ Agent tools can set layouts (`snap_window(window, zone)`) and create or
  switch desktops.

## 14. Everything else found in the audit

- ☐ Island tab strip: move into the expanded island (no separate strip).
- ☐ Spotlight capsule must not cover menu titles: menu titles that would sit
  under it hide while it is open (as macOS hides titles under the notch).
- ☐ Lensing visible: verify on the busy "liquid" and bridge wallpapers;
  increase refraction at the rim only if the probe shows no bending.
- ☐ Contrast gate stays 10/10 WCAG AA in all three materials.
- ☐ RAM budget re-measured after the merge and reported.

## 15. Verification and delivery

- ☐ Every item above has at least one CI VM screenshot; materials have nine.
- ☐ Side-by-side comparison sheets (ours vs reference photo, private
  reference kept out of the repo; only our shots are published).
- ☐ Boot test of the ISO and install to disk in CI (antigravity's flow);
  `solyra-disk` and ISO artifacts linked with sizes and SHA-256.
- ☐ Morning report (claude.ai artifact): what is done, what is limited and
  why, every screenshot grouped by surface, how to install the disk image in
  VMware / QEMU and on hardware.

## 16. Revamp and improve, area by area (not just consolidate)

Each area: what is wrong today (from the audit screenshots) → what it becomes.
Every item gets before/after VM screenshots and is checked against the
user's macOS 27 photos (private) and the repo references.

1. **Liquid Glass (all surfaces).** Today: mostly blur and tint; lensing is
   not visible on bright wallpapers; three materials feel similar. → Real
   edge refraction visible on every card (probe-verified), specular rim that
   follows the light, tuned per surface (CC midpoint, dock clearer, menus
   denser), and three clearly different materials (§2). Smooth material
   switching animation.
2. **Top bar.** Today: close but generic spacing, Spotlight icon that macOS
   does not show, dark veil. → Exact macOS 27 spacing and order, app name
   bold, menu cards in glass with keyboard navigation, divider only with a
   window under it, notch-aware layout (titles never under the notch or the
   Spotlight capsule), per-app menus for every installed app (from the app's
   own D-Bus menu where it publishes one).
3. **Dock.** Today: oversized icons, heavy shelf. → macOS 27 metrics (§4),
   real magnification curve when on, smooth reorder by drag, drag files onto
   app icons, right-click menus (Options, Show in Finder, Quit), stacks for
   Downloads as fan/grid, minimise "genie-lite" animation, recent apps
   section, bounce on attention.
4. **Notch / Dynamic Island.** Today: works, but the tab strip floats under
   it, expanded state is grey glass. → Pure black island, tabs inside it,
   Apple-like spring morphs between states, multiple live activities
   (split pill like iPhone), approvals at top priority, Droppy parity
   features kept and polished, and agent questions answered in the notch.
5. **Control Center.** Today: right layout, wrong glass, some tiles fake in a
   VM. → Midpoint glass, Edit Controls that actually rearranges and adds
   tiles, detail views for Wi-Fi/Bluetooth/Sound/Display that match the photos,
   honest states, material switcher.
6. **Spotlight ("Search or Ask").** Today: good. → Results with previews,
   app/file/action/clipboard categories with ⌘1–4, calculator and unit
   conversion, "Ask" answered by the signed-in Claude/ChatGPT CLI, and agent
   actions ("change the dock to…") routed to the look tools (§12).
7. **Notification Center and banners.** → Grouping by app, swipe to dismiss,
   actions, widgets area with Edit Widgets (calendar, weather, reminders,
   battery), Focus filtering.
8. **Lock screen.** Today: small one-line clock. → macOS 27 large clock,
   full-art now playing, notch lock animation, Touch-ID-like ring for the
   password field, widgets row.
9. **Finder.** Keep antigravity's Cupertino Finder; improve: status line,
   toolbar matching macOS 27, tags, Quick Look (space), path bar, drag and
   drop with the dock and shelf, sidebar edits.
10. **Settings.** Cupertino's Settings app, exactly its look (§6), with
    Solyra panes added in the same style; every pane live (no restart).
11. **Terminal.** One app (§10), matching both recordings, plus speed (GPU
    text, instant start), tabs/splits persistence, agent chat view polish.
12. **Window management.** Snap layouts and drag-to-snap with live preview,
    tiling that feels like macOS (centre, halves, quarters), Mission Control
    with desktops strip, smooth app switcher (⌘Tab) with live thumbnails,
    traffic-light title bars for every app (§8).
13. **Browser.** Ask as the default browser (§9), with traffic-light title bar
    and media in the notch.
14. **Motion.** One spring system for the whole shell (open/close, morph,
    dock bounce, menus), 60/120 Hz, Reduce Motion honoured.
15. **Performance and memory.** Today ~500 MB for shell + compositor in the
    VM, over the 250 MB budget. → Lazy-load overlays, share image caches,
    measure and report; target under budget.
16. **Agents.** Desktop control in shared or isolated desktop (§11) and live
    restyling of every surface with skins and decorations (§12), with a
    Settings pane to see and undo every change.

## 17. Lean and fast, with nothing removed

Hard rule from the user: **no feature, surface or visual effect is removed or
cut back** to hit these numbers. Everything in this plan ships; the savings
come from how it is built, loaded and packaged.

### Targets (measured in the VM and reported every run)
| Metric | Today (VM) | Target | Stretch |
|---|---|---|---|
| Idle RAM, whole desktop session (compositor + shell + session services, after login, nothing open) | ≈ 500 MB shell+compositor alone; ≈ 2.1 GB whole guest | **200–300 MB** | **50–100 MB** for shell + compositor |
| Installed disk size | ≈ 2.9 GB | **≤ 1.5 GB** | lower where it is free |
| Shell start to first frame | not measured | < 400 ms | < 200 ms |
| Open any surface (notch, CC, Spotlight, menus) | not measured | < 16 ms to first frame, 60/120 Hz | no dropped frames |
| Idle CPU | low | 0 % (no timers faster than 1 s while nothing moves) | |
| Install time (NVMe) | not measured | **1.8 s** | lower |
| Boot to usable desktop | not measured | **2–3 s** | under 2 s |

### How RAM comes down (without removing anything)
1. **Load on demand, free on close.** Every overlay (Control Center, Spotlight,
   Notification Center, menus, snap layouts, Mission Control, lock screen,
   widgets, screenshot tool, notch tabs) is a `LazyLoader` that is created on
   first open and destroyed a few seconds after it closes. Only the top bar,
   dock, idle notch and wallpaper live permanently.
2. **One QML engine, shared components.** No duplicated singletons or second
   Quickshell instance; shared icon atlas and image cache with strict
   `sourceSize` everywhere (no full-resolution art held in memory).
3. **Software vs GPU render choice measured**: on llvmpipe VMs the shell uses
   the lightest scene-graph backend that keeps the effects; on real GPUs
   textures are released when hidden.
4. **Compositor tuning**: Hyprland with `misc:vfr`, damage tracking, blur
   only on visible glass surfaces, smaller blur buffers, no extra
   framebuffers for hidden layers; XWayland started only when an X11 app
   asks for it.
5. **Session services trimmed, not removed**: services start on demand via
   D-Bus/socket activation (BlueZ, UPower, NetworkManager applets,
   PipeWire's helpers, portals, the agent server), and the clipboard
   history, media and notification daemons live inside the shell instead of
   separate processes.
6. **Apps**: Finder, Settings and Terminal start in < 300 ms and free their
   GPU/texture memory when minimised.
7. **Measured, not guessed**: `tools/vm/ram_probe.sh` records PSS per process
   (smem) at idle, after opening every surface once, and after closing
   them, and fails CI if idle grows between runs. Results go in the report.
8. **Stretch 50–100 MB (shell + compositor)**: profile QML allocations
   (`QSG_INFO`, heaptrack in CI), move hot paths (clipboard, search index,
   media art) to small native helpers, and keep only the always-visible
   surfaces resident. Reported honestly if a VM's software renderer keeps us
   above it.

### How disk comes down to 1.5 GB (without removing anything)
1. Packages installed with `--needed`, no docs/man/locales beyond the chosen
   language (`NoExtract` rules), no static libraries or headers.
2. Rust apps built with `lto = "fat"`, `opt-level = "s"` where it does not
   slow drawing, `strip`, `panic = "abort"`, one shared CupertinoKit
   build instead of one per app.
3. Wallpapers stored as compressed AVIF/WebP at screen sizes, fonts subset
   to the scripts installed, icons as one compressed atlas.
4. Filesystem: btrfs with zstd compression on the root (already planned in
   the ISO), so the installed footprint on disk is the compressed size.
5. Optional components (Ask browser, extra wallpapers, agent CLIs) installed
   on first use or offered in Setup, still all available.
6. CI reports the installed size (`du` and `btrfs filesystem du`) and fails
   above 1.5 GB.

### Install in 1.8 s, boot in 2–3 s
User target: beat Omarchy's 2.8 s install record with **1.8 s**, and boot in
**2–3 s**. Same rule: nothing is removed to get there.

**Install (target 1.8 s, from pressing Install to "ready to restart",
measured on an NVMe SSD):**
1. The ISO carries the finished system as one pre-built, zstd-compressed
   btrfs image (built once in CI), not packages to install. The installer
   partitions (GPT: EFI + root), streams the image to the root partition at
   disk speed, and grows it to fill the partition.
2. Everything personal (account, language, time zone, look) moves to the
   first-run Setup (§18), so the installer has nothing else to do.
3. Bootloader: systemd-boot with a signed-ready Unified Kernel Image copied
   in one step; no `mkinitcpio` or GRUB generation at install time.
4. `fsync` once at the end, not per file.
5. A 1.5 GB image at about 3 GB/s is about 0.5 s of copying; partitioning,
   resizing and bootloader leave headroom inside 1.8 s. The installer's own
   timer prints the measured time; CI measures it in the VM too (a VM disk is
   slower, so the report shows both the VM number and the throughput-based
   estimate for NVMe, clearly labelled).

**Boot (target 2–3 s, firmware handoff to a usable desktop):**
1. systemd-boot + UKI, `quiet`, no boot menu timeout.
2. Minimal initramfs (systemd-based, only the drivers for the root disk),
   zstd-compressed kernel and modules.
3. `systemd-analyze` driven: every service on the critical path is
   socket/D-Bus activated or ordered after the desktop; no
   `NetworkManager-wait-online`, no `systemd-udev-settle`.
4. Auto-login straight into Hyprland after Setup is done (with the lock screen
   on top when the user wants a password at boot), shell first frame
   < 200 ms (§17).
5. CI records `systemd-analyze` (kernel, initrd, userspace) and the time to
   the first shell frame on every run and fails if it regresses.

### Beautiful, snappy, fast
- One spring motion system (§16.14) with Apple-like curves; every animation
  runs on the render thread (Animators / ShaderEffects), never on timers.
- Frame-time probe in CI: open/close every surface 10 times and record the
  worst frame; any frame over 16.7 ms on the VM is a failing finding.
- Input to visual response < 50 ms for clicks, keys and hover.

## 18. First-run Setup, like macOS Setup Assistant

Replaces the current `apps/solyra-setup` flow with a macOS-style first-boot
experience, built on the same CupertinoKit look as Settings (Inter, glass,
large titles, one task per page, Continue/Back at the bottom right).

Pages, in order (each skippable where macOS allows, all changeable later in
Settings):
1. **Hello**: animated multilingual "hello" over the wallpaper (original
   animation, not Apple's), press any key or click to begin.
2. **Language and Region**: language, region, keyboard layout (live preview
   of typing).
3. **Accessibility**: Vision / Motor / Hearing / Cognitive quick options
   (larger text, Reduce Motion, Reduce Transparency, VoiceOver-equivalent
   screen reader via Orca).
4. **Wi-Fi**: list of networks (NetworkManager), password sheet, "Other
   Network", or continue offline.
5. **Migration / Restore**: import from another Solyra (backup file), from a
   Linux home folder, or skip.
6. **Terms and licences**: the open-source licence summary.
7. **Create Your Account**: full name, account name, password + hint,
   picture (camera via Notchface or a set of original avatars). Uses the
   existing polkit-gated helper; password never stored in plain text.
8. **AI tools (every part skippable)**: two pages, each a grid of cards
   with the tool's name, a one-line description, size and a checkbox;
   "Skip" and "Continue" at the bottom. Choices are installed after Setup
   finishes (in the background, progress in the notch), so Setup itself
   stays instant, and everything can be added or removed later in Settings
   → AI & Agents.
   - **8a. Agentic development environments (ADEs)**: zeron.sh, Claude
     Desktop, Codex, Antigravity, OpenCode (desktop), Cursor, Zed, Windsurf,
     VS Code, Kiro, Warp, and other popular ones.
   - **8b. Terminal harnesses / agent CLIs** (they appear in the Terminal's
     Agents sidebar and chat view): Antigravity CLI, Claude Code, Codex CLI,
     omp, OpenCode, fx, pi, Gemini CLI, Amp, Crush, Aider, Goose, Cursor
     Agent, Factory Droid, GitHub Copilot CLI, Qwen Code, Kimi CLI, Cline
     CLI, and other popular ones.
   - Then, for each chosen tool, an optional **sign-in** step using the
     tool's own official login (no passwords stored by Solyra), and the
     agent permission choices: may agents control the desktop, and do they
     use the isolated Agent Desktop by default.
   - Rules: only official sources (each project's own Linux release,
     package repository, npm/pip package or install script), checksums
     verified, nothing installed without the box ticked. A catalogue file
     (`/usr/share/solyra/ai-tools.json`) lists each tool's source, install
     and uninstall commands and its sign-in command, so new tools are a
     data change, not a code change. A CI job checks every catalogue entry
     still installs on Linux.
   - Honest labels: a tool with no Linux build (for example, if Claude
     Desktop or the Codex desktop app have none) is shown greyed with
     "Not available for Linux yet" and, where one exists, the official web
     or CLI alternative offered instead.
   - Identified (web search, 29 Nov):
     - **pi**: Pi coding agent, a minimal terminal coding harness
       (npm `@earendil-works/pi-coding-agent`, formerly
       `@mariozechner/pi-coding-agent`; installer at pi.dev). Not the
       separate Rust port.
     - **omp**: Oh My Pi, a fork of Pi with LSP, a DAP debugger and
       subagents (github.com/can1357/oh-my-pi, `bun install -g
       @oh-my-pi/pi-coding-agent`, or the omp.sh script). MIT.
     - **fx**: fx by Vercel Labs, a native Zig coding agent that works like a
       Unix shell, with ACP support (github.com/vercel-labs/fx, installer at
       fx.sh). Apache-2.0, marked experimental upstream.
9. **Location Services and Time Zone**: automatic time zone (geoclue) or a
   map/city picker; Melbourne pre-filled when detected.
10. **Analytics**: off by default, explained plainly.
11. **Screen Time / Focus**: optional Focus schedule.
12. **Choose Your Look**: Light / Dark / Auto, and the material (Normal,
    Acrylic, Glass) with a live preview of the dock, top bar and notch.
13. **Default browser**: Ask (if installed) or Firefox, plus optional
    components (extra wallpapers) installed on demand.
14. **Setting Up Solyra**: progress ring while settings are
    applied, then a welcome animation into the desktop.

Verification: CI boots the fresh ISO image, drives Setup end to end with a
scripted keyboard, screenshots every page in light and dark, and checks the
account, time zone, look and browser were applied.

## 19. Rename: Solyra becomes nexiloopOS, with the pixel nL logo

### Name
- Product name everywhere the user sees it: **nexiloopOS** (wordmark),
  "nexiloop OS" in running text where a space reads better, `NEXILOOP_OS` only
  in terminal/boot styling.
- Scope: About, Setup, installer, boot splash, lock screen, Settings, menus
  ("About nexiloopOS"), Spotlight, notifications ("nexiloopOS"), the
  `/etc/os-release` `NAME`/`PRETTY_NAME`, hostname default, the ISO volume
  label, the GRUB/systemd-boot entry, docs and README.
- Internal names (`solyra-*` binaries, `~/.config/solyra`, D-Bus names,
  layer namespaces) are renamed to `nexiloop-*` with compatibility: old
  command names stay as symlinks for one release, and the first start moves
  `~/.config/solyra` and `~/.local/share/solyra` to the new paths (keeping a
  symlink back). Nothing the user has set is lost.

### Logo: nL in pixel style
- **The mark**: lowercase `n` + uppercase `L` drawn on a pixel grid (square
  pixels, no anti-aliasing, 1-pixel gap between letters), in the spirit of
  `𝚗𝙻`. Drawn as an original SVG/PNG set (16, 24, 32, 64, 128, 256, 512 px)
  plus a QML/SVG version for the shell, so it stays crisp at every size.
- Where it appears: the top-left menu-bar mark (replacing the current
  Solyra mark), boot splash, installer, Setup, lock screen, About, Settings
  sidebar header, Spotlight's empty state, dock's Finder-equivalent badge,
  and the default user avatar fallback.
- Draft of the mark (final drawn as vector pixels):

```
           ██
           ██
████████   ██
██      ██ ██
██      ██ ██
██      ██ ██
██      ██ ██████████
```

### Text-style variants (the user's list plus more to choose from)
User's: `ɴL` · `𝚗𝙻` · `𝗻𝗟` · `𝙣𝙇` · `𝓷𝓛` · `ｎＬ` · `ⓝⓛ` · `NΛL` · `nŁ` ·
`⟦ nL ⟧` · `『nL』` · `⌬ nL` · `nL.exe` · `nL_01` · `N E X U S // nL`

More: `▚nL` · `[nL]` · `‹nL›` · `◖nL◗` · `▣ nL` · `nL∞` (the loop) ·
`↻ nL` · `nL▮` (blinking cursor) · `n̲L̲` · `nL/` · `░▒▓ nL` · `nL·os` ·
`⌁ nL` · `{nL}` · `nL::loop`

**Finalised (recommended)**: the pixel mark as the logo, with **`𝚗𝙻`** as its
text form (monospace, matches the pixel mark and the user's favourite).
Wordmark next to it: `nexiloopOS` in Inter SemiBold, all lowercase except
`OS`. Shown to the user for approval before it is applied everywhere.

### Welcome text (install and Setup)
The user's favourite, kept as option 0:

```
𝚗𝙻
hello, welcome to
nexiloopOS.
INITIALIZING A NEW EXPERIENCE...
```

New, different options (each with its own animation):

1. **Loop closes**: a pixel ring draws itself around the nL, then:
   ```
   𝚗𝙻
   the loop begins.
   welcome to nexiloopOS.
   ```
2. **Signal found**: static noise resolves into the logo.
   ```
   ░▒▓ signal found ▓▒░
   𝚗𝙻 · nexiloopOS
   hello. you're connected.
   ```
3. **Handshake**: two pixels meet in the middle and become the nL.
   ```
   𝚗𝙻 ⇄ you
   handshake complete.
   welcome to nexiloopOS.
   ```
4. **First light**: a dark screen, one pixel lights, the logo grows from it.
   ```
   •
   𝚗𝙻
   first light. welcome to nexiloopOS.
   ```
5. **Compile**: lines scroll fast, then stop on a clean summary.
   ```
   compiling you a new desktop… done.
   𝚗𝙻 nexiloopOS
   0 errors. 1 new experience.
   ```
6. **Orbit**: the nL is drawn by a pixel orbiting the screen once.
   ```
   𝚗𝙻
   one loop around, and we're home.
   welcome to nexiloopOS.
   ```
7. **Boot poem**: three short lines fading in one by one.
   ```
   𝚗𝙻
   new loop.
   new look.
   nexiloopOS.
   ```
8. **Pixel rain**: pixels fall and stack into the logo and the words.
   ```
   𝚗𝙻
   hello, world. hello, you.
   welcome to nexiloopOS.
   ```
9. **Calibration**: a thin scanline sweeps, a progress bar fills to 100.
   ```
   [nL] calibrating · ▮▮▮▮▮▮▮▮▮▮ 100%
   hello, welcome to nexiloopOS.
   ready when you are.
   ```
10. **Quiet premium**: the most minimal, Apple-like.
    ```
    𝚗𝙻

    hello.
    ```
    (then cross-fades through "bonjour", "hola", "こんにちは", "kia ora",
    "g'day", each in the user's language list).

**Finalised**: option 0 (the user's favourite) with option 1's animation:

```
𝚗𝙻
hello, welcome to
nexiloopOS.
INITIALIZING A NEW EXPERIENCE...
```

- Sequence (about 3.5 s, skippable with any key): a pixel ring draws around a
  dark screen centre (0.6 s, the "loop"); the nL lights pixel by pixel inside
  it (0.6 s); the ring fades; "hello, welcome to" and "nexiloopOS." type in
  (1.2 s); "INITIALIZING A NEW EXPERIENCE..." types in small caps with a
  blinking block cursor and a faint dither shimmer (1.1 s); then
  "press any key to begin".
- Used on Setup page 1 and the installer's start screen. Reduce Motion shows
  the final frame with a simple fade.
- **Rotation (all of them get shown):** the full set is the user's favourite
  (0), the ten new ones (1–10) and the user's original eight styles
  (minimal, cyberpunk, premium, terminal boot, clean, sci-fi, hacker,
  sleek): 19 greetings in total.
  - The installer always opens with the finalised one (first impression).
  - After install, every boot splash, every startup greeting after login,
    and every lock-to-desktop "welcome back" shows the **next** greeting in
    the rotation, so all 19 appear in turn; none repeats until every one
    has been shown, then the order reshuffles (no same greeting twice in a
    row across the reshuffle).
  - The rotation position is stored in `~/.local/state/nexiloop/greeting`
    (boot splash uses a system-wide copy readable before login).
  - Settings → General → Startup: "Rotate all greetings" (default on),
    or pin one favourite, or pick which ones are in the rotation.
  - Boot speed is unaffected: the boot splash version of each greeting is a
    pre-rendered frame sequence shown while services start (§17 boot budget
    of 2–3 s still applies; the greeting never delays the desktop). Any key
    skips it.
  - CI renders every greeting (19 × light/dark) so the report shows them all.

### Install / Setup banner (ASCII + dither)
A dithered pixel banner for the installer (TTY and graphical) and the top of
Setup, rendered with a 5×7 pixel font and ░▒▓█ dithering that darkens left
to right. Draft:

```
█   █ █▓█▓█ █   █ █▓█▓█ █      ▓▓▓   ▓▓▓  ▓▓▓▓       ███   ████
▓█  ▓ ▓     ▓   ▓   ▓   ▓     ▓   ▓ ▓   ▓ ▓   █     █   █ █
█ █ █ █      ▓ ▓    █   ▓     ▓   ▓ ▓   ▓ █   █     █   █ █
▓  █▓ ▓█▓█    ▓     ▓   ▓     ▓   ▓ ▓   █ ████      █   █  ███
█   █ █      ▓ ▓    ▓   ▓     ▓   ▓ █   █ █         █   █     █
▓   ▓ ▓     ▓   ▓   ▓   ▓     ▓   █ █   █ █         █   █     █
█   █ █▓█▓█ ▓   ▓ ▓▓▓▓▓ ▓▓▓▓▓  ███   ███  █          ███  ████```

- The graphical installer and Setup draw the same banner as real pixels with
  an animated ordered-dither (Bayer 4×4) wipe; the TTY installer prints the
  text version above, and `nexiloop --banner` prints it in the terminal.
- All logo and banner art is original and committed with the source.

## Order of work (after approval)

1. Merge and ports (§1) → push → CI run A.
2. Materials and Control Center glass (§2) + menu bar (§3) + dock (§4) +
   fonts (§5) → push → CI run B.
3. Look schema, skins, `solyra-mcp`, isolated desktop (§11, §12) → push.
4. Cupertino Settings (§6), title bars (§8), browser (§9) → push → CI run C.
5. Terminal (§10), audit fixes (§14) → push → CI run D.
6. Performance and size work (§17), measured each run.
7. First-run Setup (§18), driven end to end in CI on a fresh ISO.
8. Rename to nexiloopOS and the nL logo across the system (§19), after the
   user approves the final logo.
9. Fix everything the screenshots show wrong; final ISO + disk run; report.

## Decisions (user, 29 Nov)
- Q1: `main` reverted to its pre-night state (9553c43) with a normal revert
  commit; all work stays on `Claude-consolidation-branch` until approved.
- Q2: the branch starts from antigravity + batch 1 + the local §12 start.
- Q3: CI finds the Ask browser's Linux build; Firefox stays default if not.
- Q4: Cupertino's Settings app is vendored as is; only backends swapped and
  Solyra panes added in its style.

## Questions as asked

- **Q1.** `main` already has the antigravity merge and the first batch
  (pushed before the pause). Keep it on `main`, or put `main` back to what
  it was before (9553c43) and keep all of this only on
  `Claude-consolidation-branch`?
- **Q2.** Start `Claude-consolidation-branch` from antigravity plus the work
  already done (batch 1 + the local §12 start), or from antigravity only?
- **Q3.** Ask browser: thisisask.com cannot be reached from my sandbox. Can
  you paste the Linux download link (or the file name/format)? Otherwise CI
  tries to find it, and Firefox stays default until it works.
- **Q4.** Settings: replace ours entirely with Cupertino's Settings app
  (exact look, our panes added in its style), or keep our pane list and copy
  Cupertino's look onto it?
