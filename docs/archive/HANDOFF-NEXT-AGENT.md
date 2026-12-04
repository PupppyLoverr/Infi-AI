# nexiloopOS: one-shot master implementation handoff

You are taking over nexiloopOS from a previous agent. Read this whole file, then
`docs/MASTERPLAN-DEBIAN-CUTEFISH.md` (the plan; §6 is the surface inventory with
parity gates, §7 the step order, §9 the budgets, §9b devices, §9c progress).
Finish everything below end to end. Commit small, push often, and verify every
claim in CI with screenshots before calling anything done.

## Ground rules (from the owner)

- Repository `PupppyLoverr/Infi-AI`, branch **`nexiloop-debian-cutefish`**. Never
  touch `main` or `Claude-consolidation-branch` (the frozen reference build with
  the old Arch/Hyprland/Quickshell shell and its screenshots).
- Never force-push. If a push is rejected: `git fetch origin
  nexiloop-debian-cutefish && git merge --no-edit FETCH_HEAD`, then push. CI
  commits screenshots to `docs/shots/debian/` on the branch, so this happens often.
- Commit trailers, exactly:
  ```
  Co-Authored-By: PupppyLoverr <165215920+PupppyLoverr@users.noreply.github.com>
  Co-Authored-By: Claude <noreply@anthropic.com>
  ```
  Never put the model name or the owner's email in commits.
- No Apple, Microsoft or pearOS artwork, fonts or code in the repo. SF Pro only
  if the user installs it; Inter is the default. Icons and wallpapers are original.
- No phone notifications.
- The owner wants CI fast (~10 min for a shell change, warm caches), every surface
  screenshotted, and individual screenshots sent in chat with an honest report.
  Never call something done that has not been built, booted and screenshotted.
- Time zone: Melbourne.

## Stack (decided; do not re-litigate)

Debian 13 trixie + **the Cutefish stack, kept whole**: C++20 + Skia through
cutefish-toolkit; cutefish-compositor (Wayland server + WM + renderer + the whole
shell in one process); cutefish-core (session, appruntime, services); cutefish-dm;
cutefish-framework; private `cutefish_*` protocols; live-build ISO; APT packaging.
Deviations, kept in Rust: **nexiloop Terminal** (`apps/terminal`, zgx @3218e80e +
Luau), **Cupertino Settings** + `nexiloop-settingsd` (`third-party/cupertino`), and
agent tools (Rust MCP, in `cutefish-computer-use`). Windows apps via Wine
(`nexiloop-winapps`). **Mac apps: Cutefish already has the path** — Files opens
`.dmg`, `cutefish-services`' BundleRunner runs `.app` and offers to install
`cutefish-reef` from `download.cutefish.org/reef` (added by `cutefish-desktop`);
CI probes that repo every run. Darling is only a fallback.

## Repository map

- `os/cutefish/<repo>/` — 23 Cutefish repositories vendored at pinned commits
  (`os/cutefish/UPSTREAM.md`; `tools/cutefish-sync.sh <repo>` refreshes one).
  `cutefish-webkit` is pinned, not vendored (`os/nexiloop/pins/cutefish-webkit`).
- `os/cutefish/packaging/` — Cutefish's packaging; `debian/build.sh` builds every
  package from the sibling directories (project dirs inside one monorepo work
  because `git archive` run in a subdirectory takes only that directory).
  `debian/nexiloop-winapps/` is ours (native package).
- `os/nexiloop/iso/` — our ISO overlay: `build.sh` (copies Cutefish's live-build
  profile, overlays `config/`, drops `remove.list` packages, injects our .debs
  from `packages/` into `config/packages.chroot` pinned with `Pin: origin ""`
  priority 1001, lists `ours/built.list` packages that were built, adds
  `ours/*.list.chroot`, and honours **`skip.list`** for A/B tests: package names,
  `ALL`, or `ALL-BUT name name …`). `config/hooks/normal/0900-nexiloop-branding`
  (os-release), `config/includes.chroot/usr/local/sbin/nexiloop-probe` (memory
  probe + diagnostics + surface scenario, gated by `nexiloop.probe` on the kernel
  command line).
- `os/nexiloop/wl-glass/` — Rust crate: Cutefish glass for Rust clients (tests pass).
- `tools/ci/build-rust-debs.sh` — builds `nexiloop-terminal` and
  `nexiloop-settings` .debs inside debian:trixie.
- `tools/ci/vm-driver.py` — answers the probe's `NXP shot|click|key` serial
  requests over QMP (screendump, absolute clicks, send-key).
- `tools/ci/nxp-report.py` — turns probe output into `measurements.md`.
- `.github/workflows/debs.yml` — package build (queued, never cancelled; ccache,
  Skia, PDFium and Rust caches; ~40–50 min warm-ish, longer cold). Artifacts
  `nexiloopOS-debs-<arch>` and `nexiloopOS-rust-debs-<arch>`.
- `.github/workflows/debian.yml` — ISO (amd64 + arm64, ~7 min build) + boot in
  QEMU twice (llvmpipe; virgl via Xvfb + SDL GL) + probe + scenario; publishes
  `docs/shots/debian/` (frames, `surfaces-<label>/`, `measurements.md` with
  session diagnostics). Takes the newest artifact of each kind from debs runs
  (including in-progress runs). Also runs after each debs run (`workflow_run`).
- GitHub access from the agent: the GitHub MCP server is retired; use `gh api`
  (REST) — e.g. `gh api repos/PupppyLoverr/Infi-AI/actions/workflows/debian.yml/runs?per_page=1`,
  job logs `gh api repos/PupppyLoverr/Infi-AI/actions/jobs/<id>/logs`, rerun
  `gh api -X POST repos/PupppyLoverr/Infi-AI/actions/runs/<id>/rerun-failed-jobs`.

## What is implemented (compiles in CI for amd64 + arm64)

In `os/cutefish/cutefish-compositor/src`:
- `shell/nexiloop/look.{h,cpp}` — `~/.config/nexiloop/look.conf`: `[Look]
  Material=glass|acrylic|normal`, `Rim`, `Vibrancy`, `Specular`; `[Surfaces]
  Dock|MenuBar|ControlCenter|Popup|Notch|Widget`; `[MenuBar] Logo`; `[Lock]
  Layout`; file-watched (`nexiloop::changed()`), `applyLook()` maps materials
  onto Cutefish `GlassParams`. Used by `popupGlass()` (shell_data), the Control
  Center panel and the dock. Unit test `tests/nexiloop_look_test.cpp` (tests are
  not run in the package build — run them).
- `shell/nexiloop/layouts.{h,cpp}` — Snap Layouts; menu bar app menu → **Move &
  Resize** (halves/fill via Cutefish snap/maximize states; thirds, two-thirds,
  quarters, centre via `requestBounds`).
- `shell/island/island.{h,cpp}` — notch / Dynamic Island component (idle pill,
  activity pill, hover-open player with MPRIS art/title/transport), D-Bus
  `org.nexiloop.Island /Island Post(id,title,detail) Clear(id) Open() Close()`;
  created after the menu bar in `core/compositor_shell.cpp`; shows once placed on
  an output.
- Dock: Downloads stack (`shell/dock/downloads_stack.*`, a `DockIcon::Kind::Downloads`
  before Trash), floating dock radius 40/86 of thickness.
- Control Center: Material tile (cycles Glass/Acrylic/Normal, writes look.conf).
- Menu bar: nL mark (`data/shell/nexiloop-logo.svg`) instead of the avatar, macOS
  wording in the user menu. `Shell::openSettings` launches `cupertino-settings`
  when installed.
- `wayland/protocols/background_effect.*` — standard `ext-background-effect-v1`
  (vendored XML) answered with Cutefish's blur.
- `auth/auth_view.*` — lock layouts classic / editorial / glance / depth from
  look.conf `[Lock] Layout`.
Elsewhere: installer says nexiloopOS (brand from os-release NAME, wordmark logo);
Plymouth splash shows the nL mark and one of 19 greetings at random;
`cutefish-computer-use` has `look_get/look_set/island_post/island_clear`
(+ `lock_layout`), 20 tests pass; `nexiloop-settingsd` Cutefish backend (dock,
menu bar keys in `~/.config/cutefish/shell.conf`, look.conf, Appearance D-Bus for
dark mode/accent/reduce transparency), 4 tests pass; `nexiloop-winapps` (catalogue
of official Linux versions, Wine on first use via pkexec, per-app prefix without
Z:, launcher entries with extracted icons, progress in the notch).

## STATUS 30 Nov 11:10 UTC — the blocker is FIXED

With `LIBSEAT_BACKEND=logind` and seatd masked, the ISO with **all our packages**
logs in (`session 1: Name=nexiloop … Class=user`), and the scenario captured our
own surfaces (`docs/shots/debian/surfaces-llvmpipe/`, run for dbe1025c): the
notch idle pill, activity pill and open island; Downloads stack in the dock;
Launchpad with nexiloop Terminal and System Settings (Cupertino); Control Center
Material tile switching Glass/Acrylic/Normal live (the dock follows); the nL
menu with macOS wording; Cupertino Settings; the screenshot tool; the editorial
lock layout. Memory (llvmpipe, our build): idle 389 MB, ten apps 1327 MB; (virgl)
idle 231 MB, ten apps 672 MB.

Fix next, seen in those shots:
- **Editorial lock layout**: the huge clock overlaps the user picture and the
  sign-in field (`auth/auth_view.cpp` layout(): move the pod/picker for
  editorial, or shrink the clock to fit beside it).
- Scenario screenshots lag one step (raise the waits in `shot()`), the live
  installer covers the centre (close it first), snap/maximise keys don't match
  Cutefish's accelerators, nexiloop Terminal's window wasn't confirmed open.
- Open island with no music shows only the activity text; build the player view
  check with a real MPRIS player (e.g. play a file with `cutefish-video-player`).
- Find which package pulls `seatd` and drop it if ours.

## THE BLOCKER — root cause found (30 Nov, 10:50 UTC)

The probe's seat/logind log showed `seatd[…]: Created VT-bound seat seat0` and
`Opened client 1 on seat0` for the user's compositor: a **seatd** daemon (pulled
in as a dependency) won libseat's backend choice over systemd-logind, so logind
never set VT 2 to VT_PROCESS and cutefish-dm ended the session. Fix (commit after
this note): `/etc/environment` gets `LIBSEAT_BACKEND=logind` and `seatd.service`
is masked in `os/nexiloop/iso/config/hooks/normal/0900-nexiloop-branding.hook.chroot`.
Verify in the next ISO run that `session 1: Name=nexiloop … Class=user` appears;
then find which package pulls in `seatd` (`apt-cache rdepends --installed seatd`
in the probe) and drop that dependency if it is ours. The A/B history below is
kept for reference.

## THE BLOCKER (history)

With **all** our packages the live ISO never reaches the desktop: cutefish-dm's
automatic login starts the `nexiloop` session, but VT 2 never enters VT_PROCESS
within 10 s, so the dm logs `Cannot switch to the session on VT 2 - ending it`
and shows the login screen (the user compositor ran and drew frames; no crash).
A/B results (`os/nexiloop/iso/skip.list`):
- Cutefish's published compositor, splash theme, dm+core, Files/installer/desktop/
  icons/wallpapers, apps+extras — each swapped in while the rest stayed ours:
  **still fails**. Removing the VM's USB devices: still fails.
- **None of ours: works. Only our wallpapers: works** (the injection mechanism is fine).
- Every failing run kept our **cutefish-toolkit, cutefish-framework,
  cutefish-qt-plugins**. Their source commits are identical to Cutefish's
  published ones (toolkit 9cb9896, framework c738f9b), so suspect **our build**
  of them (Skia, build flags, a missing optional build dependency, ccache with
  `CCACHE_NOHASHDIR`/sloppiness — try a clean build without ccache).
- **Result of `ALL-BUT cutefish-toolkit cutefish-framework cutefish-qt-plugins`
  (commit 74500a3c): the session STARTS.** So no single package is the cause;
  it is a combination (each subset swapped back still failed, and these three
  alone work). Continue the bisection with `ALL-BUT` sets that grow from the
  working set: add our compositor (+ toolkit/framework/qt-plugins), then dm+core,
  then the rest, until it fails; then shrink. Prime suspects for an interaction:
  our compositor with our cutefish-core/dm (session start / VT control path), and
  our `cutefish-desktop` metapackage pulling something different.
- **Result of adding our compositor (`ALL-BUT cutefish-toolkit cutefish-framework
  cutefish-qt-plugins cutefish-compositor`, commit e609fe9b): FAILS** (login
  screen, same dm warning). So our compositor + our toolkit/framework/qt-plugins
  is enough to break it. But Cutefish's compositor + ALL our other packages also
  failed earlier, so at least two combinations break it — suspect something both
  our compositor and our core/dm do at session start with our toolkit. Next:
  `ALL-BUT cutefish-toolkit cutefish-framework cutefish-compositor` (drop
  qt-plugins), then toolkit+compositor only, and compare our compositor's
  session-start path with Cutefish's: diff `objdump -p` / `readelf -d`
  (RUNPATH, NEEDED), the systemd user units and `/usr/share/wayland-sessions`
  files each .deb installs (`dpkg -c`), and whether the session reaches logind
  TakeControl (`journalctl -b _UID=1000`, `busctl monitor org.freedesktop.login1`
  in the probe). Remember the version suffix: ours are `1.0~git2026113002…`,
  Cutefish's `…+ci20261129171749`; conffiles or `Breaks/Replaces` may differ.
Next steps: if it fails, diff `dpkg -c` / `readelf -d` / `nm -D` of our vs the
published toolkit/framework .debs (published from
`https://download.cutefish.org/debian trixie-nightly`; the CI runner can reach it,
this sandbox cannot), rebuild without ccache, and fix. If it passes, bisect the
remaining combination. Also consider the dm's 10 s `kControlTimeoutMs` under
software rendering. When fixed, **set `skip.list` back to no entries.**

## Then finish and verify every surface (plan §6, step order §7)

1. Boot our full build; run the surface scenario; fix the scenario:
   longer settle times (shots currently lag one step), close the live installer
   first (`pkill -f cutefish-installer`), use Cutefish's real snap shortcuts
   (read `src/accelerators/accelerator_configuration.cpp`), fix virgl screendumps
   (only the first frame is saved under SDL GL — try `-display egl-headless` with
   Mesa's surfaceless EGL or take shots on the llvmpipe run only).
2. Screenshot and check, against the old report on `Claude-consolidation-branch`
   (`tools/report/build_report.py` lists every shot ID): desktop, menu bar + every
   menu (nL, app, File/Edit/View/Go/Window/Help, Wi-Fi, Battery, Focus), dock
   (Downloads stack open, magnify, side/taskbar layouts), Control Center in
   Glass/Acrylic/Normal + Wi-Fi/Sound/Bluetooth details, notch (idle, activity,
   open player, each view), Spotlight, notifications + centre, lock layouts
   (classic/editorial/glance/depth), Move & Resize layouts, Settings (every pane),
   nexiloop Terminal (+ glass), Basic Terminal, Files (4 views), screenshot tool,
   OSD, shutdown dialog, installer pages, boot splash with greeting, Setup.
3. Implement what is missing (none of it exists yet):
   - **Stage Manager** (WM: strip of tilted live thumbnails on the left, swap on
     click; toggle in Control Center and Window menu).
   - **Spotlight capsule** with filters All/Apps/Files/Actions/Clipboard/Ask
     (⌘1–4), extending the launchpad search model.
   - **Notification reply** and Focus filtering in notification centre.
   - **Desktop widgets** (calendar, weather; dim while a window is open).
   - **Notch views** beyond the player: clipboard, shelf (drag in/out), calendar,
     widgets, Pomodoro, storage cleaner, mixer, AI usage, HUDs (volume/brightness
     via the OSD hooks), agent approvals at top priority; all lazy.
   - **Setup Assistant** (16 pages; the old QML lists them: `shell/qs/SetupAssistant.qml`),
     **dm greetings** at login, greetings rotation at install.
   - **Files additions**: tags, gallery view, Mac Apps / Windows Apps in the sidebar.
   - **Ask browser** on `cutefish-webkit` (WPE).
   - **Isolated Agent Desktop** (nested compositor instance in a window).
   - **Settings**: add Material, Notch material, Lock layout, Mac Apps, Windows
     Apps, Default Apps panes in Cupertino Settings; extend the bridge.
   - **Window title bars**: traffic lights for every app; Snap Layouts on
     hovering the green button (decoration is scene-graph drawn; add a shell popup).
   - **Darling fallback** for `.dmg` where Reef is unavailable; Windows-app and
     Mac-app compatibility CI tracks.
   - **Plymouth**: verify the greetings script renders (Plymouth's script syntax;
     test under QEMU with `splash` and frames saved).
4. **Performance (§9):** idle session ≤ 200 MB PSS on the GPU (virgl) run
   (measured 233 MB with Cutefish's stock packages: compositor ~100, Files
   desktop 33, services 28, polkit agent 25 — trim or lazy-start those), ten apps
   < 1 GB (580 MB: passes), ISO ≤ 2 GB (Chromium already dropped; measure the ISO
   size in the job summary), install ≤ 20 s (add the fast image-copy mode to the
   installer), boot ≤ 45 s in CI.
5. **Devices (§9b):** produce `.qcow2`/`.vmdk`/`.vhdx` from an installed image;
   document VMware/UTM/Hyper-V/Parallels; arm64 ISO boot test (QEMU aarch64 TCG).
6. **Report:** build an HTML report (adapt `tools/report/build_report.py` +
   `report_tpl.html` from `Claude-consolidation-branch`) with every new screenshot
   beside the old one, the measurements against budgets, and an honest limits list;
   publish it and send individual screenshots in chat.
7. Update `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` §9c (progress) as things land; keep
   `README` instructions for downloading the ISO artifact and booting it.

## How to work efficiently

- Syntax-check C++ locally before pushing (no full Debian/Skia build here):
  `g++ -std=c++20 -fsyntax-only -Isrc -I../cutefish-toolkit/src -I<shim>
  -I../cutefish-framework/common -I/usr/include/libdrm <file>` from
  `os/cutefish/cutefish-compositor` (shim: a dir whose `cutefish/<name>` symlinks
  to `os/cutefish/cutefish-framework/clients/<name>`).
- Rust crates test locally (`cargo test`); `cutefish-computer-use` needs to be
  copied out of its dir (its `.cargo/config` points at Debian's vendored registry).
- Pushing C++ triggers `debs.yml` (queued, ~40–50 min); pushing only
  `os/nexiloop/iso/**` or `debian.yml` triggers the ISO run (~15–20 min with boot).
- Read results from `docs/shots/debian/measurements.md` after `git fetch` + merge.
