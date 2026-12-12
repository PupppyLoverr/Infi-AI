# Consolidation Ledger

Tracks every migrated, adapted, reimplemented, excluded, or retired item on `consolidation/nexiloop-debian-cutefish`.

## Follow-up audit against the original sources and newer work

`SOURCES.md` is a baseline, not a list of moving heads. The newer Grok tip
`5edf713bd` adds window controls beyond `f8e74b322`. The follow-up integrates
compatible changes by subsystem, not by merging entire replacement desktops.
The original untouched-notch check below predates the authorized widget/theme additions.

| Additional `wip/nexiloop-*` refs | Integrated or reconciled |
|---|---|
| `store` 1a7a25d67 | Native Debian/Flatpak catalog, cache, search, launch, install/remove and updates. |
| `spotlight` f28e9dae9, `browser` ddbb55dad | Search index, previews, calculator and Hi-Fi Ask dispatch. Keep the native Hi-Fi browser and its approval model, not a second browser. |
| `perf` 4e0b9b3aa, `fix` 4a7f7b4f9 | CPU renderer, damage and blur work, shared-memory toolkit path, lazy services. Preserve the GL path on 3D hardware. |
| `desktops` 11079b501, `gestures` 4eb5e7aa8, `dock` 60700df9d, `finder` ce6ff3469 | Desktop switcher, gestures, alternate taskbar, file manager and shell actions. |
| `agentdesk` 5f99c3305 | Private Weston session, viewer, controls, network/drop switches and resource limits. |
| `gpu`, `hw`, `lights`, `phone` 4b86d9a88 | Shared window controls, driver and health tools, pairing and setup options. |
| `fontbatt`, `gaming`, `install` bf6f7902f, `brand` 0fef73a10 | Fonts, power profiles, controller mode, migration/installation entry points and branding. Optional large packages still install on demand. |

The shared hashes are aliases, not independent implementations. See `TEST-REPORT.md`
for what was actually exercised; inclusion is not hardware certification.

## Original migration

| Phase | Source | SHA | Item / Path | Action | Reason | Verification |
|---|---|---|---|---|---|---|
| 0 | A (`grok-master-rewrite`) | `f8e74b32` | Entire base tree including 9-file notch/island, lock, compositor, apps, compat | Base | Deepest modular notch, shell, WPE Ask, 16 Cupertino panes, Reef/Darling/Wine, Agent Desktop | Verified frozen SHA |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` | Copied | Authoritative Debian/Cutefish masterplan (blob `989b62ad`) | Blob verified |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `references/{cupertino,user-attachments,xnu/desktop.jpg}`, `docs/ref/glass-{dark,light}-ref.jpg` | Copied | Complete visual reference set | Files checked in |
| 0 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `os/cutefish/UPSTREAM.md`, `tools/cutefish-sync.sh` | Adapted | Reconciled directory names to Grok's 22 `os/cutefish/*` subtrees | Directory listing verified |
| 0 | I (`capy-rewrite`) | `e685b441` | `docs/DROPPY-NOTCH.md` | Copied | Reference spec only; Grok's exact notch untouched | File checked in |
| 0 | B (`devin-nexiloopOS-rewrite`) | `55ab037c` | `THIRD_PARTY.md` Debian/Cutefish/Cupertino/compat/protocol notices | Merged | Complete license & copyright attribution | Merged into `THIRD_PARTY.md` |
| 0 | E (`cursor/nexiloop-cua-isolated-e70f`) | `344a3717` | Entire branch | Excluded | Exact commit & tree alias of D | Tree hash verified |
| 0 | G (`antigravity/nexiloop-debian-cutefish-rewrite`) | `ab1e6b6a` | Entire branch | Excluded (covered via J) | Identical production source to J | Tree diff verified |
| 1 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `apps/nexiloop-notes` + `debian/` packaging + `os/nexiloop/branding/icons/editor.png` | Ported | Required GPUI Notes app + `.deb` packaging in `nexiloop.list.chroot` | `cargo test --locked`: 2/2 pass |
| 1 | J (`nexiloop-debian-cutefish`) | `4fe9ef1b` | `.github/workflows/{debs,debian}.yml`, `tools/ci/{nxp-report,measure_shot,boot-time,vm-driver}.py` | Adapted | Single-SHA amd64+arm64 package/ISO CI with `manifest.json`, `libdbus-1-dev`, required `nexiloop-notes`, no self-commit | Validated scripts + structure |
| 1 | H (`antigravity/nexiloop-debian-cutefish`) | `46d7e3b6` | `os/nexiloop/iso/install-to-disk.sh` + OVMF UEFI install/reboot CI step (`3658e7b57`) | Ported | Timed disposable-disk UEFI install & reboot check | `shellcheck -S warning` clean |
| 1 | A (`grok-master-rewrite`) | `f8e74b32` | `os/nexiloop/iso/build.sh`, `os/nexiloop/iso/hooks/0600-nexiloop-slim.hook.chroot`, `os/nexiloop/build-debs.sh` | Adapted | Multi-arch support, exclude `firmware-b43-installer`, emit `manifest.json`, ~110 MB size trim for <=2.00 GB decimal | `shellcheck -S warning` clean |
| 2 | B (`devin-nexiloopOS-rewrite`) | `d778fb8fd`, `dc7bce9cf` | `os/cutefish/compositor/{protocols/ext-background-effect-v1.xml,src/wayland/protocols/background_effect.{h,cpp},src/wayland/protocol_globals.cpp,CMakeLists.txt}` | Ported | Standard Wayland `ext-background-effect-v1` blur alongside Cutefish/kwin blur | Wired & registered in `knownInterfaces()` |
| 2 | B (`devin-nexiloopOS-rewrite`) | `e979a85cf` | `os/cutefish/compositor/src/wm/shell_surface.{h,cpp}` | Ported | Coalesce nested `ScopedConfigure` scopes instead of crashing on `assert(!m_scopedConfigure)` | Verified against Grok's `shell_surface.cpp` |
| 2 | B (`devin-nexiloopOS-rewrite`) | `96e347309` | Stage Manager refresh re-entry | Already in base | Grok's `stage_manager.cpp` already posts `arrange()` async via `core::mainLoop()->post` | Inspected line 189 |
| 2 | C (`reference/reused-debian-cutefish`) | `3bca47f3b` | Spotlight shortcut binding | Already in base | Grok's `accelerator_table.h` already binds `Super+Space`/`Cmd+Space` -> `ToggleSpotlight` and `Super+T`/`Ctrl+Alt+T` -> `OpenTerminal` | Inspected `accelerator_table.h` |
| 2 | D/F (`cursor/nexiloop-debian-cutefish-f1bb`) | `44d5e2182` | Narrow-label dock tooltip panic | Skipped (legacy) | Applies only to legacy Rust `shell/panel/src/dock.rs` (retired in Phase 4), not Cutefish C++ dock | Inspected commit diff |
| 2 | A (`grok-master-rewrite`) | `f8e74b32` | `os/cutefish/compositor/tests/{protocol_interfaces.h,shell/notification_view_test.cpp}` | Fixed | Register `ext_background_effect_manager_v1` + `org_kde_kwin_blur_manager` in `knownInterfaces()`; update notification glass test to match `applyMaterial()` Liquid Glass defaults (0.5 tint, 1.45 sat) | Fixes both pre-existing compositor CTests |
| 3 | A (`grok-master-rewrite`) | `47253fa0a` | `os/nexiloop/branding/bin/nexiloop-open-terminal` | Replaced | Removed shell `eval` Exec= parsing; replaced with safe Python `shlex.split` + `os.execvp` | `test-isolation.sh` + `shellcheck` pass |
| 3 | A (`grok-master-rewrite`) | `f8e74b32` | `os/nexiloop/settingsd/src/{main.rs,displays.rs}` | Fixed | Merged unreachable `island.conf` arm (`enabled`/`hud`), fixed unused `height` warning, added keyboard-layout bridge (`setLayouts`) with input sanitization | `cargo test --locked`: 31/31 pass, 0 warnings |
| 3 | A (`grok-master-rewrite`) | `f8e74b32` | `os/cutefish/compositor/src/shell/island/island.cpp` | Preserved (security) | Kept `answerApproval` click-only (not on D-Bus) so agents cannot self-approve; Grok's exact notch untouched | Inspected line 663 |
| 3 | A (`grok-master-rewrite`) | `f8e74b32` | `os/cutefish/filemanager/src/model/places.cpp` | Fixed | Added named tags (`Work`, `Important`, `Project`, `Design`, `Family`, `Trips`) to Files sidebar | Matches `tagbar.cpp` default tags |
| 3 | D (`cursor-debian-cutefish-rewrite`) | `344a37173` | `os/cutefish/computer-use/debian/*`, `os/nexiloop/agent-desktop/test-isolation.sh` | Adapted | Packaged `cutefish-computer-use` into `.deb`; added denied-case/isolation checks for single service (no second server) | `test-isolation.sh` + `shellcheck` pass |
| 3 | H (`antigravity/nexiloop-debian-cutefish`) | `63ca6af2f` | `docs/consolidation/COMPANION-DEVICES.md` | Documented | Scoped UTM VM & authenticated Remote PWA per Masterplan §9b | File checked in |
| 4 | Legacy Arch/Solyra | `HEAD` | `base/`, `comp/`, `shell/`, `iso/`, `.github/workflows/{ci,disk,iso,measure,vm}.yml` | Retired (deleted) | Removed 5,877 obsolete Arch/Niri/Quickshell/Solyra files after green Debian 13 amd64+arm64 package, ISO, and OVMF UEFI CI gate (`run 47261237251`) | Verified zero active Debian references |
| 5 | All | `HEAD` | `README.md`, `docs/consolidation/{COMPONENTS,TEST-REPORT,ARTIFACTS}.md` | Verified | Updated README to Debian 13 + Cutefish; recorded 5/5 green CI (`run 47261237251`), exact-SHA artifacts, and 29 individual live 1920×1080 KVM surface screenshots | CI 5/5 green; 29 live surface shots; notch diff = 0 |
| 3 | B (`devin-nexiloopOS-rewrite`) | `973887fa4` | `os/cutefish/compositor/src/shell/controlcenter/control_center_view.cpp` | Ported | Keep Display & Sound sliders visible at 0.55 opacity when hardware backlight/sink is unavailable | Code inspected |
| 1-5 | CI / Packaging | `HEAD` | `.github/workflows/{debs,debian}.yml`, `ci/pack-*.sh`, `ci/install-build-deps.sh`, `apps/nexiloop-notes/debian/control` | Optimized | Fast Cutefish APT dev deps + ccache + multi-arch `ci/pack-*.sh` + `libxkbcommon-x11-dev` + sequential `debs.yml -> debian.yml` trigger | Pushing to run full CI build |
