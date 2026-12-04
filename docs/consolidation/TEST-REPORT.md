# Consolidation Test Report

- **Branch:** `consolidation/nexiloop-debian-cutefish`
- **Base:** `grok-master-rewrite@f8e74b32208e6d05ee4cb60bfc990e3427cc8209`
- **Verified CI Run:** [GitHub Actions run 47261237251](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47261237251) (`bdccd2971534fe2a2e143a80c9e55ba5f56ee95b`) — **5/5 jobs green**

## Verified Locally & In CI (Passed)

| Check | Command / Job | Result |
|---|---|---|
| Grok notch untouched invariant | `git diff f8e74b32 -- os/cutefish/compositor/src/shell/island os/nexiloop/island \| wc -l` | **PASS** (`0` lines changed) |
| GPUI Notes build & unit tests | `cd apps/nexiloop-notes && cargo test --locked` | **PASS** (`2 passed, 0 failed`) |
| `os/nexiloop` Rust workspace (`compat-core`, `macapps`, `settingsd`, `winapps`, `wl-glass`) | `cd os/nexiloop && cargo test --locked --workspace` | **PASS** (`31 passed, 0 failed`, `0 warnings`) |
| Shell script static analysis | `shellcheck -S warning` on build/ISO/installer/hooks/launcher/isolation scripts | **PASS** (`0 warnings`) |
| Agent Desktop isolation & safe `Exec=` launcher | `os/nexiloop/agent-desktop/test-isolation.sh` | **PASS** (no `eval`, literal metacharacters, `bwrap`+`weston`, opt-in only) |
| Compositor C++20/Skia build + CTests (`amd64` & `arm64`) | `Debian 13 packages (amd64)` & `(arm64)` (`protocol_binding_test`, `notification_view_test`) | **PASS** (`1,193/1,193` targets compiled, CTests green on both arches) |
| All 11 required local `.deb`s + single-SHA manifest (`amd64` & `arm64`) | `tools/ci/manifest.py verify` | **PASS** (`11/11` packages verified against `bdccd2971`) |
| Debian 13 live ISO (`amd64`) | `Debian 13 ISO & UEFI verify (amd64)` | **PASS** (`929,038,336` bytes / `929 MB`, ≤ 2.00 GB) |
| Debian 13 live ISO (`arm64`) | `Debian 13 ISO & UEFI verify (arm64)` | **PASS** (`875,991,897` bytes / `876 MB`, ≤ 2.00 GB) |
| `amd64` OVMF UEFI disposable-disk install & reboot | `os/nexiloop/iso/install-to-disk.sh` | **PASS** (`fast_install_copy_s=1.54` ≤ 20 s; `installed_rootfs_mb=1973` ≤ 2,000 MB; reached `cutefish-dm.service` & `ttyS0` login) |
| Live KVM-booted 1920x1080 desktop & all 29 surfaces | Booted `nexiloopOS-1.0-debian13-amd64.iso` (`bdccd2971`) under KVM + OVMF | **PASS** (29 individual 1920x1080 screenshots verified: clean desktop, Grok notch Home/Shelf/Widgets/HUD/Approval, Control Center, Notification Center, Spotlight, Launchpad, Winter scene, Setup Assistant, Lock Screen, Cupertino Settings Account/Notch/Appearance, Cutefish Settings, both Terminals, Files with named Tags, WPE Ask Browser, Isolated Agent Desktop, and all 7 stock Cutefish apps) |
| Phase 4 legacy Arch/Solyra retirement | `git rm -rf base comp shell iso .github/workflows/{ci,disk,iso,measure,vm}.yml` | **PASS** (`5,877` obsolete Arch/Niri/Quickshell/Solyra files retired; zero active Debian references) |

## Remaining Environment-Dependent Notes

- **GPU-backed §9 memory budgets** (150–200 MB idle PSS at 60 s, <1 GB 10-app PSS): requires a GPU-attached host (current VM has no GPU; software rendering is not counted as GPU budget evidence).
- **GPUI Notes on GPU-less VMs:** `nexiloop-notes` (GPUI) requires a Vulkan ICD (`lavapipe`/GPU) at runtime; on this GPU-less KVM VM (`virtio-vga` without `mesa-vulkan-drivers`), GPUI exits with `Unable to init GPU context: NoSupportedDeviceFound`.
