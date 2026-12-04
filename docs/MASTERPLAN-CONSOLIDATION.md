> **Overrides (from the owner, 4 Dec 2026; these win over the text below):**
> - The working branch is `grok-consolidation-of-branches-rewrite`, not `nexiloop-consolidation`. Read that name wherever the plan says `nexiloop-consolidation`.
> - The base is `grok-master-rewrite` at `5edf713b` (not `f8e74b32`). `grok-master-rewrite` itself is never changed.
> - The notch-freeze baseline is `5edf713b`, so the 4 Dec notch upgrades are frozen in. Wherever the plan compares against `f8e74b32`, read `5edf713b`.
> - P6: `xnulinux-x86/`, `web/`, `agent/`, `references/` stay in place, awaiting the owner's decision.
> - All work is done on one box, with no cloud agents.

# nexiloopOS consolidation plan

This plan merges the nine Debian + Cutefish rewrite branches into one verified branch. Grok's branch is the base, and its notch stays exactly as it is. Everything else is taken only where it adds something Grok lacks.

Repository: https://github.com/PupppyLoverr/Infi-AI. Written 4 Dec 2026, Melbourne time.

**How the findings were checked:**
- Every claim comes from `git log`, `git diff` and `git ls-tree` against the branch tips below, from GitHub Actions results, and from reading the files named.
- Where two branches had the same feature, I compared the code itself, not only the file names.
- Anything not checked is marked **VERIFY**.

---

## 0. Decisions already made

1. **Base:** `grok-master-rewrite` at `f8e74b32208e6d05ee4cb60bfc990e3427cc8209`.
   Link: https://github.com/PupppyLoverr/Infi-AI/tree/grok-master-rewrite
2. **The notch is Grok's notch, byte for byte.** §2 lists every notch file, and CI fails on any change to them.
3. **New branch:** `nexiloop-consolidation`, cut from the base.
   - All work and pushes go there.
   - Nothing is ever force-pushed.
   - `main`, `Claude-consolidation-branch` and all ten source branches stay untouched.
4. **`docs/MASTERPLAN-DEBIAN-CUTEFISH.md` stays the product specification.** It comes from `nexiloop-debian-cutefish`. This plan says how to reach it; it does not weaken it.
5. **Branches are never merged into each other.** The source layouts differ:
   - Grok keeps Cutefish under `os/cutefish/<short>` as subtrees.
   - Claude keeps it under `os/cutefish/cutefish-<name>`, synced by a script.

   So code moves only by hand porting or by cherry-picking the single commits named in §4.
6. **House rules:**
   - Commits use the trailers already agreed.
   - No model names or emails in commits.
   - No Apple, Microsoft or pearOS images or code. SF Pro only if the user installs it.
   - No phone notifications.

---

## 1. Source branches, frozen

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

## 2. What the base already has (kept as is)

Sources: Grok's `docs/grok-handoff/{REPORT,gaps,BLOCKERS}.md` and the code. Grok tested all of this on its own machine, under TCG emulation with llvmpipe; none of it has run in hosted CI yet.

### 2.1 The notch: frozen, byte for byte

**The freeze covers these paths.** CI compares each against `f8e74b32`:
- `os/cutefish/compositor/src/shell/island/**`: 9 files, 7,468 lines.
  - `island.{h,cpp}`, `island_data.*`, `island_kit.*`, `island_pages.*`, `island_services.cpp`.
- `os/nexiloop/island/**`:
  - Solar icons (CC BY 4.0, 127 SVGs);
  - `bin/`: the on-demand installer and the Remover helper;
  - `THIRD_PARTY_NOTICES.md`.
- `os/cutefish/compositor/tests/island_data_test.cpp`.
- `third-party/cupertino/crates/cupertino-defaults/src/notch.rs`.
- `third-party/cupertino/crates/cupertino-settings/src/pane_notch.rs`.
- `third-party/cupertino/crates/cupertino-settings/tests/notch.rs`.
- `ci/vm/notch-*.sh` and `ci/vm/notch-fixtures.sh`.
- `docs/grok-handoff/NOTCH-LOCK-*.md` and `notch-lock.md`.

**Behaviour that comes with it:**
- Compact, music, clipboard, shelf, tools, calendar, face, widgets, pomodoro, storage, mixer, AI and HUD views.
- The `org.nexiloop.Island` D-Bus interface.
- Picture pools: 8 MB for the notch, freed 10 s after it collapses; 24 MB for the lock.
- Skia atlas trimming.
- Idle repaints only when an activity changes.
- Segmentation in a bubblewrap sandbox.
- Inline reply.
- Defaults: opens on click; hover is an option in Settings.

**Guard:** the CI job `notch-freeze` runs `git diff --exit-code f8e74b32 -- <paths above>`.

The only allowed exception is a build-only fix: an include path or a CMake list that **another** port forces. It goes in a separate commit whose title starts with `notch-freeze-exception:`, and it must change no behaviour or pixels. The notch screenshots in §6 must match Grok's within SSIM ≥ 0.98.

### 2.2 Kept from A without change (feature work only where §5 says so)

- **Compositor** (`os/cutefish/compositor`, +15,696 lines over 114 files on upstream `13e23ea`):
  - Lock screen: Classic, Depth, Editorial and Glance, plus the music scene with lyrics (.lrc), Playing Next, the ambient wash, Ken Burns and motion art.
  - `lock_media_scene`, greetd and PAM backends.
  - Spotlight capsule (`org.nexiloop.Spotlight`), Snap Layouts popover, split view.
  - Stage Manager with per-window thumbnails.
  - Desktop widgets (calendar, plus Open-Meteo weather via `nexiloop-weather.timer`), the optional big clock.
  - Decoration scenes (`scenes/`, `os/nexiloop/scenes`).
  - Liquid Glass (`shell/nexiloop/liquid_glass.*`) and `nexiloop_config` (shell.conf).
  - nL menu; Control Center Appearance detail and Stage Manager tile.
  - Taskbar dock layout (W01–W03), Downloads stack.
  - Snap assist with thumbnails; the clock opens the Notification Centre.
  - Dock single-launch fix.
  - 183 test files.
- **Files** (`os/cutefish/filemanager`, +1,820): Mac Apps / Windows Apps places, colour tags (`user.xdg.tags`), gallery and columns views.
- **Installer** (`os/cutefish/installer`, +1,032): fast mode (image copy), and the Setup Assistant (`installer/setup/`, 16 pages plus optional components, applied through a pkexec helper).
- **Ask** (`os/nexiloop/ask`): WPE WebKit; tabs, history, an agent side panel, `--ask`, one instance per session over a 0600 socket; the default browser.
- **Agent Desktop** (`os/nexiloop/agent-desktop`): nested Weston, bubblewrap, a private toolkit library, and the `agent-input.so` input module.
- **Settings:**
  - `os/nexiloop/settingsd` (`conf.rs`, `displays.rs`, `main.rs`);
  - Cupertino Settings with 16 + 3 panes (`compat.rs`, `pane_notch.rs`…).
  - Bridge test: Displays, Bluetooth and Keyboard repeat PASS; Wi-Fi and Sound DIRECT; keyboard layouts are a GAP.
- **Compatibility:**
  - `os/nexiloop/macapps`: Reef first, then Darling. Both actually ran.
  - `os/nexiloop/winapps`: Wine on demand, DXVK/VKD3D.
  - `os/nexiloop/compat-core`.
- **Agents and glass:**
  - `os/cutefish/computer-use`: `look.rs` with schema, get, set, undo, skins, element show/hide with approval, `ask_island`, scenes; 23 cargo tests.
  - `os/nexiloop/wl-glass`.
- **Branding and boot:** `os/nexiloop/branding` (Plymouth with 19 greetings, the nL mark, wallpapers, the weather timer).
- **ISO:**
  - `os/nexiloop/iso/build.sh` keeps Cutefish's live-build profile and adds: the Reef suite, our .debs, zstd compression, size cuts (no Chromium, Vulkan, CJK, extra firmware or git on the image), and a guard against box-store snapshots.
  - Hooks: `0500`, `0600-slim`.
- **Packaging model:**
  - Stock Cutefish packages come from `download.cutefish.org/debian trixie-nightly`.
  - Our forks are **diverting packages** built by `ci/pack-{compositor,filemanager,setup-assistant,ask}.sh` and `os/nexiloop/build-debs.sh`.
  - Rust packages: `apps/terminal`, `os/nexiloop/debian`, `os/nexiloop/branding`, `third-party/cupertino`.
- **Grok's own test harness:**
  - `ci/vm/`: `qmp.py`, `run-vm.sh`, `guest-agent.sh`, `nxctl`, `notch|lock|w-scenarios.sh`, `bridge-test.sh`, `virtual-devices.sh`;
  - `ci/compare-*.py`.
- **Grok's reported figures:** ISO 930 MB. Installed size 2,072,719,360 B, which fails the decimal 2 GB budget. Idle 236 MB. Install takes 216 s.

**Known gaps Grok itself reports** (`BLOCKERS.md`, `gaps.md`):
- No hosted CI.
- Keyboard layouts are a GAP.
- Installed size is over 2 GB.
- Notch memory and paint budgets (G2/G3) fail under TCG.
- Two compositor tests failed before Grok's work: `protocol_binding_test` and `notification_view_test`.
- Spotlight's key binding was never checked end to end.
- No notification reply or Focus filtering.
- Ask has no downloads or bookmarks.
- Wheel scrolling in Settings couldn't be driven from QMP.

---

## 3. Final ledger: what we take from each branch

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

## 4. How the build becomes reproducible

This was the open question in the earlier draft. Grounded decision:

- **The ISO keeps A's packaging model.** Stock Cutefish packages come from `download.cutefish.org/debian trixie-nightly`; forked components ship as diverting packages. That model is what Grok booted and installed, and it keeps builds short (target: about 10 min warm).
- **CI builds every fork from source.**
  - Toolkit, compositor, filemanager, installer with Setup, Ask (CMake against `cutefish-*-dev` from the Cutefish APT repo); then A's `ci/pack-*.sh`.
  - The Rust packages, through `build-debs.sh` / `build-rust-debs.sh`.
  - Any `/workspace/…` paths are replaced with `$GITHUB_WORKSPACE`.
- **A nightly job, `cutefish-full`, builds all 28 packages** in `os/cutefish/packaging/debian/build.sh`, with J's debs.yml logic. That meets masterplan step 1.
  - It needs a name map, because the packaging directory names (`cutefish-compositor`) differ from A's subtree names (`compositor`).
  - It does not block the ISO.
- **J's seatd lesson:** the probe prints `dpkg -l seatd` and the session's seat, VT and libseat backend, so a recurrence is found in one run.

---

## 5. Phases (each ends with its gates passing in hosted CI, then a commit and push)

### P0: branch, freeze, ledger (15 min)

- Create `nexiloop-consolidation` from `f8e74b32`.
- Write `docs/CONSOLIDATION.md` (§1, §3).
- Add the `notch-freeze` workflow (§2.1).
- Copy in `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` (J14).

**Gate:** `notch-freeze` is green.

### P1: hosted CI reproduces A (the first and most important gate)

1. Build `debs.yml`:
   - jobs `forks` and `rust`, on amd64 and arm64;
   - Skia, ccache and cargo caches, restored and saved even on failure;
   - queued, never cancelled;
   - path filters for A's layout.
2. Build `debian.yml`:
   - newest artifact of each kind;
   - A's `os/nexiloop/iso/build.sh` with J5 merged in;
   - `.packages` manifest and ISO size in the summary;
   - QEMU boot on llvmpipe every run, virgl on dispatch;
   - J's QMP `vm-driver.py` together with A's `ci/vm` scenario scripts, run through the guest agent where they need it;
   - J4 probe extended to A's surfaces (§6);
   - publish screenshots to `docs/shots/consolidation/`.
3. Run A's unit tests in CI:
   - compositor ctest, with the two known pre-existing failures listed as expected-fail;
   - Files `tags_test` and `columns_test`;
   - installer ctest;
   - `cargo test` for computer-use, terminal, cupertino-settings, settingsd, macapps, winapps, compat-core and wl-glass;
   - Ask's tests.
4. J6, only if `seatd` appears in the manifest or the probe shows the VT session failing.

**Gates:**
- Package builds green on both architectures.
- ISO green on both architectures, ISO ≤ 2 GB.
- The amd64 boot reaches the desktop.
- Every notch screenshot captured.
- Tests green apart from the expected failures.

Every fix is recorded in CONSOLIDATION.md.

### P2: fixes and infrastructure ports

1. B1 crash fix, with a test.
2. B2 security suite.
3. B3 only if the zram wait shows.
4. J7 + B4 blur protocol, with a protocol test.
5. B6 user services.
6. J12 + B7 settings bridge keys, with J's 4 tests adapted.
7. D1 if its test fails on A.
8. J13 if needed.

**Gate:** CI green and freeze green.

### P3: feature ports

1. J8 glass keys: settingsd, the Appearance pane, the look schema.
2. J10 Terminal Agent Mode: keep A's single-instance fix; tests `agent_cli` and the existing 15.
3. J11 + D2 agent tools and the MCP manifest: tests for the path confinement and the approval flow.
4. J9 Notes as an optional component:
   - `debian/` packaging;
   - a Setup Assistant optional-components entry;
   - a Launchpad item that offers to install it;
   - a CI build that is not part of the image.
5. Rounded screen corners, default off.
6. H7 forest scene.

**Gate:** CI green, freeze green, a screenshot of each.

### P4: devices and compatibility

1. H1 UTM bundle: arm64 artifact `nexiloopOS-utm-arm64.utm.zip` with a README for UTM SE on iPad/iPhone. That is a demo only; iOS can't install an OS.
2. H2 Remote PWA, optional, behind its security review.
3. H3 UEFI install-to-disk, then installed boot, in CI. Measure installed size there.
4. H4 + J15 compatibility CI:
   - the Win32 fixture under Wine on Xvfb;
   - the Mac sample through `nexiloop-macapps` (Reef if the suite is reachable, otherwise Darling);
   - a `.dmg` and an `.exe` opened from Files.
   - **Reef `.dmg` check (Grok's result, now in hosted CI):**
     - on the live ISO, run `nexiloop-macapps install HexFiend-2.18.1.dmg`; this installs Reef on demand from `download.cutefish.org/reef trixie-nightly`;
     - launch the app through `/usr/bin/reef` and take a screenshot;
     - record the `cutefish-reef` version;
     - Hex Fiend is open source and is downloaded at CI time, not stored in the repo.
     - If the Reef suite is unreachable, the job reports that and falls back to Darling with the Mach-O sample.
5. H5 licence audit, H6 tests.

**Gate:** install, installed boot and compatibility jobs green, or each failure written up with its log.

### P5: masterplan gaps nobody finished

| Gap | Where it's tracked | Work |
|---|---|---|
| Installed size ≤ 2.0 GB decimal (now 2.07) | Grok's `gaps.md` | Probe prints the 40 largest packages. Candidates: move `cutefish-webkit`/Ask's WPE to a first-run optional component if over budget (decision recorded); trim `libLLVM` only if the virgl path survives; drop more firmware; make Reef's `z3`/`clang` on-demand only (check nothing pulls them). Must stay ≤ 2.0 GB and the ISO ≤ 2 GB. |
| Keyboard layouts (GAP) | `BLOCKERS.md` | settingsd → `org.cutefish` keyboard / xkb in `kwinrc`-equivalent; a bridge-test row turns PASS |
| Notification reply and Focus | `REPORT.md` §6.7 | Reply action in the Notification Centre (notch untouched; the inline reply already exists in the island); Focus filter in settingsd and the notification server; tests |
| Spotlight from a real key press | `REPORT.md` §6.6 | Hosted-CI scenario: QMP Super+Space, then a screenshot showing the capsule |
| Settings wheel scrolling in VM | `BLOCKERS.md` | Use `virtio-tablet-pci` (J's driver) so wheel events reach it; re-shoot S01/S02/S05 |
| Ask downloads and bookmarks | `gaps.md` | Downloads into ~/Downloads (feeds the Dock stack), and bookmarks |
| Files: named tags in the sidebar | `BLOCKERS.md` | Sidebar section listing tag names; `tags_test` |
| Memory budgets | Masterplan | Measured on the **virgl** boot (a GPU session), llvmpipe reported separately: idle 150–200 MB, ten apps < 1 GB. If over, use Grok's G2 fix path (unload hidden island pages after 60 s, **only via the allowed config, no notch code change**; otherwise record it as an owner item). |
| Two pre-existing failing tests | `BLOCKERS.md` | Update `protocol_binding_test` with the new globals, and `notification_view_test` with the current material values |

**Gate:** each row is either PASS with a test and screenshot, or written up in CONSOLIDATION.md with the reason.

### P6: remove the old tree (one commit, last)

- **Delete:** `comp/`, `shell/`, `base/`, `iso/`, `pkg/`, `demo/`, `apps/solyra-*`, `crates/`, the old `.github/workflows/{ci,disk,iso,measure,vm}.yml`, `scripts/` and `tools/` entries used only by those.
- **First:** `grep` that nothing in the new CI or packages references them.
- **Ask the user first** about `xnulinux-x86/`, `web/`, `agent/`, `references/`.

**Gate:** CI green after the deletion.

### P7: final report

`docs/CONSOLIDATION.md` holds:
- source SHAs;
- every ledger row with its outcome: migrated, adapted, re-implemented, excluded or skipped, each with a reason and commit link;
- an inventory: surface → implementation path → test → screenshot;
- every CI job with its run link;
- measurements: ISO size, installed size, idle and ten-app memory on virgl and llvmpipe, install time;
- remaining gaps, stated honestly.

Each surface screenshot is also sent in chat.

---

## 6. Screenshots CI must produce (each surface, one image)

- **Boot and login:** Plymouth greeting, GRUB.
- **Live desktop:** menu bar, nL menu, dock, Downloads stack, taskbar layout, widgets, big clock.
- **Notch (Grok's, frozen):** compact, music, clipboard, shelf, tools, calendar, widgets, pomodoro, mixer, AI, a HUD.
- **Lock:** Classic, Depth, Editorial, Glance, lyrics, Playing Next.
- **Shell:** Spotlight via key press; Control Center with Appearance detail and the Stage Manager tile; Stage Manager; Snap Layouts popover; split view; Notification Centre; scenes.
- **Settings:** each pane, including Notch, Mac / Windows / Default Apps and the new glass keys.
- **Files:** tags, gallery, columns.
- **Apps:** nexiloop Terminal (plus Agent Mode), Terminal (Basic), Ask (tabs, agent panel), Agent Desktop, Notes (installed on demand).
- **Setup and install:** Setup Assistant pages, installer, installed boot.
- **Compatibility:** a Mac app through Reef or Darling, a Windows app through Wine.
- **Devices:** the UTM bundle booted (arm64).

---

## 7. Risks and how each is handled

| Risk | Handling |
|---|---|
| Grok's results don't reproduce in hosted CI | P1 comes before everything else. Fixes go into A's code and are logged. |
| A port changes the notch | Freeze job, plus SSIM ≥ 0.98 against Grok's notch screenshots |
| The two Cutefish upstream pins differ (A `13e23ea`, J `bebbcf1`; which is newer is unverified, because this session can't reach `cutefishos/*`) | Keep A's pins. Resync is out of scope. |
| GPUI Notes needs Vulkan | Optional component with `mesa-vulkan-drivers` installed on demand |
| Over the size budget | P5 size row; every cut written up |
| The diverting-package model is fragile on upgrades | A `dpkg-divert --list` check in the probe, and an apt upgrade test in the install job |
| The Remote PWA is an exposed service | Optional, off by default, token pairing, review before enabling |
| Runner disk and time limits | Grok's slim cuts, lz4 for dev ISOs, caches saved even on failure, jobs split by architecture |
