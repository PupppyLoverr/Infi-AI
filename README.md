# nexiloopOS

nexiloopOS is a Debian 13 (trixie) desktop operating system built around the
Cutefish compositor. The compositor owns the Wayland server, window manager,
renderer and shell in one process; nexiloopOS adds its Rust applications,
settings bridge, compatibility layers, installer branding and agent tooling.

## Layout

```
os/cutefish/             pinned upstream Cutefish source and Debian packaging
os/nexiloop/             nexiloopOS branding, settings bridge, compatibility layers
apps/                    Rust/zgx applications, including nexiloop Terminal
third-party/cupertino/   Cupertino Settings source and notices
ci/                      package and image build helpers
docs/                    implementation report
```

## Build

Build the full Debian package matrix and the live ISO in a Debian 13 container:

```sh
os/cutefish/packaging/debian/build.sh
os/nexiloop/packaging/build-integration.sh
os/nexiloop/packaging/build-apps.sh
os/cutefish/packaging/iso/build.sh nexiloopos-debian-13-amd64
```

The ISO builder copies the locally built non-debug packages into the image and
installs them after the Debian package phase. The image uses systemd and the
local Cutefish display-manager package.

## Implemented desktop surfaces

- Cutefish compositor, window manager, shell, menu bar, dock, launchpad,
  notifications, lock/login UI and control surfaces
- Dynamic Island/Ask capsule with media, clipboard, shelf, tools, calendar,
  widgets, app/file/action search and D-Bus control
- Stage Manager with `Super+S`, D-Bus control and compositor-owned strip
- Desktop widgets, screenshot/capture, OSD, window snapping and overview
- Standard `ext_background_effect_manager_v1` adaptation into Cutefish blur
- Rust nexiloop Terminal, Cupertino-derived settings, setup assistant and Ask
- `nexiloop-settingsd`, preserving Cutefish `shell.conf`/`services.conf` keys
- Mac application catalog/runtime bridge and Windows Wine/umu application bridge
- Rust MCP computer-use tools for screenshots, input, windows and applications

See `docs/REPORT-DEVIN-SCRATCH.md` for validation evidence, measurements and
known limitations.
