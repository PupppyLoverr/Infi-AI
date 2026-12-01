# nexiloopOS — night of 30 November 2026

Branch: `nexiloop-debian-cutefish`. This is the report for the run that
rebuilt the notch, the Control Center and the terminal defaults, and added
nexiloop Notes.

## What shipped

### The notch / Dynamic Island

`os/cutefish/cutefish-compositor/src/shell/island/` is now a drawer rather
than a single player card. Geometry comes from the measured Droppy reference
pack (`references/02…31`), not from guesswork: a convex rounded body (the
references have no concave ears), a 300 px activity pill, a 228 × 64 compact
media card while something plays, a 392 × 116 hover peek, and a 560 × 404
drawer at 26 px radius.

The drawer has five tabs:

| Tab | What it shows | Data |
| --- | --- | --- |
| Media | Artwork, title/artist, scrubber, transport, a Playing Next / Lyrics pane switch | MPRIS (`Position` and `mpris:length`, new on `MprisPlayer`) |
| Calendar | Month grid, weekday header, today's accent dot | The system clock |
| Clipboard | The last four copies with kind and preview | `~/.local/share/cutefish/clipboard-history/index.json` |
| Tools | Pomodoro ring (Start/Pause/Reset, posts an activity when it lands) and the storage cleaner (statvfs on `/`, empties thumbnail and Cutefish caches) | Live |
| Usage | Claude and Codex rings | `~/.config/nexiloop/usage.conf` |

Hardware HUDs ring the same body for volume, brightness and battery. The
D-Bus service `org.nexiloop.Island` gains `Hud(kind, value, label)` and
`SetTab(tab)` beside `Post`/`Clear`/`Open`/`Close`.

### Control Center

Cupertino proportions: 26 px panel radius, 18 px modules, 36 px icon plates,
a 88 px module height, the label under the plate, the status top-right, and a
checked module filling with the accent while its text turns white. Glass is
Cutefish's (`cutefish_surface_blur_v1`) through `popupGlass`.

### Terminals

`nexiloop-terminal` is registered as `x-terminal-emulator` (priority 60) in
the image hook, so the Dock, Super+T and app menus reach it; Cutefish's is
renamed **Terminal (Basic)**.

### Files

The sidebar now lists `Applications (Mac)` and `Applications (Windows)` once
those folders exist, so both compatibility layers are reachable from Files.

### nexiloop Notes (`apps/nexiloop-notes`)

A Markdown notepad in Rust on GPUI 0.2.2: rendered preview, source editing
with a caret (Ctrl+E), saving (Ctrl+S), and direct image viewing. Packaged as
its own `.deb`; the build is guarded, so a GPUI failure reports and skips
rather than blocking the terminal and Settings packages.

Measured, not estimated: the packaged binary is `usr/bin/nexiloop-notes` at
12,996,840 bytes (13.0 MB against the 15 MB budget), the `.deb` is 3.3 MB
compressed, `dpkg` in the live image lists `nexiloop-notes
1.0~git20261201000410`, and the app holds 72 MB PSS once it is running.

## Verified in CI

- The live session starts on both runs: `session 1: Name=nexiloop
  Type=wayland Class=user State=active` in `docs/shots/debian/measurements.md`.
  This is the fix for the long-standing "Cannot switch to the session on VT 2"
  blocker: `LIBSEAT_BACKEND=logind` plus `systemctl mask seatd.service`.
- The surface scenario produces distinct frames, and the measured geometry
  matches the code: the idle notch is 176 × 32 at y 8, the activity pill
  300 × 32 centred at x 490, the open drawer 560 × 406 (360..919 × 8..414),
  and the Control Center covers the right-hand panel region. Against the
  desktop frame: island activity 0.46 %, island open 21.6 %, Control Center
  Glass 7.6 %, Acrylic/Normal 12.1 %, lock 58 %.
- **The app windows in the capture VM carry no client pixels.** The frames
  show the compositor's decoration around a window whose interior is 98 %
  identical to the wallpaper underneath, and the journal is full of
  `libEGL warning: egl: failed to create dri2 screen`. The compositor's own
  surfaces — notch, drawer, Control Center, Launchpad, menus, lock — are
  painted and measured; the toolkit and GPUI apps run (their processes hold
  their memory) but no buffer of theirs reaches the scanout. Two attempts to
  route around it are recorded in the log and neither moved a pixel: the
  capture VM has `/dev/dri/renderD128`, so a render-node rule did nothing, and
  the apps are built on the Cutefish toolkit rather than Qt Quick, so a Qt
  scene-graph variable never applied to them. The honest reading is that a
  virtual GPU hands clients no dmabuf, the compositor then advertises no
  linux-dmabuf global, and these clients have no drawing path left; that is a
  limitation of the capture VM (and of plain QEMU boots), not something the
  screenshots can show. Booting the same image with `-device virtio-vga-gl
  -display gtk,gl=on` (the command at the end of this report) gives clients a
  dmabuf, and that boot is what will settle it.
- amd64 and arm64 ISOs both build; `nexiloopOS-1.0-debian13-amd64` is the
  installable image (2,074,279,936 bytes, sha256
  `4d58d9aaac09c5f9570f49a3328bfa5edfa48b259a8e589039c43157d4a33254`), and
  the copy in the delivery folder was hashed again after download and matches.
- The image's own squashfs was read after the download: it carries
  `usr/bin/nexiloop-notes` and `usr/share/applications/nexiloop-notes.desktop`,
  the 9.7 MB `cutefish-compositor` with `org.nexiloop.Island` and the drawer's
  strings ("Nothing copied yet", "Storage cleaned"), `nexiloop-terminal.desktop`,
  and `cutefish-terminal.desktop` reading **Terminal (Basic)**.
- The booted image agrees: its `dpkg` listing inside the live session shows
  `nexiloop-notes 1.0~git20261201000410`, and the app holds 72 MB PSS there.

## Budgets

| Metric | Budget | Measured |
| --- | --- | --- |
| Idle session PSS (llvmpipe) | ≤ 200 MB | 368 MB (miss) |
| Ten apps open | < 1 GB | 1,453 MB (miss) |
| nexiloop Notes binary | < 15 MB | 13.0 MB (pass) |
| nexiloop Notes, running | — | 72 MB PSS |
| ISO | ≤ 2 GB | 2.07 GB (miss) |

The idle figure is the compositor (208 MB) plus the session's services. The
ten-app figure rose from 672 MB in the earlier run to 1,453 MB in this one,
and the two are not directly comparable: this run's list counts the session's
clock, calendar and installer alongside the ten windows, while the earlier
one did not. Both remain misses against the budgets the masterplan set, and
the idle miss is the compositor's own footprint rather than the shell's.

## Still not built

These are in `docs/MASTERPLAN-DEBIAN-CUTEFISH.md` §6 and are **not** in this
build; the report does not claim them:

- Stage Manager strip.
- Spotlight filters (All/Apps/Files/Actions/Clipboard/Ask) and the Ask hand-off.
- Notification reply and Focus filtering.
- Desktop widgets (calendar, weather).
- Setup Assistant's 16 pages as a toolkit app.
- Ask browser on WPE WebKit.
- Isolated Agent Desktop.
- Darling fallback and the Mac/Windows compatibility CI tracks.
- A visual pass against the reference screenshots: this run's model could not
  render images, so the numbers above are pixel measurements and the design
  values come from the reference pack's measured spec, not from eyeballing.

## Screenshot index

Every frame below is published by the surface scenario to
`docs/shots/debian/surfaces-llvmpipe/`. `tools/ci/measure_shot.py <frame>` prints
the dark and bright regions and the notch's bounding box, so a frame can be
checked without an image model.

| Frame | Surface |
| --- | --- |
| `01-desktop.jpg` | Desktop, menu bar, dock, idle notch |
| `02-island-activity.jpg` | Notch in its live activity state |
| `03`–`07-island-*.jpg` | Drawer: Media, Calendar, Clipboard, Tools, Usage |
| `08`–`09-island-hud-*.jpg` | Volume and brightness HUDs |
| `10-launchpad.jpg` | Launchpad |
| `11-clipboard-picker.jpg` | Clipboard picker |
| `12-notification.jpg` | Notification banner |
| `13`–`15-control-center-*.jpg` | Control Center: Glass, Acrylic, Normal |
| `16-menu-nl.jpg` | The nL menu |
| `17-window.jpg` | A window |
| `18`–`20` | Snap left, maximised, Overview |
| `21-settings.jpg` | Cupertino Settings |
| `22-nexiloop-terminal.jpg` | nexiloop Terminal |
| `23-terminal-basic.jpg` | Terminal (Basic) |
| `24-notes.jpg` | nexiloop Notes |
| `25-files.jpg` | Files |
| `26`–`32` | Text editor, Calculator, Calendar, Clock, Disk Utility, System Monitor, Preview |
| `33-screenshot-tool.jpg` | Screenshot tool |
| `34-lock-classic.jpg` | Lock screen |

Every frame is written by the capture probe after the step that creates it has
settled. Eleven of them (`18`–`20`, `31`, `33`) are pixel-identical to the
frame before, and that is the finding rather than a duplicate: the snap,
maximise and Overview accelerators, and two of the app launches, do not change
the screen under the keys the probe sends.

No application window in this set carries client pixels: measured against the
wallpaper behind it, the interior of every app frame is 99–100 % identical.
The mechanism is in the log — `NXP render virtio-pci`, a client-side
`libEGL warning: egl: failed to create dri2 screen`, and QEMU itself refusing
the GPU boot with `egl: no drm render node available`. A runner has no GPU, so
the guest gets software rendering only, the compositor advertises no
linux-dmabuf global, and Mesa gives no client an EGL screen. `run-with-3d.ps1`
in the delivery folder boots the same image with `virtio-vga-gl` on a machine
that does have one; that boot is what shows the apps drawing.

## Running the ISO

```sh
# write to a USB stick (replace /dev/sdX)
sudo dd if=nexiloopOS-1.0-debian13-amd64.iso of=/dev/sdX bs=4M status=progress oflag=sync
```

or boot it in QEMU:

```sh
qemu-system-x86_64 -m 4096 -smp 4 -accel kvm -cpu host \
  -device virtio-vga-gl -display gtk,gl=on \
  -cdrom nexiloopOS-1.0-debian13-amd64.iso
```

The live session logs in as `nexiloop`; the installer is on the desktop.
