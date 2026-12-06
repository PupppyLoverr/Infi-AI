# nexiloopOS consolidation: ledger

This branch is `nexiloop-consolidation`, cut from `grok-master-rewrite` @ `f8e74b32`.
- The plan is [MASTERPLAN-CONSOLIDATION.md](MASTERPLAN-CONSOLIDATION.md).
- The product specification is [MASTERPLAN-DEBIAN-CUTEFISH.md](MASTERPLAN-DEBIAN-CUTEFISH.md).
- Every row below records where a piece came from, what happened to it, and the evidence.

Status values:
- **migrated**: copied over;
- **adapted**: ported and changed to fit Grok's tree;
- **re-implemented**: written again from the source as a reference;
- **excluded**: deliberately not taken;
- **pending**: not done yet;
- **conditional**: taken only if a check shows it is needed.

## Source revisions (frozen 4 Dec 2026)

| ID | Agent | Branch | Tip |
|---|---|---|---|
| A | Grok Bot | [grok-master-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/grok-master-rewrite) | [`f8e74b32`](https://github.com/PupppyLoverr/Infi-AI/commit/f8e74b32208e6d05ee4cb60bfc990e3427cc8209) (**base**) |
| B | Devin | [devin-nexiloopOS-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/devin-nexiloopOS-rewrite) | [`55ab037c`](https://github.com/PupppyLoverr/Infi-AI/commit/55ab037c) |
| C | Devin | [reference/reused-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/reference/reused-debian-cutefish) | [`3bca47f3`](https://github.com/PupppyLoverr/Infi-AI/commit/3bca47f3) |
| D | Cursor | [cursor-debian-cutefish-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/cursor-debian-cutefish-rewrite) | [`344a3717`](https://github.com/PupppyLoverr/Infi-AI/commit/344a3717) |
| E | Cursor | [cursor/nexiloop-cua-isolated-e70f](https://github.com/PupppyLoverr/Infi-AI/tree/cursor/nexiloop-cua-isolated-e70f) | `344a3717` (the same commit as D) |
| F | Cursor | [cursor/nexiloop-debian-cutefish-f1bb](https://github.com/PupppyLoverr/Infi-AI/tree/cursor/nexiloop-debian-cutefish-f1bb) | `36ec3e43` (D minus one commit) |
| G | Antigravity | [antigravity/nexiloop-debian-cutefish-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/antigravity/nexiloop-debian-cutefish-rewrite) | `ab1e6b6a` (already in J's history) |
| H | Antigravity | [antigravity/nexiloop-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/antigravity/nexiloop-debian-cutefish) | [`46d7e3b6`](https://github.com/PupppyLoverr/Infi-AI/commit/46d7e3b6) |
| I | Capy | [capy-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/capy-rewrite) | [`e685b441`](https://github.com/PupppyLoverr/Infi-AI/commit/e685b441) |
| J | Claude | [nexiloop-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/nexiloop-debian-cutefish) | [`4fe9ef1b`](https://github.com/PupppyLoverr/Infi-AI/commit/4fe9ef1b) |

## Notch freeze

`tools/ci/notch-freeze.sh` (the `notch freeze` workflow) fails if any notch path differs from the approved baseline. The paths are listed in plan §2.1. The baseline was `f8e74b32` until 5 Dec 2026, when the owner asked for the notch fixes below; it moved to `6d60dfd0`, then to `dba95f42` when the additive nL Intelligence page landed, then to `12522441` on 6 Dec 2026 for the widgets, gallery and themes the owner asked for (below).

## Ledger

| Row | Source | What | Status | Evidence / commit |
|---|---|---|---|---|
| J1 | J | Hosted CI: `debs.yml`, `debian.yml` | adapted | `debs.yml` (forks + Rust, amd64 + arm64, in debian:trixie) and `debian.yml` (ISO both arches, amd64 QEMU probe boot); `tools/ci/build-forks.sh`, `build-rust-debs.sh`, `ci-apt.sh` |
| J2 | J | VM driver, report, boot-time and screenshot tools | migrated | `tools/ci/vm-driver.py`, `nxp-report.py` (+ desktop time, decimal 2 GB gate, package table), `boot-time.py`, `measure_shot.py` |
| J3 | J | Rust .deb builder | adapted | `tools/ci/build-rust-debs.sh` (cached per-package target dirs; `os/nexiloop/debian/rules` honours `CARGO_TARGET_DIR`) |
| J4 | J | Serial boot probe `nexiloop-probe` | adapted | `nexiloop-probe` + `nexiloop-probe.service` (`ConditionKernelCommandLine=nexiloop.probe`), Grok's surfaces and live user `nexi` |
| J5 | J | ISO: skip.list A/B testing, package pin, built.list, lz4 for dev builds | adapted | `os/nexiloop/iso/build.sh`: `skip.list`, `built.list`, per-arch image and bootloader, lz4 unless `NEXILOOP_RELEASE=1` |
| J6 | J | Login fix (seatd/logind) | adapted (conditional at build time) | hook `0510`: logind backend + seatd masked only if seatd is installed |
| J7 | J | ext-background-effect-v1 | adapted | `protocols/ext-background-effect-v1.xml`, `src/wayland/protocols/background_effect.{h,cpp}`, registered next to the KWin blur global |
| J8 | J | Glass keys: Rim, Vibrancy, Specular, menu bar logo | adapted \| shell.conf `[Appearance] Rim/Vibrancy/Specular` (0..1; defaults reproduce GlassTokens) in `liquid_glass`, `[MenuBar] Logo=nexiloop\|avatar` read live by the menu bar; Cupertino Settings sliders (compositor.json `glass_*`) and switches (menubar.conf `logo.avatar`, `show.sound`); settingsd mapping + test; computer-use keys `appearance.glass_*`, `menubar.logo` |
| J9 | J | nexiloop Notes (GPUI) as an optional component | done | `apps/nexiloop-notes` (J's 1,054 lines, unchanged) + `debian/` (Depends `mesa-vulkan-drivers`); built by debs.yml but kept off the image: published to the `nexiloop-optional` release. Setup Assistant offers it under Optional Components; Launchpad shows an offer item (`offer-notes`) that installs it on first open, then hides. 2 tests; 13 MB release binary. Not in the probe (not on the image). |
| J10 | J | Terminal Agent Mode | adapted | J's terminal changes applied three-way on Grok's (83f60f74 single-instance lock kept): `agent_cli.rs` (installed claude/codex CLI, cancellable), `agent_mode.luau`, titlebar Agent button, `clear` drops scrollback (test); `appearance.rs` rewritten to follow `shell.conf [Appearance] Material`; model choices are family aliases; Grok's glass tokens and 10 px radius kept; probe shot `40b` |
| J11 | J | Agent tools: island_post/clear, agent_desktop_* | done | computer-use `island_post`/`island_clear` (Grok's `setActivity`/`setProgress`/`clearActivity`/`toast`, ids namespaced per agent; island code untouched); `agent_desktop_start/status/stop/run/read_file/write_file/remove_path` over `nexiloop-agent-desktop`. computer-use is now built in CI (`build-rust-debs.sh`, `1.0-1+nexiloop1`); 28 tests. |
| J12 | J | Settings bridge keys written to Cutefish's own files | adapted | settingsd writes ShowWiFi/ShowBattery/ShowSound/ShowBluetooth to `~/.config/cutefish/shell.conf` (the file the menu bar reads); dock, dark mode, accent and Reduce Transparency were already driven through Cutefish's D-Bus services. Test `menu_bar_items_land_in_cutefish_shell_conf` |
| J13 | J | Installer name taken from os-release | adapted | the installer hardcoded "Cutefish": `os/cutefish/installer/src/brand.h`, 10 strings named after os-release |
| J14 | J | Masterplan, handoff, report, UPSTREAM.md | migrated (docs) | P0 commit |
| J15 | J | Compatibility test fixtures | done (CI unverified) | `winapps/samples/win32-demo` (J's BSD-3 source, built with mingw in CI, no binary committed); Hex Fiend 2.18.1 `.dmg` fetched at run time. Locally: the exe builds (PE32+ GUI) and `nexiloop-macapps install` extracts Hex Fiend and reads its universal Mach-O. |
| J16 | J | Look test (the island test is not ported: notch freeze) | adapted \| `tests/nexiloop_look_test.cpp` (5 tests on the dials and logo key); the island test is not ported (notch freeze) |
| H1 | H | UTM bundle | done (CI pending) | `os/nexiloop/utm/build-utm-bundle.py` from 63ca6af2, fixed: needs qemu-img (H's hand-made qcow2 header dropped), always attaches the ISO it is given, defaults to UTM SE (no hypervisor, plain virtio-gpu, 2 GB/2 CPUs; `--mac` for UTM on a Mac), no port forward to a service the image lacks. 2 tests; debian.yml arm64 uploads `nexiloopOS-utm-arm64.utm.zip` with the ISO inside. iOS: a demo only. |
| H2 | H | nexiloop Remote PWA | done (rewritten) | H's server listened on 0.0.0.0 with no authentication and bridged to wayvnc, which this compositor cannot serve, so it was rewritten: `os/nexiloop/remote` is a token-paired web app over `cutefish-computer-use`, local-only unless started with `--lan`, behind the compositor's consent prompt. See `docs/REMOTE-SECURITY-REVIEW.md`. Optional package (`nexiloop-optional` release; Setup Assistant entry); 6 tests; phone screenshot taken locally. |
| H3 | H | UEFI install test in CI | done (CI pending) | Not H's unsquashfs shortcut: `nexiloop-install-probe` (kernel `nexiloop.install=/dev/vda`) calls the real `org.cutefish.Installer` `Install` under OVMF, reports stages, time and installed size, and leaves `nexiloop-installed-check`, which reports the installed boot's login and photographs it (`shots/installed/60-installed-login`). debian.yml fails on a failed install or no login. |
| H4 | H | Wine CI track | done (CI unverified) | `debian.yml` step "Windows and Mac apps on the live system": the probe's `nexiloop.compat=URL` mode opens both like Files (MIME default), reports Wine/Reef versions, shoots `70-wine-win32` and `71-reef-hexfiend`. Gate: Wine must open the exe; Reef is gated only when its suite is reachable. |
| H5 | H | Licence audit | done | `docs/LICENCE-AUDIT.md` rewritten from the tree (every LICENSE, Cargo `license`, debian/copyright, font and icon). Added the missing `debian/copyright` for remote, notes, terminal and cupertino; terminal and Settings now install the OFL texts of their embedded fonts. Transitive crate licences left to `cargo about` (follow-up). |
| H6 | H | Compatibility and bridge tests | done | `os/nexiloop/tests/test_nexiloop_compat.py` (6 tests, run in `debian/rules` against the built binaries): the three outcomes for Windows and Mac files, install into `~/Applications` and the Settings record, MIME handlers. settingsd: `every_settings_file_reaches_the_desktop` and `an_unchanged_file_is_not_applied_twice`. Found and fixed a bug: installer names with an arch or version (`VSCodeUserSetup-x64-1.95.3.exe`) missed their catalogue row; `compat-core::lookup` now drops trailing parts (unit test). |
| C1 | J | Rounded screen corners (from J's `desktop_extras`), default off | done | `shell/desktopwidgets/screen_corners.{h,cpp}`: four click-through 14 px panels per output above windows, `[Appearance] ScreenCorners` / `ScreenCornerRadius` in nexiloop shell.conf; Cupertino Appearance switch (moved out of the frozen Notch pane) → dock.conf `ScreenCorners` → settingsd. Mask test in `nexiloop_look_test`. |
| H7 | H | Forest scene | done | H's forest is a QML skin, not this format: an original `os/nexiloop/scenes/forest/` (procedural pine ridge, pines, fern; firefly sparkles, drifting needles) in Grok's scene JSON. Added to `scenes_test` BuiltInScenesAreValid and the probe (`51-scene-forest`, plus `52-screen-corners`). |
| B1 | B | Crash fix: nested configure scopes (`e979a85c`) | adapted | `shell_surface.{h,cpp}` + test `AStateChangeEnteredFromAnotherCoalescesIntoOneConfigure` |
| B2 | B | Debian 13 security suite (`69337eac`) | adapted | hook `0105-debian-security` |
| B3 | B | No zram wait (`7c4e620b`) | conditional (measured) | the probe reports zram units in `systemd-analyze blame`; decided from the first CI boot |
| B4 | B | Background-effect protocol type fix (`dc7bce9c`) | adapted | taken with J7 (`const struct` interface types) |
| B5 | B | Stage Manager re-entry guard (`96e34730`) | conditional | Grok's Stage Manager is different code; no reentry crash is known |
| B6 | B | settingsd user service and D-Bus activation | adapted | `nexiloop-settingsd.service` (Type=dbus, Restart=on-failure) + 3 D-Bus activation files; autostart now starts the unit |
| B7 | B | Settings in Cutefish's real files (`1f5138a6`) | adapted (with J12) | see J12 |
| B8 | B | Live boot with systemd and local packages | conditional | |
| B9 | B | Greetings in splash images | excluded (reference) | Grok's `f21d058d` fixes greetings differently |
| D1 | D | Dock tooltip crash (`44d5e218`) | excluded | `44d5e218` fixes the old Rust `shell/panel` dock; Grok's dock is C++ and has no such tooltip code |
| D2 | D | MCP manifest and path confinement | done | `nexiloop-computer-use.mcp.json` installed in `/usr/share/nexiloop/mcp/`, `cutefish-computer-use --print-mcp`; Cursor's `confine()` ported for the Agent Desktop file tools, hardened against symlinks out. The separate headless `nexiloop-cua-isolated` compositor is not ported: Grok's Agent Desktop already is the isolated machine. |
| D3 | D | llvmpipe readback | conditional | |
| I1 | I | DROPPY-NOTCH.md | migrated | P0 commit, `docs/reference/` |
| C | C | (nothing: already in A, H or J) | excluded | |
| F | F | (nothing: a subset of D) | excluded | |
| G | G | (nothing: already in J) | excluded | |

## P5: masterplan gaps

Each row is either done with a test and a probe shot, or written up with the reason. "CI pending" means
the change is committed but no hosted run has executed it yet: the branch has not been pushed (see Gates).

| Row | Gap | Status | Evidence / commit |
|---|---|---|---|
| P5-1 | Installed size ≤ 2.0 GB decimal, ISO ≤ 2 GB | pass (CI) | `debian.yml` fails when the ISO is over 2,000,000,000 bytes or the installed root (df used, right after the UEFI install) is over 2,000,000,000, or was not measured. First measured 2,151,833,600 B. Cut: firmware is stored xz-compressed (`nexiloop-compress-firmware`, at build and after every dpkg run; the kernel loads xz firmware): 1,183 files, 231 → 86 MiB. Run 47400638695: **1,985,556,480 B** installed, 1,996,722,176 B after the first boot. No package removed. Loading compressed firmware is not exercised in the VM (no device there needs it). |
| P5-2 | Keyboard layouts | done (CI pending) | `e6625344`: settingsd turns Cupertino's `input_sources` into `org.cutefish.Keyboard1.setLayout` (`fr(nodeadkeys)` → `fr-nodeadkeys`). settingsd test; the probe writes `de(nodeadkeys)` and reads the compositor's layout back, and CI fails on a mismatch. |
| P5-3 | Notification reply and Focus | done (CI pending) | `04969bde`: Reply on banners and in the Notification Centre opens the island's existing inline reply (`replyRequested` → `startReply`; notch code untouched) and sends `NotificationReplied`. The Focus filter (critical during Focus, allowed apps) is in the notification server, D-Bus `setFocusFilter`, Cupertino's "Allow during Focus" row and settingsd. Tests: `FocusLetsThroughOnlyWhatItsFilterAllows`, `ReplyAsksForTheReplyFieldAndSendsNotificationReplied`, Cupertino `an_application_can_break_through_focus`, settingsd `notifications_conf_sets_the_focus_filter_and_application_modes`. Probe shots `26a–26c`, `27-focus-holds-banner`; CI gates on `notification-reply ok` and `focus-filter ok`. |
| P5-4 | Spotlight from a real key press | done (CI pending) | `84142581`: QMP Super+Space, shot `22-spotlight-from-key`. Spotlight gains a read-only `isShown`, and CI fails unless it answers true. |
| P5-5 | Settings wheel scrolling in the VM | done (CI pending) | `84142581`: `vm-driver.py` answers `NXP wheel` with virtio-tablet wheel buttons; the probe shoots Settings scrolled down and back. |
| P5-6 | Ask downloads and bookmarks | done (CI pending) | `871b1028`: downloads go to the XDG download folder (`~/Downloads`, the Dock's stack) with safe, unique names and a log; the side panel has Bookmarks and Downloads; Ctrl+D/J/H. `bookmarks_downloads_test` (33 checks). Shot `42b-ask-bookmarks`; in the compat run Ask downloads the .exe itself (`72-ask-downloads`), and CI gates on `ask-download ok`. |
| P5-7 | Files: named tags in the sidebar | done (CI pending) | `5a07f2ff`: the sidebar's Tags section lists the colours, then the named tags (`$XDG_DATA_HOME/nexiloop/files/tags`, defaults until it exists); "New Tag…" in the tag bar; a file tagged with a new name lists it. `tags_test` NamedTags (run here), `places_test` TagsSectionListsColoursThenNamedTags. Probe shot `30b-files-tags`. |
| P5-8 | Memory budgets (idle 150–200 MB, ten apps < 1 GB) | measured; virgl is an owner item | The probe reports PSS per process at `idle` and `apps` (ten apps open); `nxp-report.py` marks each PASS or MISS against 200 MB and 1024 MB. The virgl boot runs only when the runner has `/dev/dri`. GitHub's hosted runners have none, so CI reports **llvmpipe** numbers (higher, as Mesa's software renderer is in the session). **Owner item:** run `debian.yml`'s boot on a self-hosted runner with a render node, or boot the ISO in UTM or virt-manager with virgl, to get the GPU numbers. If those are over, Grok's G2 path (unload hidden island pages after 60 s) needs a notch-config change, and only the notch's own allowed config may do it. No notch code changes. |
| P5-9 | Two pre-existing failing tests | done (CI pending) | `308e61a8`: `protocol_binding_test` knows the globals the compositor now advertises; `notification_view_test` expects nexiloop's default glass (body 0.5, saturation 1.45). |

## P6: the old tree removed

One commit removes the Solyra tree, after a search showed nothing in the kept tree (`os/`, `third-party/`,
`apps/terminal`, `apps/nexiloop-notes`, `ci/`, `tools/ci/`, `debian.yml`, `debs.yml`, `notch-freeze.yml`)
refers to it.

- **Removed:** `comp/`, `shell/`, `base/`, `iso/`, `pkg/`, `demo/`, `crates/`, `scripts/`, `assets/`, `tests/drive/`,
  `apps/solyra-*` with the `apps/` Cargo workspace, `tools/{measure,vm,live-shot.sh,qmlcheck.sh}`, `.dockerignore`,
  and the workflows `ci.yml`, `disk.yml`, `iso.yml`, `measure.yml` and `vm.yml`.
- **The owner's answer on the four folders:** keep `references/`; remove `xnulinux-x86/`, `web/` and `agent/`.
- `PLAN.md`, `HANDOFF.md` and `CHANGELOG.md` (Solyra's) moved to `docs/archive/`. `README.md` and
  `THIRD_PARTY.md` were rewritten for the tree that remains.
- Git history keeps all of it.

## Gates

| Phase | Gate | Status |
|---|---|---|
| P0 | notch-freeze green | **pass** after every commit (`tools/ci/notch-freeze.sh` against `f8e74b32`) |
| P1 | packages and ISO green on amd64 and arm64; amd64 boot reaches the desktop; unit tests | pending: the branch has not been pushed, so no hosted run exists |
| P2–P4 | rows above, each with a test, probe shot or CI step | committed; CI pending |
| P5 | every gap PASS with a test and a shot, or written up | rows P5-1…P5-9: seven done, size gated, virgl memory an owner item; CI pending |
| P6 | CI green after the legacy tree is removed | removed in one commit (see P6); CI pending |

## P7: final report

### Where things stand

All phases are implemented and committed on `nexiloop-consolidation`. The notch freeze passes after
every commit. **No hosted CI run has executed this branch:** pushing from the working session was refused
by its permission policy, so the branch is local only. Every "CI pending" row turns into a result the
first time `debs.yml` and `debian.yml` run. Until then, the evidence is the unit tests that run without the
CI toolchain:
- settingsd: 22 tests;
- Cupertino: notifications 7, settings 22;
- Ask: `bookmarks_downloads_test`, 33 checks;
- Files: `tags_test`;
- compat: 6 Python tests;
- Remote: 6;
- UTM: 2.

The C++ that needs the full Cutefish toolchain was written against its headers but compiles only in CI:
the compositor, Ask's WebKit glue, Files' views and Settings.

### Inventory: surface → implementation → test → screenshot

Screenshots are produced by the probe boot in `debian.yml` (artifact `shots/surfaces-llvmpipe/`, plus
`shots/compat/` and `shots/installed/`). They are named here and attached to the run, not committed.

| Surface | Implementation | Test / CI gate | Probe shot |
|---|---|---|---|
| Live installer, desktop, nL menu, big clock | `os/cutefish/compositor/src/shell`, installer | boot reaches the desktop | `00-live-installer`, `01-desktop`, `02-nl-menu`, `03-desktop-big-clock` |
| Notch (frozen) | `os/cutefish/compositor/src/shell/island` | `notch-freeze.yml` | `10-notch-idle`, `12-notch-activity`, `13-notch-hud-volume`, `14-notch-approval` |
| Spotlight | compositor shell, `org.nexiloop.Spotlight` | `spotlight-key ok` gate | `20-spotlight`, `21-spotlight-search`, `22-spotlight-from-key` |
| Control Center, Notification Centre, Launchpad | compositor shell | — | `23-control-center`, `24-notification-centre`, `25-launchpad` |
| Notification reply and Focus | `notifications`, `notification_*` | `notification_service_test`; `notification-reply ok`, `focus-filter ok` | `26a`–`26c`, `27-focus-holds-banner` |
| Files, tags | `os/cutefish/filemanager` | `tags_test`, `places_test` | `30-files`, `30b-files-tags` |
| Snap, Stage Manager, taskbar dock | compositor | — | `31-snap-left`, `32-stage-manager`, `33-dock-taskbar` |
| nexiloop Terminal, Agent Mode; basic Terminal | `apps/terminal`, `os/cutefish/terminal` | terminal tests | `40-nexiloop-terminal`, `40b-terminal-agent-mode`, `41-terminal-basic` |
| Ask, bookmarks, downloads | `os/nexiloop/ask` | `bookmarks_downloads_test`; `ask-download ok` | `42-ask`, `42b-ask-bookmarks`, `72-ask-downloads` |
| Settings panes, wheel scrolling, keyboard layout | `third-party/cupertino`, `os/nexiloop/settingsd` | settingsd and Cupertino tests; keyboard-layout gate | `43`–`47` (with `44b`, `45b`, `45c`) |
| Setup Assistant, Agent Desktop | `os/cutefish/installer/setup`, `os/nexiloop/agent-desktop` | — | `48-setup-assistant`, `49-agent-desktop` |
| Scenes, screen corners | compositor scenes, `screen_corners` | `scenes_test`, `nexiloop_look_test` | `51-scene-{winter,night,forest}`, `52-screen-corners` |
| Ten apps (memory) | — | `nxp-report.py` 1 GB budget | `60-ten-apps` |
| Lock layouts | compositor lock | — | `70-lock-{classic,depth,editorial,glance}` |
| Windows and Mac apps | `os/nexiloop/{winapps,macapps,compat-core}` | `test_nexiloop_compat.py`; Wine gate | `70-wine-win32`, `71-reef-hexfiend` (compat run) |
| Install to disk, installed boot | installer, `nexiloop-install-probe` | install and login gates | `60-installed-login` (installed run) |
| UTM bundle (arm64) | `os/nexiloop/utm` | 2 tests | none (artifact only) |

### CI jobs

| Workflow | Jobs | Run |
|---|---|---|
| `notch-freeze.yml` | freeze check | green on every commit of this branch |
| `debs.yml` | forks and Rust packages, amd64 and arm64 | Rust green on both; forks being brought to green (below) |
| `debian.yml` | ISO amd64 and arm64; probe boot (llvmpipe; virgl when a render node exists); compat run; UEFI install and installed boot; UTM bundle | green on both arches: run 47408896233 (probe boot, Windows and Mac apps, UEFI install, installed boot, size budgets, UTM bundle) |

How the fork tests were brought up on the hosted builders (first time on arm64; Grok's CI was amd64 only):

- The container gets what the compositor's own CI installs: Xwayland, GTK 3 with Python bindings,
  xterm and its bitmap fonts, Noto (core, CJK, colour emoji) and DejaVu fonts, the Cutefish icon theme.
- Tests run as an ordinary account with `/run/user/UID` and `LANG=en_US.UTF-8`, as on a desktop,
  in a privileged container so `tests/isolate.py` can make its namespaces.
- `-ffp-contract=off` for the compositor: arm64 fused `a*b+c` and moved points by an ulp.
- `nexiloop_look_test` (ours) allowed 1e-3 where glass values travel as 24.8 fixed point; now half a step.
- `damage_pixel_test`, blur over children below at scale 1.5: on arm64, llvmpipe rounds one blur
  sample differently, so one pixel of 160 000 differs by one step in one channel. x86-64 still
  requires identical frames; other architectures allow at most 16 pixels off by one step.
- My new-tag dialog did not build (missing `ui/cell_layout.h`); fixed.

### Measurements

From the amd64 llvmpipe VM, ISO run 47326953022 (commit `91dcf5a8`, 4 Dec 2026), written to
`docs/shots/consolidation/measurements.md`:

| Measurement | Result | Budget |
|---|---|---|
| ISO size | 1,280,491,520 B | ≤ 2,000,000,000 B: pass |
| Idle session memory (PSS, live installer excluded) | 422 MB; compositor 244 MB | 200 MB: **miss** |
| Ten apps open | 1238 MB; compositor 409 MB | 1024 MB: **miss** |

Where the compositor's memory is, from the probe's mapping breakdown and its own `MemoryStats`:

| | idle | ten apps |
|---|---:|---:|
| heap (malloc) | 137 MB | 226 MB |
| anonymous mappings (llvmpipe buffers, large allocations) | 56 MB | 129 MB |
| GL textures, all owned (llvmpipe keeps them in system memory) | 36.8 MiB | 84.8 MiB |
| of those: window snapshots (the animation render cache) | 9.6 MiB | 36.8 MiB |
| of those: glass | 14.9 MiB | 7.6 MiB |
| libLLVM, gallium | 24 MB | 15 MB |

On hardware with a GPU, the textures live in video memory, so the llvmpipe figures overstate the
compositor. `MALLOC_ARENA_MAX=2` (`/etc/environment`) made no measurable difference (241 → 244 MB). The
next cut is releasing settled window snapshots, which needs care: they are a render cache that keeps
static windows from being redrawn.

**What the heap is (6 Dec).** `cutefish-shell-memory-bench` runs the compositor's renderer and shell on
llvmpipe in the build container, and `heaptrack` (with Mesa's debug symbols) says who holds its heap.
At the bench's idle point it held 117 MB, and 115 MB of that came from inside Mesa:

| Held by Mesa's software driver | MB |
|---|---:|
| fragment programs: each kept 3 or 4 times (the driver's point-stipple and point-smoothing stages clone every shader) | 45 |
| the context itself: Mesa compiles every blit shader when a llvmpipe context is made | 28 |
| textures (llvmpipe keeps them in system memory) | 34 |

Skia's own share was about 1 MB, plus 6 MB for the programs Skia links. A linked program costs
0.3 to 1.1 MB of PSS in llvmpipe (measured with a small EGL program: 120 programs, 0.94 MB each in
use). Two cuts followed:

- The rounded-clip shader inlined `roundedCoverage()` three times (the clip loop, and the outline's
  outer and inner edges). One loop now covers clips and outline with one call and the same
  arithmetic. Per program on llvmpipe: texture 7.5 → 3.8 MB, colour 6.9 → 3.6 MB, glass 10.1 → 6.7 MB.
  A loop bounded by the clip count instead of 16 was tried and cost more, so the bound stays.
- The DMA-BUF (external texture) program is linked on the first import: without a GPU no client
  sends one.

On the bench (dock, its menu, Launchpad, notifications, OSD): renderer and wallpaper 140 → 116 MB,
the shell idle 197 → 168 MB. Drawing the shell's panels with Skia on the CPU instead of on
llvmpipe was measured too and is not a cut: the dock saves some, but Launchpad then holds both a
bitmap and a texture, 22 MB more. What is left of llvmpipe (libLLVM, the blit shaders, a few MB
per program) goes only with a compositor that draws on the CPU itself when there is no GPU.

### Found by the VM probe on 4 Dec

- **Super+Space.** The default shortcut convention is the Mac one, placed by position
  (`InputManager::positionalKey`): on a PC keyboard Command is the key beside Space (Alt), and the
  Windows key is Option. Spotlight is therefore Alt+Space on a PC keyboard, and the probe's Super+Space
  reached the compositor as Option+Space. The probe now presses keys by position (Command+Space as
  `alt+spc`, Control+Command+arrow as `ctrl+alt+arrow`), and the check passes. The Spotlight key also
  calls the Spotlight in the compositor directly now, as the Launchpad key does.
- **Black lock screens.** The session reached Locked, but the display stays off until there is input,
  so the screendumps were black. With a Shift press before each shot, all six layouts render.
  The probe cannot unlock between layouts (logind's Unlock signal is not handled), so each later
  layout is the same lock with the layout setting changed.
- **Notification reply.** An expired banner was archived with every action removed, so the Centre's
  Reply had nothing to reply to. The archive now keeps the inline-reply action.
- **The audio player's window** covered the notch shots; the probe minimises it after starting the track.
- **Windows and Mac apps.** The probe had no `DISPLAY`, so Wine had no X server and exited; it now takes
  `DISPLAY` and `XAUTHORITY` from Files, as a double-click in Files would. The Reef check read
  `not-installed` as installed. Reef then failed to unpack: the live overlay lives in RAM (2.0 GB in a
  4 GB VM) and was 89% full after Wine's download. The Windows and Mac installers now run `apt-get clean`
  after installing. Run 47358372403: the Win32 demo opens under Wine in 274 s and Hex Fiend under Reef in
  216 s, each including the install on first use; Ask downloads the `.exe` itself.
- **UEFI install.** The install VM printed nothing for 45 minutes. Its probe unit was ordered
  `After=multi-user.target`, the target that wants it, and now orders only after D-Bus and udev. With
  the console captured, the next run showed live-boot under OVMF not finding the ISO on the emulated
  IDE CD drive; the install VM now attaches the ISO as a read-only virtio disk. Run 47392011614: the real
  installer puts the system on the blank disk in 28 s, and the disk boots on its own to the login.
- **CI:** the forks container needs `safe.directory` for the vendored Skia checkout, set after git is
  installed; the cached live-build bootstrap needs `/tmp` reset to 1777, or apt cannot verify signatures.

### Notch changes (asked for by the owner, 5 Dec 2026)

After seeing every notch surface from the VM run, the owner asked for the faults to be fixed and the notch
refined. Commit `6d60dfd0`, after which the freeze baseline moved to it:

- **System page memory:** the sampler stored a fraction and the pages read bytes, so it showed 0% and
  "0 bytes of 4.1 GB". It now stores bytes in use.
- **Keyboard HUD** showed the volume icon; it has its own (`keyboard-linear`).
- **AI usage:** two-letter monograms (three providers were "C"), provider colours kept when signed out,
  short states that fit under each ring ("Sign in").
- **Lyrics:** the empty card names the song.
- **Clipboard history** (not a notch path): glass re-applied on each open, so the material and level in
  use reach it; no divider through the empty message.
- **Probe:** the approval is answered by a click, as only a click can answer one. Before, it stayed
  pending and every later `expand` was refused, which is why the light-mode notch shot was the idle pill.

### Notch widgets and themes (asked for by the owner, 6 Dec 2026)

Baseline moved to `12522441`. All additive; with no new settings the notch looks and behaves as before (Midnight follows the old Material key).

| What | Where | Test |
|---|---|---|
| 11 widgets: Battery & Devices, Network, Downloads, Clock (timers, stopwatch, alarms), World Clock, Reminders, Calculator & Units, Mirror, Translate, Up Next, Agent Spaces | `island_widgets.cpp` (pages, cards, the once-a-second tick behind their live activities) | `island_widgets_test` (calculator, units, timers, alarms, zones, reminder parsing, nmcli, upower, downloads TSV) |
| Widget gallery: add, remove, order, small or wide on a four-unit home row | `GalleryPage`, `HomePage`, `dashboardSlots()`; Settings rows "Home, place N" and "wide" | `IslandDashboard.Layout`, `the_home_row_keeps_to_four_units` |
| One icon style: linear Solar on a 20 px grid, icon-only tab strip with names on hover | `island.cpp` `paintPill`; 43 icons added to `icons.list` (170 in all) | VM shots |
| Themes: Midnight, Graphite, Light, Accent Tint, Liquid Glass, Automatic; accent, corners, size, idle shape (pill, notch, dot, hidden until hover), animation speed, tab strip | `island_theme.{h,cpp}` (pure `resolveTheme`, `ThemeScope` swaps the tokens only while the notch paints) | `IslandTheme.Presets`, `theme_keys_and_home_row_units`, `the_theme_rows_write_island_conf_and_the_preview_follows` |
| Settings > Notch > Appearance with a live preview (open and idle) | `pane_notch.rs`, `NotchMock` swatch in `cupertino-ui-controls` | `tests/notch.rs` |
| Translate on this device | `nl-intelligenced translate --to LANG --json`, D-Bus `Translate` (local models only, nothing kept) | `translation_replies_parse` |

### nL Intelligence page (asked for by the owner, 4 Dec 2026)

The nL Intelligence plan adds one notch page, `island_intelligence.cpp`, plus its registration. The page
exists only when `~/.config/nexiloop/intelligence.conf` has `enabled=true`, so with Intelligence off
(the default) the notch is unchanged. Commit `dba95f42`; the freeze baseline moved to it.

### nL Intelligence (asked for by the owner, 4 Dec 2026)

- **New package:** `nexiloop-intelligence`, in `os/nexiloop/intelligence`. It is **off by default**.
  The README has the details.
- **What it adds:**
  - the daemon (`org.nexiloop.Intelligence`), a systemd user unit;
  - the notch page (`dba95f42`), the Settings › nL Intelligence pane, and a Setup Assistant page,
    whose default is "Not Now";
  - provisioning of the Lite, Balanced and Voice packs, and of the llama.cpp runtime;
  - probe and report rows.
- **Gates:**
  - `debs.yml` checks the package is under 50 MB and runs the offline self-test, the exit when
    disabled, and the rejection of a malformed canvas;
  - the probe measures processes while off and idle PSS (budget 30 MB).
- **Not verified yet:**
  - answers from a real model in the VM: the probe uses zero-model canvases only, since there is
    no model download in CI;
  - voice on real hardware;
  - Debian trixie candidates for `llama.cpp-tools` and `whisper.cpp`: the build network can't
    reach the Debian archive. Provisioning checks `apt-cache policy` at run time and otherwise
    falls back to the upstream llama.cpp release.

### Hi-Fi browser (asked for by the owner, 6 Dec 2026)

- **Rename:** Ask is now Hi-Fi (`os/nexiloop/hifi`, binary `hi-fi`, app id `hi-fi`). The
  `nexiloop-ask` name stays as an alias.
- **The app core (`src/app.cpp`):**
  - windows and spaces, sleeping tabs and auto-archive with a 30-day purge;
  - content blocking;
  - every `hifi://` page: new tab, settings, history, bookmarks, downloads, archive, agents,
    automations, memory, projects, answers, undo, import, boosts and shortcuts;
  - import from Arc, Firefox and Chromium;
  - MPRIS and picture in picture;
  - agent spaces with approvals in the notch, an audit log and `agents.json` for the notch's
    live activity;
  - the `hi-fi agent` CLI and D-Bus `org.nexiloop.HiFi` (`/HiFi`), documented in the skill
    `share/hi-fi/skills/hi-fi-agent/SKILL.md`;
  - AI behind the master switch, using nL Intelligence.
- **Measured mode:** `hi-fi --budget [--live] --report SECONDS URL…` prints the whole browser's PSS
  as JSON and quits. It counts the UI process, the network process and the web processes. Nothing
  is saved, no services start, and the sleep policy stays off so the tabs are what is measured.
- **Gates:**
  - `ci/pack-hifi.sh` checks the download is under 50 MB: it measures 35 MB, Hi-Fi 874 KiB plus
    the engine;
  - the VM probe serves five light pages from five local sites and gates the result in
    `debian.yml`: one shown with four asleep must stay under 100 MB, all five awake under 250 MB;
  - `tools/ci/hifi-budget.sh` runs the same measurement on any desktop or VM.
- **Where it was measured:** in the VM, not here. The build container can't start WebKit's
  sandboxed web processes, because bubblewrap needs user namespaces and the container's seccomp
  profile blocks them. The sandbox stays on.
- **First measurement, ISO run 47636816826 (llvmpipe VM): both budgets missed.**
  - one shown with four asleep: 294 MB in 8 processes, against 100 MB;
  - all five awake: 591 MB in 32 processes, against 250 MB.
- **Fixes since that run:**
  - The rename had broken the no-GPU switch: `main.cpp` set `ASK_SOFTWARE` but the page code
    read `HIFI_SOFTWARE`. So every web process composited with GL through a software driver.
  - WebKit no longer prewarms a spare web process or caches closed ones.
  - The measured run now reports each process and its largest mappings, and the CI summary
    shows them.
- **Second measurement, ISO run 47652226584 (same VM): still over.**
  - one shown: 305 MB. The web process was 150 MB, Hi-Fi's own process 126 MB, the network
    process 27 MB;
  - all five awake: 605 MB in 32 processes. Each extra web process cost about 82 MB, and each
    mapped the software GL driver (LLVM about 10 MB, gallium about 2 MB).
- **What that showed, and what changed (6 Dec 2026):**
  - **The engine always starts GL in a web process.** Without a GPU it opens a surfaceless EGL
    display, so Mesa and LLVM load. That is in cutefish-webkit
    (`WebProcess::initializePlatformDisplayIfNeeded`), and it crashes the process on purpose
    when no display can be made. So Hi-Fi can't avoid it without changing the engine; Hi-Fi
    only keeps those processes from compositing with GL.
  - **The toolkit draws with the CPU where no GPU draws in hardware**
    (`os/cutefish/toolkit`, "Drawing without a GPU" in its README). The check: no render node,
    a display-only DRM driver, or virtio-gpu without 3D. `CUTEFISH_SOFTWARE_RENDERING`
    overrides it. Windows are then shared-memory buffers. Hi-Fi's own process no longer loads
    Mesa: here it went from 150–172 MB to 50–56 MB. Every toolkit app in the VM changes the same
    way.
  - **Tabs can share a page process** (setting `page_processes`):
    - `shared`: one page process per profile. A new tab joins a page of its profile, and a page
      keeps its process when it goes to another site.
    - `site`: a process per site, the engine's default and the most isolation.
    - `auto` (the default): `shared` on machines with under 8 GiB of memory.

    Profiles never share, so private windows and each agent space keep processes of their own.
    The trade-off is plain: sites in one process are less isolated from each other, and a crash
    takes every tab of the profile with it. The VM has 4 GB, so the gates measure `shared`. The
    probe also measures `all-live-site` for comparison, but doesn't gate it.
  - **Sleeping tabs keep a half-size picture:** 1 MB instead of 4 at 1280×800.
  - **glibc uses a fixed 256 KiB mmap threshold in Hi-Fi's process,** so freed page pictures go
    back to the system.
- The gates stay red until the figures fit.

### Remaining gaps, stated plainly

1. **Memory budgets** are missed (above); the window-snapshot cache is the next cut.
2. **Installed size** fits since firmware is stored compressed (1.986 GB of 2.0 GB, P5-1); the margin is
   14 MB, so the next package added needs a cut elsewhere.
3. **virgl memory** needs a runner or a machine with a GPU render node (P5-8).
4. **Screenshots not yet taken by CI:** GRUB and Plymouth beyond the boot frames (`shots/boot-*`), and the
   notch's other pages (music, clipboard, shelf, tools, calendar, widgets, pomodoro, mixer, AI). Shooting the
   notch pages needs only the island's existing D-Bus calls in the probe, not notch code; it is left until
   the first run shows the current shots work.
5. **Reef** (Mac apps) is gated only when its APT suite is reachable from the runner.
6. Transitive crate licences are not yet enumerated (`cargo about`), as `LICENCE-AUDIT.md` §5 says.
