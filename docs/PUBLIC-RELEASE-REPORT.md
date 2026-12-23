# nexiloopOS public release verification

**Status: not yet a release sign-off.** The verified ISO was built at
`e275faecaf7298a04faed10ac1c03b38ac4a3162`. Later visual fixes and the
compositor optimization are on the branch but were not part of that ISO.

## Build and installation

| Evidence | Result |
|---|---|
| [Package build 51326790103](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51326790103) | Success, `e275faeca` |
| [ISO build 51331549894](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894) | amd64 and arm64 builds and amd64 UEFI install passed; the separate virgl scenario job had not completed at verification time |
| [amd64 ISO artifact 17662602381](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894/artifacts/17662602381) | 1,380,270,080 bytes; downloaded and verified |
| [arm64 ISO artifact 17663080221](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894/artifacts/17663080221) | Built in CI; not installed locally |
| amd64 SHA-256 | `196c3ebca9eb957a7f0b15496fb573f67fd56b6ec8890f74b4c9ed97fc5fcfd3` |
| Fresh local amd64 install | QEMU/KVM + UEFI; 37.7 s from Install to Finished; 2,247 MiB installed root (`du -sxm`); rebooted and logged in with a password |
| [Latest code package build 51340767229](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51340767229) | `3b6225ba3`; pending when this report was written. No matching ISO verified. |

## First-login performance

Method: [donor TEST-REPORT.md](https://github.com/PupppyLoverr/Infi-AI/blob/3e06c4911cfd733a58bd8e6ac83219ab9b93f7c8/docs/consolidation/TEST-REPORT.md).
Three snapshot boots of the installed amd64 system with Setup Assistant open:
4 vCPUs, 4 GiB, 1920×1080 virtio VGA without 3D, no network. RAM is
`MemTotal - MemAvailable` at 62 s after kernel start. Busy CPU is the
sum of user, nice, system, IRQ, soft IRQ and steal ticks; the idle
interval is 62–82 s. Busy seconds sum across all vCPUs.

| Boot | RAM (MiB) | CPU busy through 62 s | CPU busy 62–82 s (% of one core) |
|---|---:|---:|---:|
| 1 | 890.62 | 40.11 s | 3.75% |
| 2 | 894.77 | 37.86 s | 1.65% |
| 3 | 894.66 | 37.20 s | 2.55% |
| **Median** | **894.66** | **37.86 s** | **2.55%** |

The donor's after median was 552 MiB, 14.05 s busy, and 0.80% over the
idle interval. The metrics and VM configuration match; the package set and
underlying builds differ, and these boots were not interleaved with donor
boots. The donor figures are not a controlled attribution to any one
component.

In a separate instrumented boot with Setup Assistant open, PSS at 62 s
was 281.2 MiB for the software-rendered compositor, 90.3 MiB for Setup
Assistant, and 82.6 MiB for Files (also the desktop shell). The compositor
used 15.22 CPU seconds; Setup Assistant and Files used 0.42 s and 0.19 s.
ModemManager was active despite its deferred boot configuration (6.4 MiB
PSS and 0.04 CPU seconds in that run); App Store refresh can start
PackageKit, but that is not evidence that it drove the first-login result.
The branch already carries the ISO performance hook, allocator/Mesa
environment, sysctl, oomd, PackageKit idle timeout, Chromium and mpv
settings. Glass and the frozen notch were not disabled.

### Compositor optimization experiment

`3b6225ba3` adapts `f03e0f2bf` from the Claude consolidation branch:
it simplifies the shared rounded-clip shader and defers linking the
external-texture program until first use. It does not remove clipping,
glass, or DMA-BUF support. Renderer internals, damage pixels, and window
visual pixels passed with the normal CI full-effects setting.

For the local A/B experiment, both variants ran the same installed ISO
with autologin and Setup Assistant, replacing just the compositor binary.
The control used an unpatched branch build. The boots were not interleaved,
so this measures the combined patch in this guest, not its individual
changes, nor final ISO performance.

| Boot | Control RAM (MiB) | Patched RAM (MiB) | Control CPU to 62 s | Patched CPU to 62 s | Control CPU 62–82 s | Patched CPU 62–82 s |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 899.90 | 854.31 | 25.98 s | 20.36 s | 0.80% | 1.50% |
| 2 | 898.52 | 861.94 | 26.62 s | 21.42 s | 0.85% | 0.90% |
| 3 | 882.24 | 855.55 | 25.24 s | 20.42 s | 0.75% | 2.20% |
| **Median** | **898.52** | **855.55** | **25.98 s** | **20.42 s** | **0.80%** | **1.50%** |

Idle percentages are of one core. The patch reduced median RAM by
42.97 MiB and first-minute busy CPU by 5.56 s in this experiment; the
short idle interval was noisier and its median was higher. This does not
explain the full gap to the donor or replace the exact-ISO baseline above.
Serial logs are in `/home/ubuntu/audit/public-release-validation/profile/`
under `control-{1,2,3}` and `optimized-{1,2,3}`.

## Consolidation ledger

Source selection follows the branch-audit synthesis; proposals were
checked against the public-release branch rather than counted as shipped.

| Area | Source | Public-release branch |
|---|---|---|
| Base and notch freeze | `grok-consolidation-of-branches-rewrite` `7db25e90a` | `b97159d58` preserves Grok's notch |
| Notes | `consolidation/nexiloop-debian-cutefish` `250ffa31d`, `a4245c03e` | `30ad9ab31`, Quiet 0.2.11 with nexiloop branding |
| Control Centre | Debian/Cutefish `1a4cad65f`, `98427485c` | `aa8695738`, floating tiles and tile polish |
| Glass strength | Debian/Cutefish `a8e724d7e`, `888eaa5dc` | `7fa004e69`, independent controls outside frozen notch code |
| Lock/login | Debian/Cutefish `888eaa5dc`, `ed980fbfd`, `9c738aa24`, `466106adb`, `ef3d86b5e`, `cf35cbfc3` plus Grok greeter/helper | `e55a38346`, layouts, Caps Lock, greeter cleanup and logind Unlock; `0369bec64`, independent Settings pane and greeter publication |
| Widgets and Xwayland | Debian/Cutefish `271b63071`, `64680dabd`, `ae37d9178`, `77ad0153b`, `9ebcbf67e`, `3e06c4911` | `a143a270e`, widget cards and repaint on change; `dd25f5240`, idle Xwayland |
| Dock | Debian/Cutefish `51a44f665` | `625d58679`, Minimal Dock in unified Settings |
| Mac/Windows support | Debian/Cutefish `233599c0e`, `44fc1389a`, `18abd4ef0`; Claude rewrite `f41a233c7b`, `cb5099548b` | `0b8bea2b0` stages Windows installers; `5ed4921c2` matches filename suffixes; `de80b44f8` cleans APT archives; `4a167683f` installs Wine32 on demand; `44e859dbd`, `7d79859c6` add Store sections and package metadata; `c8f1c3f51` updates terminology |
| Spotlight and clipboard | `claude-consolidation-rewrite-branches` `7e88244705`, `6d60dfd071` | `70e005666`, direct Super+Space dispatch; `719b5db08`, clipboard picker hunks |
| Files drop selection | `build/nexiloop-iso-20261220-5197f61` `9a965997` | `a5ea44886`, select dropped files once refresh completes |
| Terminal | Earlier direct-argv behavior; Debian/Cutefish `c04488f41` | `d140a58f0`, `8173efe63`, direct PTY argv without shell eval; `8ce579ec3`, touchpad scroll test |
| Branding and Launchpad | Debian/Cutefish `0a99d2a45`, `235601eeb`; existing Grok labels | `fb56c0dde`, Fastfetch; `e55c23ecb`, icons and hidden handler; `eea70475f`, remaining descriptions |

## Fixes from verification

- `e275faeca` makes the Terminal hang-up regression test independent of
  whether its temporary directory permits script execution.
- `10c19bcc3` corrects the Setup Assistant welcome text.
- `ed82b2f81` increases calendar card and text contrast on bright backgrounds.
- `2b6d79de5` gives the Caps Lock/password hint a dark rounded backing.

## Screenshot evidence

PNG directory: `/home/ubuntu/audit/public-release-shots/`.
Contact sheet: `/home/ubuntu/audit/public-release-shots/contact-sheet.jpg`.
These are local audit paths, not artifact download URLs. The screenshot
set includes captures from an instrumented VM as well as the installed ISO.

| Surface | Files |
|---|---|
| Login, wrong password/Caps Lock, first login | `01-installed-login.png`, `02-wrong-password-caps-lock.png`, `03-first-login.png` |
| Lock styles | `08-lock-{classic,depth,editorial,glance,big,banner,corner,card}.png` |
| Widgets, Dock, Control Centre | `04-desktop-widgets-dock-floating.png`, `09-dock-{docked,minimal,taskbar}.png`, `05-control-centre-recheck.png` |
| Notch | `07-notch-{black,glass,acrylic,frosted}.png` (Frosted shows fallback, not a fourth material) |
| Settings | `10-settings-lock-screen.png`, `10-settings-appearance.png`, `10-settings-glass-{1,2,3}.png` |
| Files, Terminal and Notes | `11-files.png`, `12-terminal-fastfetch-direct-argv.png`, `13-notes-{library,new}.png` |
| App Store and browser | `14-app-store-{fresh,mac,windows}.png`, `15-ask-browser.png` |
| Spotlight | `06-spotlight-real.png`, `06-spotlight-dbus.png` (activation exercised; clean results capture outstanding) |

## Known limits

- The frozen Grok notch renders Black, Liquid Glass and Acrylic. Requesting
  Frosted falls back to Black. The system Frosted Glass intensity control
  does not add a Frosted notch.
- The latest fixes require a matching CI package build, ISO, and installed
  visual retest. Some Settings and app captures contain other windows; the
  set is not a clean, full-coverage gallery. A saved-and-reopened Notes edit,
  clean Spotlight results, and a loaded browser page were not verified.
  Store tabs were opened, not a real Mac/Windows app installation.
- The bundled browser is nexiloop Ask, not the donor Hi-Fi replacement.
  No second Settings package, donor firmware-pruning hook or media-test
  workflow was imported. Donor notification Focus exceptions/banner Reply,
  floating bounds persistence, Files 0/1/N status and optional wallpapers
  were not transplanted.
