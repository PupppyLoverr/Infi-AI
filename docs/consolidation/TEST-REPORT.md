# Consolidation Test Report

- **Branch:** `consolidation/nexiloop-debian-cutefish`
- **Base:** `grok-master-rewrite@f8e74b32208e6d05ee4cb60bfc990e3427cc8209`
- **Verified CI Run:** [GitHub Actions run 47261237251](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47261237251) (`bdccd2971534fe2a2e143a80c9e55ba5f56ee95b`) — **5/5 jobs green**

## Follow-up checks (Debian 13 amd64)

* Toolkit: 747 passed, one theme-icon test skipped. Plate tests explicitly
  select uncoloured controls; coloured tests check the 22 px cells and shared hover.
* Terminal: 21 tests passed. Cupertino Settings: 21. Notes: 2.
  Installer: 38. File manager: 34 with locale
  configured. Hi-Fi: four suites. Store: catalog and a local Flatpak repository
  transaction (install, check content, update, check content, remove). The catalog
  rendered in the VM; this is not a remote Flathub install test.
* Compositor: the visual test hit the interactive resize deadline under CPU load.
  After presenting the initial frame before dragging and requesting EGL for
  subsurface clients only, the focused suite passed three consecutive runs.
  The scheduler suite has 41 passing cases, including callback-only commits,
  resize, uploads, pending presentation feedback and in-flight callbacks.
* Agent Desktop: start, stop, pause, resume, network and drop options, file
  round trip, Weston window and screenshot. The viewer cleared its picture
  on stop and resumed after restart. Static isolation checks passed.
* Branding: installation and removal with both Debian and Cutefish diversion owners.
* The new UEFI check requires an actual serial login prompt, not a timeout.
  Local smoke test with the **old** image: 3.20 s copy, 1,973 MiB root,
  reached login. Only amd64 has the OVMF disk check. An ARM64 UTM bundle
  passed `qemu-img check`, not a physical Apple Silicon boot.

### Whole guest at first login

Compared the [previous amd64 Hi-Fi release](https://github.com/PupppyLoverr/Infi-AI/actions/runs/47634919323)
with a local build of `c0fae1615` (same ISO size and extracted root size as
[the CI build](https://github.com/PupppyLoverr/Infi-AI/actions/runs/48941311801)).
Both disposable UEFI disks showed the Setup Assistant on first boot.
KVM, 4 vCPUs, 4 GiB, 1920×1080 virtio VGA without 3D, no network.
Three snapshot boots per disk, alternating the order, median values:

| Guest metric | Before | After |
|---|---:|---:|
| Total minus available RAM around 62 s after kernel start | 831 MiB | 552 MiB |
| Busy CPU time through that sample | 28.21 s | 14.05 s |
| Busy CPU over the next 20 s (% of one core) | 1.25% | 0.80% |
| Kernel start to Setup Assistant process start | 8.84 s | 6.52 s |

Busy time sums the user, nice, system, IRQ, soft IRQ and steal fields in
`/proc/stat` at 100 Hz. The short idle intervals are noisy. Process start
is field 22 of `/proc/PID/stat` in a separate three boots per disk; this
doesn't measure time to first interaction. The single ISO builds measured
932,184,064 vs 924,844,032 bytes, and `du -sm` on the unpacked ext4 roots
reported 1,980 vs 1,973 MiB. The new build includes Mesa Vulkan and Flatpak.

### Matched desktop run

In a 1920×1080 KVM guest without accelerated 3D, restart the display
manager, time its user Wayland socket, wait 15 seconds, read `smaps_rollup`
and measure process ticks over the next 20 seconds (100 Hz). Only the
compositor binary was switched. Results are not whole-system measurements.

| Metric | Previous | Updated |
|---|---:|---:|
| Compositor PSS | 276,680 KiB | 115,314 KiB |
| Compositor RSS | 299,012 KiB | 137,316 KiB |
| CPU time through first sample | 9.46 s | 1.73 s |
| CPU time over idle interval | 0.01 s | 0.02 s |
| Display manager restart to socket | 457 ms | 556 ms |

Less startup CPU work does not establish faster boot. The socket timing
regressed in this sample and idle CPU is near the measurement limit.

### Idle Notes window, separate compositor comparison

With Notes visible on software Vulkan, the client requested a new frame
callback after each completion without changing pixels. Each commit also
invalidated the entire server decoration. Updating that geometry only when
it changes lets the display service callbacks at the draw deadline without a
render or flip. Actual damage, captures, uploads and presentation feedback
still take the rendering path.

Using the same guest and Notes package, restart the display manager for each
compositor, wait 12 s, start Notes with `WAYLAND_DEBUG=1`, settle for 10 s
and count user + system ticks for 30 s (100 Hz). Against the CPU renderer
before both fixes, compositor CPU went from 2,974 to 91 ticks (99% to 3%
of one core). Notes itself used 19 vs 61 ticks. Wayland tracing confirmed
callbacks continued, and the final compositor PSS with Notes visible was
130,045 vs 125,079 KiB before. These are single runs, not system-wide results.

## Idle desktop: widgets and Xwayland (12 December)

amd64 KVM guest, 4 vCPU, 4 GiB, software rendering, live session with a Terminal open. Compositor
CPU is user + system ticks (100 Hz) over 60 s. Single boots.

| Desktop widgets | CPU ticks / 60 s before | after | Compositor PSS after |
|---|---:|---:|---:|
| None | 4 | not rerun | 120,979 KiB (before) |
| Six static (calendar, weather, battery, world clock, reminders, notes) | 31 | 23 | 126,107 KiB |
| All eight (adds System and Now Playing) | 331 | 13 | 127,810 KiB |

Before, every 5 s refresh repainted all cards and their blur. Now a card is repainted only when
its text changes. The "default" row of the earlier run (105 ticks) is not comparable: it includes
login settling.

Xwayland was started about a minute after login by a client that connected and left, and then
stayed for the session at 59,366 KiB PSS (65,420 KiB RSS). With the idle stop it logged
`Xwayland idle: stopped until the next X11 client` 60 s after becoming ready and was gone from the
process list. Largest processes afterwards: compositor 128,259 KiB, packagekitd 27,922,
file manager 20,757, cutefish-services 9,179, NetworkManager 9,117, wireplumber 7,275,
xdg-desktop-portal 6,524 (PSS). Not tested live: an X11 app started after the stop (covered by
the unit test only).

## Historical checks for the CI build above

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
- **GPUI Notes on GPU-less VMs:** reproduced `NoSupportedDeviceFound` without
  an ICD and verified Notes renders with Mesa's software Vulkan driver in the
  same KVM guest. The package now requires an ICD and the ISO retains Mesa.
