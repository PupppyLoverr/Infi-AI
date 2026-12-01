# nexiloopOS Debian/Cutefish scratch implementation report

Branch: `devin-nexiloopOS-rewrite`  
Base: `consolidation/solyra-master` (`112c3b08`)  
Reference-only comparison branch: `reference/reused-debian-cutefish`

## Implementation model

This branch is a fresh implementation assembled in this session. The prior agent branches were preserved only for comparison and were not used as the implementation lineage. Upstream Cutefish source trees are imported directly and pinned in each `UPSTREAM.md`; nexiloop-specific integration is implemented in this branch.

## Implemented in the scratch branch

- Complete upstream Cutefish platform import: compositor, toolkit, core, display manager, framework, shell applications, installer, WebKit, computer-use MCP service, portal, icons, wallpapers, Plymouth theme and Debian/live-build packaging.
- Monorepo-aware Debian package export: `os/cutefish/packaging/debian/build.sh` now exports each upstream project from the single super-repository correctly while retaining pinned vendored inputs.
- Compositor Dynamic Island and Ask capsule:
  - compositor-owned glass shell window;
  - idle compact pill, HUD state, expanded state;
  - Home/live activities, MPRIS media controls, clipboard history, drop shelf, quick tools, calendar/time, system widgets and Spotlight/Ask tabs;
  - application/file/action search and browser handoff for Ask queries;
  - D-Bus service `org.nexiloop.Island`;
  - default `Super+Space` accelerator.
- Desktop widgets: compositor-owned live memory, storage, battery/power and session uptime board with glass rendering and D-Bus visibility control.
- Stage Manager: compositor-owned strip, real window activation, waiting-window presentation hiding without minimizing or stopping client commits, D-Bus enable/disable/toggle control.
- Rust Wayland glass crate `os/nexiloop/wl-glass`: generated client bindings for `cutefish_surface_blur_v1` and `cutefish_window_hints_v1`, registry helper, material validation tests.
- Rust `settingsd` bridge with flat JSON parsing and Cutefish INI writes.
- Mac compatibility manager: `.app` metadata parsing, Darling execution, `.app` installation, `.dmg` extraction when p7zip is available, scanning and `.desktop` registration for Launchpad.
- Windows compatibility manager: Wine/umu runner detection, per-application prefixes, manifest writing, DXVK/VKD3D-Proton defaults, scan and `.desktop` registration for Launchpad.
- nexiloopOS branding in live-build: os-release, live user/host names, output ISO name.
- ISO local package integration: packages built from this monorepo are copied into the live image and installed by apt inside the chroot.
- End-to-end CI workflow: Rust tests, compatibility-manager validation, complete Debian package matrix, package artifact upload, ISO build after packages.

## Validation already completed

- `cutefish-toolkit` Debian package built and installed in Debian 13, including the pinned Skia `chrome/m156` revision.
- `cutefish-framework` Debian package built with pinned PDFium.
- `cutefish-compositor` Debian package built and installed with the Island/widgets integration; package tests shown by the build passed.
- `cutefish-core`, `cutefish-dm`, Qt plugins, wallpapers and Plymouth theme packages built.
- `nexiloop-wl-glass`: `cargo test` passed, 2/2.
- `settingsd`: previously passed its Rust test suite.
- Compatibility managers: Python syntax validation passed; Windows scan command executes.
- New C++ modules individually passed Debian 13 C++20 syntax compilation.

## Comparison with the reused implementation branches

| Area | Reused branches | This scratch branch |
|---|---|---|
| Lineage | Prior agents' implementation copied forward | Fresh implementation from `consolidation/solyra-master` plus direct upstream imports |
| Cutefish source | Already curated/consolidated | Complete upstream monorepo import with explicit pins |
| Shell integration | Some surfaces risked being detached models | New modules are compositor components using `ShellWindow` and D-Bus |
| Spotlight/Ask | Partly present in prior work | Implemented inside the compositor Island with real app/file/action search |
| Stage Manager | Previously repaired after being detached | Fresh compositor strip and real window presentation/activation state |
| Packaging | Existing baseline | Monorepo export fixed and validated in Debian 13 |
| Evidence | Prior VM screenshots | Fresh screenshots must come only from this branch |

## Remaining verification gates

These are not claimed complete until evidenced from this branch:

1. Finish every remaining package in the Debian matrix.
2. Rebuild the compositor package after the Stage Manager commit so the packaged binary includes it.
3. Build the live ISO.
4. Boot the result in a VM/headless scenario.
5. Capture fresh desktop, Island/Ask, widgets, Stage Manager, installer/setup and application screenshots.
6. Measure boot time, idle memory and installed/ISO size against the masterplan budgets.
7. Complete deeper Cupertino Settings and Rust terminal packaging integration.

## Notes

The old Arch/Hyprland/Quickshell tree is intentionally still present until the replacement image boots and the screenshot/performance gates pass; deleting it earlier would destroy the fallback before parity is proven.


## Current end-to-end verification update

Validation completed after the scratch rewrite:

- `cutefish-compositor` builds and packages successfully with the compositor Island, desktop widgets, Stage Manager, Super+Space, Super+T and nexiloop Terminal launch integration.
- `cutefish-terminal` now packages successfully after the Debian packaging dependency path was corrected.
- `cutefish-ghostty-vt` packages successfully through the pinned, signature-checked Zig toolchain.
- The Rust nexiloop Terminal and Rust applications compile in release mode and are packaged as `nexiloop-apps`.
- `nexiloop-integration` packages the settings bridge, Mac/Windows compatibility managers, systemd user services and D-Bus activation.
- The live image configuration now uses systemd, Debian 13 `trixie-security`, and monorepo-local Cutefish packages rather than unavailable upstream binary packages.
- Boot and login greetings use the canonical 19-entry nexiloop greeting list; the final greeting is `welcome home`.

The authoritative validation evidence is in the build logs and generated packages; this file is updated again when the final ISO/VM evidence is captured.
