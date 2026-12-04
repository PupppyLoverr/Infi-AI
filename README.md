# nexiloopOS

A desktop Linux distribution built on **Debian 13 (trixie)** and the **Cutefish** desktop, with a
macOS-style shell (menu bar, dock, notch, lock screens, Spotlight, Stage Manager, Liquid Glass
materials), first-party apps, Mac and Windows app compatibility, and agent tooling.

- Product specification: [`docs/MASTERPLAN-DEBIAN-CUTEFISH.md`](docs/MASTERPLAN-DEBIAN-CUTEFISH.md)
- Consolidation plan and report: [`docs/MASTERPLAN-CONSOLIDATION.md`](docs/MASTERPLAN-CONSOLIDATION.md),
  [`docs/CONSOLIDATION.md`](docs/CONSOLIDATION.md)
- Licences: [`docs/LICENCE-AUDIT.md`](docs/LICENCE-AUDIT.md), [`THIRD_PARTY.md`](THIRD_PARTY.md),
  Cutefish pins in [`os/cutefish/UPSTREAM.md`](os/cutefish/UPSTREAM.md)

## Layout

```
os/cutefish/      Cutefish components as git subtrees (compositor, toolkit, Files, installer, ...),
                  with nexiloop changes as ordinary commits on top
os/nexiloop/      nexiloop layer: settingsd, Ask, Agent Desktop, macapps/winapps, branding,
                  scenes, remote, UTM bundle, the live ISO (os/nexiloop/iso)
apps/terminal     nexiloop Terminal (Rust, zgx), with Agent Mode
apps/nexiloop-notes  nexiloop Notes (Rust, GPUI), an optional component
third-party/cupertino  Cupertino Settings and its crates
ci/               package builders (pack-*.sh, build-forks.sh), VM scenarios (ci/vm), compat tests
tools/ci/         CI helpers (VM driver, probe report, Rust .deb builder)
.github/workflows debs.yml (packages), debian.yml (ISO, boot, install), compat.yml, notch-freeze.yml
```

Not yet decided by the owner and left in place: `xnulinux-x86/`, `web/`, `agent/`, `references/`.

## Building

Hosted CI builds everything: `debs.yml` builds and tests the forks and Rust packages on amd64 and
arm64, `debian.yml` builds the live ISO from those packages with `os/nexiloop/iso/build.sh`, boots it
under KVM, runs the scenarios and installs it to a UEFI disk. Locally:

```
ci/build-forks.sh             # C++ forks and their packages (needs the Cutefish APT repo)
os/nexiloop/iso/build.sh WORK DEBS NAME
```

The pre-Debian Arch/Fedora tree was removed in the consolidation (P6); it remains in git history.
