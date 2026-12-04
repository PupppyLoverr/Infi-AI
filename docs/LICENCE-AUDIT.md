# nexiloopOS licence audit (Debian 13 + Cutefish tree)

Ported from the `antigravity/nexiloop-debian-cutefish` branch (H5) and rewritten for this tree
during the consolidation (4 Dec 2026). It covers what the image and the packages built by
`debs.yml` ship. Source of each row: the `LICENSE` files in the subtree and the crates'
`Cargo.toml` `license` fields, checked on this branch.

| Component | Where | Licence | Notes |
|---|---|---|---|
| Debian 13 base | Debian archive | DFSG (GPL, LGPL, MIT, BSD, Apache-2.0, …) | Copyright files in `/usr/share/doc/*/copyright` |
| Cutefish toolkit (fork, repacked as `cutefish-toolkit +nexiloopN`) | `os/cutefish/toolkit` | BSD-3-Clause; bundled Skia BSD-3-Clause | |
| Cutefish compositor (fork, `nexiloop-compositor`) | `os/cutefish/compositor` | BSD-3-Clause, plus `LICENSE.apsl` (APSL-2.0, one file), `LICENSE.chromium` (BSD-3), `LICENSE.sommelier` (BSD-3) | The four texts ship in the package's doc folder |
| Cutefish Files, installer, Setup Assistant, computer-use, core, dm, framework, settings, and the small apps | `os/cutefish/*` | BSD-3-Clause | |
| Cutefish Terminal (basic) | `os/cutefish/terminal` | MIT (+ libghostty-vt MIT) | |
| Cutefish icons (fallback) | `os/cutefish/icons`, APT | GPL-3.0 | |
| cutefish-webkit (WPE WebKit), used by nexiloop Ask | APT | LGPL-2.1 / BSD-2-Clause | Dynamically linked |
| Reef (Mac app runtime, optional) | APT suite `download.cutefish.org/reef` | BSD-3-Clause and APSL-2.0 parts, per its package copyright | Not on the image; installed on demand (`mac-apps` option, or first use) |
| nexiloop Terminal | `apps/terminal` | GPL-3.0-only AND MIT (zgx) | |
| nexiloop Notes (optional) | `apps/nexiloop-notes` | GPL-3.0-only; GPUI Apache-2.0 | Carried in the image, not installed |
| nexiloop-settingsd, macapps, winapps, compat-core, wl-glass | `os/nexiloop/*` | GPL-3.0-or-later (workspace) | Original code |
| nexiloop Ask, agent desktop, scenes, branding, remote, UTM tool | `os/nexiloop/*` | **Unstated**: no per-file headers; the repository root `LICENSE` is an Apache-2.0 text (copyright line from an unrelated project) | Original code and artwork. **Owner decision needed**: pick the licence for these and fix the root `LICENSE` |
| Cupertino Settings and its crates | `third-party/cupertino` | GPL-3.0-or-later (apps); MPL-2.0 (CupertinoKit crates); OFL-1.1 (bundled fonts) | |
| Wine, DXVK, VKD3D-Proton | Debian / upstream, fetched on first use | LGPL-2.1, zlib, LGPL-2.1 | Not on the image |
| Darling (alternative Mac backend) | upstream, user-installed | GPL-3.0 | Separate process |
| Fonts | Inter, Geist | SIL OFL 1.1 | |
| Icons | Solar glyphs (480 Design) | CC BY 4.0 | Credited in `THIRD_PARTY.md` |
| Wallpapers and scenes | `os/nexiloop/branding/wallpapers`, `os/nexiloop/scenes` | Original | |

## Verdict

No incompatibility found. The one APSL-2.0 file is inside the compositor, a separate program;
the GPL-3.0 apps talk to it over Wayland and D-Bus (aggregation, not a combined work). No Apple,
Microsoft or pearOS artwork, icons, fonts or code are shipped; pearOS and Droppy are design
references only (`docs/reference/`).

Open items: the licence of the original nexiloop code without headers (row above); the zgx and GPUI dependency trees are covered by `cargo` licence metadata only; a
`cargo deny` licence check in CI would make that mechanical.
