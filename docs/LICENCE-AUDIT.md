# nexiloopOS (Debian 13 + Cutefish) — Step 0 Licence Audit

Audited: 30 Nov 2026 against pinned upstream snapshots in `os/cutefish/UPSTREAM.md` and `third-party/cupertino/UPSTREAM.md`.

## 1. Per-Component Licence Inventory

| Component | Source / Directory | Upstream Licence | Compatibility & Obligations |
|---|---|---|---|
| **Debian 13 (`trixie`) base** | Debian archive | DFSG-compliant (GPL, LGPL, MIT, BSD, Apache-2.0, etc.) | Standard Debian copyright preservation in `/usr/share/doc/*/copyright` |
| **cutefish-toolkit** | `os/cutefish/toolkit` | BSD-3-Clause (+ bundled Skia BSD-3-Clause) | Permissive; compatible with GPL-3.0; retain LICENSE notice |
| **cutefish-compositor** | `os/cutefish/compositor` | BSD-3-Clause + APSL-2.0 (single file, `LICENSE.apsl`) + Chromium BSD-3 (`LICENSE.chromium`) + Sommelier BSD-3 (`LICENSE.sommelier`) | Separate binary process communicating over Wayland IPC (not statically linked with GPL-3 binaries); retain `LICENSE`, `LICENSE.apsl`, `LICENSE.chromium`, `LICENSE.sommelier` verbatim in package `/usr/share/doc/cutefish-compositor/` |
| **cutefish-core, cutefish-dm, cutefish-framework, cutefish-installer, cutefish-computer-use, filemanager, xdg-desktop-portal-cutefish, qt-plugins, text-editor, preview, video-player, calendar, calculator, clock, disk-utility, system-monitor** | `os/cutefish/*` | BSD-3-Clause | Permissive; compatible with GPL-3.0; retain copyright notices |
| **Cutefish Terminal** (`Terminal (Basic)`) | `os/cutefish/terminal` | MIT (+ `libghostty-vt` MIT) | Permissive; retain MIT licence notices |
| **Cutefish Icons** (fallback base) | APT `cutefish-icons` | GPL-3.0 | Compatible; overridden by original nexiloopOS SVG/PNG icons (`os/nexiloop/branding`) |
| **Cutefish WebKit (`cutefish-webkit`)** | APT `cutefish-webkit` | LGPL-2.1 / BSD-2-Clause (WPE WebKit) | Dynamically linked; source availability respected via upstream/Debian |
| **nexiloop Terminal (`apps/terminal`)** | `apps/terminal` | GPL-3.0-only AND MIT (zgx) | Separate Wayland client process; linked only to `nexiloop-wl-glass` (MIT/BSD-3) |
| **Cupertino Settings** | `third-party/cupertino/crates/cupertino-settings` | GPL-3.0-or-later (CupertinoKit crates MPL-2.0) | Separate Wayland client process communicating over D-Bus (`org.cupertino.Session1`) & Wayland; compatible with `nexiloop-wl-glass` (MIT/BSD-3) |
| **nexiloop-settingsd, nexiloop-wl-glass, nexiloop-macapps, nexiloop-winapps, nexiloop-remote, nexiloop-setup** | `os/nexiloop/*` | BSD-3-Clause / GPL-3.0-or-later (see per-crate manifests) | Original nexiloopOS code |
| **Darling (`nexiloop-macapps` backend)** | Debian / upstream Darling | GPL-3.0 | Separate runtime / process execution; cleanly isolated behind `macapps-backend` interface so Reef can plug in if ever released under a shippable licence |
| **Wine, DXVK, VKD3D-Proton, umu-launcher** | Debian / upstream | LGPL-2.1 (Wine, VKD3D), zlib (DXVK), GPL-3.0 (umu) | Standard Linux user-space compatibility packages |
| **Apple / pearOS Assets & Fonts (Rule D11)** | `os/nexiloop/branding`, `assets/` | **ZERO Apple or pearOS artwork, icons, wallpapers, code, or proprietary fonts shipped.** | Default UI font is **Inter** (SIL OFL 1.1) + **Geist** (SIL OFL 1.1). SF Pro is only referenced if explicitly installed by the end user in `~/.local/share/fonts/`. **Reef** is NOT bundled (closed source/unreleased). |

## 2. Audit Verdict

**GO — Clear for Distribution.**
- No licence incompatibilities exist: the single APSL-2.0 file lives exclusively inside `cutefish-compositor` (which communicates with GPL-3.0 apps like Cupertino Settings and nexiloop Terminal strictly across standard Wayland socket IPC and D-Bus, constituting aggregate distribution of independent programs rather than a single combined binary).
- All upstream licence texts (`LICENSE`, `LICENSE.apsl`, `LICENSE.chromium`, `LICENSE.sommelier`) are preserved in their respective Debian `debian/copyright` files and installed into `/usr/share/doc/<pkg>/copyright`.
- Zero proprietary Apple or pearOS binary assets, icons, wallpapers, or fonts are included.
