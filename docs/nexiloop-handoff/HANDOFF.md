# nexiloopOS handoff prompt (self-contained, written 2026-12-07 by K22 for Aarav)

You are a coding agent finishing nexiloopOS (Debian 13 + Cutefish fork, C++ Chromium-Ash-port compositor plus Rust "nexiloop" components under os/nexiloop). Product owner: Aarav.

## Repo and branch rules
- Repo: https://github.com/PupppyLoverr/Infi-AI, local checkout /workspace/infi-ai. Integration branch: `grok-consolidation-of-branches-rewrite`.
- NEVER force-push. NEVER touch `antigravity*` branches or `grok-master-rewrite`. No cloud agents. Work locally. Use `git pull --rebase` then push.
- Half-done work is parked on remote branches `wip/nexiloop-<topic>` (list below). Local worktrees: /workspace/nx-<topic>/wt (branch nx-<topic>) and /workspace/nexiloop-fix/wt (nx-usertest-fix). Each has a PROGRESS.md (copies in docs/nexiloop-handoff/progress/). Common brief: docs/nexiloop-handoff/nx-common-brief.md. Research: docs/nexiloop-handoff/linux-wants.md.
- Merge a wip branch into main only after it builds and its VM check passes: `git rebase origin/grok-consolidation-of-branches-rewrite` on the topic branch, build, then push to main.

## Product rules (from Aarav)
- Visible branding is nexiloopOS / "nL" only (official logo = white nL on black from x.com/woozlitofficial profile picture). No "Cutefish" anywhere the user sees. Internal names stay: cutefish apps, reef, package names.
- Real frosted blur everywhere, VMs included. On software GL (llvmpipe/softpipe/swrast) it is computed from a 1/8 backdrop. `NEXILOOP_REDUCE_EFFECTS=1` opts out (translucent tint). `NEXILOOP_FULL_EFFECTS=1` forces full-res. Never remove the glass, including on the dock.
- Windows go full height to the screen bottom with the dock floating over them. Work area = [0,32,W,H]. The top bar turns acrylic (with a hairline divider) when a window is open.
- Dock behaves exactly like macOS: always shown on an empty desktop, auto-hides when a window is maximized or snapped full, reveals at the bottom edge.
- Traffic lights in all apps: red rounded square (close), yellow triangle (minimize), green circle (zoom); glyphs show on hover; grey when unfocused.
- Dock modes: default macOS dock; a Windows 11 taskbar mode; and the "Windows 12 style" dynamic dock (sections like media appear only when relevant). Both Windows modes have NO top bar; everything lives in the dock/taskbar.
- Aarav wants the fastest, lightest Linux: ~200 MB in use, ~120 MB idle with full effects. Do not promise RAM numbers publicly until measured on real hardware.

## Warm-build VM test loop
Incremental build -> write changed files into a COW overlay qcow2 of /workspace/nexiloop-usertest/vm/disk.qcow2 (qemu-storage-daemon FUSE export + loop mount; ~1 min/round; see each worktree's deploy.sh) -> boot under QEMU TCG + OVMF -> QMP screenshots. VM slot locks: take `flock` on /workspace/nexiloop-vm-slot-{A,B,C}.lock before booting; each VM max 2.5-3 GB RAM and 3 vCPU (box: 8 cores, 15 GB RAM). Unmount FUSE/loop mounts and kill qemu when done. Convert big PNGs to JPG before sharing.

## ISO
- CI: `.github/workflows/debian.yml` ("nexiloopOS ISO", builds via os/nexiloop/iso/build.sh) and debs.yml ("nexiloopOS packages"). Latest ISO runs FAIL (run 47743449278, ISO amd64/arm64): apt solver error `cutefish-core depends libavcodec61 (>= 7:7.1.6)` not installable from the Debian 13 mirror, so the ISO job dies and the downstream install/boot jobs report "artifact nexiloopOS-debian13-amd64 not found". Fix: relax/vendor the libavcodec dependency (or build against the Debian 13 ffmpeg version) in the cutefish-core packaging, then re-run `gh workflow run debian.yml --ref grok-consolidation-of-branches-rewrite`.
- Newest existing ISO on the box: /workspace/nexiloop-usertest/iso/nexiloopOS-debian13-amd64.iso (1.4 GB, 2026-12-04, old, pre-rebrand).

## Per-feature status
Branch tips are in the table at the bottom (they may move; use `git ls-remote origin 'refs/heads/wip/*'`).

| Feature | Done | Branch / SHA | Remaining next steps | Verify |
|---|---|---|---|---|
| Bug fixes: lock screen black, Chromium, video player, Settings lag | Relock-after-unlock fix (28a2a7490), terminal keys, window refit after scale change (05c868ed5), software-GL blur cost fix (4f687eaf4), setup assistant Wi-Fi/timezone/auth fixes, Notes shipped. Lock screen black not reproduced on latest build (login screen shot OK). | main; wip/nexiloop-fix (4a7f7b4f9, 1 WIP commit) | Chromium and video player bugs and Settings lag NOT re-verified; reproduce in VM, profile, fix. Merge wip/nexiloop-fix after rebase. | Boot VM, lock/unlock, open Chromium + a video, open Settings; check CPU with NEXILOOP_FRAME_TRACE. |
| Work area/acrylic bar/glass | Done and pushed (5233d0782, fca7a2801, 4f687eaf4). Maximized = [0,32,1920,956] verified. | main | Final VM screenshot of acrylic bar + dock floating over a maximized window if not yet captured. | Open Terminal, maximize; compare shots. |
| Finder: tags via right-click, Copy Path, bottom Tags/Collect area removed | Code done and VM-verified (tag strip gone, Copy Path, Copy Path As, Tags submenu, tag persistence). | wip/nexiloop-finder | Verify Edit Tags dialog, Copy Path clipboard, path-bar copy, Alt-click, sidebar tag filter; rebase, merge to main. | Right-click a file in Files. |
| Traffic lights | Shapes done and pushed (4b86d9a88): toolkit/compositor painter, GTK3/4 svgs, Qt, Luau lights, Chromium prefs; VM-verified in cutefish-terminal, Files, Qt6, GTK3, GTK4, Settings (unfocused/hover). | main (wip/nexiloop-lights == 4b86d9a88) | OPEN: GTK3 group hover (only hovered light shows glyph; CSS :hover does not reach the box); nexiloop Terminal Luau lights untested in VM (use ZGX_SCRIPTS=source); focused Settings screenshot; gtest suites not run; Notes (gpui) not checked. Do NOT commit the local Skia.cmake edit. | VM shots of each app, focused/unfocused/hover. |
| Dock modes (macOS default, Win11 taskbar, Win12 dynamic dock, no top bar in Windows modes) | Code in and pushed to main (60700df9d): Layout=macos/windows/unified in ~/.config/nexiloop/shell.conf, tray->Control Centre, Show Desktop, bar menus, dynamic Win12 sections. macOS dock hide/reveal VM-verified on old build (shots 01-05). | main (wip/nexiloop-dock 60700df9d) | Re-verify on a new build: all three layouts, Windows modes have no top bar/notch. | Switch Layout in shell.conf, reboot shell. |
| Rebrand and logo | DONE: a9a89386c..0e831b259, fa6032a8a (official nL), 0fef73a10 (greeter). | main (wip/nexiloop-brand 0fef73a10) | Live screenshots of About/login/Plymouth with the new logo never taken (VMs were busy). | Settings > About, login screen, boot splash. |
| Fully isolated agent desktop | Sandbox design pushed to main: pasta -> bwrap (userns uid 2000, pid/ipc/uts/cgroup ns, seccomp, cap-drop ALL, private /dev /tmp /run, ro /usr /etc) -> session; view-only Wayland viewer with AGENT badge, Pause/Reset/Stop; 25 escape probes pass on box; passt in ISO; docs/agent-desktop-isolation.md. | main + wip/nexiloop-agentdesk (5f99c3305, 1 extra WIP commit) | In-VM run (systemd limits, cgroup freezer pause, viewer in real session). Merge the WIP commit. | os/nexiloop/agent-desktop/escape-test; run in VM. |
| Spotlight-style search (Apple feel, not a copy) | Rewrite builds (calc/index/ui). | wip/nexiloop-spotlight | Never VM-tested; deploy to overlay, screenshot, tune; keep design distinct from Apple's. | Super+Space / Ctrl+Space in VM. |
| Virtual desktops (Ctrl+Shift+D create, switch, drag window/tab to notch, overview) | Coded: Win11/macOS desktop keys, 4-finger swipe, wm WindowDropTarget hook, notch desktop shelf (IslandDesks), HUD. Uncommitted-then-WIP-committed. | wip/nexiloop-desktops | Build, VM test, conflicts with nx-gestures edits to wm_gesture_handler/overview_controller (rebase carefully). | Ctrl+Shift+D, drag title bar to notch. |
| App Store with all Linux apps | WIP commit only. | wip/nexiloop-store | Read the branch, finish catalog (apt/flatpak/AppImage), build, VM test. | Open App Store in VM. |
| Setup browser choice (Zen offered, not preinstalled, warning on skip) | Page + helper built and committed. | wip/nexiloop-browser | Test in installer/setup VM; confirm skip warning; merge. | Run setup assistant. |
| Memory/perf (200 MB used, 120 MB idle) | Config layer written (0610-nexiloop-perf hook, journald/zram/sysctl/udev/timer drop-ins; on-demand GPU+fonts for windowless daemons). Baseline never measured. | wip/nexiloop-perf | Measure baseline in VM, tune, report real numbers. | `free -m` after boot idle. |
| Gaming pack + Xbox-style controller mode | Not started (branch == main base). | wip/nexiloop-gaming | Steam/Proton/FPS overlay pack, controller UI, "will it run" badge in App Store, EAC v2 note (Valorant will not run). | - |
| Drop-to-install .dmg/.exe/.deb, Mac and Windows apps smooth | Not started (existing os/nexiloop/macapps, winapps dirs may help). | wip/nexiloop-install | One Install button; wire macapps/winapps; dock integration. | Drop files on desktop. |
| Mac trackpad gestures | Plan + WIP commit (ScrollInertia, 3-finger drag, 3/4-finger swipes, pinch->Launchpad, Settings Trackpad page, debug injection). | wip/nexiloop-gestures (based on older main, rebase needed) | Implement/finish per PROGRESS.md; rebase; tests. | Gesture injection debug in VM. |
| Font presets (crisp, apply to browsers/Electron) | Not started. | wip/nexiloop-fontbatt | Settings presets + fontconfig/Chromium/Electron flags. | - |
| Battery mode and sleep-drain fix | Not started (shares branch with fonts). | wip/nexiloop-fontbatt | Power profile switch, deep sleep s2idle/S3 fix, TLP/ppd. | - |
| NVIDIA auto-drivers + Graphics panel | Not started. | wip/nexiloop-gpu (== main base) | Auto-install nvidia driver, Settings Graphics panel (FPS cap, power, hybrid). | - |
| Android pairing (KDE Connect protocol) | Not started. | wip/nexiloop-phone | First-boot pair, clipboard/files/notifications, "send to phone" in notch. | - |
| Printer/scanner auto-setup + Hardware Health | Not started. | wip/nexiloop-hw | cups/sane auto-config, Health page. | - |
| Windows 10 migration helper | Not started (no branch created). | none | Copy files/bookmarks, suggest replacement apps. | - |
| DEFERRED: update snapshots with boot-menu Undo | Deferred by Aarav ("leave for later"). | - | btrfs/snapper or overlay snapshot before apt upgrade; GRUB entry. | - |

## Branch tips at handoff
```
5f99c3305 wip/nexiloop-agentdesk
0fef73a10 wip/nexiloop-brand
ddbb55dad wip/nexiloop-browser
11079b501 wip/nexiloop-desktops
60700df9d wip/nexiloop-dock
ce6ff3469 wip/nexiloop-finder
4a7f7b4f9 wip/nexiloop-fix
bf6f7902f wip/nexiloop-fontbatt
bf6f7902f wip/nexiloop-gaming
4eb5e7aa8 wip/nexiloop-gestures
4b86d9a88 wip/nexiloop-gpu
4b86d9a88 wip/nexiloop-hw
bf6f7902f wip/nexiloop-install
4b86d9a88 wip/nexiloop-lights
4e0b9b3aa wip/nexiloop-perf
4b86d9a88 wip/nexiloop-phone
f28e9dae9 wip/nexiloop-spotlight
1a7a25d67 wip/nexiloop-store
main (grok-consolidation-of-branches-rewrite) = 60700df9d (before this docs commit)
```

## Final state (6 Dec 2026, 8:30 PM PT)

Main (`grok-consolidation-of-branches-rewrite`) now contains merges of every parked feature branch. Merge tip: `995bfed52` (merge of the ISO fixes cd31fc710 / 275f9d409 on top). Merged with plain merge commits, no force-push. Compile checks only (no VM): compositor `ninja` in the nx-dock cbuild built clean at the merged tree; filemanager built clean except `mountd/smbbackend.cpp` (missing libsmbclient.h on this box, environment, not a code error); store has no CMakeLists yet (not wired into any build), its sources were only syntax-checked (store.cpp needs base/dbus.h from the real tree).

### Merged into main
| Branch | Tip SHA merged | Notes |
|---|---|---|
| wip/nexiloop-agentdesk | 5f99c3305 | clean |
| wip/nexiloop-fix | 4a7f7b4f9 | clean (compositor, builds) |
| wip/nexiloop-perf | 4e0b9b3aa | clean; touches ISO hooks/package-lists/udev/toolkit, so watch the ISO CI |
| wip/nexiloop-finder | ce6ff3469 | clean; bottom Tags area removed, tags in right-click menu, Copy Path |
| wip/nexiloop-store | 1a7a25d67 | clean, additive only (os/nexiloop/store, no CMake wiring yet) |
| wip/nexiloop-browser | ddbb55dad | conflict in installer/setup/setup_window.cpp resolved: kept `networkIsOnline()` |
| wip/nexiloop-desktops | 11079b501 | clean |
| wip/nexiloop-spotlight | f28e9dae9 | conflict in compositor_shell.cpp resolved: kept main's `NEXILOOP_HEADLESS_SERVICES` block (registers Spotlight + screenshot services) |
| wip/nexiloop-gestures | 4eb5e7aa8 | conflict in wm/gestures/wm_gesture_handler.cpp resolved: took gestures' `claimGesture` (GestureOptions); desktops' 4-finger desk-switch constants (kDeskSwitchFingers/Alt) may no longer be used there, so re-check 4-finger desktop swipe |

None were skipped. The wip/* branches are kept on the remote (do not delete).

### Remaining work (nothing below is verified in a VM)
1. **VM-verify every merged feature** (none were booted after merging): Finder tags/Copy Path, Spotlight, virtual desktops (Ctrl+Shift+D, notch shelf, overview), App Store, setup browser choice + skip warning, trackpad gestures (esp. 4-finger desktop swipe vs the gesture conflict resolution), perf config (measure real idle RAM), agent desktop in VM, bug-fix commit.
2. **App Store wiring**: add CMakeLists/packaging for os/nexiloop/store and put it in the image/dock/Launchpad.
3. **ISO**: confirm packages + ISO CI still green after these merges (perf touched iso hooks/package lists).
4. Bugs not re-verified: Chromium, video player, Settings lag.
5. **Traffic lights**: GTK3 group hover (only the hovered light shows its glyph); nexiloop Terminal Luau lights untested in VM; focused Settings screenshot; gtest suites; Notes (gpui).
6. Dock modes re-verify on a fresh build (macOS / Windows 11 / Windows 12; no top bar or notch in Windows modes).
7. Rebrand: live screenshots of About / login / Plymouth with the nL logo.
8. **Never started** (branches wip/nexiloop-gaming, -install, -fontbatt, -gpu, -phone, -hw sit at the main base): Gaming pack with Xbox-style controller mode (Steam/Proton/FPS overlay, "will it run" badge, EAC v2 note, Valorant will not run); drop-to-install .dmg/.exe/.deb with Mac/Windows apps running smoothly (wire os/nexiloop/macapps, winapps); font presets (crisp, apply to browsers/Electron); battery mode + sleep-drain fix; NVIDIA auto-drivers + Graphics panel (FPS cap, power, hybrid GPU); Android pairing (KDE Connect protocol, send-to-phone in notch); printer/scanner auto-setup + Hardware Health page; Windows 10 migration helper (no branch yet).
9. **Deferred by Aarav**: update snapshots with boot-menu Undo.

## Session 9 Dec 2026 (K22 for Aarav, 2-hour time box)

Already landed 7 Dec (verified on the 37dc4f9e2 ISO in a VM): top bar clear unless a window is fully maximized/fullscreen (c4189bdfd); installer says "Install nexiloopOS" + themed nL GRUB menu with a 5 s countdown (08f07c95a); nL boot mark painted on the first DRM modeset (917d85b2b).

This session (CI-built, NOT VM-tested):
- Boot mark (f40bb79a7; the wallpaper also ends it, see below) compositor/drm: the nL mark is drawn on every DRM frame until a client maps a desktop-sized buffer (>= 1000x600; os/cutefish/compositor/src/backend/drm/boot_logo_state.h, hook in compositor/surface.cpp). Targets the ~23 s black after the mark; the ~32 s black before the first modeset is compositor start-up under TCG and is not addressed.
- notch-freeze CI: baseline moved to the consolidated notch at 37dc4f9e2 (job was red on every push since the merges). Passes.
- nexiloop-control (os/nexiloop/iso/includes.chroot/usr/local/bin) + launchers in /usr/share/applications: font presets (fontconfig: nexiloop/mac/windows/classic/readable), Battery Mode toggle (power-profiles-daemon), Graphics status + NVIDIA driver install (enables non-free) and nexiloop-nvidia-auto.service (installed system, once, NVIDIA GPU only; /etc/nexiloop/no-nvidia-auto opts out), Hardware Health (sensors, SMART, battery wear, memory, disks), Install App = drop-to-install handler for .deb/.exe/.msi/.dmg/.pkg/.flatpakref/.AppImage (drop on its Dock icon or open with), Move from Windows (copies user folders from an NTFS Windows 10/11 disk read-only), Controller Mode (Steam Big Picture + gamemode), Phone (KDE Connect), Printers (system-config-printer).
- Image adds power-profiles-daemon, lm-sensors, smartmontools, pciutils, fonts-inter, fonts-jetbrains-mono. Setup Assistant Optional Components add printing, gaming pack, Android pairing, Windows apps (Wine), NVIDIA driver (installed after setup; 2 GB image budget).
- smbbackend: Build-Depends already has libsmbclient-dev; it only fails on the box (no -dev package there). No change needed.

### Still open after 9 Dec
- App Store (os/nexiloop/store): backend only (catalog/apt/flatpak C++), no CMakeLists, no UI, no main: needs a Toolkit window + packaging before it can ship.
- Traffic lights: GTK3 group hover cannot work with box.left:hover (no-window widgets never get :hover in GTK3); needs a GTK3 module or decorations from the compositor. Terminal's own lights untested.
- Black ~32 s before the first modeset (compositor start under TCG); boot-logo change untested in VM.
- debian.yml has workflow_run on "nexiloopOS packages" but it never fires: workflow_run only triggers from the default branch's copy of the workflow. Dispatch by hand, or put debian.yml on the default branch.
- 4-finger desktop swipe, Chromium/video player/Settings lag, dock modes on a fresh build: unverified.
- New tools are shell + launchers, not Settings panes; drop-to-install has no Finder/Dock drop zone of its own beyond the launcher.
- Snapshots with boot-menu Undo: deferred.

CI for 2d9b72eb8: packages https://github.com/PupppyLoverr/Infi-AI/actions/runs/48280983023 (success), notch freeze https://github.com/PupppyLoverr/Infi-AI/actions/runs/48280983041 (success), ISO dispatched by hand https://github.com/PupppyLoverr/Infi-AI/actions/runs/48283492435.

VM boot of the 2d9b72eb8 ISO (TCG, 1280x800, shots every 10 s in /workspace/nexiloop-usertest/shots9): splash 20-60 s, black 70-100 s (before the compositor's first modeset), nL mark 110-150 s, then the mark sat on the wallpaper until ~190 s; 6eff809cc ends the mark when the wallpaper is first painted (not VM-tested). 2d9b72eb8 "UEFI install and installed boot" passed.
CI for 6eff809cc: packages https://github.com/PupppyLoverr/Infi-AI/actions/runs/48286860330 (success), notch freeze https://github.com/PupppyLoverr/Infi-AI/actions/runs/48286860409 (success), ISO https://github.com/PupppyLoverr/Infi-AI/actions/runs/48289756501.

## Session 16 Dec 2026 (K22 for Aarav)

Commits (all pushed to grok-consolidation-of-branches-rewrite):
- e78870e17 App Store: Toolkit window (os/nexiloop/store/src/storewindow.*, main.cpp: Discover with search + category buttons, Installed, Updates; Get/Open/Remove/Cancel with % progress), CMakeLists, ci/pack-store.sh, "store" component in ci/build-forks.sh (non-fatal), nexiloop-store in ours/built.list, flatpak in the image. Built and packaged in CI first try.
- a516091d0 GTK 3 traffic-light group hover: GTK 3 module os/nexiloop/window-controls/gtk3-module/nexiloop-lights.c (emission hooks on enter/leave of title buttons put class nx-lights-hover on their box, gaps included; cleared when the pointer leaves the header bar), loaded via /usr/lib/environment.d/90-nexiloop-lights.conf (GTK3_MODULES); gen.py adds the .nx-lights-hover selectors. Tested on the box under Xvfb (class set on hover, cleared on leave; none without the module). NEXILOOP_LIGHTS_MODULE=0 disables.
- cbd6c9b53 compositor/drm: DrmBackend::showEarlyBootLogo() sets a CPU-drawn nL mark (dumb buffer, legacy SetCrtc) right after createOutputs(), before the renderer starts, to cover the black after the DM hands over. NEXILOOP_BOOT_LOGO=0 disables.
- 28b5a9112 App Store in the default Dock apps.
- 3c012d6b4 Lights back to the classic round red/yellow/green discs (spec.json geometry.shapes = "circles"; "shaped" restores square/triangle); Linux button style (plain glyph buttons, same place) from ~/.config/nexiloop/window-buttons ("linux"/"mac") or NEXILOOP_WINDOW_BUTTONS, toggled with `nexiloop-control window-buttons mac|linux` (toolkit CSD and compositor frames; GTK 3/4 header bars keep the lights CSS); hovering minimize also opens Snap Layouts on compositor-drawn (SSD) frames. Toolkit CSD headers have no Snap Layouts flyout at all yet (needs a request to the compositor).
- 9a439b89c Taskbar (Windows 11 layout) after Aarav's screenshot: Start = nL mark, Start + Search + apps centred (Task View button dropped, Win+Tab still works), tray "ENG" + network + volume + battery + "NN%", 12-hour clock over dd/mm/yyyy, darker glass (blur kept).

Verified in a VM (TCG, /workspace/nexiloop-usertest/shots16-6eff): the 6eff809cc ISO ends the nL mark when the wallpaper is painted (splash 20-70 s, black 80-110 s, mark 120-160 s, wallpaper 170 s).
Code-checked, not VM-tested: 4-finger desktop swipe (GestureOptions::takesSwipe takes 3 or 4 fingers; DesksController::startSwipeAnimation refuses with fewer than 2 desktops, so with one desktop nothing moves), Terminal lights (shared lights_hover state; regenerated from spec), nexiloop-control launchers (script parses; every Exec exists; lm-sensors, smartmontools, pciutils, power-profiles-daemon, fonts-jetbrains-mono are in the 6eff809cc image).
ABI: upstream trixie-nightly moved to cutefish-toolkit 1.0~git20261214; no upstream app needs a symbol our fork lacks (nm check), and pack-toolkit.sh takes the current upstream version, so the push-triggered ISO failure of e78870e17 (old package artifacts) is gone.
Box: no KVM; qemu, gcc, libgtk-3-dev etc. were reinstalled with apt (box was replaced). /workspace is ~99% full: old ISOs 7ef68ef1f and 37dc4f9e2 and topbar-work/fs.squashfs were removed.

Not done: Chromium/video player/Settings lag (not profiled), auto tiling / window dragging / auto snapping fixes (not diagnosed), idle RAM reduction (only measured), snapshots with boot-menu Undo (deferred).

### Final results (16 Dec 2026, 23:05 AEDT)
- Final ISO: run https://github.com/PupppyLoverr/Infi-AI/actions/runs/49787959181 (artifact 16995492212, expires 2026-12-23 22:50 AEDT). ISO amd64/arm64 and UEFI install + installed boot: success. Boot and scenarios: still running at 23:02.
- Local copy: /workspace/nexiloop-usertest/iso/nexiloopOS-debian13-amd64-20261216-9a439b89c.iso, 1316339712 bytes, sha256 3938f53e8810c1e8e1891790cb9e69b86f4875cba8a691f59add4c50f10503da.
- VM (TCG) shots: /workspace/nexiloop-usertest/shots16-9a43/. The nL boot mark showed. Terminal shows round red/yellow/green lights. The Terminal window only appeared about 100 s or more after the click, so the typed free/ps command and the Layout=windows switch were lost: there is NO idle RAM measurement, and the Win11 taskbar was not checked in the VM.
- The App Store icon is still missing from the default dock in the live session (the defaults() change was not picked up; check the skel dock pins).
- Not done: Chromium/video/Settings lag, tiling/drag/snap fixes, RAM reduction, VM-check of the Linux-buttons toggle and the minimize-hover snap (SSD only).

### Idle RAM measured (16 Dec 2026, 23:08 AEDT, ISO 9a439b89c, live session, TCG VM, 2.5 GB, llvmpipe)
Measured over the serial console (kernel booted with console=ttyS0, logged in as nexi), about 3 minutes after boot:
- free -m: used 618 MB, buff/cache 770, available 1847.
- Sum of process RSS: about 694 MB. cutefish-compositor alone is 294 MB RSS (software GL under llvmpipe is a large share). Next largest: cutefish-services 25, packagekitd 23, cutefish-polkit 21, NetworkManager 19, filemanager 17, installer 16 (live only), wireplumber 15, session 15, calendar 15, clock 15, ModemManager 13.
- Removable waste: packagekitd and ModemManager idle at startup; compositor memory needs profiling on real GPU hardware. Nothing was changed.
Dock: ~/.config/cutefish/shell.conf Pinned = filemanager, terminal, ask, nexiloop-store, calculator, screenshot. The App Store IS pinned. The gear icon in the 5th slot is the store showing a fallback icon, because Icon=system-software-install doesn't resolve in the theme. The fix is to ship a nexiloop-store icon.

### 23:12 AEDT correction and changes
- Correction: system-software-install.svg IS in the Cutefish theme. It is Cutefish's own "software installer" icon, a gear with a wrench, which is what the 5th dock slot shows. The App Store was pinned all along.
- 1079895eb: new os/cutefish/icons/src/apps/scalable/nexiloop-store.svg (blue shop front), and nexiloop-store.desktop now has Icon=nexiloop-store. Not built in CI and not in the ISO yet.
- packagekitd and ModemManager: neither is enabled at boot in the 9a439b89c image (no wants links in the squashfs), and both have D-Bus activation files, so they started on demand. The App Store uses apt-get/flatpak directly, but the cutefish framework has a PackageKit client. Left unchanged, since they already start on demand.

## Session 23 Dec 2026 (K22 for Aarav)

Commits pushed to `grok-consolidation-of-branches-rewrite`:
- `8e803d70a` Settings: unified on `cupertino-settings` across Dock, Shell, Files, and Launchpad (`-m` compat, deduplicated Dock pins, single `Settings` entry).
- `46e594728` Perf: zero-sacrifice RAM & latency tuning (toolkit on-demand GPU+fonts for `calendar-reminders`, `clock-alarms`, `session`, `appruntime`; `MALLOC_ARENA_MAX=2` + trim/mmap thresholds; capped shader cache; PackageKit on-demand + 30 s idle shutdown; Chromium native Wayland + renderer cap; mpv fast/bounded cache).
- `d2decd6a3` WM: Snap Layouts on CSD minimize/zoom buttons for all resizable CSD windows; register quarter/third snap zones as snapped state with restore bounds.

CI & ISO builds (for `d2decd6a3`):
- `nexiloopOS packages` run `51223297354`: PASSED (all 4 jobs: Rust amd64/arm64 + Forks amd64/arm64). URL: https://github.com/PupppyLoverr/Infi-AI/actions/runs/51223297354
- `nexiloopOS Debian ISO` run `51228724694` (`workflow_dispatch`): `ISO amd64` PASSED, `ISO arm64` PASSED; `Boot and scenarios (amd64, KVM, llvmpipe)` and `UEFI install and installed boot (amd64, KVM)` were still running at the 1:44 PM AEDT cutoff. URL: https://github.com/PupppyLoverr/Infi-AI/actions/runs/51228724694
- Artifacts (GitHub Actions zip digests, expire 30 Dec 2026 ~1:35 PM AEDT):
  - `nexiloopOS-debian13-amd64` (1,317,663,271 bytes): https://github.com/PupppyLoverr/Infi-AI/actions/runs/51228724694/artifacts/17619765969 (artifact zip sha256: `53f7f3301d2319db01c641910aa1abcf58f3f02cbac33437e433ce26729d9913`)
  - `nexiloopOS-debian13-arm64` (1,335,603,409 bytes): https://github.com/PupppyLoverr/Infi-AI/actions/runs/51228724694/artifacts/17619702360 (artifact zip sha256: `5313f46a83891f2a9dfbd313c61afaa9e12b7582f7627d229fc43da8a77e87e6`)
  - `nexiloopOS-debian13-arm64-utm` (2,186 bytes): https://github.com/PupppyLoverr/Infi-AI/actions/runs/51228724694/artifacts/17619277380 (artifact zip sha256: `9519013fa2aecebc3982937f756c4786fac8e4f67a4c1df8b0dc0f0e0a7b0f77`)

Verification status at 1:44 PM AEDT cutoff:
- Local TCG VM boot and idle/10-app RAM measurement were NOT completed before the cutoff: the amd64 artifact finished uploading at 1:36:51 PM AEDT, and the local `gh run download` extraction into `/workspace/nexiloop-usertest/iso/` aborted on an existing `ours-used.txt` at 1:39:34 PM AEDT, leaving too little time for a re-download and 3–4 minute TCG boot.
- Still to verify on the `d2decd6a3` ISO: idle RAM and 10-app RAM measurements, duplicate Settings consolidation, CSD Snap Layouts, quarter/third snap restore, App Store shop-front icon, Windows 11 taskbar, mac/linux window buttons, and Chromium/mpv/Settings responsiveness.
