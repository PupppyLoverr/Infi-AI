# Consolidation Ledger

Tracks every migrated, adapted, reimplemented, excluded, or retired item on `consolidation/nexiloop-debian-cutefish`.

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
