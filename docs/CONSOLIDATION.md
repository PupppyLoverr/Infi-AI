# nexiloopOS consolidation: progress and report

Branch: `grok-consolidation-of-branches-rewrite` (https://github.com/PupppyLoverr/Infi-AI/tree/grok-consolidation-of-branches-rewrite)
Plan: [`docs/MASTERPLAN-CONSOLIDATION.md`](MASTERPLAN-CONSOLIDATION.md). Product spec: [`docs/MASTERPLAN-DEBIAN-CUTEFISH.md`](MASTERPLAN-DEBIAN-CUTEFISH.md).

## Overrides from the owner (these win over the plan)

1. **Branch:** all work is on `grok-consolidation-of-branches-rewrite`, cut from `grok-master-rewrite` at `5edf713b`. The plan's `nexiloop-consolidation` means this branch. Nothing is force-pushed.
2. **Base:** `grok-master-rewrite` at `5edf713b` (it contains `f8e74b32` plus the 4 Dec notch and window-lights rounds). `grok-master-rewrite` is never changed.
3. **Notch-freeze baseline:** `5edf713b`, so today's notch upgrades are frozen in. Paths: `ci/freeze/notch-paths.txt`; check: `ci/freeze/notch-freeze.sh`.
4. **Every other branch is read-only** (main, claude, devin, cursor, capy, antigravity). Code arrives only by `git show`, cherry-pick or hand port.
5. **All work on one box**, no cloud agents. The owner's live VM is never touched.
6. **P6:** `xnulinux-x86/`, `web/`, `agent/` and `references/` stayed in place pending the owner's decision; the owner then chose to remove the first three and keep `references/` (see P6 below).
7. **House rules:** no model names or emails in commit messages; no Apple, Microsoft or pearOS assets; no phone notifications.

## Progress log

Times are Melbourne (AEDT, UTC+11).

- **P0** (4 Dec 2026): branch cut from `5edf713b`; plan, product masterplan and this file committed; `notch-freeze` workflow added.
- **P1** (4 Dec 2026, [`457d8078`](https://github.com/PupppyLoverr/Infi-AI/commit/457d8078e)): hosted CI. `debs.yml` builds and tests the C++ forks (toolkit, compositor, Files, installer, Ask) and the Rust packages on amd64 and arm64 in `debian:trixie`; `debian.yml` builds the live ISO from those artifacts (our packages pinned over stock Cutefish, list in `os/nexiloop/iso/ours/built.list`) and boots it under KVM, running the frozen notch/lock scenarios plus the new surface scenarios and the boot probe. CI-only hooks are inert unless the kernel line carries `nexiloop.ci` / `nexiloop.probe`.
  - Known upstream test failures that CI skips, all in subtrees we do not change: Files `FileOperationsDaemonTest.*` and `*.NamesSortNumerically` (need a real session bus with the daemon and a locale collation the container lacks); compositor `protocol_binding_test` and `notification_view_test` were expected failures until P5 fixed them.
- **P2** (4 Dec 2026): Debian/Cutefish correctness.
  - B1 [`07d98a39`](https://github.com/PupppyLoverr/Infi-AI/commit/07d98a399): nested `ScopedConfigure` restores the outer state; new `shell_surface_nested_configure_test` passes.
  - B2 [`50be2a53`](https://github.com/PupppyLoverr/Infi-AI/commit/50be2a537): image gets `trixie-security` and an upgrade at build time.
  - J7 + B4 [`e59e6298`](https://github.com/PupppyLoverr/Infi-AI/commit/e59e62987): `ext-background-effect-v1` global in the compositor (J's protocol files, A's registration).
  - B6 [`fe8b14ec`](https://github.com/PupppyLoverr/Infi-AI/commit/fe8b14ecc): settingsd is a systemd user service, D-Bus activated for `org.cupertino.{Session1,NotificationCenter1,Displays1}`; `nexiloop-compat-scan.service` runs new `macapps scan` / `winapps scan` subcommands at login.
  - J12 + B7 [`48a5f192`](https://github.com/PupppyLoverr/Infi-AI/commit/48a5f1924): settingsd writes the Cutefish keys the shell really reads (`services.conf [MenuBar] ShowWiFi/ShowBattery/ShowSound/ShowBluetooth`, dock, appearance); A's old `ShowWifi` key in shell.conf never reached the compositor.
  - J13 [`c4b76b5e`](https://github.com/PupppyLoverr/Infi-AI/commit/c4b76b5ee): installer strings say nexiloopOS (`brand.h`); new `nexiloop-installer` package diverts the stock installer binaries so the change ships.
  - D1 skipped: its fix is in the old Rust `shell/panel/src/dock.rs`, which A no longer has.
  - P2 CI: forks build against our staged toolkit ([`8d0ee3ee`](https://github.com/PupppyLoverr/Infi-AI/commit/8d0ee3ee5); stock headers broke the compositor), package roots 0755 ([`8c35763d`](https://github.com/PupppyLoverr/Infi-AI/commit/8c35763da)), build deps from our debian/control files ([`5d5a652e`](https://github.com/PupppyLoverr/Infi-AI/commit/5d5a652eb)).
- **P3** (4 Dec 2026): feature ports.
  - J8 + J16 [`74a9d1ce`](https://github.com/PupppyLoverr/Infi-AI/commit/74a9d1ce7): `[Appearance] Rim/Vibrancy/Specular` (0..1) and `[MenuBar] Logo=nexiloop|avatar` in shell.conf, read live by `liquid_glass`; at the defaults the look is exactly the audited tokens (saturation 1.45, rim and specular unchanged). settingsd keys `glass_rim/glass_vibrancy/glass_specular/logo`, computer-use look schema entries, `nexiloop_look_test` (4 cases).
  - J11 + D2 [`2615624a`](https://github.com/PupppyLoverr/Infi-AI/commit/2615624a0): computer-use tools `island_post/island_clear` (the notch's existing D-Bus API, no notch code touched) and `agent_desktop_start/status/stop/run/screenshot/read_file/write_file`, file access confined to the Agent Desktop home (lexical and symlink checks, 1 MiB cap); `nexiloop-agent-desktop.mcp.json`; the fork now ships as the diverting `nexiloop-computer-use` package (27 cargo tests).
  - J10 [`a033dfd8`](https://github.com/PupppyLoverr/Infi-AI/commit/a033dfd86): Terminal Agent Mode (agent CLI runner with cancel, chat view), with generic model names; A's one-start session handling kept (19 tests).
  - J9 [`980f8f19`](https://github.com/PupppyLoverr/Infi-AI/commit/980f8f190): nexiloop Notes packaged (`apps/nexiloop-notes/debian`, depends on `mesa-vulkan-drivers`), carried in the image under `/usr/share/nexiloop/optional/` but not installed; offered by Setup Assistant (Optional Components) and a Launchpad item that installs it through the setup helper.
  - Rounded screen corners [`6ad8bfa7`](https://github.com/PupppyLoverr/Infi-AI/commit/6ad8bfa71): 14 px, a Panel-role overlay with an empty input region, `Appearance/ScreenCorners`, default off.
  - H7 [`568663b4`](https://github.com/PupppyLoverr/Infi-AI/commit/568663b4c): forest scene in A's scene format, in `scenes_test`.
- **P4** (4 Dec 2026): devices and compatibility.
  - H2 [`0910e74e`](https://github.com/PupppyLoverr/Infi-AI/commit/0910e74e0): Remote PWA as an optional package. Security review: binds 127.0.0.1 by default; `--lan` only binds private/link-local addresses; every `/api` and `/websockify` request needs the pairing token (`~/.config/nexiloop/remote-token`, 0600, constant-time compare); the user service is not enabled. 4 tests.
  - H1 [`c946d0a5`](https://github.com/PupppyLoverr/Infi-AI/commit/c946d0a5d) + H3 [`409ba8e7`](https://github.com/PupppyLoverr/Infi-AI/commit/409ba8e73): UTM bundle artifact for arm64; CI install job drives the real `org.cutefish.Installer` service over D-Bus on a UEFI (OVMF) disk, measures the installed size from the disk, boots the installed system and screenshots it.
  - H4 + J15 [`f1efe34c`](https://github.com/PupppyLoverr/Infi-AI/commit/f1efe34c9), [`23d5a500`](https://github.com/PupppyLoverr/Infi-AI/commit/23d5a500e), [`c86c66e8`](https://github.com/PupppyLoverr/Infi-AI/commit/c86c66e8d): compatibility workflow. Wine 10 on Xvfb maps the Win32 fixture's window; the D3D11 sample builds with mingw-w64; `nexiloop-macapps` installs Reef from `download.cutefish.org/reef` (needs the main Cutefish suite for `cutefish-toolkit`), classifies the Hex Fiend 2.18.1 `.dmg` as "runs (reef)" and launches it in a headless Weston.
  - H5 [`ef7fb6b0`](https://github.com/PupppyLoverr/Infi-AI/commit/ef7fb6b0d), [`c40c6004`](https://github.com/PupppyLoverr/Infi-AI/commit/c40c6004e): `docs/LICENCE-AUDIT.md`. Found: original nexiloop code under `os/nexiloop/` has no licence header and the repository root `LICENSE` is an unrelated Apache-2.0 text, so an owner decision is needed.
  - H6 [`1b6e949f`](https://github.com/PupppyLoverr/Infi-AI/commit/1b6e949f5), [`a20c86c3`](https://github.com/PupppyLoverr/Infi-AI/commit/a20c86c32): `tests/test_nexiloop_compat.py` adapted to A's binaries (run in the compat job); settingsd pane-bridge test over every watched file, which found that the Control Center's `island.conf` `enabled`/`hud` keys sat in an unreachable match arm (fixed).
  - I1 + J14 [`3b45d5eb`](https://github.com/PupppyLoverr/Infi-AI/commit/3b45d5eb3): `docs/reference/DROPPY-NOTCH.md`; J's handoff and report in `docs/archive/`; `os/cutefish/UPSTREAM.md` rewritten from A's subtree import commits; `os/nexiloop/pins/cutefish-webkit`.
- **P5** (4 Dec 2026): gaps nobody finished.
  - Keyboard layouts [`85954e81`](https://github.com/PupppyLoverr/Infi-AI/commit/85954e81b): `keyboard.conf input_sources` sets `org.cutefish.Keyboard1.setLayout` (`fr(nodeadkeys)` becomes `fr-nodeadkeys`); bridge-test row `keyboard-layout`.
  - Pre-existing compositor failures [`79c0f400`](https://github.com/PupppyLoverr/Infi-AI/commit/79c0f4008): `protocol_binding_test` now knows the two blur globals; `notification_view_test` expected stale material values. No expected failures remain; the full compositor ctest (177 tests) passes locally.
  - CI fix [`d1d2d712`](https://github.com/PupppyLoverr/Infi-AI/commit/d1d2d712d): the compositor's tests run under `tests/isolate.py`, which needs user namespaces, so the forks container is privileged.
  - Files named tags [`8839d0b8`](https://github.com/PupppyLoverr/Infi-AI/commit/8839d0b8a): Work, Important, Project, Design, Family, Trips, Finance and any tag the user writes are in the sidebar and the Tags menu (`tags-tests`).
  - Ask [`a86ce734`](https://github.com/PupppyLoverr/Infi-AI/commit/a86ce7341): downloads (responses the page can't show) go to the XDG download folder with a unique safe name and a Downloads panel; bookmarks panel; `library_test` (21 checks).
  - Notifications [`1403b7d0`](https://github.com/PupppyLoverr/Infi-AI/commit/1403b7d06): an `inline-reply` notification gets a Reply field on its Notification Centre card (emits `NotificationReplied`); Focus allow-list `[Notifications] FocusAllowed` lets chosen apps through Do Not Disturb, set from settingsd `notifications.conf focus_allowed` over D-Bus `setFocusAllowed`. Two new view tests.
  - Spotlight key press and Settings wheel [`6cc3837a`](https://github.com/PupppyLoverr/Infi-AI/commit/6cc3837ae): `ci/vm/p5-scenarios.sh` drives Super+Space and wheel notches through QMP on virtio devices and passes a row only when the screen changes; also Ask download/bookmarks, Files tags and the Centre reply shots.
  - Installer fast mode [`bc3ce274`](https://github.com/PupppyLoverr/Infi-AI/commit/bc3ce2748): optional `live/rootfs.img.zst` (`NEXILOOP_FAST_IMAGE=1`); off by default because it adds about the squashfs's size to the ISO.
  - Cupertino tests [`cfc8c44a`](https://github.com/PupppyLoverr/Infi-AI/commit/cfc8c44af): its diagnostic-events tests need a process per test (they set the environment and install one emitter per process), so CI runs Cupertino under nextest as upstream does; the Chromium launcher cache now also compares file size, since a rewrite within the file system's time granularity was missed.
- **P6** (4 Dec 2026, [`a4f30454`](https://github.com/PupppyLoverr/Infi-AI/commit/a4f304545)): the Arch/Fedora-era tree is gone: `comp/`, `shell/`, `base/`, `iso/`, `pkg/`, `demo/`, `crates/`, the Solyra apps (`apps/solyra-*`, `apps/Cargo.toml`, `apps/Cargo.lock`), the workflows `ci.yml`, `disk.yml`, `iso.yml`, `measure.yml`, `vm.yml`, and the scripts only they used (`scripts/`, `tools/measure`, `tools/vm`, `tools/live-shot.sh`, `tools/qmlcheck.sh`, `tests/drive/`, `ci/compare-old-new.py`). Nothing kept referenced them. README rewritten for the Debian + Cutefish tree.
  - **Owner's decision on the ask-first folders (4 Dec 2026):** `xnulinux-x86/`, `web/` and `agent/` removed ([`5c7c4478`](https://github.com/PupppyLoverr/Infi-AI/commit/5c7c44782)); `references/` kept. Nothing in CI, packaging or the ISO referenced them (the `web/` paths in `os/cutefish/packaging/.github/` are that subtree's own `web/`, not the root one).
- **P5/P7 CI fixes** (4 Dec 2026, 19:16–22:58 AEDT): getting the boot and install gates to run end to end.
  - Forks CI green on both arches ([run 47299810726](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47299810726)): compositor test runtime packages [`9a5ad230`](https://github.com/PupppyLoverr/Infi-AI/commit/9a5ad230d), [`15c38ab1`](https://github.com/PupppyLoverr/Infi-AI/commit/15c38ab1a); no fused multiply-add on aarch64; three skipped cases written up as gaps [`298b10b0`](https://github.com/PupppyLoverr/Infi-AI/commit/298b10b0d), [`fdda383d`](https://github.com/PupppyLoverr/Infi-AI/commit/fdda383d1).
  - The VM driver held QEMU's only QMP socket, so every scenario screendump waited for hours; it now has its own socket [`3e883f7c`](https://github.com/PupppyLoverr/Infi-AI/commit/3e883f7c7). Scenario order and step timeout [`8c082547`](https://github.com/PupppyLoverr/Infi-AI/commit/8c0825477); ISO cache keeps only downloaded packages [`569841f3`](https://github.com/PupppyLoverr/Infi-AI/commit/569841f39); apt refresh for the UTM step [`4baae63b`](https://github.com/PupppyLoverr/Infi-AI/commit/4baae63b5).
  - The live kernel was 6.12.118 while the squashfs had 6.12.117 modules (live-build upgrades the chroot after making the squashfs), so 9p and ext4 never loaded: binary hook `0910-nexiloop-kernel-match` picks the kernel whose modules are in the image [`892b404b`](https://github.com/PupppyLoverr/Infi-AI/commit/892b404b2), [`04d26f2c`](https://github.com/PupppyLoverr/Infi-AI/commit/04d26f2c0), [`80971fcd`](https://github.com/PupppyLoverr/Infi-AI/commit/80971fcdf), [`de3239d2`](https://github.com/PupppyLoverr/Infi-AI/commit/de3239d22). 9p mount retries with a diagnostic [`e46f8ca8`](https://github.com/PupppyLoverr/Infi-AI/commit/e46f8ca83).
  - Install test: ISO as the first virtio disk (OVMF live-boot found no medium on the IDE CD), target `/dev/vdb` [`0e389ef8`](https://github.com/PupppyLoverr/Infi-AI/commit/0e389ef86); time zone as Area/Location [`734ab37f`](https://github.com/PupppyLoverr/Infi-AI/commit/734ab37f8).
  - B3 ported [`00214093`](https://github.com/PupppyLoverr/Infi-AI/commit/002140939). `gpu=virgl` dispatch input [`37c70d6b`](https://github.com/PupppyLoverr/Infi-AI/commit/37c70d6bb); virgl runs can reuse an earlier run's ISO and publish to `ci-virgl` [`91088708`](https://github.com/PupppyLoverr/Infi-AI/commit/910887083).
- **P7** (4 Dec 2026): final report below.

## Source branches, frozen (plan §1)

| ID | Agent | Branch | Tip | Starts from | What it really is |
|---|---|---|---|---|---|
| **A** | Grok Bot | [grok-master-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/grok-master-rewrite) | [`f8e74b32`](https://github.com/PupppyLoverr/Infi-AI/commit/f8e74b32) | `5d6a59b3` (antigravity/macos27-droppy-liquid-glass) from `3d2abf05` | Full fork: 22 Cutefish subtrees and the nexiloop layer. **Base.** |
| B | Devin | [devin-nexiloopOS-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/devin-nexiloopOS-rewrite) | [`55ab037c`](https://github.com/PupppyLoverr/Infi-AI/commit/55ab037c) | `47b099ca` | Scratch rewrite, old tree deleted. Last finished CI run failed (`c570d715`). |
| C | Devin | [reference/reused-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/reference/reused-debian-cutefish) | [`3bca47f3`](https://github.com/PupppyLoverr/Infi-AI/commit/3bca47f3) | `976a2e95` | H and J merged together, plus old Arch-era Devin commits. Latest run failed. |
| D | Cursor | [cursor-debian-cutefish-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/cursor-debian-cutefish-rewrite) | [`344a3717`](https://github.com/PupppyLoverr/Infi-AI/commit/344a3717) | Grok at `ed7fc99a` | Grok's early state plus 6 Cursor commits. |
| E | Cursor | [cursor/nexiloop-cua-isolated-e70f](https://github.com/PupppyLoverr/Infi-AI/tree/cursor/nexiloop-cua-isolated-e70f) | `344a3717` | — | **The same commit as D** |
| F | Cursor | [cursor/nexiloop-debian-cutefish-f1bb](https://github.com/PupppyLoverr/Infi-AI/tree/cursor/nexiloop-debian-cutefish-f1bb) | `36ec3e43` | — | D minus its last commit |
| G | Antigravity | [antigravity/nexiloop-debian-cutefish-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/antigravity/nexiloop-debian-cutefish-rewrite) | `ab1e6b6a` | — | Already inside J's history |
| H | Antigravity | [antigravity/nexiloop-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/antigravity/nexiloop-debian-cutefish) | [`46d7e3b6`](https://github.com/PupppyLoverr/Infi-AI/commit/46d7e3b6) | `976a2e95` | Earlier Steps 0–9 attempt, 20 commits. Green on 30 Nov. |
| I | Capy | [capy-rewrite](https://github.com/PupppyLoverr/Infi-AI/tree/capy-rewrite) | [`e685b441`](https://github.com/PupppyLoverr/Infi-AI/commit/e685b441) | `fd0fa813` (in J's history) | One unique commit: the Droppy notch spec |
| **J** | Claude | [nexiloop-debian-cutefish](https://github.com/PupppyLoverr/Infi-AI/tree/nexiloop-debian-cutefish) | [`4fe9ef1b`](https://github.com/PupppyLoverr/Infi-AI/commit/4fe9ef1b) | `976a2e95` | **The only branch with green hosted CI**: packages and ISO on amd64 + arm64, at `ab1e6b6a`. |

The first commit on the new branch writes this table into `docs/CONSOLIDATION.md`.

---

## Ledger (plan §3): what we take from each branch

### J: `nexiloop-debian-cutefish` (Claude). Infrastructure plus four features.

| # | Take | From (J paths) | Into A | Why (checked) |
|---|---|---|---|---|
| J1 | **Hosted CI workflows** | `.github/workflows/debs.yml`, `debian.yml` | Same paths, rewritten (§5, P1) | A has no Debian CI; its workflows are the old Arch ones with 0 runs |
| J2 | **VM driver and report** | `tools/ci/vm-driver.py`, `nxp-report.py`, `boot-time.py`, `measure_shot.py` | `tools/ci/` | Not in A |
| J3 | **Rust .deb builder** | `tools/ci/build-rust-debs.sh` | `tools/ci/`, retargeted to A's packages | Not in A |
| J4 | **Boot probe** | ISO `includes.chroot/usr/local/sbin/nexiloop-probe` and its `.service` | `os/nexiloop/iso/includes.chroot/…` | A's probes need a person or a box with a guest agent; this one reports over serial |
| J5 | **ISO A/B and package pin** | `skip.list` (names, ALL, ALL-BUT), `Pin: origin ""` priority 1001, `ours/built.list`, lz4 unless `NEXILOOP_RELEASE=1` | Merged into A's `os/nexiloop/iso/build.sh` | A has none of these |
| J6 | **Login fix** | 0900 hook: `LIBSEAT_BACKEND=logind`, mask `seatd` | `os/nexiloop/iso/hooks/0510-nexiloop-seat.hook.chroot` | **Only if** `seatd` is in A's `.packages` manifest. Not in A's ISO config today. **VERIFY in P1.** |
| J7 | **Standard blur protocol** | `protocols/ext-background-effect-v1.xml`, `src/wayland/protocols/background_effect.{h,cpp}`, `protocol_globals.cpp` registration | `os/cutefish/compositor/…` | A has it only in the old niri tree (`comp/`) |
| J8 | **Glass keys** | From `look.h`: Rim (0–1), Vibrancy, Specular, `[MenuBar] Logo=nexiloop\|avatar`, live reload | Added to A's `liquid_glass` and `nexiloop_config` as new `shell.conf` keys, plus a settingsd mapping, a computer-use schema entry and `nexiloop_look_test` | A has Material and GlassLevel only. **No second config file.** |
| J9 | **nexiloop Notes** (Rust + GPUI Markdown editor, 1,054 lines) | `apps/nexiloop-notes/**` | `apps/nexiloop-notes/` with a new `debian/` | No editor in A. Uses GPUI 0.2.2, which renders through Vulkan on Linux, and A removed `mesa-vulkan-drivers` from the image. So Notes is an **optional component**: Setup Assistant and Launchpad install it with `mesa-vulkan-drivers` on demand. |
| J10 | **Terminal Agent Mode** | `apps/terminal/src/agent_cli.rs` (369), `appearance.rs` (190), `ui/components/agent_mode.luau` (275); changes to `main.rs`, `session.rs`, `state.luau`, `tabs.luau`, `theme.luau`, `glass.json` | `apps/terminal` | A's terminal predates Agent Mode. **Keep A's `83f60f74`** (one start, separate state folders) and A's `debian/`. Merge `session.rs` by hand. |
| J11 | **Agent tools A lacks** | In `cutefish-computer-use/src/nexiloop.rs`: `island_post`, `island_clear` (over `org.nexiloop.Island`), `agent_desktop_start`, `_status`, `_stop` | `os/cutefish/computer-use/src/look.rs` or a new `agent.rs` | A only reaches the Agent Desktop by CLI and has no island-post tool. The notch itself is not touched; these only call its existing D-Bus API. |
| J12 | **Settings bridge mappings** | From `nexiloop-settingsd/src/cutefish.rs` and its 4 tests: dock (IconSize, Direction, Visibility, MagnifiedIconSize) and menu bar (ShowWiFi, ShowBattery, ShowSound, ShowBluetooth, BatteryPercentage) written to `~/.config/cutefish/shell.conf`; dark mode, accent and Reduce Transparency through `org.cutefish.Services` Appearance | `os/nexiloop/settingsd` | A's `conf.rs` writes only Cupertino and nexiloop files. **VERIFY** in A's `main.rs`; port only the missing keys. |
| J13 | **Installer name from os-release** | `cutefish-installer/src/brand.h` | `os/cutefish/installer/src/` | Port only if A hardcodes "nexiloopOS" or "Cutefish" (**VERIFY**: `grep -rn Cutefish installer/src`) |
| J14 | **Docs** | `docs/MASTERPLAN-DEBIAN-CUTEFISH.md`, `HANDOFF-NEXT-AGENT.md`, `REPORT-2026-11-30.md`, `os/cutefish/UPSTREAM.md` (licences), `os/nexiloop/pins/cutefish-webkit` | `docs/`, `docs/archive/`, `os/cutefish/UPSTREAM.md` (rewritten to A's subtree pins) | A has no masterplan or licence table |
| J15 | **Compatibility test fixtures** | `winapps/samples/{win32_demo.c,NexiloopWin32Demo.exe}`, `macapps/samples/NexiloopMacSample.app` | `os/nexiloop/{winapps,macapps}/tests/fixtures/` | For the CI compatibility smoke test |
| J16 | **Island and look tests** | `tests/shell/nexiloop_island_test.cpp`, `nexiloop_look_test.cpp` | Look test only (adapted to J8). The island test is **not** ported: it would test a different notch. | Notch freeze |

**Not taken from J, because A has a fuller version:**
- J's island, lock layouts, Downloads stack, Stage Manager and decoration scene;
- `desktop_extras` (widgets, corners, Stage Manager strip, Spotlight, snap flyout);
- `layouts.*`, Files columns and gallery, the Plymouth script, the greetings;
- `os/nexiloop/{setup,ask-browser}`, bash `nexiloop-winapps` / `nexiloop-macapps`;
- `cupertino-files` (the old Finder; Files is Cutefish Files);
- the `nexiloop-settingsd` and `nexiloop-vpointer` crates;
- `cutefish-sync.sh` (A uses subtrees);
- `ai-tools.yml` (Arch);
- `docs/consolidation/*` (moved to `docs/archive/`).

**One part of `desktop_extras` A lacks:** the 14 px rounded screen corners. Port them as a small A component, default **off**.

J's screenshots stay on J; `docs/CONSOLIDATION.md` links to them.

### H: `antigravity/nexiloop-debian-cutefish` (Antigravity, earlier)

| # | Take | From | Into A | Why |
|---|---|---|---|---|
| H1 | **UTM bundle** (iPhone/iPad demo in UTM SE) | `os/nexiloop/utm/build-utm-bundle.py` ([`63ca6af2`](https://github.com/PupppyLoverr/Infi-AI/commit/63ca6af2)) | `os/nexiloop/utm/`, plus an arm64 CI artifact | Not in A. The masterplan §9b lists the devices. |
| H2 | **nexiloop Remote PWA** | `os/nexiloop/remote/{nexiloop-remote-server,nexiloop-remote.service,www/index.html,manifest.json,sw.js}` | `os/nexiloop/remote/` as an optional package | Not in A. The phone-browser path. **Security review:** binds to localhost or LAN, requires a pairing token, never serves without one. |
| H3 | **UEFI install test in CI** | `nexiloop-debian.yml`: OVMF pflash disk install, then installed boot ([`cf3c6c0d`](https://github.com/PupppyLoverr/Infi-AI/commit/cf3c6c0d), [`3658e7b5`](https://github.com/PupppyLoverr/Infi-AI/commit/3658e7b5)), plus `install-to-disk.sh` | `debian.yml` job `install` | A tested this by hand only |
| H4 | **Wine CI track** | Wine on Xvfb :99 ([`5e273ef1`](https://github.com/PupppyLoverr/Infi-AI/commit/5e273ef1), [`5057d2e6`](https://github.com/PupppyLoverr/Infi-AI/commit/5057d2e6)) | `debian.yml` job `compat`, using fixture J15 | No hosted compatibility test exists |
| H5 | **Licence audit** | `docs/LICENCE-AUDIT.md` | `docs/` (updated for A's subtrees, Solar CC BY 4.0, Reef BSD-3/APSL, WPE) | Not in A |
| H6 | **Tests** | `tests/test_nexiloop_compat.py`, `settingsd/tests/pane_bridge_tests.rs` | Adapted to A's binaries | More test coverage |
| H7 | **Forest scene** | `branding/skins/forest/scene.json` | `os/nexiloop/scenes/forest/` (A's scene format, after `scenes_test` passes) | One more built-in scene |

**Not taken from H:** its compositor, toolkit material, island, Setup, Ask, packaging and branding. A's versions supersede them.

### B: `devin-nexiloopOS-rewrite` (Devin)

| # | Take | Commit | Checked against A | Action |
|---|---|---|---|---|
| B1 | **Crash fix for nested configure scopes** | [`e979a85c`](https://github.com/PupppyLoverr/Infi-AI/commit/e979a85c) | A's `wm/shell_surface.cpp:45` still has `assert(!m_scopedConfigure)` | **Port**, with a regression test |
| B2 | **Debian 13 security updates** | [`69337eac`](https://github.com/PupppyLoverr/Infi-AI/commit/69337eac) (`0105-debian-security` hook) | A has no trixie-security suite | **Port** to `os/nexiloop/iso/hooks/` |
| B3 | **No zram wait at boot** | [`7c4e620b`](https://github.com/PupppyLoverr/Infi-AI/commit/7c4e620b) | A's `desktop.list.chroot:42` still installs `systemd-zram-generator` | Port **only if** the boot log shows the zram wait (the probe checks for it) |
| B4 | **Background-effect protocol type fix** | [`dc7bce9c`](https://github.com/PupppyLoverr/Infi-AI/commit/dc7bce9c) | Applies to J7 | Merge into J7 |
| B5 | **Stage Manager re-entry guard** | [`96e34730`](https://github.com/PupppyLoverr/Infi-AI/commit/96e34730) | A's Stage Manager is different code | Re-implement **only if** a test re-entering refresh crashes A |
| B6 | **Settingsd as a user service** | `packaging/integration/`: `org.nexiloop.Settings.service` (D-Bus activation), `nexiloop-settingsd.service`, `nexiloop-compat-scan.service` | A starts settingsd from an autostart `.desktop` | **Port**: the systemd user unit and D-Bus activation replace the autostart, and the compat scan runs as a unit |
| B7 | **Settings in Cutefish's real files** | [`1f5138a6`](https://github.com/PupppyLoverr/Infi-AI/commit/1f5138a6) | The same aim as J12 | Done as part of J12 |
| B8 | **Live boot with systemd and local packages** | [`15d9c1ec`](https://github.com/PupppyLoverr/Infi-AI/commit/15d9c1ec), [`3aeb410f`](https://github.com/PupppyLoverr/Infi-AI/commit/3aeb410f) | A's ISO boots per Grok | Reference only; port if P1's boot fails the same way |
| B9 | **Greetings in splash images** | [`bd841008`](https://github.com/PupppyLoverr/Infi-AI/commit/bd841008) | A fixed its greetings differently (`f21d058d`) | Reference |

**Not taken from B:**
- its island window, Stage Manager and widgets;
- the separate `screenshot` app;
- the 34k vendored `cutefish-webkit` files (A uses the package);
- the `.pyc`-only `utm/` and `remote/` (H has the source);
- `nexiloop-scratch.yml`, `ci/build-cutefish.sh`.

Its screenshots and `REPORT-DEVIN-SCRATCH.md` are kept as links.

### D / E: Cursor (`344a3717`)

| # | Take | Commit / file | Action |
|---|---|---|---|
| D1 | **Dock tooltip crash on a narrow label** | [`44d5e218`](https://github.com/PupppyLoverr/Infi-AI/commit/44d5e218) | Cherry-pick **if** a narrow-label tooltip test fails on A |
| D2 | **MCP server entry for the isolated agent desktop** | `os/nexiloop/cua-isolated/nexiloop-cua-isolated.mcp.json`, `computer-use/src/isolated.rs` (path confinement under a root, `../` refused) | Ship an MCP manifest `nexiloop-agent-desktop.mcp.json` for A's Agent Desktop, and port the path-confinement checks into the J11 `agent_desktop_*` tools, with tests |
| D3 | **Shell and lock readback** | [`cb3199f1`](https://github.com/PupppyLoverr/Infi-AI/commit/cb3199f1), `ci/capture-surfaces.sh` | Use only if QMP screendump shows black lock frames in P1 |

**Not taken from D/E:** `settings-ui`, setup-helper and setup-assistant, `fastcopy_test`, and Cursor's island, Spotlight and snap code. A's versions supersede them, and the notch is frozen.

### I: `capy-rewrite`

- **I1:** take `docs/DROPPY-NOTCH.md` ([`e685b441`](https://github.com/PupppyLoverr/Infi-AI/commit/e685b441)) into `docs/reference/`, as design reference. A's notch is not changed to match it.

### C, F, G

Nothing taken:
- **C**'s Stage Manager and Spotlight-shortcut work is already in A; the rest is H, J, or Arch-era code.
- **F** is a subset of D.
- **G** is already inside J.

---

---

## P7: final report (4 Dec 2026)

Branch `grok-consolidation-of-branches-rewrite`, cut from `grok-master-rewrite` at `5edf713b`. Tip at the time of writing: the commit that adds this section (see the branch). Times are AEDT (UTC+11).

### Phases

| Phase | Commits |
|---|---|
| P0 branch, plan, ledger, notch freeze | [`ebd784de`](https://github.com/PupppyLoverr/Infi-AI/commit/ebd784de9) |
| P1 hosted CI | [`457d8078`](https://github.com/PupppyLoverr/Infi-AI/commit/457d8078e), [`5d5a652e`](https://github.com/PupppyLoverr/Infi-AI/commit/5d5a652eb), [`8c35763d`](https://github.com/PupppyLoverr/Infi-AI/commit/8c35763da), [`8d0ee3ee`](https://github.com/PupppyLoverr/Infi-AI/commit/8d0ee3ee5) |
| P2 Debian/Cutefish correctness | [`07d98a39`](https://github.com/PupppyLoverr/Infi-AI/commit/07d98a399) B1, [`50be2a53`](https://github.com/PupppyLoverr/Infi-AI/commit/50be2a537) B2, [`e59e6298`](https://github.com/PupppyLoverr/Infi-AI/commit/e59e62987) J7+B4, [`fe8b14ec`](https://github.com/PupppyLoverr/Infi-AI/commit/fe8b14ecc) B6, [`48a5f192`](https://github.com/PupppyLoverr/Infi-AI/commit/48a5f1924) J12+B7, [`c4b76b5e`](https://github.com/PupppyLoverr/Infi-AI/commit/c4b76b5ee) J13 |
| P3 feature ports | [`74a9d1ce`](https://github.com/PupppyLoverr/Infi-AI/commit/74a9d1ce7) J8+J16, [`2615624a`](https://github.com/PupppyLoverr/Infi-AI/commit/2615624a0) J11+D2, [`a033dfd8`](https://github.com/PupppyLoverr/Infi-AI/commit/a033dfd86) J10, [`980f8f19`](https://github.com/PupppyLoverr/Infi-AI/commit/980f8f190) J9, [`6ad8bfa7`](https://github.com/PupppyLoverr/Infi-AI/commit/6ad8bfa71) corners, [`568663b4`](https://github.com/PupppyLoverr/Infi-AI/commit/568663b4c) H7 |
| P4 devices and compatibility | [`0910e74e`](https://github.com/PupppyLoverr/Infi-AI/commit/0910e74e0) H2, [`c946d0a5`](https://github.com/PupppyLoverr/Infi-AI/commit/c946d0a5d) H1, [`409ba8e7`](https://github.com/PupppyLoverr/Infi-AI/commit/409ba8e73) H3, [`f1efe34c`](https://github.com/PupppyLoverr/Infi-AI/commit/f1efe34c9) H4+J15, [`ef7fb6b0`](https://github.com/PupppyLoverr/Infi-AI/commit/ef7fb6b0d) H5, [`1b6e949f`](https://github.com/PupppyLoverr/Infi-AI/commit/1b6e949f5) / [`a20c86c3`](https://github.com/PupppyLoverr/Infi-AI/commit/a20c86c32) H6, [`3b45d5eb`](https://github.com/PupppyLoverr/Infi-AI/commit/3b45d5eb3) I1+J14 |
| P5 unfinished gaps | [`85954e81`](https://github.com/PupppyLoverr/Infi-AI/commit/85954e81b), [`79c0f400`](https://github.com/PupppyLoverr/Infi-AI/commit/79c0f4008), [`8839d0b8`](https://github.com/PupppyLoverr/Infi-AI/commit/8839d0b8a), [`a86ce734`](https://github.com/PupppyLoverr/Infi-AI/commit/a86ce7341), [`1403b7d0`](https://github.com/PupppyLoverr/Infi-AI/commit/1403b7d06), [`6cc3837a`](https://github.com/PupppyLoverr/Infi-AI/commit/6cc3837ae), [`bc3ce274`](https://github.com/PupppyLoverr/Infi-AI/commit/bc3ce2748), [`cfc8c44a`](https://github.com/PupppyLoverr/Infi-AI/commit/cfc8c44af) |
| P6 old tree removed | [`a4f30454`](https://github.com/PupppyLoverr/Infi-AI/commit/a4f304545), [`ac2a1ada`](https://github.com/PupppyLoverr/Infi-AI/commit/ac2a1ada7), [`5c7c4478`](https://github.com/PupppyLoverr/Infi-AI/commit/5c7c44782) (owner's decision: `xnulinux-x86/`, `web/`, `agent/` removed; `references/` kept) |
| P7 CI gates, measurements, report | [`9a5ad230`](https://github.com/PupppyLoverr/Infi-AI/commit/9a5ad230d) … [`91088708`](https://github.com/PupppyLoverr/Infi-AI/commit/910887083) (see the log above), and this commit |

### CI

| Workflow | Run | Result |
|---|---|---|
| Packages (forks + Rust, amd64 + arm64) | [47299810726](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47299810726) at `fdda383d` | green |
| Compatibility (Wine, Reef + Hex Fiend) | [47298002412](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47298002412) at `8c082547` | green |
| Notch freeze | [47326978638](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978638) at `de3239d2` | green |
| ISO amd64 + arm64 | [47326978709](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978709) at `de3239d2` | green (both arches) |
| UEFI install + installed boot | [job 145024389625](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978709/job/145024389625) | **PASS** |
| Boot and scenarios (llvmpipe) | [job 145024389666](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978709/job/145024389666) | **FAIL (step timed out at 215 min)**: desktop reached and probed; the in-guest scenario steps did not take effect (see gap 1) |
| Boot + probe (virgl) | [47330013877](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47330013877) (reuses the ISO of 47326978709) | green; memory measured, screendumps unavailable (see gaps) |

Note: `workflow_run` triggers never fire on a branch that is not the default branch, so on this branch the ISO workflow runs on push (path filters) or by dispatch.

### Ledger outcomes
| Row | Outcome |
|---|---|
| J1 Hosted CI | Done (P1): `debs.yml`, `debian.yml`, `compat.yml`, `notch-freeze.yml`. |
| J2 VM driver and report | Done (P1): `tools/ci/vm-driver.py`, `nxp-report.py`. The driver now has its own QMP socket ([`3e883f7c`](https://github.com/PupppyLoverr/Infi-AI/commit/3e883f7c7)). |
| J3 Rust .deb builder | Done (P1): `tools/ci/build-rust-debs.sh`, retargeted to A's packages. |
| J4 Boot probe | Done (P1): `nexiloop-probe` with installed size, 40 largest packages, zram (B3), seat (J6), diverts, idle memory. |
| J5 ISO A/B and package pin | Done (P1) in `os/nexiloop/iso/build.sh` (`skip.list`, local pin 1001, `built.list`, lz4 dev builds). |
| J6 Login fix | **Not needed**: the probe reports `seatd` not installed and the ISO manifest has none (`seat 0 seatd: not-installed`, session on seat0, VT 2, Wayland). |
| J7 + B4 Blur protocol | Done (P2) [`e59e6298`](https://github.com/PupppyLoverr/Infi-AI/commit/e59e62987). |
| J8 Glass keys | Done (P3) [`74a9d1ce`](https://github.com/PupppyLoverr/Infi-AI/commit/74a9d1ce7). |
| J9 nexiloop Notes | Done (P3) [`980f8f19`](https://github.com/PupppyLoverr/Infi-AI/commit/980f8f190), optional package, not installed by default. |
| J10 Terminal Agent Mode | Done (P3) [`a033dfd8`](https://github.com/PupppyLoverr/Infi-AI/commit/a033dfd86). |
| J11 + D2 Agent tools, MCP entry, path confinement | Done (P3) [`2615624a`](https://github.com/PupppyLoverr/Infi-AI/commit/2615624a0). |
| J12 + B7 Settings bridge | Done (P2) [`48a5f192`](https://github.com/PupppyLoverr/Infi-AI/commit/48a5f1924). |
| J13 Installer name | Done (P2) [`c4b76b5e`](https://github.com/PupppyLoverr/Infi-AI/commit/c4b76b5ee). |
| J14 Docs | Done (P4) [`3b45d5eb`](https://github.com/PupppyLoverr/Infi-AI/commit/3b45d5eb3). |
| J15 Compat fixtures | Done (P4) [`f1efe34c`](https://github.com/PupppyLoverr/Infi-AI/commit/f1efe34c9). |
| J16 Look test | Done (P3), island test deliberately not ported (notch frozen). |
| Rounded corners | Done (P3) [`6ad8bfa7`](https://github.com/PupppyLoverr/Infi-AI/commit/6ad8bfa71), default off. |
| H1 UTM bundle | Done (P4) [`c946d0a5`](https://github.com/PupppyLoverr/Infi-AI/commit/c946d0a5d); arm64 artifact `nexiloopOS-debian13-arm64-utm` (the bundle references the ISO). |
| H2 Remote PWA | Done (P4) [`0910e74e`](https://github.com/PupppyLoverr/Infi-AI/commit/0910e74e0), optional package, loopback by default. |
| H3 UEFI install test | Done (P4) [`409ba8e7`](https://github.com/PupppyLoverr/Infi-AI/commit/409ba8e73); **gate passes** in [run 47326978709](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978709/job/145024389625): real installer service, UEFI, 27.1 s, installed disk boots to the greeter. |
| H4 Wine track | Done (P4); `compat.yml` green. |
| H5 Licence audit | Done (P4); owner items flagged in `docs/LICENCE-AUDIT.md`. |
| H6 Tests | Done (P4) [`1b6e949f`](https://github.com/PupppyLoverr/Infi-AI/commit/1b6e949f5), [`a20c86c3`](https://github.com/PupppyLoverr/Infi-AI/commit/a20c86c32) (found and fixed a dead `island.conf` arm). |
| H7 Forest scene | Done (P3) [`568663b4`](https://github.com/PupppyLoverr/Infi-AI/commit/568663b4c). |
| B1 Nested configure crash | Done (P2) [`07d98a39`](https://github.com/PupppyLoverr/Infi-AI/commit/07d98a399). |
| B2 Security updates | Done (P2) [`50be2a53`](https://github.com/PupppyLoverr/Infi-AI/commit/50be2a537). |
| B3 No zram wait | **Ported** (`zram wait: no` in the virgl boot; the llvmpipe boot of the same ISO still flagged `ZRAM_WAIT` once, so it is not proven gone) [`00214093`](https://github.com/PupppyLoverr/Infi-AI/commit/002140939): the probe reported `ZRAM_WAIT` on the CI boot. |
| B5 Stage Manager re-entry | **Not needed**: A's Stage Manager already defers its re-arrange after activation through `core::mainLoop()->post`, the same guard B added. |
| B6 settingsd user service | Done (P2) [`fe8b14ec`](https://github.com/PupppyLoverr/Infi-AI/commit/fe8b14ecc). |
| B8 Live boot | Reference only: A's ISO boots to the desktop in CI. |
| B9 Greetings | Reference only. |
| D1 Dock tooltip | Skipped: the fix is in the removed Rust shell. |
| D3 Shell/lock readback | Not needed: QMP screendumps in CI are not black. |
| I1 Droppy notch doc | Done (P4) as reference. |
| C, F, G | Nothing taken (as planned). |

### Measurements

| Measure | Value | Budget |
|---|---|---|
| ISO size amd64 | 1,398,276,096 B (1333 MiB), run 47326978709 | ≤ 2 GB: PASS |
| ISO size arm64 | 1,276,766,208 B (1218 MiB), run 47303747190 | ≤ 2 GB: PASS |
| Installed size (du of the installed root) | 1981 MB, run 47326978709 | ≤ 2.0 GB: PASS (19 MB headroom) |
| Installed size (sum of package Installed-Size) | 2055 MiB = 2.15 GB | (the packages' declared estimate; the `du` row is the real installed root) |
| Install time | 27.1 s (Install call to Finished, UEFI, KVM) | — |
| Live boot to desktop | 71 s (llvmpipe), 74 s (virgl) | — |
| Idle session memory, llvmpipe | 469 MB PSS (compositor 280 MB); all userspace 640 MB; `free` used 870 MB (run 47303747190) | ≤ 200 MB: MISS |
| Idle session memory, virgl | **271 MB PSS** (compositor 132 MB); all userspace 411 MB; `free` used 670 MB (run 47330013877) | ≤ 200 MB: MISS |
| Ten apps open, virgl | 620 MB PSS; all userspace 767 MB; `free` used 1087 MB (run 47330013877) | ≤ 1024 MB: PASS |
| Ten apps open, llvmpipe | 1296 MB PSS; all userspace 1503 MB; `free` used 1792 MB (run 47326978709, figures rebuilt from its serial log because the timed-out step skipped the report copy) | ≤ 1024 MB: MISS |
| Idle session memory, llvmpipe, latest ISO | 475 MB PSS (same ISO, run 47326978709) | ≤ 200 MB: MISS |

The live installer (65–97 MB) is left out of the session figures, as it does not run on an installed system. The largest packages are `cutefish-webkit` 124 MiB, `libllvm19` 123, `firmware-iwlwifi` 111, the kernel 106 and `firmware-amd-graphics` 89; trimming firmware or webkit is an owner decision.

### Gaps

1. **Boot scenarios did not exercise the features** ([job 145024389666](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47326978709/job/145024389666), timed out at the 215-minute step limit at 02:23 AEDT, conclusion failure). What did work: the live ISO booted to the desktop in 71 s, the guest agent came up in 74 s, the boot probe ran (idle and ten-apps figures, below) and the scenario share mounted. What did not: the in-guest scenario steps did not take effect. The first step, the fixtures' `apt-get update` (the guest may have no working network), hit its 280 s timeout and nothing queued afterwards visibly ran, which points at the guest agent's single, serial step queue being blocked inside a guest apt call: `p5` rows `Spotlight` and `Settings wheel` report 0 px changed and `Ask download` times out, `surfaces` produced its 14 shots then waited out its 40-minute limit (exit 124), `notch`, `notch-upg` and `lock` hit their limits too (exit 124), `w` was running when the step timed out and `traffic` never started (the sets' limits add up to 270 minutes against the 215-minute step). The 89 scenario pictures are therefore the same live desktop with the installer's "Choose Your Language" window on top plus whatever QMP clicks opened (Control Center, menus, notification card), not the features they are named after, and the p5 `PASS` rows (`Ask bookmarks`, `Files tags`) only prove a screenshot was taken. `fixtures` also failed on a missing `ffmpeg` on the runner (exit 127). Fix tried in [`cdbb6134`](https://github.com/PupppyLoverr/Infi-AI/commit/cdbb6134f) (apt refresh capped at 60 s, ffmpeg installed on the runner) and checked with a short `fixtures p5` re-run on the same ISO, [run 47365053486](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47365053486) (the job succeeds, but only because it does not gate on the scenario rows): it was **not enough**. The fixtures step now gets past the media generation (ffmpeg is there) and then stalls on the later in-guest `apt-get install mpv mpv-mpris playerctl` until the set's 900 s limit (exit 124), and `p5` gives the same three FAIL and two screenshot-only PASS rows. So the cause is still open; the leading suspect is the guest's network (QEMU user networking, `-nic user`) not reaching the Debian mirrors, so any guest apt call blocks the agent. Next steps for the owner or a follow-up: check `curl` and DNS from the guest over the serial console, add a bounded guest-side timeout to every queued step in `ci/vm/guest-agent.sh`, and bake `mpv`, `mpv-mpris` and `playerctl` into the CI image instead of installing them at run time. The full set has not been re-run after the fix, so the notch, lock, surfaces, W and traffic scenarios remain unverified on this branch. The notch itself is frozen and untouched (notch-freeze check green).
2. **Idle memory over budget on both GPUs**: 271 MB (virgl) and 469 MB (llvmpipe) against 200 MB. The compositor is the largest item (132/280 MB), then Files (34/72 MB). Not tuned in this consolidation.
3. **virgl screenshots**: with `virtio-vga-gl` and `-display egl-headless` on the runner (vgem render node, host Mesa), QMP `screendump` answers `no surface`, so the virgl run has memory figures and no pictures ([log](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47330013877/job/145030995314)). The probe's `render` line only names the PCI driver, so virgl use is shown indirectly (the compositor's memory halves).
4. **Compositor test cases skipped in CI** (pass locally): `DamagePixels.ABlurOverChildrenBelowRedoneInPartMatchesTheCompleteFrame` on aarch64 (llvmpipe pixel difference); `AuthUiTest.TheUnlockPromptSitsWhereThePasswordFieldWas` (0.5 px) and `ControlCenterTest.TheDeviceUsersTileShowsWhoUsesTheCamera` (8 px), layout differences only in the CI container; `WindowDebugServiceTest.OnARealSessionTakesInputOnlyWithRootsFile` when run as root. Files: `FileOperationsDaemonTest.*` and `*.NamesSortNumerically` (upstream, need a session bus and a collation the container lacks).
5. **Extra kernel on the ISO**: live-build upgrades the chroot after making the squashfs, so `live/` also carries 6.12.118, which has no modules in the image. The kernel-match hook boots 6.12.117; the unused kernel and initrd cost about 70 MB, and GRUB's extra entry for 6.12.118 would not find its modules. The proper fix is to hold the kernel in the binary stage.
6. **Branding left over from Cutefish**: the installer labels the root partition `Cutefish` (`plan.cpp:259`, `installjob.cpp:199/261`) and the greeter's session is called "Cutefish (Wayland)".
7. **Licence**: owner items in `docs/LICENCE-AUDIT.md` (H5): original nexiloop code has no licence header and the root `LICENSE` is an unrelated Apache-2.0 text.
8. **arm64** is built (ISO and UTM bundle) but not boot-tested in CI; only amd64 has KVM on hosted runners.
9. **Installed size** passes with 19 MB headroom, so any new default package can push it over.

### Key screenshots

In `docs/shots/consolidation/final/` (kept; the CI publishers only replace `ci-latest/`, `ci-install/` and `ci-virgl/`):

- `01-boot-splash.jpg`: the nexiloop boot splash
- `02-live-desktop.jpg`: the live desktop, menu bar, dock and widgets (the installer window is open on it by design)
- `03-probe-idle-desktop.jpg`, `04-probe-ten-apps.jpg`: the boot probe's idle desktop and its ten-apps state (Settings and other windows open behind the installer)
- `05-control-center-popup.jpg`, `06-nl-menu.jpg`, `07-notification-centre.jpg`: Control Center, the nexiloop menu and a Notification Centre card, opened by QMP clicks
- `10-install-live-after-install.jpg`, `12-installed-first-frame.jpg`, `11-installed-greeter.jpg`: the install test: the live system after the installer finished, then the installed disk's first frame and its greeter with the user the installer made
- `20-compat-wine-win32.jpg`: the Win32 fixture's window under Wine (compat job)

The rest of the run's pictures are in `docs/shots/consolidation/ci-latest/` (llvmpipe boot run: `probe/`, `p5/`, `surfaces/`, `notch/`, `notch-upg/`, `lock/`, `w/`) and `ci-install/`; as gap 1 says, the scenario ones show the installer window rather than the feature. Copies of the key ones are also on the box in `/workspace/consolidation-shots/`.

