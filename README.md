# nexiloopOS (Infi-AI)

Debian 13 (Trixie) + Cutefish desktop operating system, consolidated on `consolidation/nexiloop-debian-cutefish` from `grok-master-rewrite@f8e74b32`.

## Architecture

- **Base OS:** Debian 13 Trixie (`amd64` and `arm64`), live-build hybrid ISO (`os/nexiloop/iso/build.sh`) + UEFI/BIOS installer (`os/nexiloop/iso/install-to-disk.sh`).
- **Compositor & Native Shell (`os/cutefish/compositor`):** Single C++/Skia Wayland compositor owning the menu bar (`nL` plain-text mark), Dock + Downloads stack + optional taskbar (`dock/taskbar/`), **Dynamic Island / Notch** (9 modular C++ files + 127 Solar SVGs under `os/nexiloop/island/`), Spotlight, Control Center, Snap Layouts, Stage Manager with live per-window thumbnails, desktop widgets, decoration scenes, and lock screen (Lyrics, Playing Next, Editorial, Glance, depth).
- **Glass & Blur:** Cutefish private `cutefish-surface-blur-v1`, standard Wayland `ext-background-effect-v1`, and `org-kde-kwin-blur`, plus Rust client helper `os/nexiloop/wl-glass`.
- **Applications:**
  - **Files:** Cutefish Files (`os/cutefish/filemanager`) with Columns, Gallery, colour & named sidebar tags, Drag & Collect (`shelf.json`), and Mac/Windows Apps places.
  - **Terminals (both kept distinct):** `nexiloop-terminal` (`apps/terminal`, Rust + zgx + Luau, default) and Cutefish Terminal Basic (`os/cutefish/terminal`).
  - **Notes:** Native Rust + GPUI Markdown editor (`apps/nexiloop-notes`, required `.deb`).
  - **Hi-Fi Browser:** WPE WebKit as a shared library (`os/nexiloop/hifi`: Spaces, vertical and pinned tabs, sleeping tabs, agent panel with approvals and undo, agent Spaces via `hifi-browser`, Firefox/Chromium import).
  - **Settings:** Cupertino Settings (`third-party/cupertino`, default) + Cutefish Settings (`os/cutefish/settings`, stock) unified through one Rust bridge (`os/nexiloop/settingsd`).
  - **Compatibility Layers:** Reef + Darling (`os/nexiloop/macapps`) and Wine/DXVK/Proton (`os/nexiloop/winapps`), sharing `os/nexiloop/compat-core`.
  - **Agents:** Opt-in isolated Agent Desktop (`os/nexiloop/agent-desktop`: nested Weston + bubblewrap) + `os/cutefish/computer-use` (click-only Island approvals).

## Local Checks

```bash
# Rust workspaces
(cd os/nexiloop && cargo test --locked --workspace)
(cd apps/nexiloop-notes && cargo test --locked)

# Shell & isolation checks
shellcheck -S warning os/nexiloop/build-debs.sh os/nexiloop/iso/build.sh \
  os/nexiloop/iso/install-to-disk.sh os/nexiloop/iso/hooks/*.hook.chroot \
  os/nexiloop/branding/bin/nexiloop-open-terminal os/nexiloop/agent-desktop/test-isolation.sh
os/nexiloop/agent-desktop/test-isolation.sh
```

## Consolidation Docs

- `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` — authoritative specification.
- `docs/consolidation/SOURCES.md` — all 12 frozen source branch SHAs.
- `docs/consolidation/LEDGER.md` — per-phase migration, adaptation, and exclusion log.
- `docs/consolidation/COMPONENTS.md` — single-owner component inventory.
- `docs/consolidation/TEST-REPORT.md` — verified local tests and pending CI/GPU checks.
- `docs/consolidation/ARTIFACTS.md` — packages, workflows, and provenance manifest spec.
