# nexiloopOS 1.0: pre-release status report

Branch `consolidation/nexiloop-debian-cutefish` at `a4245c03e` (code) / `bc6a4e0cb` (docs), [PR #249](https://github.com/PupppyLoverr/Infi-AI/pull/249), not merged to `main`.
Source of truth for every item: `docs/RELEASE-PLAN.md`. "Seen in the VM" = checked live in a KVM guest with software rendering.

## Latest build

| Item | Result |
|---|---|
| CI run | [49065119196](https://github.com/PupppyLoverr/Infi-AI/actions/runs/49065119196): Rust & script checks, Debian 13 packages amd64 + arm64, ISO & UEFI verify amd64 + arm64: all passed |
| amd64 ISO | [artifact](https://github.com/PupppyLoverr/Infi-AI/actions/runs/49065119196/artifacts/16656887682), zip 963,673,692 bytes (ISO + SHA-256 + manifest + package list) |
| arm64 ISO | [artifact](https://github.com/PupppyLoverr/Infi-AI/actions/runs/49065119196/artifacts/16656868308), zip 902,882,604 bytes |
| Vercel check | Fails on every commit and on `main`: the repo has no web app. Ignored by decision. |
| Artifacts expire | GitHub keeps them about 90 days; attach the ISOs to a GitHub Release for the public launch. |

## Done

**Branding**
- fastfetch shows the nexiloop logo, "nexiloopOS 1.0", "nexiloop Desktop", "nexiloop Compositor".
- Login session picker says "nexiloop"; Weston entry removed.
- `/etc/os-release` names nexiloopOS in the CI ISO.
- Settings > About: nL logo, "nexiloopOS 1.0 (trixie)".
- Terminal built from this tree as nexiloop Terminal (title, `--help`, version, colour scheme).
- Notes rebranded (see below). Launchpad cleaned of Fcitx setup, keyboard viewer, htop, vim.

**Glass and Control Centre**
- Notch materials: Black, Liquid Glass, Acrylic, Frosted Glass; stronger defaults.
- Liquid Glass / Frosted Glass intensity sliders for the notch, and separately for Dock, menu bar, panels and widgets (Settings > Appearance > Materials). Live, persisted, tested.
- Control Centre redesigned to the reference image: Wi-Fi / Bluetooth / Microphone pills, Now Playing tile, round Screenshot / Lock / Mute / Camera buttons, Focus pill, Display and Sound sliders with white fill, Edit Controls. Seen in the VM; frosted tiles and icons fixed in the follow-up commit.

**Lock and login screen**
- Overlapping boot logo and greeting removed.
- Layouts: Classic, Depth, Editorial, Glance, Big Clock, Banner, Corner, Glass Card, plus three music layouts. Login screen follows the chosen style.
- Options: clock weight, 12/24 h, date, greeting, wallpaper blur, widget line (weather and next reminder seen live).
- Real-password lock and login tested on an installed VM: wrong password refused, right password unlocks, Caps Lock hint.
- Release blocker fixed: CI-built lock screen rejected every password ("Authentication service unavailable") because of a wrong install prefix.

**Desktop widgets and Dock**
- Widgets: Calendar, Weather, Battery, System (CPU/RAM/disk), World Clock, Reminders, Notes, Now Playing, Photos, Hi-Fi. Small / medium / large, glass cards readable on bright wallpaper.
- Add / remove / resize from Settings; right-click Remove / size / Edit; drag to reorder (order saved).
- Dock layouts: Floating, Docked, Minimal (new), Taskbar (checked live).

**Apps**
- Notes is now Quiet 0.2.11 (Rust + GPUI) rebranded as nexiloop Notes: folders, rich text, Markdown, whiteboards, databases, compiled-in guides renamed. Update checks, usage counts and crash reports off by default. About credits "Based on Quiet by s1dashu, MIT". Seen running in the VM; 1,086 core tests and both guide round-trip tests pass.
- Mac Apps and Windows Apps: App Store sections (list, add from file, open, remove); double-click `.dmg` / `.exe` opens the right installer. Real apps installed and opened: Hex Fiend 2.18.1 (`.dmg`) and Notepad++ 8.6.9 (32-bit installer). 32-bit Windows support fetched on first use (about 300 MB). Reef and Wine never named in user-visible text.
- Hi-Fi browser: native Zephium-style layout, blank tabs don't start the engine, tab sleeping, Memory Saver option.

**Performance work shipped**
- Xwayland stops after 60 s with no X11 app and restarts on demand.
- Widgets repaint only on change: 331 → 13 compositor ticks per minute with eight widgets.
- packagekitd exits after 5 idle minutes (checked, left as is).

## Partially done (implemented, not fully verified)

| Item | What's missing |
|---|---|
| Settings > Lock Screen preview | Built and committed (`ef3d86b5e`); not seen live in the Settings window |
| `loginctl unlock-session` unlocks the lock screen | Compositor listens for logind `Unlock`; not confirmed live |
| Live user name ("Debian Live user") | Boot parameter fix added; not checked on a booted ISO |
| Control Centre final look | Second polish pass seen once; no side-by-side review against the reference; Sound/Display fill not checked with real audio |
| `.msi`, `.pkg`, `.app` | Associated with the right installer; never run with a real file |
| First-use Mac/Windows download | Notification and status line, no progress bar |
| Desktop widgets placement | Reorder works; cards stay in the right-hand column (no free placement) |
| Notes branding | Two guide screenshots (`toolbar.jpg`, `slash.jpg`) still show "Quiet" |
| Branding of stock Cutefish apps | Calculator, Calendar, Clock, Preview, Disk Utility, System Monitor, Text Editor, Video Player: `--help` text, audio stream names "Cutefish Audio", icon theme name. Fixed in source, but the ISO uses the stock packages |
| Two Settings apps | "Settings" (Wi-Fi, display, sound) and "System Settings" (Notch, Lock Screen, Dock…) both installed, not merged |
| UEFI verification | Both ISO jobs pass; amd64 boots an installed disk to the login prompt under OVMF; arm64 only checks the disk image, no boot |

## Not started

- Start Store catalog, Agent Desktop, nL Intelligence broker, weather, phone pairing and printers on demand instead of at login.
- Share blur buffers between notch, dock, menu bar and widgets.
- Idle wake-up audit; `malloc_trim` in daemons; zram / swappiness check.
- Windows apps share unchanged system files (each app currently 0.8–1.4 GB).
- Widget gallery on the desktop itself.
- Dock style picker with previews.
- Setup Assistant page for notch material, lock style, dock style, light/dark.
- Terminal: tabs/splits polish, startup/RAM/scroll measurements, Agents sidebar check.
- Hi-Fi: dark theme, compact sidebar and Memory Saver switch checked live; real websites; real model.
- nL Intelligence voice; nL Canvas Save / Pin / Export.
- App Store against real Flathub.
- arm64 live boot speed (minutes in `live-config` under emulation; unknown on hardware).
- Fresh install from the final ISO on physical hardware, amd64 and arm64; final screenshots of every surface; GitHub Release with ISOs, checksums and notes.

## Measurements

All in a KVM guest, 4 vCPU, 4 GiB, 1920×1080, no 3D, no network, unless stated.

**Whole system at first login** (previous Hi-Fi release vs `c0fae1615`, three boots each, median)

| Metric | Before | After |
|---|---:|---:|
| RAM in use about 62 s after kernel start | 831 MiB | 552 MiB |
| Busy CPU time through that point | 28.21 s | 14.05 s |
| Busy CPU over the next 20 s (one core) | 1.25% | 0.80% |
| Kernel start to Setup Assistant process start | 8.84 s | 6.52 s |
| ISO size | 932,184,064 B | 924,844,032 B |
| Installed root | 1,980 MiB | 1,973 MiB |

A later build (`9c738aa24`) measured 549–563 MiB in use in three boots on a busy host; its root is 2,000 MiB and the disk install copy takes 3.06 s.
**The final ISO (`a4245c03e`) was not measured.** It adds Notes (about 115 MB binary), so expect a larger ISO and root: the zipped artifact grew from 921.7 MB to 963.7 MB.

**Hi-Fi browser, 5 local test pages**

| State | Software rendering | GPU (NVIDIA T4) |
|---|---:|---:|
| One blank tab | 129–133 MB | 91 MB |
| One page open | 405 MB | 289 MB |
| 5 pages, four asleep | 436 MB | 300 MB (292 MB after freeing page pictures) |
| 5 pages, all awake | 1,075 MB | 688 MB |

Goal was 100 MB for five tabs: **not met**. One awake page alone costs at least 129 MB in the web engine.

**Other**
- Compositor memory: 58% lower after the branch restore work (single VM run).
- Widgets: 331 → 13 compositor ticks per minute with eight widgets on.
- Notes: about 260 MB RSS at first open (software rendering, single run).
- Windows apps: 0.8–1.4 GB disk per installed app.

## Must do before public release

1. Measure the final ISO (RAM, CPU, ISO size, root size) with the same method as the table above.
2. Install the final ISO on at least one physical amd64 machine and one Apple Silicon VM; check boot, login, Wi-Fi, audio, suspend.
3. Verify live: Lock Screen preview, `loginctl unlock-session`, live user name, Control Centre against the reference.
4. Decide on the stock Cutefish apps' branding (rebuild them, or accept "Cutefish" in their `--help` and audio names).
5. Publish a GitHub Release with the ISOs, checksums, manifest and `docs/RELEASE-NOTES.md`, labelled public beta, with the known limits above.
