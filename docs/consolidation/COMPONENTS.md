# Single-Owner Component Inventory

Every responsibility on `consolidation/nexiloop-debian-cutefish` has exactly one owner (preserving intentionally distinct apps where required by `docs/MASTERPLAN-DEBIAN-CUTEFISH.md`).

| Responsibility | Owner Path | Debian Package | Distinct Companion (if intentional) |
|---|---|---|---|
| Wayland compositor & native shell | `os/cutefish/compositor` | `nexiloop-compositor` | — |
| Dynamic Island / Notch (exact Grok) | `os/cutefish/compositor/src/shell/island/*` + `os/nexiloop/island/*` | `nexiloop-compositor` + `nexiloop-branding` | — |
| Lock screen & greetings | `os/cutefish/compositor/src/auth/*` + `os/cutefish/plymouth-theme` | `nexiloop-compositor` + `nexiloop-branding` | — |
| Backdrop glass protocols | `cutefish-surface-blur-v1`, `ext-background-effect-v1`, `org-kde-kwin-blur`, `os/nexiloop/wl-glass` | `nexiloop-compositor` | — |
| Stage Manager & Snap Layouts | `os/cutefish/compositor/src/shell/{stagemanager,snaplayouts}` | `nexiloop-compositor` | — |
| Spotlight & Desktop Widgets | `os/cutefish/compositor/src/shell/{spotlight,desktopwidgets}` | `nexiloop-compositor` | — |
| Files / Finder | `os/cutefish/filemanager` | `nexiloop-filemanager` | — |
| Default Terminal | `apps/terminal` (Rust + zgx + Luau) | `nexiloop-terminal` | Cutefish Terminal (Basic): `os/cutefish/terminal` |
| Markdown Notes (required) | `apps/nexiloop-notes` (Rust + GPUI) | `nexiloop-notes` | — |
| Hi-Fi browser (shared Cutefish WebKit) | `os/nexiloop/hifi` | `nexiloop-hifi` (provides `nexiloop-ask`) | — |
| Settings frontend & bridge | `third-party/cupertino` + `os/nexiloop/settingsd` | `cupertino-settings` + `nexiloop-settingsd` | Cutefish Settings (stock): `os/cutefish/settings` |
| Setup Assistant & Installer | `os/nexiloop/iso/install-to-disk.sh` + `os/cutefish/installer` | `nexiloop-setup-assistant` | — |
| Mac Apps compatibility | `os/nexiloop/macapps` + `os/nexiloop/compat-core` (Reef + Darling) | `nexiloop-macapps` | — |
| Windows Apps compatibility | `os/nexiloop/winapps` + `os/nexiloop/compat-core` (Wine/DXVK/Proton) | `nexiloop-winapps` | — |
| Agent Desktop & MCP | `os/nexiloop/agent-desktop` (Weston + bwrap) + `os/cutefish/computer-use` | `cutefish-computer-use` | — |
| Single-SHA CI & UEFI harness | `.github/workflows/{debs,debian}.yml`, `os/nexiloop/iso/build.sh` | — | — |
