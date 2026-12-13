# nexiloopOS 1.0 release plan

Working document for the public release. Every item here is to be fully implemented, tested in a
VM and ticked off. Status: `[ ]` open, `[~]` in progress, `[x]` done and verified unless
explicitly marked “implemented; not verified live.”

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

- [x] `fastfetch`: nexiloop logo and colours, "nexiloop Desktop", "nexiloop Compositor (Wayland)"
      (`os/nexiloop/iso/includes.chroot/etc/xdg/fastfetch/config.jsonc`).
- [x] (confirmed in the CI ISO of 12 Dec: `/etc/os-release` there names nexiloopOS) Live session `/etc/os-release` says Debian (live-build copies it before branding is
      installed); rewrite it from ours in `0500-nexiloop.hook.chroot`.
- [x] Login session picker says "Cutefish (Wayland)"; branding package diverts the session file and
      shows "nexiloop" (seen on the login screen in the VM). The Weston entry is removed from the picker.
- [ ] `--help` and description text of source-built apps (Terminal, installer, compositor tools).
- [ ] Upstream Cutefish apps installed from APT (Calculator, Clock, Calendar, Preview, System
      Monitor, Disk Utility, Video Player, Text Editor): check window titles, About dialogs and
      `.desktop` names in the built image; override what still says Cutefish.
- [ ] Audio stream names ("Cutefish Audio"), default icon theme display name.
- [x] Settings > About: name, logo, version. New `nexiloop-settings` package (our build of
      `os/cutefish/settings`, `ci/pack-settings.sh`); seen in the VM: nL logo, "nexiloopOS",
      "nexiloopOS 1.0 (trixie)".
- [x] Launchpad no longer lists Fcitx setup, keyboard layout viewer, htop and vim (hook; needs a
      fresh ISO to see).
- [ ] Two settings apps are installed: "Settings" (Cutefish: Wi-Fi, display, sound…) and "System
      Settings" (ours: Notch, Desktop & Dock, Lock Screen…). Not merged.
- [~] (boot parameter added; needs a fresh ISO to confirm) Live user is shown as "Debian Live user" in Settings and on the lock screen; name it for nexiloop.
- [x] Grep the built image for user-visible "Cutefish" (CI ISO of 12 Dec). `.desktop` names,
      session name and os-release are clean. What remains, all in packages taken from Cutefish's
      APT repository and not rebuilt by us: the `--help` line of Calculator, Calendar, Clock,
      Preview, Disk Utility, System Monitor, Text Editor and Video Player; the audio stream names
      "Cutefish Audio" / "Cutefish volume monitor" (`libcutefish-audio-client`); the icon theme's
      name "Cutefish" (it is also the theme's id, so it stays); `XDG_CURRENT_DESKTOP=Cutefish`
      (apps and portals match on it, so it stays).

## 2. Notch glass

- [x] Frosted Glass material (commit `cf35cbfc3`).
- [x] Stronger defaults (60 of 100): Liquid Glass is clearer and bends more, Frosted Glass is pale
      and milky.
- [x] Settings > Notch sliders "Liquid Glass intensity" and "Frosted Glass intensity", applied
      live, shown in the preview. Keys `GlassStrength` / `FrostStrength` in `island.conf`, passed
      by `nexiloop-settingsd` to `shell.conf [Island]`.
- [x] Tests for clamping and round trip; VM screenshots at 0, 60 and 100.
- [x] Same two sliders for the Dock, menu bar, panels and desktop widgets: Settings > Appearance > Materials. Checked live (software rendering; the Liquid Glass range is subtle there).
- [x] Control Centre redesign: floating Liquid Glass tiles for connectivity, microphone, media,
      quick actions, Focus, Display and Sound (`1a4cad65f`; seen in the VM). Follow-up
      `98427485c` strengthens the blur and tint, embeds the Screenshot and Lock icons, removes the
      slider knobs and simplifies the artwork placeholder. The follow-up passed the compositor
      Control Centre tests; no final live visual check is recorded here.

## 3. Lock screen and login screen

- [x] Overlapping boot logo and greeting removed (commit `cf35cbfc3`).
Already there before this plan (Settings > Lock Screen): Classic, Depth, Editorial, Glance, and
three music layouts (Full Art, Lyrics, Playing Next).

- [x] New clock layouts Big Clock, Banner, Corner (all three seen in the VM; the black Big Clock
      frame was the capture racing the layout switch).
- [x] Glass Card style: avatar, name and password field on a glass plate in the middle of the
      screen (seen on an installed VM). The plate is a dark veil with a rim, not a live blur.
- [x] Login screen follows the chosen style: settingsd publishes it to `/var/lib/nexiloop/lock-style/<user>.conf`, which the login screen reads. Glass Card seen on the login screen in the VM.
- [x] Options in Settings > Lock Screen > Clock & Date: clock weight, 12/24 h, show date, show greeting, wallpaper blur. Seen on the lock and login screens in the VM.
- [x] Lock-screen widget line by the clock: battery, weather, next reminder, and the song when the music layout is off. Weather and reminder seen in the VM; battery and song not (the VM has neither).
- [x] Settings > Lock Screen page with preview — implemented; not verified live (`ef3d86b5e`).
- [x] Password variant tested on an installed VM (not the live medium, which never asks): login
      with wrong then right password, lock with wrong then right password, Caps Lock hint on both.
- [x] Release blocker found by that test: CI built the compositor with the default `/usr/local`
      prefix, so the lock screen looked for its password helper in `/usr/local/libexec` and
      answered "Authentication service unavailable" to every password. CI now builds with
      `/usr`. Confirmed with the compositor from the CI package of `ed980fbf` on the installed VM:
         wrong password refused, right password unlocks. The `pam_unix ... setuid failed` line in the
         journal comes with a successful unlock and is harmless.

## 4. RAM and CPU

Baseline: 552 MiB in use at first login, 0.80% busy CPU idle (KVM, 4 vCPU, 4 GiB, no 3D).

- [x] Per-process PSS and CPU table at idle desktop; recorded in `docs/consolidation/TEST-REPORT.md`
      (single boots, not three).
- [x] Xwayland (59 MiB, second largest process) stayed up for the whole session after one X11
      client probed the display. It now stops after 60 s without a client and starts again for
      the next one (seen in the VM; unit test added).
- [x] Desktop widget cards repaint only when what they show changes: all eight widgets went from
      331 to 13 compositor CPU ticks per minute.
- [x] `packagekitd` (28 MiB): started at login by the software-update check in
      `cutefish-services`; it exits by itself after 5 idle minutes (seen in the VM) and comes back
      for the hourly check. Left as is.
- [ ] Start on demand, not at login: Store catalog, Agent Desktop, nL Intelligence broker, weather,
      phone pairing, printers.
- [ ] Share blur buffers between notch, dock, menu bar and widgets; drop buffers of hidden surfaces.
- [ ] Idle wakeups: find timers that fire with nothing on screen (clock, widgets, notch).
- [ ] Trim after startup (`malloc_trim`) in long-lived daemons; check zram and swappiness settings.
- [ ] Hi-Fi: keep blank-tab and sleeping-tab savings; re-measure.
- [ ] Before/after table, same VM settings, three boots each.

## 5. Terminal

- [x] nexiloop branding (title, `--help`, version reply, settings sample, `fastfetch`). The Terminal is
      now built from this tree as `nexiloop-terminal` and replaces the stock binary.
- [ ] Other Cutefish apps (Clock, Calendar, Calculator, Text Editor, Preview, System Monitor, Disk
      Utility, Video Player, session, audio, icon theme) still ship as stock packages, so their
      renamed `--help` and audio labels in this tree do not reach the ISO yet.
- [ ] Tabs and splits polish, readable glass, selection and scrollback behaviour.
- [ ] Measure startup time, RAM, scroll throughput; fix what is slow.
- [x] Settings: font, size, opacity, blur, cursor shape and 13 colour schemes already existed; added
      a `nexiloop` colour scheme (default stays Tokyo Night).
- [ ] Agents sidebar: empty state and running state checked live.

## 6. Desktop widgets

Existing: clock, calendar, weather.

- [x] Bug: calendar and weather text is almost unreadable over a bright wallpaper; give the cards a
      real glass body.

- [x] New: Battery, Notes, Reminders, Now Playing, System stats (CPU/RAM), World clock (seen in the VM).
- [x] New: Photos (a picture from ~/Pictures, changing every 5 minutes), Hi-Fi (tabs, asleep, RAM,
      agents, approvals waiting) and disk in System stats. Seen in the VM, with their switches in
      Settings > Desktop & Dock working live.
- [x] Sizes small / medium / large (seen in the VM).
- [x] Widget glass follows the system material (it goes through the same material code as the
      menus) and is remade when the material changes. It has no strength slider of its own.
- [x] Add / remove and size from Settings > Desktop & Dock, persisted (seen in the VM).
- [x] Drag a card onto another to reorder; the order is saved and Settings keeps it (seen in the
      VM). Cards stay in the right-hand column; free placement anywhere is not built.
- [x] Right-click a card: Remove Widget, Small / Medium / Large, Edit Widgets… (opens Settings >
      Desktop & Dock). All three seen in the VM.
- [ ] A widget gallery on the desktop itself (adding is done from Settings).

- [x] Covered widgets refresh once a minute instead of every 5 s, and a card repaints only when
      its content changes (measured, see section 4).

## 7. Dock and taskbar styles

Existing: macOS Dock and Taskbar layouts (Settings > Desktop & Dock), Floating / Docked, position,
size, magnification, hide modes, taskbar alignment, widgets, tray and clock.

- [x] Check the Taskbar layout live (launcher, tasks, weather, tray and clock capsules render).
- [x] Minimal style: icons only, no plate (Settings > Dock & Desktop > Style; seen live, switches without restart).
- [ ] Settings > Dock & Desktop: style picker with previews.

## 8. Mac and Windows apps

- [x] User-facing names "Mac Apps" and "Windows Apps"; Reef and Wine not shown in status text, notifications or icons.
- [x] Double-click `.dmg`, `.exe` opens the right installer flow, from Files and from `xdg-open`. Seen in the VM for `.dmg` and `.exe`; `.msi`, `.pkg` and `.app` are associated but not run there.
- [x] App Store sections "Mac Apps" and "Windows Apps": list, add from a file, open, remove. First-use download shows a notification and a status line, not a progress bar.
- [x] Test one real app of each kind: Hex Fiend 2.18.1 (`.dmg`) installs and opens; Notepad++ 8.6.9 (32-bit installer, 64-bit program) installs by double-click and opens.
- [x] 32-bit Windows programs: their support is fetched the first time one is opened (about 300 MB). Before this, most installers failed to start.
- [x] Installers are run from a copy inside the app's own C: drive; before this every NSIS installer failed with "Error launching installer".
- [ ] Each Windows app gets its own C: drive of 0.8–1.4 GB. Share the unchanged system files between apps.
- [x] Handle logind's `Unlock` signal for a locked session (e.g. `loginctl unlock-session`) —
      implemented; not verified live (`ef3d86b5e`).

## 9. First run

- [ ] Setup Assistant page: choose notch material, lock style, dock style, light/dark.

## 10. Other bugs and polish

- [x] Replaced Notes with Quiet 0.2.11 (Rust + GPUI), rebranded as nexiloop Notes
      (`250ffa31d`, `a4245c03e`). Seen running in the VM with the “nexiloop Notes” library and
      updated guides. Existing libraries remain readable.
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
- Two Notes guide screenshots still show Quiet branding. The stripped Notes binary is about
  115 MB (Cargo release profile, not the size-optimised `dist` profile). Notes used about 260 MB
  RSS at first open in the software-rendered VM. The global Quick Note shortcut is unsupported on Linux.
- Not tested on physical hardware, real Wi-Fi or Apple Silicon.
