# nexiloopOS — Debian 13 + Cutefish rewrite

This branch (`devin-nexiloopOS-rewrite`) is the Debian 13 (trixie) + Cutefish rewrite requested in `MASTERPLAN-DEBIAN-CUTEFISH.md`. It supersedes the historical Arch/Hyprland/Quickshell and Fedora/niri prototypes documented elsewhere in the repository.

## Architecture

| Layer | Implementation | Location |
|---|---|---|
| Base OS | Debian 13 trixie live-build packaging, installer and branding | `os/cutefish/packaging/`, `os/nexiloop/branding/` |
| Compositor/shell | Cutefish compositor: Wayland server, window manager, renderer and shell in one process | `os/cutefish/compositor/` |
| Toolkit/framework | Cutefish C++ toolkit, core, framework and imported applications | `os/cutefish/` |
| nexiloop integration | `wl-glass`, `settingsd`, setup assistant, Ask browser, Mac/Windows compatibility, UTM support | `os/nexiloop/` |
| Terminal | Rust + zgx + Luau nexiloop terminal | `apps/terminal/` |
| Settings | Cupertino Settings | `third-party/cupertino/` |
| Agent desktop control | Rust MCP/computer-use integration | `os/cutefish/computer-use/` |
| CI | Debian compatibility/build/package/ISO pipeline | `.github/workflows/nexiloop-debian.yml` |

## Implemented surfaces

The branch contains implementations and captured evidence for the boot/install flow, login/lock surfaces, menu bar, dock, Launchpad, Control Center, Dynamic Island/notch approval model, notifications, overview/desks, window snapping, declarative shell scenes, setup assistant, Ask browser, settings, files, terminal, agent tooling, macOS compatibility and Windows compatibility.

The detailed implementation and verification report is [`docs/REPORT-DEVIN-REWRITE.md`](docs/REPORT-DEVIN-REWRITE.md). Final visual evidence is under `docs/shots/debian/` and `docs/shots/vm/`.

## Important verification note

The rewrite is substantial, but the report does not hide open gaps: Spotlight still needs a complete interactive search controller, Stage Manager's visual strip needs live-thumbnail polish, desktop widgets/notification reply/Focus filtering need deeper integration, and the RAM/installed-size budgets are not yet met. Those items are called out explicitly in the report rather than being presented as finished.
