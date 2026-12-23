# nexiloopOS public release verification

**Status: test candidate, not public release sign-off.** The downloadable build
verified here is `50b8f2d36`. Later test-harness and documentation commits
are not part of those downloads. GitHub sign-in is required; artifacts expire.

## Rebuilt images: 50b8f2d36

Both [ISO jobs](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51391622375)
used both package sets from [51391622252](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51391622252).
Both downloaded images passed `sha256sum -c` and include `fonts-alee` 13.3.

| ISO | Bytes | Manifest rows | SHA-256 |
|---|---:|---:|---|
| [amd64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51391622375/artifacts/17703276315) | 1,018,167,296 | 908 | `130f27f6ff9807fc77fc1af917102b1b0b1827efe4cdbc5b5848524c8034c79d` |
| [arm64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51391622375/artifacts/17703261161) | 1,037,615,104 | 896 | `14d668b39bc1ddff41a8f234d41a6a630b4c4feec76191283a65867a8c4c2a83` |

### Installation and first login

[CI UEFI installation and reboot](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51391622375/job/158914360720)
passed. Locally the amd64 installer took 53.3 seconds from Install to Finished;
root occupied 2,250 MiB, 202 MiB above the 2 GiB target. Password login
reached Setup Assistant and the Korean greeting rendered without manual changes.
The installed disk was instrumented for sampling and booted in snapshots
(4 vCPUs, 4 GiB RAM, UEFI/KVM, virtio 1920×1080). Other VM work ran
concurrently; do not interpret small differences as performance improvements.

| Boot | RAM at 62 s (MiB) | Busy CPU through 62 s (s) | CPU 62–82 s (% one core) |
|---|---:|---:|---:|
| 1 | 863.12 | 35.15 | 1.15 |
| 2 | 858.88 | 42.24 | 1.60 |
| 3 | 868.32 | 32.21 | 0.25 |
| Median | 863.12 | 35.15 | 1.15 |

The unmodified arm64 ISO reached the live desktop and installer via AAVMF
UEFI, QEMU TCG, Cortex-A72, 2 vCPUs, 4 GiB and `-icount shift=1,sleep=off`.
This does not verify ARM disk installation, normal-speed emulation or hardware.

### Desktop evidence and release gates

The original hosted desktop job was cancelled after the install check because
it used the same flawed harness as the previous timeout. See the separate
CI evidence below. No full desktop feature pass is claimed.

- Local corrected P5: Alt+Space opened Spotlight on the Command layout;
  opposite wheel directions moved Settings; Ask downloaded a 65,536-byte
  file matching the source and recorded its path in history.
- Bookmarks, Files tags and the notification panel are captures, not
  automated passes. No end-to-end inline reply was demonstrated.
- Notes reopened the saved title and body. Ask rendered local HTTP content.
  The Store showed its offline state. No online catalogue or purchase was tested.
- The session gallery has 124 PNGs including 28 Settings panes, 17 setup pages,
  eight lock layouts, Dock variants, Control Centre, notch states, app windows,
  installed boots and the arm64 installer. Some views are empty states.
  Live unlock is not an installed password check. See older evidence below.
- Physical GPU, Wi-Fi, Bluetooth, phone pairing, printing, suspend, migration,
  broad Wine/Reef support, AI services and agent isolation need independent
  validation before public sign-off. The 13-path Grok notch freeze passed.

## Hosted retakes: eb9c8d505

[Notch freeze](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51445019572)
and [CI](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51445019587)
passed, including both ISO builds and amd64 UEFI installation and reboot.
All eight scenario groups exited zero. The [162 captures](https://github.com/PupppyLoverr/Infi-AI/tree/18f5ac834/docs/shots/consolidation/ci-latest)
and [raw logs](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51445019587/artifacts/17714329596)
are separate from the verified downloads above.

- G6 shows the Dock below Settings. SP1 shows Spotlight.
- SL1 shows the Qt Snap Layouts popover. SV1 shows Text Editor snapped
  left with Calculator offered on the right, not yet selected.
- T02–05 show GTK 3 Widget Factory, a GTK 4 dialog, Qt 6 settings and
  XWayland xclock. These test apps were installed in the disposable VM.
- Spotlight, wheel scrolling and Ask download checks passed. Bookmarks,
  Files tags and notification reply remain screenshots only.

Live session PSS missed both budgets: 414 MB idle (target 200 MB) and
1,319 MB with apps (target 1,024 MB). Summed package Installed-Size was
2,321 MiB (2.43 GB decimal; target 2.0 GB). These are not installed boot
measurements. The successful workflow does not enforce these targets.

## Separate CI evidence: 84f63c103

[Run 51429773663](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51429773663)
passed its package gate, both image jobs, amd64 UEFI installation and
[desktop job](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51429773663/job/158925532729).
All eight scripts exited zero. This is not the revision of the downloads above.
[161 published captures](https://github.com/PupppyLoverr/Infi-AI/tree/3f2afed31/docs/shots/consolidation/ci-latest)
include boot and probe frames; [raw scenario artifact](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51429773663/artifacts/17708214519).

| Group | Evidence and limits |
|---|---|
| Fixtures | Demo media and calendar files staged; mpv and playerctl found. |
| P5 | Spotlight and wheel movement passed; Ask file and history matched. Bookmarks, Files and notification reply are capture-only. |
| Surfaces | 32 frames. Control Centre, Launchpad, settings and setup visible. Agent Desktop, Snap Layouts and the separate Spotlight shortcut frame do not demonstrate those features. |
| Notch | 42 frames including media, lyrics, calendar and materials. G6 Dock capture failed on an output directory permission error. |
| Notch upgrades | 37 frames including memory, dashboard and HUD sequence. No timing or animation-quality assertion. |
| Lock | 10 frames including media, lyrics and privacy states. No installed authentication test in this job. |
| Widgets and layouts | 17 frames including taskbar variants and desktop clock. Start and tray interaction not established. |
| Window controls | 9 frames. GTK 3, GTK 4, Qt and XWayland samples absent; desktop-only frames are invalid evidence. |

[CI live-session measurements](https://github.com/PupppyLoverr/Infi-AI/blob/3f2afed31/docs/shots/consolidation/ci-latest/measurements.md)
missed all three budgets: idle PSS 410 MB vs 200 MB, apps PSS 1,271 MB vs
1,024 MB, summed package Installed-Size 2,321 MiB vs 2.0 GB decimal.
These are not installed first-login system RAM or measured filesystem usage.

### Follow-up local harness checks

The `84f63c103` harness changed a protected test fixture. The earlier freeze
check compared commits, not working files. The follow-up restores the original
fixture and moves package installation to the outer VM runner. No notch UI
code was changed. On the `50b8f2d36` amd64 ISO with disposable test packages,
GTK 3, GTK 4, Qt 6 and XWayland each displayed a window. The separate
Spotlight capture and Qt caption-button Snap Layouts popover were visible.
The unmodified G6 script wrote its screenshot through the runner's output
link. These retakes do not retroactively validate the missing CI frames.

### Why try nexiloopOS?

Keyboard users can search and launch from Spotlight, tile windows, then
drop into Terminal without leaving the desktop. Users moving from a
traditional desktop can instead start with the taskbar or floating Dock,
Files, Notes and the Control Centre. The case for switching is the choice
of workflows on Debian 13, not a claim of lower memory use or universal
application compatibility.

## Release-compressed images: 2806b6c0c

Both [ISO jobs](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51380802709)
used desktop and Rust packages from [51375408589](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51375408589).
The logs confirm release compression. Both downloaded images passed
`sha256sum -c`. GitHub sign-in is required; CI retains images for seven days.

| Image | Bytes | Manifest rows | SHA-256 |
|---|---:|---:|---|
| [amd64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51380802709/artifacts/17683646186) | 1,018,167,296 | 907 | `ba9110a5eadc4bfe2c7aee20579e5e0e3973bbeaf20ad1e37c9eee00d5055dbd` |
| [arm64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51380802709/artifacts/17682552773) | 1,037,148,160 | 895 | `5c6626cdb2ac38873e9e4ac30905b67705c5286f57ffa18781756cc6b5709b62` |

The amd64 UEFI install passed, but the desktop job timed out after 215 minutes.
The installer obscured P5 screenshots, invalidating its reported passes.
The Vercel failure was not investigated further.

Local amd64 KVM/UEFI: 48.7 seconds from Install to Finished, 2,247 MiB
installed root. Smaller downloads did not reduce the installed footprint.
ARM64 GRUB configuration contains the architecture guards and live user
display name. The live medium uses Enter to unlock, not password verification.

The [amd64 UEFI job](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51380802709/job/158755128320)
passed. Three independent snapshots of the installed disk reached Setup
Assistant after password entry. Same guest configuration and sampling
method as below, with login initiated 33 seconds after starting QEMU.
An ARM emulator ran concurrently, so this is not a controlled A/B test.

| Boot | RAM at 62 s (MiB) | Busy through 62 s (CPU s) | Busy 62–82 s (% of one core) |
|---|---:|---:|---:|
| 1 | 873.21 | 31.52 | 1.75 |
| 2 | 860.56 | 30.94 | 0.35 |
| 3 | 866.93 | 31.16 | 2.10 |
| **Median** | **866.93** | **31.16** | **1.75** |

After packaging, the Notes release checks detected stale About-page keys.
`084bc489a` translates the upstream website and source labels in eight
locales. The full Linux check passed on rerun; it skipped the optional
WebAssembly check because the target was not installed. This translation
change is not in the above ISOs.

### Desktop verification and blockers

The live amd64 gallery contains 115 captures, including 28 Settings panes,
17 setup pages, eight lock layouts, the Dock layouts, Spotlight, Ask with
local content, and the Store. These are not 115 functional test passes.
On an installed disk copy with `fonts-alee`, the Korean greeting rendered,
Alt+Space on the Command layout found Notes, and the lock rejected an
incorrect password before restoring Notes with the correct password.
The linked ISOs lack that font. The release branch also has a test-only
watcher timing fix (`d109b7b94`); ten focused tests passed locally.

ARM64 booted the unmodified ISO automatically to the graphical desktop
under AAVMF/UEFI with QEMU `-machine virt,accel=tcg -cpu cortex-a72
-smp 2 -m 4096 -icount shift=1,sleep=off` and virtio graphics. This is
a functional check, not a speed measurement or an installation test.
With `-cpu max -smp 4` and the default clock it stopped at the greeter.
A diagnostic boot with the image's kernel and initrd logged
PAM opening the nexi session, then `Cannot switch to the session on VT 2 -
ending it`. The display manager closed the session and started the greeter.
Its source allows ten seconds for terminal control; the log alone cannot
distinguish that timeout from failed activation. Retest on native ARM64
before distribution. Physical GPU, wireless, suspend, peripherals, online
Flathub and broad Wine/Reef application compatibility remain unverified.

## Installed candidate: 7c57a60e7

Both architectures used the same [package run](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51342586847)
for the desktop and Rust packages. Both downloaded ISO files passed the
supplied SHA-256 checks. The [amd64 UEFI installation job](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51350439883/job/158650801329)
passed; this is not a full desktop scenario pass or an ARM installation test.

| Image | Bytes | SHA-256 |
|---|---:|---|
| [amd64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51350439883/artifacts/17670781703) | 1,380,270,080 | `78c52c10840bfff2c153c4f79e27fef71275f8cdd76e4af126a3d8ffd537cec9` |
| [arm64](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51350439883/artifacts/17671295579) | 1,395,396,608 | `6b37a460c65a92d6b9c32b91d851a4ceb4978bc84818700b4abe131446733da4` |

Local amd64 KVM installation on a fresh 20 GiB disk: 37.9 s from Install
to Finished (not including boot or setup). Installed root: 2,247 MiB,
above the 2 GB goal. A separate disk boot reached the greeter and Setup
Assistant. On a disk snapshot the lock screen rejected a wrong password,
showed Caps Lock and reopened the session with the correct password.
The same sampling protocol as below gave:

| Boot | RAM at 62 s (MiB) | Busy through 62 s (CPU s) | Busy 62–82 s (% of one core) |
|---|---:|---:|---:|
| 1 | 847.44 | 36.30 | 5.35 |
| 2 | 855.06 | 27.27 | 0.65 |
| 3 (state unconfirmed) | 642.04 | 29.40 | 35.05 |
| 3b (repeat) | 866.79 | 36.45 | 6.25 |
| **Median of 1, 2, 3b** | **855.06** | **36.30** | **5.35** |

### Per-process PSS at 62 seconds

The `7c57a60e7` profile is in
`/home/ubuntu/audit/public-release-validation/final-install/profile-pss-run/serial.log`:
854.55 MiB system memory used, 30.33 CPU seconds, 531.46 MiB summed
process PSS across 37 processes. Linux `comm` names below are truncated.

| Rank | Process comm | PSS (KiB) | CPU (s) |
|---:|---|---:|---:|
| 1 | `cutefish-compos` | 249,220 | 11.11 |
| 2 | `nexiloop-setup-` | 95,345 | 0.54 |
| 3 | `cutefish-filema` | 84,407 | 0.19 |
| 4 | `NetworkManager` | 10,999 | 0.06 |
| 5 | `cutefish-servic` | 9,035 | 0.04 |
| 6 | `wireplumber` | 7,213 | 0.07 |
| 7 | `ModemManager` | 6,528 | 0.06 |
| 8 | `systemd` | 6,370 | 0.80 |
| 9 | `cutefish-polkit` | 5,529 | 0.01 |
| 10 | `pipewire` | 5,487 | 0.03 |

The compositor, Setup Assistant and Files are the dominant measured
consumers. The `a4245c03e` donor report provides 552 MiB system RAM,
14.05 CPU seconds and 0.80% idle CPU, but no donor per-process PSS table;
which processes are *extra* versus that build cannot be established from
these data. The base already includes the identified service and memory
configuration work. No further safe autostart/service reduction was
identified from this profile, and no feature was removed.

The third boot had unusually high activity after the sample point and
no confirmed equivalent desktop state. The repeat showed Setup Assistant.
These results do not reproduce the controlled compositor-only CPU figure.

## Subsequent changes and evidence

- `fb3c795f1`: calendar dimming and Caps Lock legibility updates. On the
  amd64 live image, 28 Settings panes, 17 setup pages and 14 app launches
  were captured. Notes retained title and body after restart, Ask rendered
  a local HTTP page, and launching Store again reused its process. The
  offline catalogue state is not evidence of a working online install.
- ARM emulation reached a graphical greeter, not a confirmed desktop.
  `449821891` skips unavailable ARM GRUB modules and `78830c08e` sets
  the live display name. Neither change is in the measured pair.
- `2806b6c0c`: Spotlight now binds animations after window attachment.
  The rebuilt compositor, supplied separately to the live VM, rendered
  results and previews. Alt+Space on the emulated PC keyboard in Command
  mode opened search; typing Terminal and pressing Enter launched it.
- No physical GPU, radio, suspend, printer, phone, or broad Wine/Reef
  application matrix was certified. No public image has been published.

## Historical baseline: e275faeca

### Build and installation

| Evidence | Result |
|---|---|
| [Package build 51326790103](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51326790103) | Success, `e275faeca` |
| [ISO build 51331549894](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894) | amd64 and arm64 builds and amd64 UEFI install passed; the separate virgl scenario job had not completed at verification time |
| [amd64 ISO artifact 17662602381](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894/artifacts/17662602381) | 1,380,270,080 bytes; downloaded and verified |
| [arm64 ISO artifact 17663080221](https://github.com/PupppyLoverr/Infi-AI/actions/runs/51331549894/artifacts/17663080221) | Built in CI; not installed locally |
| amd64 SHA-256 | `196c3ebca9eb957a7f0b15496fb573f67fd56b6ec8890f74b4c9ed97fc5fcfd3` |
| Fresh local amd64 install | QEMU/KVM + UEFI; 37.7 s from Install to Finished; 2,247 MiB installed root (`du -sxm`); rebooted and logged in with a password |

### First-login performance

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
| Spotlight | `06-spotlight-real.png`, `06-spotlight-dbus.png` (older attempts; see the Command-layout keyboard check above) |

### Fresh installed-candidate captures (`2806b6c0c`)

These refreshed captures are from the installed `2806b6c0c` candidate,
not the rebuilt `50b8f2d36` ISO run. Contact sheet:
`/home/ubuntu/audit/public-release-shots/final-head-2806c0-contact-sheet.jpg`.

| Surface | Capture |
|---|---|
| App Store offline state | `/home/ubuntu/audit/public-release-shots/final-01-app-store-offline.png` |
| Setup Assistant welcome | `/home/ubuntu/audit/public-release-shots/final-02-setup-assistant-welcome.png` |
| Calendar and weather widgets | `/home/ubuntu/audit/public-release-shots/final-03-calendar-widget.png` |
| Lock Caps Lock hint | `/home/ubuntu/audit/public-release-shots/final-04-lock-caps-lock-hint.png` |
| Terminal Fastfetch branding | `/home/ubuntu/audit/public-release-shots/final-05-terminal-fastfetch.png` |
| `nexiloop-open-terminal -e` live launch (`sleep 30`) | `/home/ubuntu/audit/public-release-shots/final-06-terminal-open-e.png` |
| Files Music folder | `/home/ubuntu/audit/public-release-shots/final-07-files-music-folder.png` |

The offline Store message, Setup Assistant wording, brighter-wallpaper
card contrast, Caps Lock hint and Terminal branding were visually checked.
The `-e sleep 30` launch showed a separate Terminal window with a `sleep`
tab. This subset does not replace the older mixed-revision gallery.

## Known limits

- The frozen Grok notch renders Black, Liquid Glass and Acrylic. Requesting
  Frosted falls back to Black. The system Frosted Glass intensity control
  does not add a Frosted notch.
- The captures span multiple revisions and are not a single full-coverage
  gallery. The first screenshot set predates the subsequent checks above.
  Store tabs were opened, not a real Mac/Windows app installation.
- On the VM's Command layout, physical Super+Space did not open Spotlight.
  Physical Alt+Space did open it, and Enter launched a selected result.
- The bundled browser is nexiloop Ask, not the donor Hi-Fi replacement.
  No second Settings package, donor firmware-pruning hook or media-test
  workflow was imported. Donor notification Focus exceptions/banner Reply,
  floating bounds persistence, Files 0/1/N status and optional wallpapers
  were not transplanted.
