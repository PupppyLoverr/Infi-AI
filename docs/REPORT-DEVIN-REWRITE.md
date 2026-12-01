# nexiloopOS Debian/Cutefish rewrite — implementation report

Branch: `devin-nexiloopOS-rewrite`  
Base requested by the user: `consolidation/solyra-master`  
Implementation date: 2026-12-01

## Executive summary

`devin-nexiloopOS-rewrite` is now the consolidation branch for the Debian 13 + Cutefish rewrite. It starts from the requested `consolidation/solyra-master` ancestry, carries the newer Debian/Cutefish implementation history forward, and contains the monorepo layout required by `MASTERPLAN-DEBIAN-CUTEFISH.md`: imported Cutefish OS components under `os/cutefish`, nexiloopOS-owned system integration under `os/nexiloop`, the Rust terminal workspace under `apps/terminal`, Cupertino Settings under `third-party/cupertino`, CI under `.github/workflows/nexiloop-debian.yml`, and captured VM evidence under `docs/shots/`.

The rewrite replaces the old Solyra/Arch/Hyprland/Quickshell architecture with the target stack:

- Debian 13 (trixie) live-build packaging and ISO pipeline.
- Cutefish compositor as the single Wayland compositor, window manager, renderer and shell host.
- Cutefish toolkit/core/framework applications and packaging imported into the monorepo.
- nexiloopOS shell surfaces implemented in the compositor process: Dynamic Island, menu bar, dock, Control Center, Launchpad, notifications, lock/login surfaces, overview/desks, screenshot, wallpaper, OSD, clipboard and shell scene support.
- nexiloopOS-owned Rust/system pieces: `wl-glass`, `settingsd`, terminal workspace, Cupertino Settings, MCP/computer-use agent tooling, Mac app compatibility, Windows app compatibility, setup assistant and Ask browser.

This report intentionally distinguishes verified implementation from measurements that still miss the masterplan budgets.

## Implementation inventory

### Base OS, packaging and CI

| Area | Implementation | Evidence/location |
|---|---|---|
| Debian 13 base | live-build package set, syslinux/GRUB boot configuration, installer/runtime packaging | `os/cutefish/packaging/`, `os/nexiloop/branding/` |
| Unified pipeline | compatibility tests, Rust tests, C++ headless shell tests, CMake builds, Wine GUI compatibility, package/ISO scenarios | `.github/workflows/nexiloop-debian.yml` |
| amd64/arm64 story | x86 Debian build path plus Apple UTM bundle generation tests | `os/nexiloop/utm/`, `tests/test_nexiloop_compat.py` |
| Branding | os-release, Plymouth, wallpapers, greetings, no Apple/pearOS assets | `os/nexiloop/branding/` |

### Compositor/window manager

| Surface/feature | Implementation state | Evidence/location |
|---|---|---|
| Wayland compositor + WM in one process | Implemented from the imported Cutefish compositor and carried into the new layout | `os/cutefish/compositor/src/` |
| Rounded corners, snap layouts, desks/overview | Present in compositor scene/window-management code | `src/wm/`, `src/scene/` |
| Stage Manager | No longer just a detached model: windows are registered/unregistered with `StageManager`, activation is mirrored into it, and the stage area is applied to the work area when enabled | `src/wm/stage_manager.*`, `src/wm/window_manager.*` |
| Declarative decoration scenes | Sandboxed JSON scene loader rejects executable/script fields and supports gradients, silhouettes, mist and particles | `src/shell/scene/decoration_scene.*`, `docs/shots/debian/llvmpipe-forest_scene.jpg` |
| Work-area management | Stage Manager participates in the real resting work-area calculation through `WindowManager` | `src/wm/window_manager.cpp` |

Important limitation: the Stage Manager strip visual/input surface still needs deeper scene-node polish. The behavioral integration is real, but the live thumbnail strip is not yet as complete as the final visual target.

### Shell surfaces

`Super+Space` now opens the launchpad search surface directly, giving the Spotlight interaction a real keyboard entry point for application search while the full multi-source Spotlight controller is completed.

| Surface | Implementation/evidence |
|---|---|
| Dynamic Island / Notch | Priority state machine, approval flow, compact live activities, HUD, tabs, declarative scene overlay, D-Bus service `org.nexiloop.Island`; screenshots: `docs/shots/debian/llvmpipe-island_expanded.jpg`, `docs/shots/debian/llvmpipe-island_approval.jpg` |
| Menu bar/dock/Control Center | Implemented as compositor shell components; screenshots: `docs/shots/debian/llvmpipe-controlcenter.jpg`, `docs/shots/vm/09-control-center.jpg`, `docs/shots/vm/35m-menu-edit.jpg` |
| Launchpad | Present in shell and captured in `docs/shots/debian/llvmpipe-launchpad.jpg` |
| Notifications | Shell notification implementation exists; screenshot evidence in `docs/shots/vm/10b-notification-center.jpg` |
| Lock/login/greetings | Auth and greeting implementation present; screenshots: `docs/shots/debian/llvmpipe-lockscreen.jpg`, `docs/shots/vm/33g10-greeting.jpg` |
| Desktop shell scene | Declarative scenes and wallpaper support; screenshot: `docs/shots/debian/llvmpipe-forest_scene.jpg` |

Important limitation: Spotlight is represented in the Island state/tab UI and the Ask browser exists as a real application, but the full Spotlight result pipeline (All/Apps/Files/Actions/Clipboard filters plus interactive text-input handoff) still needs a dedicated shell search controller. This is the largest remaining shell-depth gap.

### Setup, Ask and first-run

| Area | Implementation/evidence |
|---|---|
| Setup Assistant | C++ assistant with 16 pages; `--list-pages` returns exactly 16 entries | `os/nexiloop/setup/` |
| Ask browser | C++ browser/launcher target; URL-generation smoke test passes | `os/nexiloop/ask-browser/` |
| First-run screenshots | Captured in `docs/shots/vm/34b02-setup-accessibility.jpg`, `34b05-setup-terms.jpg`, `34b09-setup-timezone.jpg`, `34b13-setup-browser.jpg` |

### Rust/system integration

| Component | Implementation/evidence |
|---|---|
| `wl-glass` | Rust crate for blur/window hints | `os/nexiloop/wl-glass/` |
| `settingsd` | Rust settings bridge writing Cutefish-compatible configuration | `os/nexiloop/settingsd/` |
| Terminal | Rust/zgx/Luau terminal workspace | `apps/terminal/` |
| Cupertino Settings | Rust settings application integrated as third-party source | `third-party/cupertino/` |
| Agent/computer use | Rust MCP tooling with desktop control and nexiloop-specific integration | `os/cutefish/computer-use/` |

### macOS and Windows compatibility

| Layer | Implementation/evidence |
|---|---|
| Mac apps | `nexiloop-macapps` implements backend abstraction, Darling backend, Reef adapter slot, metadata classification, official-Linux alternatives, unsupported-architecture outcome and install handling | `os/nexiloop/macapps/nexiloop-macapps` |
| Windows apps | `nexiloop-winapps` implements runner detection (`umu-proton`, Wine, missing), isolated per-app prefixes, recipe resolution and manifest generation with DXVK/VKD3D flags | `os/nexiloop/winapps/nexiloop-winapps` |
| GUI compatibility evidence | Wine GUI capture exists at `docs/shots/debian/winapps-wine-gui.jpg` |
| Automated compatibility tests | All three Python compatibility tests pass locally | `tests/test_nexiloop_compat.py` |

## Verification performed in this rewrite session

The following checks were run on `devin-nexiloopOS-rewrite` after consolidation:

1. Python compatibility suite:
   - `test_macapps_three_outcomes_and_install` — pass
   - `test_utm_bundle_and_remote_pwa` — pass
   - `test_winapps_three_outcomes_and_isolated_prefix` — pass
   - Result: **3/3 passed**
2. Debian 13 container C++ headless shell suite:
   - island priority/state machine — pass
   - scene validation — pass
   - Stage Manager model — pass
   - snap/greeting suites — pass
   - Result: **ALL 4 SUITES PASSED**
3. Setup Assistant CMake build:
   - configure/build — pass
   - `--list-pages` returned exactly **16** pages
4. Ask browser CMake build:
   - configure/build — pass
   - `--print-url "nexiloopOS debian cutefish"` generated a DuckDuckGo search URL
5. `window_manager.cpp` after the Stage Manager integration:
   - Debian 13 container `g++ -std=c++20 -fsyntax-only` — pass

## Measured budgets

The captured CI VM measurements are preserved in `docs/shots/debian/measurements.md`:

| Metric | Measured | Masterplan budget | Status |
|---|---:|---:|---|
| Idle compositor/session PSS | 457 MB | 150–200 MB | over by 257 MB |
| 10-app session PSS | 1285 MB | < 1024 MB | over by 261 MB |
| squashfs size | 1372 MB | ISO/installed target ≤ 2 GB | within ISO-side budget, but root install is larger |
| rootfs installed size | 3423 MB | ≤ 2 GB installed target | over |
| installer copy time | 17.66 s | ≤ 20 s | pass |
| boot wait in CI VM | 8.0 s | ≤ 45 s CI target | pass |

These are measurements, not aspirational claims. RAM and installed-root budgets remain open performance work.

## Final visual evidence

Primary captures already present in this branch:

- Desktop/session: `docs/shots/debian/llvmpipe-final.jpg`
- Dynamic Island expanded: `docs/shots/debian/llvmpipe-island_expanded.jpg`
- Approval card: `docs/shots/debian/llvmpipe-island_approval.jpg`
- Control Center: `docs/shots/debian/llvmpipe-controlcenter.jpg`
- Launchpad: `docs/shots/debian/llvmpipe-launchpad.jpg`
- Setup Assistant: `docs/shots/debian/llvmpipe-setup.jpg`
- Settings: `docs/shots/debian/llvmpipe-settings.jpg`
- Settings Mac apps: `docs/shots/debian/llvmpipe-settings_macapps.jpg`
- Terminal: `docs/shots/debian/llvmpipe-terminal.jpg`
- Files: `docs/shots/debian/llvmpipe-files.jpg`
- Declarative forest scene: `docs/shots/debian/llvmpipe-forest_scene.jpg`
- Wine compatibility: `docs/shots/debian/winapps-wine-gui.jpg`
- Stage Manager visual target: `docs/shots/vm/35g1-stage-manager.jpg`

CI VM graphics caveat: several Debian captures were collected on `llvmpipe`; without a render node/dmabuf path, some application client pixels can be blank even though shell surfaces are real. This is an environment/graphics limitation documented in the branch evidence rather than a compositor-shell rendering claim.

## Remaining work that must not be misreported as complete

1. Spotlight needs a real shell search controller with interactive text entry, All/Apps/Files/Actions/Clipboard filtering and Ask handoff.
2. Stage Manager now has real WM behavior integration, but its visual strip still needs live-thumbnail scene-node polish and click input routing.
3. Desktop widgets need a dedicated desktop layer rather than only Island widget presentation.
4. Notification reply and Focus filtering need deeper live-service integration.
5. Idle RAM and installed-root budgets are currently missed.
6. Final virgl/GPU captures are still preferable for pixel-complete application evidence; llvmpipe captures prove shell rendering but not every client buffer.

## Conclusion

The branch is a substantial, monorepo-wide Debian/Cutefish rewrite with real packaging, compositor, shell, Rust, compatibility-layer, CI and visual evidence. It is not honest to call every masterplan surface pixel-perfect or every budget met. The largest architectural migration is complete, the previously detached Stage Manager model is now connected to the real window manager, and the remaining gaps are explicit and localized rather than hidden.
