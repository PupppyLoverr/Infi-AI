# nexiloopOS licence audit

Audited 4 Dec 2026 on branch `nexiloop-consolidation`, from the files in the tree: every `LICENSE*`/`COPYING`
file, every Cargo `license` field, every `debian/copyright`, and the bundled fonts and icons. This replaces
the Step 0 audit on H's branch (`63ca6af2`). That audit was written before Grok's subtrees, Solar, Reef,
Notes and Remote existed.

**Verdict: clear to distribute.** The conditions are in §3. Four packages had no `debian/copyright`; each now has one (§4).

## 1. What ships, and under which licence

| Component | Where | Licence (from the file) | Obligations met by |
|---|---|---|---|
| Debian 13 base | Debian archive | DFSG (GPL, LGPL, MIT, BSD, Apache-2.0, …) | Debian's own `/usr/share/doc/*/copyright` |
| Cutefish toolkit, core, framework, dm, installer, settings, filemanager, preview, video-player, text-editor, calculator, calendar, clock, disk-utility, system-monitor, xdg-desktop-portal-cutefish | `os/cutefish/*` (subtrees pinned by Grok) | BSD-3-Clause (`LICENSE`, © 2026 Reion Wong) | `os/cutefish/packaging/debian/*/debian/copyright` (26 files) |
| Cutefish compositor (nexiloop shell inside it) | `os/cutefish/compositor` | BSD-3-Clause, plus one file under APSL-2.0 (`LICENSE.apsl`), Chromium BSD-3 (`LICENSE.chromium`), Sommelier BSD-3 (`LICENSE.sommelier`) | The four texts are kept verbatim and installed by `cutefish-compositor`'s copyright file |
| computer-use (MCP server) | `os/cutefish/computer-use` | BSD-3-Clause (`LICENSE`) | `packaging/debian/cutefish-computer-use/debian/copyright` |
| Cutefish Terminal (basic) | `os/cutefish/terminal` | MIT (+ `libghostty-vt`, MIT) | `packaging/debian/terminal` and `cutefish-ghostty-vt` |
| Cutefish icons (fallback theme) | `os/cutefish/icons` | GPL-3.0 | `packaging/debian/icons` |
| Cutefish WebKit (Ask's engine) | `packaging/debian/cutefish-webkit` | WPE WebKit: LGPL-2+ and BSD-2-Clause; BSD-3 glue | Its copyright file lists all three; dynamically linked, and the source is in the package build |
| Reef (Mac app runtime) | **not on the image**; installed on demand from the `cutefish-reef` APT suite | BSD-3-Clause, with APSL-2.0 parts from Apple's open-source releases | Its own package's copyright file. We neither ship nor link it: `nexiloop-macapps` runs it as a separate program |
| Darling (fallback Mac runtime) | not on the image; Debian/upstream | GPL-3.0 | Separate program |
| Wine, winetricks, DXVK | not on the image; installed on first use from Debian | LGPL-2.1+ (Wine), LGPL-2.1 (winetricks), zlib (DXVK) | Debian's copyright files |
| Cupertino Settings | `third-party/cupertino` | GPL-3.0-or-later; the toolkit crates are MPL-2.0 (per-crate `license`); Inter font OFL-1.1 | New `third-party/cupertino/debian/copyright`; Inter's OFL text installed as `/usr/share/doc/cupertino-settings/Inter-OFL.txt` |
| nexiloop tools: settingsd, wl-glass, winapps, macapps, compat-core, island, scenes, agent-desktop, setup helpers | `os/nexiloop` | GPL-3.0-or-later (workspace `license`) | `os/nexiloop/debian/copyright` |
| nexiloop branding (wallpapers, logo, plymouth) | `os/nexiloop/branding` | GPL-3.0-or-later; original artwork | `os/nexiloop/branding/debian/copyright` |
| nexiloop Terminal | `apps/terminal` | MIT (zgx example, `LICENSE-MIT`) and GPL-3.0-only (our changes); Geist fonts OFL-1.1 | New `apps/terminal/debian/copyright`; `Geist-OFL.txt` and `LICENSE-MIT` installed in `/usr/share/doc/nexiloop-terminal/` (the fonts are embedded in the binary) |
| nexiloop Notes (optional, off the image) | `apps/nexiloop-notes` | GPL-3.0-only; GPUI 0.2.2 is Apache-2.0 | New `apps/nexiloop-notes/debian/copyright` |
| nexiloop Remote (optional, off the image) | `os/nexiloop/remote` | GPL-3.0-or-later; the PWA files are ours | New `os/nexiloop/remote/debian/copyright` |
| Solar icons (notch and shell glyphs) | `os/nexiloop/island/assets/icons/solar` | CC BY 4.0 (480 Design, via `@iconify-json/solar` 1.2.18), adapted | `LICENSE-solar.txt` beside them; credited in `os/nexiloop/island/THIRD_PARTY_NOTICES.md`. The notch is frozen, so the credit stays as Grok wrote it |
| Forest scene | `os/nexiloop/scenes/forest` | GPL-3.0-or-later; original procedural SVG drawn for nexiloop | `os/nexiloop/debian/copyright` |
| Win32 CI fixture | `os/nexiloop/winapps/samples/win32-demo` | BSD-3-Clause (SPDX header) | Built in CI only; no binary in the tree or on the image |
| Hex Fiend (Mac CI fixture) | downloaded in CI from its GitHub release | BSD-2-Clause | Fetched at run time, never committed or shipped |

## 2. Fonts, icons and artwork from Apple, Microsoft and pearOS

- **None ship.** The UI fonts are Inter and Geist (both OFL-1.1). SF Pro is used only if the user installs it themselves into `~/.local/share/fonts`.
- The icons are Solar (CC BY 4.0), Cutefish's (GPL-3.0) and original nexiloop artwork. No Apple app icons and no pearOS recreations of them are used.
- pearOS, Droppy and Apple's screenshots were used as design references (measurements and behaviour) only. This is recorded in `THIRD_PARTY.md`.
- Reef is installed from its own suite and is not redistributed by us.

## 3. Why the combinations are fine

- **BSD/MIT/MPL into GPL-3.0.** Every GPL-3.0 program links only permissive (BSD-3, MIT, Apache-2.0, Zlib) or weak-copyleft (MPL-2.0, LGPL) code. All of these are GPL-3.0-compatible.
- **APSL-2.0 (one compositor file, and parts of Reef).** APSL-2.0 is not GPL-compatible, so it must not be linked into a GPL binary. It is not:
  - the compositor is BSD and contains no GPL code;
  - GPL programs (Cupertino Settings, the nexiloop tools, Terminal) talk to it only over Wayland and D-Bus;
  - Reef runs as its own process.

  This is aggregation of separate programs, not a combined work.
- **Cupertino toolkit (MPL-2.0) in a GPL-3.0 app.** MPL-2.0 §3.3 permits it. The MPL files stay MPL, and their source is in the tree.
- **OFL fonts embedded in binaries.** OFL-1.1 allows bundling with software if the licence goes with it. It now does, in `/usr/share/doc/<package>/`.
- **CC BY 4.0 icons.** Attribution plus a note of the changes, both of which `THIRD_PARTY_NOTICES.md` carries.

## 4. Changes made by this audit

- Added a `debian/copyright` to `os/nexiloop/remote`, `apps/nexiloop-notes`, `apps/terminal` and `third-party/cupertino`. Before this, none of the four had one.
- `apps/terminal/debian/rules` now installs `Geist-OFL.txt` and `LICENSE-MIT`, and `third-party/cupertino/debian/rules` installs Inter's `OFL.txt`. Both packages embed fonts.

## 5. Not verified here

- Licences of the transitive crates.io dependencies are not listed file by file. The workspaces pin them in `Cargo.lock`, and `cargo about` (or `cargo deny check licenses`) in CI is the way to enumerate them. That is left as a follow-up.
- The exact licence split inside the `cutefish-reef` package is taken from its suite's copyright file, as the masterplan records it (BSD-3 with APSL parts), and is not re-read here, because the suite is unreachable from this sandbox.
