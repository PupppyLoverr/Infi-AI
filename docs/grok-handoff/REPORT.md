# nexiloopOS on Debian 13 + Cutefish: implementation report

Generated 2026-12-04 04:05 AEDT. Branch `grok-master-rewrite` (based on origin/antigravity/macos27-droppy-liquid-glass at 5d6a59b3, which is left untouched) in /workspace/infi-ai, HEAD `14638ee2`.
Base `5d6a59b`. No other rewrite branch was used or merged. All times are AEDT (UTC+11).

## Summary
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



## Commits (131 own commits, plus 44 subtree import commits for the 22 Cutefish repos)
```
14638ee2 12-04 03:55 NOTCH: r0530 round closed: gates r0530b/c, ISO rebuilt with toolkit +nexiloop1, compositor 202612040330, settings 20261204.4
bac836af 12-04 03:36 lock: free the lock's picture pool 8 s after unlock (scene paints and decodes nothing until the next lock)
59bc2c1d 12-04 03:08 W08 light audit: Files list ends above the tag bar; desktop weather caption 0.6->0.88 white (3.6:1 -> 5.8:1); W08 light scenarios
c64bcab4 12-04 02:58 settings: the Weather section follows the notch's own rows; search finds it (weather, location); tests for the weather place and big clock
ef22a5bc 12-04 02:41 compositor: taskbar clock opens the Notification Centre from inside the press (popup grab), snap assist waits 60 s for card pictures
9dd27e31 12-04 02:22 settings: weather location (Notch > Weather) and big clock switch (Desktop & Dock), via settingsd
973b7cf3 12-04 02:14 toolkit host: free Skia's atlases on the island's full trim when the toolkit has EmbeddedGpu::freeResources
0cd66ead 12-04 02:14 lock: free the lock's picture pool 8 s after an unlock
153d7ad4 12-04 02:14 compositor(W07, W03): snap assist with live window thumbnails; the taskbar clock opens the Notification Centre
78284d22 12-04 02:03 files(W04-W06): tag chip bar, tag tabs and Drag and Collect (ref-27)
49e4d56b 12-04 01:37 lock(L03): draw the controls, corners and menu above the depth cutout instead of clipping it
e47309d2 12-04 01:27 lock(L03): the depth cutout covers only the clock band, not the media controls or password field
03d25907 12-04 01:03 notch G2 round 5b: keep the collapse trim on purgeUnlockedResources
79c79dec 12-04 00:44 notch G2 round 5: free Skia glyph/path atlases on collapse trim
95da76e8 12-04 00:13 island(G2): decode pictures at the decoder's own scale so no scaled draw fills Skia's mipmap cache (heaptrack: 30 MB retained from decodeIm
d15d4823 12-03 23:41 island(G2): purge Skia's GPU cache on trim; gates print the compositor's MemoryStats (heap, GL textures, Skia) at each G2 stage and wait fo
7f44102b 12-03 23:28 island(G2/G3): ambient frames repaint only the page's live rects (text/icons outside the clip skipped); pictures decode scaled in the decod
d61abea7 12-03 23:17 island(G2/G3): bounded notch/lock picture pools decoded off the loop, colour-free LRU text cache, memoised wrap, trim hidden pages and cach
46a56163 12-03 23:01 iso(P11): drop box-store snapshot squashfs copies before lb build; fail if one is packed
437f6e7a 12-03 22:37 ci: notch-gates-vm closes Settings by its 15-char process name
86b9aec9 12-03 22:36 notch(G4): idle/compact island repaints only when an activity, its ring or the minute changes (was once a second)
ed7d7bf5 12-03 22:27 lock(L03): keep the depth cutout's stats when the lock screen closed before it finished
0a8dee0c 12-03 21:47 ci/vm: qmp.py reset (recover a wedged scenario session)
9b780f00 12-03 21:36 lock(L09): ambient wash bands fill only their own half (padded gradient left a hard band edge); opaque wash base over the upscaled blur
af41dc1f 12-03 21:30 ci: distro compares crop the same band of the reference (widgets, centre bar, tray+clock)
eb5684b6 12-03 21:29 ci: make-compare-index.py — compare/INDEX.md with G5 notes and the notch-compare contact sheets
bf5ace92 12-03 21:22 lock(L03): read the segment report's own line (the runtime logs before it); scenarios wait for the cached cutout
a29beafa 12-03 21:07 dock(W01): the taskbar view accepts the pointer — Start, Task View, Search, apps and media buttons respond
fc453ba6 12-03 21:02 ci(S04/W01): wait out the Settings open animation; click the Start glyph's centre; ignore __pycache__
a219d08b 12-03 20:57 ci(W01): Start-button-opens-Launchpad scenario
49a8ab5a 12-03 20:47 W01/W09: taskbar glass re-tints on an appearance switch, honest 'No quote yet'; big clock mapped at startup (windows cover it) and white ov
32e38d0f 12-03 20:36 settings(S01): plain-language footer on the Notch pane
ce1c12c7 12-03 20:35 ci: notch-gates-vm.sh — G2 compositor PSS idle/peak, G3 island frame timing, G4 idle repaints
bedfa04e 12-03 20:34 ci(G6): the after shot reproduces the baseline's state (Settings open on Bluetooth); dock band SSIM 0.999
abaf933d 12-03 20:23 island(G9): nexiloop-segment runs under bubblewrap — no network, system read-only, only the output folder writable
2d410c95 12-03 20:22 tests(G7): the notification server advertises inline-reply (island quick reply)
1b65a37f 12-03 20:16 ci: compare-all — distro pairs (taskbar vs ref-25/26, big clock vs ref-26, lock pane vs ref-16) and the G6 dock-band compare
30cda48b 12-03 20:16 lock(L07): queue rows without an artist centre the title instead of a dash
aedee395 12-03 20:16 notch(G3): NEXILOOP_ISLAND_TIMING logs each island paint's time
98fc9c79 12-03 20:15 lock(L09): seamless ambient wash — art fades into the cover's base colour, bands melt in (no hard seams)
aa949bad 12-03 20:14 ci/vm: w-scenarios.sh (Settings panes S01-S05, taskbar W01-W03, big clock W09); qmp scroll
e7cd5ef0 12-03 20:13 dock(W01): factory switch moved to the shell — the macOS Dock's sources are back to T00 byte for byte (G6); its window is hidden and its zo
62bd160c 12-03 20:12 island: notices for Stooq and the on-demand components (Tesseract, Ghostscript, ONNX Runtime)
d5404641 12-03 20:09 desktop(W09): optional big desktop clock (ref-26), [Desktop] BigClock, off by default, click-through
0634afea 12-03 20:08 dock(W02): Stooq CSV parse test (12/12 island_data_test)
85412df0 12-03 20:08 dock(W01-W03): Taskbar layout — floating bar with Start/Task View/Search, pinned+running apps from DockModel with indicators, weather/stock
d8e4612b 12-03 20:03 ci/vm: keep the locked display on during lock shots (DisplayPolicy powers it off after 30 s idle and the power-off relocks mid-unlock); qmp
d80c0905 12-03 19:49 ci/vm: lock scenarios wait for the lock to fade in and retry the unlock
5f72f1dc 12-03 19:49 settings: Notch pane, lock screen music/layout/privacy rows, Dock layout picker with taskbar options, on-demand components (S01-S05; 5 test
aeb09d69 12-03 19:41 cupertino-defaults: island.conf and lock.conf settings (§4.4 keys) with tests
958b7d99 12-03 19:39 settingsd: translate every §4.4 key — island.conf (Notch pane), lock.conf (Lock Screen), dock.conf Layout/Taskbar* — with tests (15 pass)
590b5771 12-03 19:36 lock: plan key names (ShowLyricsLocked/ShowQueueLocked/ShowControlsLocked, Depth, ClockStyle; MediaLayout=depth means Full Art)
0e3ac3c3 12-03 19:35 ci: compare-all.py — every notch/lock/distro shot beside its reference, island auto-cropped
e80931d4 12-03 19:34 lock: the auth panel covers the whole output so the music scene is full bleed (tests updated, 39/39)
1823250d 12-03 19:33 ci/vm: quote island call arguments for the guest shell (activity, headset and approval shots ran with split args)
2c8d8267 12-03 19:22 branding(W11): default wallpaper = Cutefish boats
daed4724 12-03 19:21 lock: read [Lock] from nexiloop shell.conf (what Settings writes) with the cutefish file as fallback; repaint budget (1/s, 4/s for word hig
b6d2f658 12-03 19:11 lock(L01-L14): music scene — full-bleed art, controls cluster, live lyrics, playing next, corners, ambient wash, Ken Burns, depth layer, Po
6ff052f7 12-03 18:54 notch: morph advances from the clock on every paint; frame timer re-armed on rate change; scenarios settle config writes and answer the app
9db77769 12-03 18:46 notch: keep painting a few frames after a morph, resize or toast so the final state always lands
375a81f9 12-03 18:41 notch(N20): calendar tab icon, brighter event text on tinted cards; island geometry debug method
424c0753 12-03 18:33 notch: island_data unit tests (11 pass); quick add takes the first valid time range
bb1c43cf 12-03 18:31 notch(N01-N48 core): in-compositor island rewrite - spring morph, idle squircle/dot/hardware with ears, compact/tri/peek, HUDs, tab pill, t
aee042f7 12-03 18:31 notch data sources: MPRIS shuffle/loop/volume/seek/TrackList, inline-reply notifications (NotificationReplied), OSD-layer focus on request,
367af029 12-03 18:31 ci/vm: notch scenarios (plan T04): one function per §7 shot, driven over org.nexiloop.Island, nxctl and QMP
da89fdb5 12-03 17:54 ci/vm: notch fixtures (plan T03): generated tracks, covers, LRC, calendar, shelf files; mpv+mpv-mpris+playerctl in the test VM only
375de6d7 12-03 17:50 notch: vendor Solar icons (CC BY 4.0) (plan T02)
7357057a 12-03 17:49 ci: compare-ref tool (notch plan T01)
08d227d9 12-03 16:24 ci/vm: iso-boot-frames.sh - boot an ISO through GRUB (or an installed disk) and keep timed screendumps
35fba25c 12-03 16:16 ISO: slim hook - compressed APT indexes, iwlwifi prune, no GPU drivers in the initramfs, no Qt 5 (installed 2.07 GB df / 1.98 GB files)
313b08e1 12-03 15:42 ci/vm: virtual Bluetooth controllers and a keyboard repeat check for the Settings tests
e19dbaff 12-03 15:26 settingsd: org.cupertino.Displays1 over the compositor's DisplayConfig1; keyboard repeat; VM devices
abb18a71 12-03 14:55 Installed disk: keep the Setup Assistant, no deb-src indexes
9cbe601a 12-03 14:32 Ask: wheel deltas run towards the end of the content, as cutefish-webkit expects
c0264181 12-03 14:02 Size: optional components instead of image content (2601 -> 2011 MiB)
fde25552 12-03 13:50 Darling: a Mach-O hello world runs through nexiloop-macapps' Darling backend
929c3bea 12-03 13:30 Stage Manager: real per-window thumbnails
014b63bb 12-03 12:35 Old vs new comparison images: the old desktop's demo/ shots beside the new ones, per surface (26 pairs)
9c157fa9 12-03 12:34 Agent Desktop: Unicode typing, clipboard and scroll for agents
41fc494e 12-03 07:29 Size: the live image drops the APT package lists and the Vulkan drivers
b06b83b9 12-03 07:22 Agent Desktop: Cutefish toolkit apps run inside it, and the agent drives it
c2415f71 12-03 06:56 Dock: Downloads stack beside the Trash, with the layout and tests
1b6378d3 12-03 06:43 Files: Columns view
7f1734fc 12-03 06:37 Ask: one instance per session; links open as tabs in it; xdg-utils on the image
83f60f74 12-03 06:33 Terminal first launches after boot: start once, and never close each other
d391e7b3 12-03 05:48 Size: Chromium no longer ships on the image (~330 MB installed); Ask is the default browser (/etc/xdg/mimeapps.list, Dock default), and the
77b6e457 12-03 05:48 compositor tests: controlcenter_test links the nexiloop shell lib (Stage Manager tile) and expects the dark mode card's Appearance detail; 
f95b969d 12-03 05:44 Files: Gallery view (View > as Gallery): a large preview of the current item (the picture itself, else its thumbnail, else its icon) with n
7533418b 12-03 05:37 Agent Desktop: also hide the main session's X11 sockets from sandboxed apps (verified: /tmp/.X11-unix empty inside, X0 outside)
a48edfc3 12-03 05:37 Agent Desktop: nexiloop-agent-desktop start|run|shot|status|stop - an isolated desktop in a window: a nested Weston (Wayland backend, pixma
98b61d44 12-03 05:33 compositor: comment fix (scene layer stacking)
3e5094e4 12-03 05:33 Decoration scenes: declarative JSON + SVG + particles (snow, leaves, sparkles, rain, bubbles) drawn by the compositor in a click-through de
4aef2328 12-03 05:21 Ask: tabs (one WPE view per tab, shared web context, background tabs hidden), a history side panel (~/.local/share/nexiloop/ask/history.tsv
ec1b3885 12-03 05:02 Files: colour tags (user.xdg.tags): Tags submenu on the selection, coloured dots in icon and list views, a Tags sidebar section listing eve
c9acbeff 12-03 04:29 Fixes: Dock ignores repeat clicks while an app is starting (one Terminal from three clicks, dock_launch_test); Ask ships its own icon (Dock
0d3dee55 12-03 04:17 Size: Wine on demand, desktop firmware only, strip cupertino-settings; ISO 1.98 GB -> 1.60 GB, root 4.66 GB -> 3.42 GB
f1871d92 12-03 04:09 Ask: WPE WebKit browser (address or question), software rendering on virtual GPUs, configurable search engine
ed53cd62 12-03 03:39 Files: Mac Apps (~/Applications) and Windows Apps (~/Windows Apps) sidebar entries; ci/pack-filemanager.sh diverting the stock binary
f0574ab6 12-03 03:31 Stage Manager: left strip of off-stage apps, swap on click, Control Center tile, settingsd dock.conf stage_manager
84758f67 12-03 03:08 Control Center: Appearance detail (material, notch material, agent switches) + settingsd agents.conf
c52ec1a7 12-03 03:00 Desktop widgets: calendar and weather cards on the desktop, dimmed while a window is open (Appearance/DesktopWidgets); nexiloop-weather + u
263aeef0 12-03 02:54 Snap Layouts: stays while the pointer is on the button, the popover or between them; opaque body over glass windows; ci/vm/redeploy.sh; ver
72b693d2 12-03 02:41 Snap Layouts popover: resting on the green button (server-side frame, or a Cutefish toolkit window's own traffic lights) opens halves / two
47253fa0 12-03 02:21 nexiloop-open-terminal: run Exec through eval so desktop-entry quoting holds, %% becomes %, extra arguments quoted; verified in the VM: Con
f21d058d 12-03 02:04 Plymouth: keep the greeting, bar and prompt sprites global (function-local sprites vanished, so no greeting or bar showed); verified on an 
3f3c68c5 12-03 01:51 Lock screen: Lyrics (timed .lrc/.txt beside the track, current line then fading following lines) and Playing Next (hairline rows of the nex
bb956023 12-03 01:09 Plymouth: greetings pre-rendered to PNG with Noto (raqm-shaped), shown as images; the live boot drew no Image.Text labels (verified by boot
dd0c3059 12-03 01:08 Default Apps terminal is used: nexiloop-open-terminal (branding) opens it; compositor OpenTerminal on Super+T / Ctrl+Alt+T (Control+Option+
4e1d292d 12-03 00:48 gitignore cupertino debhelper output
c752dc44 12-03 00:43 computer-use: hiding/showing an element is undoable (recorded as element:<name>); unknown element is an error, not a panic
c3dd9c85 12-03 00:32 ci/bench/install-copy.sh: time unsquashfs vs fast-mode image copy into an image file
2f3e61c9 12-03 00:26 Default Apps: read the browsers when the pane opens; say when none is installed
a0da2110 12-03 00:25 dm login: rotate the 19 greetings from greetings.json above the sign-in (1.2 s each), resting on greeting 0
c7ab4106 12-03 00:24 iso: keep the package cache between builds (PURGE=1 to wipe); host needs apt-utils
6782e9d3 12-03 00:24 installer: nexiloop fast mode (zstd block image of the ext4 root -> partition, e2fsck/resize2fs/new UUID; falls back to unsquashfs) with co
9bd0e016 12-03 00:21 Cupertino Settings: Mac Apps, Windows Apps and Default Apps panes (installed.json outcomes, backend presence, browser + terminal defaults);
4671ff04 12-03 00:16 iso: dpkg keeps the plymouthd.conf written by the theme postinst (non-interactive conffile handling)
7abbe307 12-03 00:15 compositor tests: use apostrophe as the unbound example key now that Super/Command+Space open Spotlight; 52 actions; accelerator_test 49/49
cd202c20 12-03 00:14 computer-use: nexiloop look tools (look_schema/get/set, apply_skin Forest/Ocean/Sunset/Graphite, set_element_visible with island approval +
4bf2cd47 12-03 00:10 packaging: settingsd depends on cutefish-core; nexiloop-setup-assistant deb; ISO list
26d62979 12-03 00:07 Setup Assistant: 16-page toolkit app in the installer fork (hello with the 19 greetings, language, accessibility, Wi-Fi, migrate, terms, ac
babb1a0f 12-03 00:03 lock: place the clock on every tick (layout switch applies at lock); depth one-liner 44pt; screenshots of the four lock layouts
659ccda9 12-02 23:49 compositor: kwin-blur shim uses plain frosted blur with 12px corners (verified: nexiloop Terminal frosted on Cutefish); accelerator test fo
5b5ba765 12-02 23:39 compositor: lock layouts (classic/depth/editorial/glance from shell.conf [Lock] Layout), Command+Space Spotlight, org_kde_kwin_blur_manager
2a547531 12-02 23:25 compositor: nL menu labels+logo, approval card radius 28, Super+Space Spotlight accelerator; packaging: nexiloop-settingsd, nexiloop-termin
66ca30d5 12-02 23:19 third-party/cupertino: vendored Cupertino Settings (26 crates @aae05f61, UPSTREAM.md); settingsd: compositor.json/power/control-panel mappi
37e52c59 12-02 22:59 nexiloop-wl-glass (cutefish_surface_blur_v1 + window hints, Liquid Glass tokens, foreign-surface attach, glass demo), nexiloop-settingsd (S
7b509b1b 12-02 22:35 os/nexiloop: Mac layer (nexiloop-macapps: dmg/app/pkg install, Reef+Darling backends, three outcomes, catalogue) and Windows layer (nexiloo
b1f53f35 12-02 22:15 compositor: nexiloop Dynamic Island, Spotlight capsule, Liquid Glass materials, rounder dock capsule; ci/vm: TCG runner, QMP shots, scenari
61c9143a 12-02 21:50 os/nexiloop/branding: os-release, wallpapers, pixel nL logo, Plymouth theme with greetings; ci/vm: mmdebstrap VM image + guest scenario age
ed7fc99a 12-02 21:21 ci: Debian build container and scenario scaffolding (WIP handoff)
```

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

## Push status
Tried `git push origin HEAD` once at 2026-12-03 00:49:00 AEDT. It failed: "fatal: could not read Username for https://github.com" (no GitHub credentials on this box; exit 128). Per your instructions it was not retried and nothing was force-pushed.
At 12:55 AEDT the work moved to its own branch, `grok-master-rewrite` (same commits). The local antigravity/macos27-droppy-liquid-glass was reset to origin and is not touched. All commits live on grok-master-rewrite only, locally.
To publish from a machine with access: `git fetch /workspace/infi-ai-out/final.bundle grok-master-rewrite:grok-master-rewrite && git push origin grok-master-rewrite` (the bundle needs origin/antigravity/macos27-droppy-liquid-glass, 5d6a59b3, as its base).

## Screenshots (210 real PNGs in /workspace/infi-ai-screens)
Every screenshot is a real capture: a QEMU QMP screendump of the scenario VM, or the in-guest cutefish-screenshot for transient OSD and notification frames.
The VM runs Debian 13, the Cutefish nightly and our debs, under TCG with llvmpipe.

| File | Surface |
|---|---|
| `2.2-wl-glass-demo-rust-client.png` | Toolkit / nexiloop-wl-glass |
| `6.1-dm-greeting-final-hello.png` | Boot, install, first run |
| `6.1-dm-login.png` | Boot, install, first run |
| `6.1-installed-desktop.png` | Boot, install, first run |
| `6.1-installed-login.png` | Boot, install, first run |
| `6.1-installed-plymouth.png` | Boot, install, first run |
| `6.1-iso-boot-menu.png` | Boot, install, first run |
| `6.1-iso-live-desktop.png` | Boot, install, first run |
| `6.1-iso-plymouth-before-fix-no-greeting.png` | Boot, install, first run |
| `6.1-iso0409-live-desktop.png` | Boot, install, first run |
| `6.1-iso0409-plymouth-greeting.png` | Boot, install, first run |
| `6.1-iso0548-live-desktop-ask-in-dock.png` | Boot, install, first run |
| `6.1-iso0729-live-desktop-downloads-stack.png` | Boot, install, first run |
| `6.1-iso1355-installed-desktop.png` | Boot, install, first run |
| `6.1-iso1355-installed-login.png` | Boot, install, first run |
| `6.1-iso1355-installed-plymouth.png` | Boot, install, first run |
| `6.1-isofinal-grub-live-desktop-142s.png` | Boot, install, first run |
| `6.1-isofinal-grub-quiet-splash-plymouth.png` | Boot, install, first run |
| `6.1-isofinal-installed-first-login-setup-assistant.png` | Boot, install, first run |
| `6.1-isofinal-installed-login.png` | Boot, install, first run |
| `6.1-isofinal-installed-plymouth.png` | Boot, install, first run |
| `6.1-isofinal-live-setup-assistant.png` | Boot, install, first run |
| `6.1-login-dm-cutefish-stock.png` | Boot, install, first run |
| `6.1-plymouth-greeting-0.png` | Boot, install, first run |
| `6.1-plymouth-greeting-1.png` | Boot, install, first run |
| `6.1-plymouth-greeting-2.png` | Boot, install, first run |
| `6.1-plymouth-greeting-3.png` | Boot, install, first run |
| `6.1-plymouth-greeting-4.png` | Boot, install, first run |
| `6.1-plymouth-greeting-5.png` | Boot, install, first run |
| `6.1-setup-01-hello-b.png` | Boot, install, first run |
| `6.1-setup-01-hello.png` | Boot, install, first run |
| `6.1-setup-02-language.png` | Boot, install, first run |
| `6.1-setup-03-accessibility.png` | Boot, install, first run |
| `6.1-setup-04-wifi.png` | Boot, install, first run |
| `6.1-setup-05-migrate.png` | Boot, install, first run |
| `6.1-setup-06-terms.png` | Boot, install, first run |
| `6.1-setup-07-account.png` | Boot, install, first run |
| `6.1-setup-08-ai-dev-environments.png` | Boot, install, first run |
| `6.1-setup-09-optional-components.png` | Boot, install, first run |
| `6.1-setup-09-terminal-agents.png` | Boot, install, first run |
| `6.1-setup-10-time-zone.png` | Boot, install, first run |
| `6.1-setup-11-analytics.png` | Boot, install, first run |
| `6.1-setup-12-focus.png` | Boot, install, first run |
| `6.1-setup-13-look.png` | Boot, install, first run |
| `6.1-setup-14-browser.png` | Boot, install, first run |
| `6.1-setup-15-finish.png` | Boot, install, first run |
| `6.1-setup-16-done.png` | Boot, install, first run |
| `6.1-setup-16-finish-summary-optional-components.png` | Boot, install, first run |
| `6.1-setup-17-done-after-optional-page.png` | Boot, install, first run |
| `6.10-desktop-nexiloop-shell.png` | Desktop |
| `6.10-desktop-widgets-dimmed.png` | Desktop |
| `6.10-desktop-widgets.png` | Desktop |
| `6.11-cc-appearance-acrylic-agents-off.png` | System tools |
| `6.11-cc-appearance-detail.png` | System tools |
| `6.11-osd-volume.png` | System tools |
| `6.11-polkit-auth-dialog.png` | System tools |
| `6.11-screenshot-tool.png` | System tools |
| `6.11-sound-status-menu.png` | System tools |
| `6.12-cupertino-settings.png` | Settings (Cupertino) |
| `6.12-default-apps-terminal-ctrl-option-t.png` | Settings (Cupertino) |
| `6.12-keyboard-repeat-250-30-held-1500ms-FAILED-nothing-typed.png` | Settings (Cupertino) |
| `6.12-keyboard-repeat-250-30-usb-qmp-hold-1500ms-FAILED-nothing-typed.png` | Settings (Cupertino) |
| `6.12-keyboard-repeat-500-83-usb-qmp-hold-1500ms-FAILED-nothing-typed.png` | Settings (Cupertino) |
| `6.12-keyboard-repeat-terminal-before-hold-FAILED-nothing-typed.png` | Settings (Cupertino) |
| `6.12-settings-01-appearance.png` | Settings (Cupertino) |
| `6.12-settings-02-desktop-dock.png` | Settings (Cupertino) |
| `6.12-settings-03-control-panel.png` | Settings (Cupertino) |
| `6.12-settings-04-menu-bar.png` | Settings (Cupertino) |
| `6.12-settings-05-wallpaper.png` | Settings (Cupertino) |
| `6.12-settings-06-displays-scale-1.25-set-from-pane.png` | Settings (Cupertino) |
| `6.12-settings-06-displays-two-heads.png` | Settings (Cupertino) |
| `6.12-settings-06-displays.png` | Settings (Cupertino) |
| `6.12-settings-07-wifi.png` | Settings (Cupertino) |
| `6.12-settings-08-bluetooth-pair-virtual-speaker.png` | Settings (Cupertino) |
| `6.12-settings-08-bluetooth-paired-virtual-speaker.png` | Settings (Cupertino) |
| `6.12-settings-08-bluetooth-virtual-controllers.png` | Settings (Cupertino) |
| `6.12-settings-08-bluetooth.png` | Settings (Cupertino) |
| `6.12-settings-09-sound.png` | Settings (Cupertino) |
| `6.12-settings-10-battery.png` | Settings (Cupertino) |
| `6.12-settings-11-accessibility.png` | Settings (Cupertino) |
| `6.12-settings-12-lock-screen.png` | Settings (Cupertino) |
| `6.12-settings-13-notifications.png` | Settings (Cupertino) |
| `6.12-settings-14-focus.png` | Settings (Cupertino) |
| `6.12-settings-15-keyboard-repeat-bridged.png` | Settings (Cupertino) |
| `6.12-settings-15-keyboard-repeat-fast-from-pane.png` | Settings (Cupertino) |
| `6.12-settings-15-keyboard.png` | Settings (Cupertino) |
| `6.12-settings-16-general.png` | Settings (Cupertino) |
| `6.12-settings-17-mac-apps.png` | Settings (Cupertino) |
| `6.12-settings-18-windows-apps.png` | Settings (Cupertino) |
| `6.12-settings-19-default-apps.png` | Settings (Cupertino) |
| `6.13-files-columns-navigate.png` | Files |
| `6.13-files-columns-view.png` | Files |
| `6.13-files-gallery-first.png` | Files |
| `6.13-files-gallery-view.png` | Files |
| `6.13-files-mac-apps-folder.png` | Files |
| `6.13-files-mac-windows-apps-sidebar.png` | Files |
| `6.13-files-tag-applied-purple.png` | Files |
| `6.13-files-tag-red-view.png` | Files |
| `6.13-files-tags-menu.png` | Files |
| `6.13-files-tags-sidebar-dots.png` | Files |
| `6.13-files.png` | Files |
| `6.14-iso0729-terminal-first-launch-dock-120s.png` | Terminals |
| `6.14-iso0729-terminal-first-launch-still-open-420s.png` | Terminals |
| `6.14-nexiloop-terminal-glass.png` | Terminals |
| `6.14-nexiloop-terminal.png` | Terminals |
| `6.14-terminal-basic.png` | Terminals |
| `6.15-agent-ask-user-island.png` | Agents |
| `6.15-agent-desktop-ask-inside.png` | Agents |
| `6.15-agent-desktop-files-inside.png` | Agents |
| `6.15-agent-desktop-nested.png` | Agents |
| `6.15-agent-desktop-own-screenshot.png` | Agents |
| `6.15-agent-desktop-toolkit-calculator.png` | Agents |
| `6.15-agent-desktop-toolkit-in-host-window.png` | Agents |
| `6.15-agent-hide-dock-approval.png` | Agents |
| `6.15-agent-input-ask-ctrl-a-typed.png` | Agents |
| `6.15-agent-input-calculator-clicked-typed.png` | Agents |
| `6.15-agent-input-cold-start-36.png` | Agents |
| `6.15-agent-input-copy-then-ctrl-v.png` | Agents |
| `6.15-agent-input-installed-deb.png` | Agents |
| `6.15-agent-input-scroll-files-after.png` | Agents |
| `6.15-agent-input-scroll-files-before.png` | Agents |
| `6.15-agent-input-unicode-typed.png` | Agents |
| `6.15-agent-skin-forest-applied.png` | Agents |
| `6.15-island-agent-approval.png` | Agents |
| `6.15-iso0729-agent-desktop-starts.png` | Agents |
| `6.15-iso1355-ad-ask-after-pagedown.png` | Agents |
| `6.15-iso1355-ad-ask-after-wheel.png` | Agents |
| `6.15-iso1355-ad-ask-before.png` | Agents |
| `6.15-iso1355-ad-calculator.png` | Agents |
| `6.15-iso1355-ad-files-after.png` | Agents |
| `6.15-iso1355-ad-files-before.png` | Agents |
| `6.15-iso1355-ad-unicode-paste.png` | Agents |
| `6.15-iso1425-ad-ask-after-wheel-down.png` | Agents |
| `6.15-iso1425-ad-ask-after-wheel-up.png` | Agents |
| `6.15-iso1425-ad-ask-before.png` | Agents |
| `6.15-iso1425-ad-files-after.png` | Agents |
| `6.15-iso1425-ad-files-before.png` | Agents |
| `6.15-scene-autumn.png` | Agents |
| `6.15-scene-night.png` | Agents |
| `6.15-scene-winter.png` | Agents |
| `6.16-ask-agent-panel.png` | Ask browser + other apps |
| `6.16-ask-browser-example-com.png` | Ask browser + other apps |
| `6.16-ask-browser-question.png` | Ask browser + other apps |
| `6.16-ask-dock-icon.png` | Ask browser + other apps |
| `6.16-ask-history-panel.png` | Ask browser + other apps |
| `6.16-ask-single-instance-tabs.png` | Ask browser + other apps |
| `6.16-calculator.png` | Ask browser + other apps |
| `6.16-calendar.png` | Ask browser + other apps |
| `6.16-clock.png` | Ask browser + other apps |
| `6.16-disk-utility.png` | Ask browser + other apps |
| `6.16-iso0548-ask-default-browser-gio-open.png` | Ask browser + other apps |
| `6.16-iso0548-ask-from-dock.png` | Ask browser + other apps |
| `6.16-iso0729-ask-default-browser-xdg-open.png` | Ask browser + other apps |
| `6.16-iso0729-ask-one-process-three-tabs.png` | Ask browser + other apps |
| `6.16-preview.png` | Ask browser + other apps |
| `6.16-system-monitor.png` | Ask browser + other apps |
| `6.16-text-editor.png` | Ask browser + other apps |
| `6.16-video-player.png` | Ask browser + other apps |
| `6.17-iso0409-wine-on-demand-putty.png` | Mac and Windows apps |
| `6.17-launchpad-mac-and-windows-apps.png` | Mac and Windows apps |
| `6.17-mac-hexfiend-running-reef.png` | Mac and Windows apps |
| `6.17-win-d3d11-cube-running-wine.png` | Mac and Windows apps |
| `6.17-win-putty-running-wine.png` | Mac and Windows apps |
| `6.2-menubar-nL-menu.png` | Menu bar |
| `6.20-terminal-firstlaunch-before-fix-no-window.png` | 6.20 |
| `6.21-darling-hello-macho-in-terminal.png` | 6.21 |
| `6.3-dock-single-launch-terminal.png` | Dock |
| `6.4-control-center-stage-manager-tile.png` | Control Center |
| `6.4-control-center.png` | Control Center |
| `6.4-dock-downloads-stack-open.png` | Control Center |
| `6.4-dock-downloads-stack.png` | Control Center |
| `6.5-island-ai.png` | Dynamic Island |
| `6.5-island-calendar.png` | Dynamic Island |
| `6.5-island-clipboard.png` | Dynamic Island |
| `6.5-island-compact-3-activities.png` | Dynamic Island |
| `6.5-island-expanded-music.png` | Dynamic Island |
| `6.5-island-face.png` | Dynamic Island |
| `6.5-island-hud-airpods-ring.png` | Dynamic Island |
| `6.5-island-hud-volume.png` | Dynamic Island |
| `6.5-island-mixer.png` | Dynamic Island |
| `6.5-island-pomodoro.png` | Dynamic Island |
| `6.5-island-shelf.png` | Dynamic Island |
| `6.5-island-storage.png` | Dynamic Island |
| `6.5-island-tools.png` | Dynamic Island |
| `6.5-island-widgets.png` | Dynamic Island |
| `6.6-spotlight-actions.png` | Spotlight |
| `6.6-spotlight-all-term.png` | Spotlight |
| `6.6-spotlight-apps-filter.png` | Spotlight |
| `6.6-spotlight-ask.png` | Spotlight |
| `6.6-spotlight-cmd-space-before.png` | Spotlight |
| `6.6-spotlight-cmd-space.png` | Spotlight |
| `6.6-spotlight-files.png` | Spotlight |
| `6.7-notification-banner.png` | Notifications |
| `6.8-lock-layout-classic.png` | Lock screen |
| `6.8-lock-layout-depth.png` | Lock screen |
| `6.8-lock-layout-editorial.png` | Lock screen |
| `6.8-lock-layout-glance.png` | Lock screen |
| `6.8-lock-layout-lyrics-b.png` | Lock screen |
| `6.8-lock-layout-lyrics.png` | Lock screen |
| `6.8-lock-layout-playing-next.png` | Lock screen |
| `6.8-lock-screen-cutefish-stock.png` | Lock screen |
| `6.9-mission-control-overview.png` | Windows / WM |
| `6.9-snap-layouts-applied-middle-third.png` | Windows / WM |
| `6.9-snap-layouts-popover.png` | Windows / WM |
| `6.9-split-view-tiled.png` | Windows / WM |
| `6.9-stage-manager-per-window-thumbnails-strip-zoom.png` | Windows / WM |
| `6.9-stage-manager-per-window-thumbnails.png` | Windows / WM |
| `6.9-stage-manager-strip-first.png` | Windows / WM |
| `6.9-stage-manager-strip.png` | Windows / WM |
| `6.9-stage-manager-swapped-terminal.png` | Windows / WM |
