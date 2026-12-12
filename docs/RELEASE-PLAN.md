# nexiloopOS 1.0 release plan

Working document for the public release. Every item here is to be fully implemented, tested in a
VM and ticked off. Status: `[ ]` not started, `[~]` in progress, `[x]` done and verified.

## Rules

- Branch: `consolidation/nexiloop-debian-cutefish` only. **No merge to `main`.** The release ISO is
  built from this branch.
- Cutefish is the backend: its apps, the Reef layer for macOS apps and Wine for Windows apps stay.
  Internal identifiers (`org.cutefish.*`, binary names, `XDG_CURRENT_DESKTOP=Cutefish`, package
  names) stay so nothing breaks.
- Everything the user sees says **nexiloop**: names, logos, login screen, Terminal output, About.
- Lower RAM and CPU without removing glass, effects or features.
- No stubs. Report only measured numbers.

## 1. Branding sweep

- [~] `fastfetch`: nexiloop logo and colours, "nexiloop Desktop", "nexiloop Compositor (Wayland)"
      (`os/nexiloop/iso/includes.chroot/etc/xdg/fastfetch/config.jsonc`).
- [~] Live session `/etc/os-release` says Debian (live-build copies it before branding is
      installed); rewrite it from ours in `0500-nexiloop.hook.chroot`.
- [~] Login session picker says "Cutefish (Wayland)"; branding package diverts the session file and
      shows "nexiloop".
- [ ] `--help` and description text of source-built apps (Terminal, installer, compositor tools).
- [ ] Upstream Cutefish apps installed from APT (Calculator, Clock, Calendar, Preview, System
      Monitor, Disk Utility, Video Player, Text Editor): check window titles, About dialogs and
      `.desktop` names in the built image; override what still says Cutefish.
- [ ] Audio stream names ("Cutefish Audio"), default icon theme display name.
- [ ] Settings > About: name, logo, version.
- [ ] Grep the built image for user-visible "Cutefish" and record what remains and why.

## 2. Notch glass

- [x] Frosted Glass material (commit `cf35cbfc3`).
- [ ] Stronger defaults: Liquid Glass more refraction and shine, Frosted Glass visibly white and
      milky rather than dark.
- [ ] Settings > Notch sliders: Liquid Glass intensity, Frosted Glass intensity (blur, tint and
      shine follow one slider each), applied live, shown in the preview.
- [ ] Keys persisted through `nexiloop-settingsd` into `shell.conf [Island]`.
- [ ] Tests for range clamping and persistence; VM screenshots at low, default and high.

## 3. Lock screen and login screen

- [x] Overlapping boot logo and greeting removed (commit `cf35cbfc3`).
- [ ] Styles, shared by lock and login: Classic (current), Big Clock (centred large clock, controls
      at the bottom), Minimal (left-aligned clock and field), Glass Card (controls in a frosted card).
- [ ] Options: clock font weight, 12/24 h, show date, show greeting, wallpaper blur amount.
- [ ] Lock-screen widgets row: battery, next event, weather, now playing.
- [ ] Settings > Lock Screen page with preview; login screen reads the same system-wide setting.
- [ ] Test the password variant (not only Enter to unlock), wrong password, caps lock hint.

## 4. RAM and CPU

Baseline: 552 MiB in use at first login, 0.80% busy CPU idle (KVM, 4 vCPU, 4 GiB, no 3D).

- [ ] Per-process PSS and CPU table at idle desktop; record in `docs/consolidation/TEST-REPORT.md`.
- [ ] Start on demand, not at login: Store catalog, Agent Desktop, nL Intelligence broker, weather,
      phone pairing, printers.
- [ ] Share blur buffers between notch, dock, menu bar and widgets; drop buffers of hidden surfaces.
- [ ] Idle wakeups: find timers that fire with nothing on screen (clock, widgets, notch).
- [ ] Trim after startup (`malloc_trim`) in long-lived daemons; check zram and swappiness settings.
- [ ] Hi-Fi: keep blank-tab and sleeping-tab savings; re-measure.
- [ ] Before/after table, same VM settings, three boots each.

## 5. Terminal

- [ ] nexiloop branding everywhere (title, About, welcome line, `fastfetch`).
- [ ] Tabs and splits polish, readable glass, selection and scrollback behaviour.
- [ ] Measure startup time, RAM, scroll throughput; fix what is slow.
- [ ] Settings: font, size, material, cursor style, colour scheme presets.
- [ ] Agents sidebar: empty state and running state checked live.

## 6. Desktop widgets

Existing: clock, calendar, weather.

- [ ] New: Battery, Notes, Reminders, Now Playing, System stats (CPU/RAM/disk), World clock,
      Photos, Hi-Fi tabs.
- [ ] Sizes small / medium / large; glass material follows the system.
- [ ] Edit mode: add from a gallery, drag to move, remove; layout persisted.
- [ ] No timers running for hidden or covered widgets.

## 7. Dock and taskbar styles

Existing: Floating, Docked; position, size, magnification, hide modes, glass slider.

- [ ] Taskbar style: full width, running apps with labels, system tray at the end.
- [ ] Minimal style: icons only, no plate.
- [ ] Settings > Dock & Desktop: style picker with previews.

## 8. Mac and Windows apps

- [ ] User-facing names "nexiloop Mac Apps" and "nexiloop Windows Apps"; Reef and Wine not shown.
- [ ] Double-click `.dmg`, `.app`, `.exe`, `.msi` opens the right installer flow.
- [ ] App Store section for both; first-use download with progress.
- [ ] Test one real app of each kind and record the result.

## 9. First run

- [ ] Setup Assistant page: choose notch material, lock style, dock style, light/dark.

## 10. Other bugs and polish

- [ ] arm64 live boot: `live-config` takes minutes under emulation; find out whether it is only
      emulation.
- [ ] Hi-Fi: dark theme, compact sidebar, Memory Saver switch, import, real model, checked live.
- [ ] nL Intelligence voice; nL Canvas Save / Pin / Export.
- [ ] App Store against real Flathub.
- [ ] Anything found while testing is added here.

## 11. Release

- [ ] All unit suites pass; CI green on amd64 and arm64 (Vercel excluded: the repo has no web app).
- [ ] Fresh install on blank disk, amd64 and arm64, reboot to desktop.
- [ ] Final screenshots of every surface.
- [ ] ISO, checksums and manifest; release notes with measured numbers and known limits.

## Known limits (state these, do not hide them)

- Hi-Fi with five tabs is about 300 MB with four asleep, above the 100 MB goal.
- Not tested on physical hardware, real Wi-Fi or Apple Silicon.
