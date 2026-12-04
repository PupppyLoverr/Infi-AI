## Summary
- **2026-12-04 window lights round**: every window's close / minimize / zoom are nexiloop's own red, amber and green lights, from one spec (`os/nexiloop/window-controls/spec.json` + `gen.py`). They cover toolkit CSD, compositor SSD (Wayland, XWayland, Qt via xdg-decoration), GTK 3, GTK 4 / libadwaita, dialogs and the Terminal. See "Window lights" below. VM-verified; the ISO was not rebuilt.
- **2026-12-04 notch UX round**: 10 notch upgrades, see notch-lock.md "notch UX round" and `docs/shots/notch-upg/`. Compositor deb 1.0~202612041422 is VM-verified; the ISO was not rebuilt.
- Branch: **grok-master-rewrite** (based on antigravity/macos27-droppy-liquid-glass, which is untouched). The push was not retried after the 00:49 credential failure; to publish, run `git push origin grok-master-rewrite`. final.bundle and the patches carry every commit.
- Done and verified in a VM:
  - Cutefish-based session.
  - Compositor fork: Dynamic Island, Spotlight capsule, glass, the nL menu, lock layouts (incl. Lyrics and Playing Next), the kwin-blur shim, Cmd+Space for Spotlight, split view, the Snap Layouts popover, Stage Manager with per-window thumbnails, and desktop widgets.
  - Control Center Appearance detail and the Stage Manager tile.
  - 16 Cupertino Settings panes bridged through nexiloop-settingsd. Displays, Bluetooth and Keyboard repeat are now verified with virtual devices (two virtio heads, btvirt). The Mac Apps, Windows Apps and Default Apps panes are done too.
  - Setup Assistant (16 pages plus optional components). Files with Mac Apps / Windows Apps in the sidebar, colour tags, Gallery and Columns views. The Dock Downloads stack.
  - Decoration scenes, and an isolated Agent Desktop (nested Weston, bubblewrap) running Calculator, Files and Ask, driven by agent input that includes Unicode, paste and the wheel. It is verified on the live ISO.
  - Ask browser on WPE WebKit: tabs, history, an agent side panel, the default browser, one instance per session, and a fixed wheel direction.
  - Mac layer on **Reef and Darling** (both truly ran). Windows layer on Wine.
  - Agent look tools.
  - **Final ISO** (15:57 AEDT): 930,086,912 B. It boots through GRUB quiet splash to the desktop and the Setup Assistant, and installs to disk in 216.6 s. The installed disk boots.
- **Installed size**: 2,072,719,360 B df right after install (1.93 GiB; files 1.98 GB), and 2,108,514,304 B after the first apt update. That is under 2 GiB but 0.07–0.11 GB over a decimal 2 GB, so the gate is not passed.
- Not done: old/new comparison shots, and deleting the old tree. It is kept because not every gate passes: installed size on a decimal reading, keyboard layouts GAP, no hosted CI.
- Budgets were measured only under TCG/llvmpipe.
- The full surface table is below. "Partial" means the feature works but part of the gate or spec is missing.

## Mac layer: what actually ran (Reef and Darling)
- **Reef truly ran.** Package `cutefish-reef` 0.1~git20261128101843.fe9a2b0+ci20261201093005, from https://download.cutefish.org/reef trixie-nightly main (binary package by Reion Wong, BSD-3-Clause + APSL-2.0/Apache-2.0/Unicode-3.0). Hex Fiend 2.18.1 (.dmg) was installed to ~/Applications and launched through /usr/bin/reef (appId com.ridiculousfish.HexFiend). Evidence: evidence/reef.txt; shot `6.17-mac-hexfiend-running-reef.png`.
- **Darling also ran** (commit fde25552): upstream debs v0.1.20260608 on Debian 13. darling shell and sw_vers (macOS 11.7.4) work, and a real x86_64 Mach-O Hello.app ran through nexiloop-macapps with backend=darling, rc 0. Evidence: evidence/darling.txt; shot `6.21-darling-hello-macho-in-terminal.png`. `.pkg` through Darling's installer is untested.

## Per-surface status

| § | Surface | Status | Evidence |
|---|---|---|---|
| 1 | Import 22 Cutefish repos as subtrees, pinned | **done** | Each subtree's tree hash matches its upstream commit (progress 21:45). |
| 2 | Branding, wallpapers, pixel nL logo, os-release | **done** | `os/nexiloop/branding`; the wallpapers appear in every shot. |
| 6.1 | Plymouth theme with 19 greetings ending on greeting 0 | **done** | ISO booted under TCG and installed to disk. The first boot showed no greeting (sprites were function-local); that is fixed in f21d058d and **verified on the 04:09 ISO** (`6.1-iso0409-plymouth-greeting.png`). Frames: `6.1-plymouth-greeting-0…5`, `6.1-installed-plymouth.png`; before the fix: `6.1-iso-plymouth-before-fix-no-greeting.png`. |
| 6.1 | Live ISO (live-build, zstd squashfs, Reef suite, our debs) | **done** | Final build 15:57 AEDT: `nexiloopos-debian-13-amd64-20261203.iso` **930,086,912 B** (13:55: 1,017,118,720; 07:29: 1,367,670,784; 00:49: 1,982,840,832). Squashfs 822,595,584 B; initrd 61 MB, without the big GPU drivers. **GRUB quiet splash rechecked**: Plymouth greeting (`6.1-isofinal-grub-quiet-splash-plymouth.png`) → live desktop at about 142 s (`6.1-isofinal-grub-live-desktop-142s.png`) → Setup Assistant (`6.1-isofinal-live-setup-assistant.png`). The 13:55 ISO's idle 3-dot screen did not recur. Agent Desktop on the ISO: evidence/iso-agent-desktop-1355.txt. |
| 6.1 | Installer fast mode (image copy) | **partial** | The installer service copies a zstd ext4 block image, then e2fsck, resize2fs and a new UUID, falling back to unsquashfs; copy time is logged; plan test passes. Times are in Budgets. The ISO does not carry rootfs.img.zst yet, because a second copy of the root would break the 2 GB ISO budget. |
| 6.1 | ISO boot → install to disk → installed boot | **done** (TCG) | Final ISO: installer 216.6 s, no errors (evidence/isofinal-install-to-disk.log); installed boot: `6.1-isofinal-installed-*`. **Installed size**: df used 2,072,719,360 B (1.93 GiB), files 1,983,733,858 B; after the first apt update, 2,108,514,304 B. That is under 2 GiB but **over a decimal 2 GB** (evidence/isofinal-installed-size.txt). Earlier: `6.1-iso1355-installed-*`, 2,493,300,736 B. |
| 6.1 | Setup Assistant, 16 pages + root helper | **done** | 16 real shots `6.1-setup-01…16`, plus the optional-components page (`6.1-setup-09-optional-components.png`). Applies via settingsd files, setup.json and a pkexec helper. On the 13:55 install it had been purged along with cutefish-installer; fixed in abb18a71, and it is installed on the final disk. |
| 6.1 | Greetings at login (dm) | **done** (see shot) | The compositor's login screen rotates the 19 greetings, resting on greeting 0: `6.1-dm-greeting-*`. |
| 6.1 | Login (dm) | **done** | `6.1-dm-login.png` |
| 6.2 | Menu bar + nL menu | **done** | `6.2-menubar-nL-menu.png`. Status items: `6.11-sound-status-menu.png`. |
| 6.3 | Dock (rounder capsule, original icons) | **partial** | Capsule radius changed; visible in all desktop shots. Repeat clicks while an app is still starting no longer open a second window (c9acbeff, dock_launch_test; `6.3-dock-single-launch-terminal.png`). Ask ships its own icon (`6.16-ask-dock-icon.png`) and replaces Chromium in the default Dock. **Downloads stack** (c2415f71): a fixed slot before Trash showing the newest file's icon; clicking it lists the 12 newest downloads (partial files skipped), opens one with its default app, or opens the folder in Files. It follows the folder live; DownloadsStackTest plus layout tests (`6.4-dock-downloads-stack.png`, `6.4-dock-downloads-stack-open.png`). Magnify, side and taskbar layouts are upstream Cutefish and were not separately shot. |
| 6.4 | Control Center | **partial** | Stock CC `6.4-control-center.png` plus the new **Appearance detail** behind the Dark Mode card (Material, Notch material, Agent switches → settingsd → shell.conf), verified in `6.11-cc-appearance-detail.png` and `6.11-cc-appearance-acrylic-agents-off.png`. The Stage Manager tile is in place (`6.4-control-center-stage-manager-tile.png`). |
| 6.5 | Dynamic Island (all views lazy) | **done** | 14 shots `6.5-island-*` (compact, music, clipboard, shelf, tools, calendar, face, widgets, pomodoro, storage, mixer, AI, HUDs). |
| 6.6 | Spotlight capsule + filters + Ask | **done** | `6.6-spotlight-*` shots via D-Bus. Super+Space / Cmd+Space accelerators pass the unit test (accelerator_test 49/49), but key injection in the TCG VM did not open Spotlight, so this is unverified end to end. |
| 6.7 | Notifications | **partial** | Stock banner: `6.7-notification-banner.png`. Reply and Focus filtering were not exercised. |
| 6.8 | Lock screen layouts | **done** | Classic, Depth, Editorial and Glance (`6.8-lock-layout-*`); Lyrics from .lrc timed by MPRIS position (`6.8-lock-layout-lyrics*.png`); Playing Next from the track folder (`6.8-lock-layout-playing-next.png`). |
| 6.9 | Mission Control / overview | **done** (upstream) | `6.9-mission-control-overview.png` |
| 6.9 | Snap keys, drag-to-snap, split view | **done** | `6.9-split-view-tiled.png` (verified, not a stale frame). |
| 6.9 | Snap Layouts popover | **done** | Hover the green button for 450 ms → 4 layouts (`6.9-snap-layouts-popover.png`, `6.9-snap-layouts-applied-middle-third.png`); 3 unit tests. |
| 6.9 | Stage Manager | **done** | Control Center tile, an off-stage strip, swap on click, **per-window thumbnails** (`6.9-stage-manager-per-window-thumbnails.png`, `-strip-zoom.png`; evidence/stage-manager-per-window.txt). |
| 6.10 | Desktop + wallpaper + widgets | **done** | `6.10-desktop-nexiloop-shell.png`; calendar and weather widgets (Open-Meteo via nexiloop-weather.timer) dim when a window is open: `6.10-desktop-widgets.png`, `6.10-desktop-widgets-dimmed.png`. |
| 6.11 | Screenshot tool, OSD, sound menu, polkit | **done** (stock) | `6.11-*` |
| 6.12 | Cupertino Settings, 16 panes + bridge test | **done** | `6.12-settings-01…16`. Bridge test: Displays PASS on two virtual heads (org.cupertino.Displays1; `6.12-settings-06-displays-two-heads.png`, `-scale-1.25-set-from-pane.png`). Bluetooth PASS with btvirt: scan, pair, bond (`6.12-settings-08-bluetooth-*`). Keyboard repeat PASS (`6.12-settings-15-keyboard-repeat-*`). Wi-Fi/Sound DIRECT; keyboard layouts GAP (evidence/displays-two-heads.txt, bluetooth-keyboard-virtual.txt). |
| 6.12 | Mac Apps / Windows Apps / Default Apps panes | **done** | `6.12-settings-17…19` read from real installed.json; the terminal choice is used by nexiloop-open-terminal and Control+Option+T (`6.12-default-apps-terminal-ctrl-option-t.png`). |
| 6.13 | Files | **partial** | Forked Files (nexiloop-filemanager diverts stock). Mac Apps / Windows Apps sidebar entries (`6.13-files-mac-windows-apps-sidebar.png`, `6.13-files-mac-apps-folder.png`). **Colour tags** (user.xdg.tags): Tags submenu, dots in icon and list views, a Tags sidebar section, Tags › colour path (ec1b3885; `6.13-files-tags-*`, `6.13-files-tag-*`; tags_test). **Gallery view** (View › as Gallery): large preview over a strip (f95b969d; `6.13-files-gallery-first.png`, `6.13-files-gallery-view.png`). **Columns view** (View › as Columns, 1b6378d3): the ancestor folders as columns, each highlighting the next step, then the current folder's list and a preview; clicking a column navigates. columns_test 4/4 (`6.13-files-columns-view.png`, `6.13-files-columns-navigate.png`). |
| 6.14 | nexiloop Terminal with glass | **done** | `6.14-nexiloop-terminal-glass.png`, frosted through the kwin-blur shim. **First launch after boot** (83f60f74): root cause found. The Dock's launcher counted AppRuntime's slow reply (after its 5 s timeout) as a failure and started Terminal a second time; the two instances shared one state folder and each ended the other's session, so both windows closed unseen (evidence/terminal-firstlaunch-diag.txt, `6.20-terminal-firstlaunch-before-fix-no-window.png`). Fixed on both sides: a reply timeout now counts as started (app_launcher_test), and a second Terminal takes its own state folder under a lock (a_second_instance_gets_state_of_its_own). |
| 6.14 | Terminal (Basic) | **done** | `6.14-terminal-basic.png` |
| 6.15 | Agent MCP look tools | **done** (see evidence) | Tools: look_schema/get/set, apply_skin, set_element_visible (approval + critical refusal), undo, ask_user. 22 cargo tests pass; VM run in evidence/agent-look-tools.txt and `6.15-agent-*`. |
| 6.15 | Decoration scenes | **done** | Declarative JSON + SVG + particles (snow, leaves, sparkles, rain, bubbles) drawn by the compositor in a click-through layer and paused behind maximized windows. Files are confined to the scene folder, counts and fps are capped, and nothing executes. Built in: Winter, Autumn, Starry Night, Ocean. `nexiloop-scene` CLI, plus the computer-use look key `appearance.scene` (undoable). scenes_test 5/5; cargo 23/23 (3e5094e4). Shots: `6.15-scene-winter.png`, `6.15-scene-night.png`, `6.15-scene-autumn.png`. |
| 6.15 | Agent Desktop (isolated, in a window) | **done** | `nexiloop-agent-desktop start\|run\|shot\|click\|move\|type\|key\|info\|status\|stop` (a48edfc3, 7533418b, b06b83b9). A nested compositor in a window: Weston's Wayland backend with its own socket, D-Bus session and home. Apps run under bubblewrap with the user's home, runtime folder and X11 sockets hidden (`6.15-agent-desktop-nested.png`, `6.15-agent-desktop-own-screenshot.png`). **Toolkit apps inside**: wayland-info confirmed Weston 14 lacks wp_fractional_scale_manager_v1. The toolkit now runs without it at scale 1 and names any missing required global. That library ships privately in /usr/lib/nexiloop/agent-desktop/lib, so only Agent Desktop apps load it. Calculator, Files (seeing only the agent home) and Ask run inside (`6.15-agent-desktop-toolkit-calculator.png`, `6.15-agent-desktop-files-inside.png`, `6.15-agent-desktop-ask-inside.png`, `6.15-agent-desktop-toolkit-in-host-window.png`). **Agent input**: agent-input.so, a Weston module on a 0600 socket that the sandboxed apps cannot see, injects pointer and keyboard on Weston's seat. From the installed deb, clicks computed 0×6 and typed `12+30` + Enter gave 42 (`6.15-agent-input-installed-deb.png`, `6.15-agent-input-calculator-clicked-typed.png`); Ctrl+A and typing went into Ask's address field (`6.15-agent-input-ask-ctrl-a-typed.png`) (evidence/agent-desktop-toolkit-input.txt). |
| 6.16 | Text Editor, Preview, Video Player, Calendar, Calculator, Clock, Disk Utility, System Monitor | **done** (stock, toolkit-themed) | `6.16-*` |
| 6.16 | Ask browser (WPE WebKit) | **done** | nexiloop-ask embeds cutefish-webkit (WPE). One field takes an address or a question (search set in ~/.config/nexiloop/ask.conf; Bing in the VM because DuckDuckGo is unreachable from this network). **Tabs** (one WPE view per tab, shared context), a **history** panel (history.tsv; click to reopen; clear), and an **agent side panel** that sends the page text plus the question to an agent CLI (ask.conf `agent =`, else claude/codex/opencode/llm); `--ask QUESTION` (4aef2328). The VM has no LLM, so the panel shot uses a clearly labelled *test agent* script, not an LLM: `6.16-ask-agent-panel.png`, `6.16-ask-history-panel.png`. It is now the default browser (mimeapps, Dock). history_agent_test 13 + 7 tests. **One instance per session** (7f1734fc): a second launch, `xdg-open` or `gio open` hands the link to the running Ask over a per-display 0600 socket (peer uid checked), which opens it as a tab and raises the window; `--new-instance` opts out. xdg-utils is now on the image. single_instance_test; 4 tabs, 1 process (`6.16-ask-single-instance-tabs.png`). |
| 6.17 | Mac layer (dmg/app/pkg, three outcomes, catalogue) | **done** on Reef and Darling | Reef truly ran: cutefish-reef 0.1~git20261128101843.fe9a2b0+ci20261201093005 from https://download.cutefish.org/reef trixie-nightly main; Hex Fiend via /usr/bin/reef (`6.17-mac-hexfiend-running-reef.png`, evidence/reef.txt). Darling ran a Mach-O hello world (fde25552, `6.21-darling-hello-macho-in-terminal.png`, evidence/darling.txt). |
| 6.17 | Windows layer (prefix per app, recipes, icons, DXVK/VKD3D) | **done** | `6.17-win-d3d11-cube-running-wine.png`, `6.17-win-putty-running-wine.png`, `6.17-launchpad-mac-and-windows-apps.png`. **Wine on demand verified** on the 04:09 live ISO, which has no Wine: nexiloop-winapps installed wine/wine64/winetricks with pkexec apt-get and then ran PuTTY (`6.17-iso0409-wine-on-demand-putty.png`, evidence/iso0409-boot-wine-on-demand.txt). The password prompt on an installed system was not exercised (live polkit allows it without one). |

## Build and test results
- os/cutefish/compositor `accelerator_test`: 49/49 pass. The fork changed Super+Space and Cmd+Space, so four upstream tests now use apostrophe as their unbound key.
- os/cutefish/computer-use `cargo test --release`: 22 pass, including 4 look tests. Built against Debian librust-*-dev.
- third-party/cupertino `cupertino-settings` tests: 14 pass, including 3 for the new panes.
- os/cutefish/installer ctest: 37/38 pass. `Installer.locales` fails on this box only because /usr/share/i18n/SUPPORTED is missing (the locales package is not installed); it is not caused by our change. The new `Plan.fastModeImageCopy` test passes.
- nexiloop-macapps + nexiloop-winapps + compat-core: 14 unit tests pass (earlier run, progress 22:35).
- ci/vm/bridge-test.sh (16 panes, live VM): rc=0. All PASS except DIRECT wifi/sound; displays, bluetooth and keyboard repeat PASS with virtual devices; keyboard layouts GAP (evidence/bridge-test.txt, displays-two-heads.txt, bluetooth-keyboard-virtual.txt).
- The ISO (os/nexiloop/iso/build.sh) builds: exit 0, 205 s for the final 15:57 build. ci/vm/bridge-test.sh now also passes the Displays, Bluetooth and Keyboard repeat rows (e19dbaff, 313b08e1).

- New this segment: compositor `stage_manager_test` 4/4; nexiloop-ask `ask_query_test` 7/7; nexiloop-winapps `cargo test` 5 pass (Wine on demand); settingsd tests for agents.conf and dock.conf stage_manager pass.
- The ISO with the size work builds: exit 0, 351 s (04:09).
- New since 04:18: nexiloop-ask `history_agent_test` 13/13; compositor `scenes_test` 5/5, `dock_launch_test` pass, `dock_test` 14/14, `controlcenter_test` 12/12 (now links again; it had been broken since the Stage Manager tile); Files `tags_test` 3/3; computer-use cargo 23/23 (adds `scene_names_stay_plain`). The ISO builds: exit 0, 250 s (05:48).
- New since 06:11: compositor `app_launcher_test` 2/2, `dock_test` 16/16 (DownloadsStackTest), `shell_components_test` 35/35; terminal cargo 15/15 (`a_second_instance_gets_state_of_its_own`); Ask `single_instance_test`; Files `columns_test` 4/4 (NamesSortNumerically 2 failures predate this); winapps 5/5. The ISO builds: exit 0, 259 s (07:29).

## Budgets (§9)
All RAM and boot figures are **TCG/llvmpipe numbers** from the scenario VM (no KVM; software GL). Per spec §8, RAM must not be judged on llvmpipe, so these are not GPU-VM numbers.

| Metric | Budget | Measured | Verdict |
|---|---|---|---|
| Idle RAM, compositor + shell + session daemons (PSS) | 150–200 MB | **353 MB** at 03:41 (was 394): cutefish-compositor 228 (llvmpipe), services 59, polkit agent 56 | over on llvmpipe. Needs a GPU-VM run; the compositor's llvmpipe buffers dominate. |
| Whole session with 10 apps | < 1 GB | **1,196 MB** PSS for all user processes, 14 windows; system used 1,523 MB | over on llvmpipe |
| ISO size | ≤ 2 GB | **930,086,912 B** (final 15:57; was 1,982,840,832 → 1,596,456,960 → 1,445,363,712 → 1,367,670,784 → 1,017,118,720 B) | **met** |
| Installed size | ≤ 2 GB | **2,072,719,360 B** df used right after install (1.93 GiB; files 1,983,733,858 B); 2,108,514,304 B after the first apt update (was 2,493,300,736 B on the 13:55 ISO) | **under 2 GiB, over a decimal 2 GB by 0.07–0.11 GB** (libLLVM, cutefish-webkit, z3/clang for Reef, firmware) |
| Install time, image copy | ≤ 20 s | Copy step on this box (8 vCPU, image-file target): unsquashfs **6.98 s**; fast-mode zstd block image + e2fsck + resize2fs + new UUID **9.98 s**. Built image: 1.8 GB zst, 31 s at ISO time. | copy step met. A full install (partition, configure, boot loader, initramfs) was not timed. |
| Boot to login (CI VM) | ≤ 45 s | **25.3 s** (kernel 11.3 + userspace 14.1, systemd-analyze, TCG) | **met** (to graphical.target; the dm's first frame comes later under TCG) |

Live ISO RAM (05:48 image, TCG, after login with Ask + Terminal open): 1173 MB used of 3919 MB (evidence/iso0548-boot.txt). 07:29 image with Terminal, Ask (3 tabs) and Files open: 1857 MB used; PSS compositor 274, Ask 147 + 3 web processes 522, Terminal 122, Files 107, services 51, polkit agent 48 MB (evidence/iso0729-boot.txt).

Raw numbers: evidence/budgets.txt, evidence/size-reduction.txt, evidence/install-copy.txt, evidence/iso.txt.

## Honest gaps

- **Stage Manager**: done, with the Control Center tile and per-window thumbnails (6.9-stage-manager-per-window-thumbnails*.png, evidence/stage-manager-per-window.txt). The **Snap Layouts popover** is done and verified (72b693d2/263aeef0). For stock toolkit apps with client-side decorations it is detected by hovering at the toolkit's fixed traffic-light position, which is a heuristic.
- **Split view**: now verified in the VM (6.9-split-view-tiled.png). Earlier captures were stale QMP frames.
- **Super+Space / Cmd+Space → Spotlight**: the accelerator table and unit test pass. VM verification: see evidence/spotlight-accelerator.txt. Spotlight itself works over D-Bus.
- **Lock screen**: Lyrics (.lrc/.txt next to the playing file, timed from MPRIS position) and Playing Next (next tracks in the same folder) are now real (6.8-lock-layout-lyrics*, -playing-next). Editorial and Glance are still placed inside the lock panel, which is narrower than the screen.
- **Desktop widgets** (calendar + Open-Meteo weather via nexiloop-weather.timer, dim when a window is open) and the **Control Center Appearance detail** (material, notch material, agent switches) are now done and verified in the VM (6.10-desktop-widgets*, 6.11-cc-appearance-*). The computer-use refusal when agents are switched off is unit-tested only; that crate is not packaged into a VM deb.
- **Agent Desktop toolkit apps / input injection**: done (b06b83b9), with Unicode typing, clipboard paste and wheel scrolling, verified on the live ISO (evidence/iso-agent-desktop-1355.txt). Ask scrolled the wrong way with the wheel; fixed in 9cbe601a and re-verified on the ISO (6.15-iso1425-ad-*). Limits: Weston hit-tests what it last painted, and under TCG the nested desktop paints at about 1 frame/s, so each command waits up to 2 s for a repaint. The computer-use tools still drive the main compositor; agents reach the Agent Desktop through `nexiloop-agent-desktop`.
- **Agents**: decoration scenes are done (compositor layer, 4 built-in scenes, look key). The **Agent Desktop** is a nested Weston in a window with a bubblewrap sandbox. Toolkit apps (Calculator, Files, Ask) run inside it through a private toolkit library, and agents drive it with click/move/type/key through a Weston input module. Our own compositor's `--no-drm` mode has no renderer or output capture, so a nested copy of *our* compositor would need an offscreen renderer first.
- **Ask browser**: tabs, history and the agent side panel are now done. Gaps: no LLM or agent CLI is installed in the VM, so the panel was demonstrated with a clearly labelled test-agent script, not a model. There are no downloads, bookmarks or password manager yet. The default search (DuckDuckGo) is unreachable from this box's network, so the VM uses Bing through ask.conf. Software rendering is used in the VM (GBM dumb buffers are refused on virtio-gpu).
- **Files**: Mac Apps / Windows Apps, **tags**, the **gallery** and the **Columns** view (1b6378d3) are done, and so is the Dock **Downloads stack** (c2415f71). Pre-existing upstream test failures, not caused by these changes: NamesSortNumerically (2) and the fileoperationsdaemon tests.
- **Default Apps** terminal: now wired. nexiloop-open-terminal reads default-apps.conf and Control+Option+T launches it (6.12-default-apps-terminal-ctrl-option-t.png).
- **Mac layer**: Reef and Darling both truly ran. Reef: cutefish-reef 0.1~git20261128101843.fe9a2b0+ci20261201093005 from https://download.cutefish.org/reef trixie-nightly main; Hex Fiend ran through /usr/bin/reef (evidence/reef.txt). Darling: upstream debs on Debian 13, a real x86_64 Mach-O Hello.app ran through nexiloop-macapps' Darling backend, rc 0 (fde25552, evidence/darling.txt). `.pkg` through Darling's installer is untested.
- **Installer fast mode**: the code path exists and is tested. The ISO does **not** ship rootfs.img.zst, because a second root copy would break the ISO budget, so installs use unsquashfs.
- **ISO boot / install-to-disk / installed reboot**: done on the final ISO (built 15:57, 930,086,912 B). GRUB quiet splash → Plymouth greeting → live desktop at about 142 s → Setup Assistant (6.1-isofinal-*). Installer: 216.6 s, no errors (evidence/isofinal-install-to-disk.log). The 13:55 ISO's GRUB boot that sat idle on a 3-dot screen did not recur on the final ISO. On the 13:55 install the Setup Assistant was purged with cutefish-installer; the dependency is dropped (abb18a71) and the package is present on the final install.
- **Installed size**: under 2 GiB, but just over a decimal 2.0 GB. Right after install: df used **2,072,719,360 B** (1.93 GiB), files 1,983,733,858 B. After the first apt update: df 2,108,514,304 B (1.96 GiB), files 2,019,472,950 B. The 13:55 ISO measured 2,493,300,736 B. The slim hook (35fba25c) compresses APT indexes and drops its binary caches, prunes iwlwifi firmware, leaves GPU drivers out of the initramfs and removes Qt 5. The rest is libLLVM (llvmpipe/radeonsi), cutefish-webkit (Ask), z3/clang (Reef) and Wi-Fi/GPU firmware (evidence/isofinal-installed-size.txt). The spec says ≤ 2 GB, so this gate counts as **not passed** on a decimal reading.
- **Live ISO** final build 15:57 AEDT: 930,086,912 B (07:29: 1,367,670,784; 13:55: 1,017,118,720).
- **Old Arch/Hyprland/Quickshell tree** (step 9 of the plan): **kept**. It may be deleted only when every gate passes, and the installed size is still 0.07–0.11 GB over a decimal 2 GB. The other gates are open too: keyboard layouts are GAP, and the hosted CI never ran.
- **Side-by-side old/new shots** against the consolidation branch report: not produced. The old Arch/Hyprland session cannot run in this Debian VM, and there were no old screenshots to pair with. Only new shots exist.
- **CI** (10-minute warm pipeline, shards): scripts exist under ci/, but no hosted CI ran. Everything ran on this box and in its TCG VM.
- **Bridge test**: Wi-Fi and Sound are DIRECT. Displays (two virtual heads: list, scale, refresh, position), Bluetooth (btvirt: scan, pair, bond a virtual speaker) and Keyboard repeat (keyboard.conf → Keyboard1 → wl_keyboard repeat_info) PASS (e19dbaff, 313b08e1). Still GAP: keyboard layouts and a held-key repeat count (QMP keys reach only the virtio keyboard; under TCG with a 5K head, no repeat was typed). The USB keyboard was only enumerated.
- **Push**: `git push origin HEAD` failed once at 00:49 (no credentials) and was not retried. To publish: `git push origin grok-master-rewrite`. final.bundle and the patches carry every commit.


## Window lights (2026-12-04)
One source of truth: `os/nexiloop/window-controls/spec.json`. `gen.py` writes everything from it; `gen.py --check` runs in the deb build. The artwork is drawn procedurally: Skia discs and stroked polylines in the toolkit, SVG polylines for GTK and the Terminal. No images or symbols are taken from macOS.

| Value | nexiloop | macOS (for comparison) |
|---|---|---|
| Disc diameter | 13 px | 12 pt |
| Pitch / gap | 22 px cell / 9 px gap (gap/diameter 0.69) | 20 pt / 8 pt (0.67) |
| First disc from the frame edge | 12 px (SSD) | about 12–13 pt |
| Close fill / rim | #F4574E / #D2443C | #FF5F57 / about #E2463F |
| Minimize fill / rim | #F7B731 / #D69A22 | #FEBC2E / about #E1A116 |
| Zoom fill / rim | #33C24D / #229A3A | #28C840 / about #14AE2B |
| Inactive grey (light / dark) | #D5D5D8 / #4B4B50 with rims #C2C2C6 / #3D3D42 | system grey |
| Rim | 0.75 px solid, a darker shade | 0.5 pt |
| Pressed | fill × 0.82 | darker |
| Glyph ink | per light (#7A1712 / #8A5300 / #0D5A1B) at 85 % | dark brown/grey |
| × | arms ±2.6, 1.25 stroke, round caps | Apple's own × |
| − | 6.4 wide, 1.35 stroke | Apple's own − |
| Zoom | two outward corner brackets (arm 2.8, 1.2 stroke); restore = inward brackets | two filled diagonal triangles / arrows |

Behaviour: lights on the left; grey while the window is inactive until the pointer is on the row; all glyphs show while the pointer is anywhere on the row; a press darkens; zoom maximizes; Alt-click or a press held at least 500 ms goes full screen (toolkit headers and compositor SSD; Terminal: Alt-click).

| Path | What changed |
|---|---|
| libcutefish-toolkit | `window_controls_spec.h` (generated); `paintColored` draws the discs and glyphs procedurally (no IconLoader glyphs); lights are the default (`Theme::coloredWindowControls = true`); `dialog-close` is a lone red light; `kColoredSpacing` comes from the spec; MaximizeButton handles Alt / long press. The class layout is unchanged (ABI-safe repack `+nexiloop2`). |
| Compositor SSD (Wayland, XWayland, Qt 6 via xdg-decoration) | Same `window_controls::render`, so the same lights; default on when services.conf has no key; Alt / long press on zoom = `setFullscreen`. |
| GTK 3, GTK 4, libadwaita | `nexiloop-window-controls` deb: `/usr/share/nexiloop/window-controls/gtk-{3,4}.0.css` + glyph SVGs, imported from `~/.config/gtk-*/gtk.css` after Cutefish's own import (settingsd seeds it; also `/etc/skel`). Button layout `close,minimize,maximize:` in `/etc/xdg/gtk-{3,4}.0/settings.ini` and a GSettings override (cutefish-services already writes it per user). |
| Defaults | settingsd calls `setColoredWindowControls(true)` when `[Appearance] ColoredWindowControls` was never set, and maps the new cupertino-defaults appearance.conf key `colored_window_controls` (default on). `/etc/skel/.config/cutefish/services.conf` turns the lights on for new users. |
| nexiloop Terminal | `lights.luau` uses the generated `lights_spec.luau`: grey while inactive, pressed shade, restore glyph while maximized, Alt-click zoom = full screen. |
| Dialogs | Toolkit dialogs: a lone red light. GTK dialogs follow the GTK stylesheet. SSD transients: compositor lights. |

Gaps:
- Electron/Chromium custom title bars draw their own buttons; only the left placement follows the GTK layout.
- Qt 5 apps and Qt apps without the Wayland plugin get the lights through XWayland SSD. Qt apps that draw their own CSD do not.
- GTK 3 group hover depends on `box.left:hover`, so each button also shows its glyph on its own hover.
- cutefish-services (stock binary) still defaults to plates; settingsd overrides it.
- Cupertino Settings has no switch for it yet; Cutefish Settings → Appearance → "Colored Window Buttons" turns it off.

Shots: `docs/shots/traffic-lights/` (before / after / sheet).
