# nexiloopOS

A desktop Linux distribution built on **Debian 13** with the **Cutefish** desktop (C++20, Skia),
the nexiloop shell inside its compositor, and Cupertino Settings. It ships as a live and
installable ISO for amd64 and arm64.

## Layout

| Path | What |
|---|---|
| `os/cutefish/` | Cutefish toolkit, compositor (with the nexiloop shell: menu bar, dock, notch, Spotlight, Control Center, lock), Files, Settings, Terminal (basic) and the other apps; `packaging/debian` builds them |
| `os/nexiloop/` | nexiloop tools: settingsd (Cupertino Settings → desktop), Ask (WebKit browser), island, scenes, wl-glass, Windows and Mac app layers, Agent Desktop, Remote, the UTM bundle, and the ISO (`iso/build.sh`, the boot probe) |
| `third-party/cupertino/` | Cupertino Settings |
| `apps/terminal/` | nexiloop Terminal (with Agent Mode) |
| `apps/nexiloop-notes/` | nexiloop Notes, an optional component |
| `ci/`, `tools/ci/` | packaging, APT and CI helpers |
| `docs/` | `CONSOLIDATION.md` (the ledger and final report), `MASTERPLAN-CONSOLIDATION.md`, `LICENCE-AUDIT.md` |
| `references/` | design reference screenshots (references only; nothing in them ships) |

## Building

CI does the builds: `.github/workflows/debs.yml` builds the packages, `debian.yml` builds the ISO for
both architectures and boots it in QEMU with `nexiloop.probe`, which measures memory and size and
photographs every surface. `notch-freeze.yml` keeps the notch byte-for-byte as of `f8e74b32`.

Locally, inside `debian:trixie`:

```bash
tools/ci/build-forks.sh
```

```bash
tools/ci/build-rust-debs.sh
```

```bash
os/nexiloop/iso/build.sh
```

The earlier Solyra tree (Fedora bootc, niri, the Rust panel) was removed in the P6 commit. Its
plans and handoff are in `docs/archive/`, and git history has the code.
