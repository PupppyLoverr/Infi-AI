# Third-party notices

## Solar icons (UI glyphs)

`shell/panel/assets/glyphs/*.png` are baked from **Solar** (Linear style) by
[480 Design](https://www.figma.com/community/file/1166831539721848736),
licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
Changes: rasterised to 48 px alpha masks and tinted at draw time.
`web/src/solar.ts` carries the same icons as SVG path data (unchanged
shapes, drawn in `currentColor`).

## solyra-web (Tauri + React)

`web/` bundles [React](https://react.dev) (MIT), [xterm.js](https://xtermjs.org)
and its fit add-on (MIT), and is built on [Tauri](https://tauri.app)
(MIT / Apache-2.0); their licences ship in `node_modules` and the Cargo
registry. The harness marks in the terminal are drawn for Solyra, not the
vendors' logos.

## Design references (no code or artwork copied)

- pearOS (`pearOS-archlinux/pkgbuilds`): dock measurements, the Tahoe dock
  skin's glass recipe and its prism shader's parameters, used as numbers.
- Droppy (`1of1Adam/Droppy`): notch, HUD and lock-screen layout measurements.
- Apple's published macOS 26 screenshots: the look of Liquid Glass.

## Shell stack (2026-11-26)

- **Hyprland** (BSD-3-Clause): the compositor; `shell/hypr/hyprland.conf` is ours.
- **Quickshell** (LGPL-3.0): the QML shell runtime; `shell/qs/*.qml` is ours.
- **Qt 6** (LGPL-3.0): through Quickshell.
- **zgx** and **zgx-terminal** (MIT, zeronsh): the terminal UI and emulator
  glue (`alacritty_terminal` Apache-2.0, `portable-pty` MIT). Pinned at
  `699ae02e`. The chat engine follows zeron's (MIT) documented stream-json
  recipe; no zeron UI (GPUI) code is used.
- **zgx terminal example** (MIT, Copyright (c) 2026 zgx contributors):
  `apps/terminal/` (Solyra Terminal) is zgx's
  `crates/zgx-desktop/examples/terminal` at `3218e80e` (its Luau interface in
  `ui/`, session server, activity, plugins and the example plugins), adapted
  for Linux by us: XDG data directory, `/proc` in place of macOS's
  `proc_listchildpids`/`KERN_PROCARGS2`/`proc_name`, and a foreground watcher
  in place of kqueue. The MIT notice applies to those files.
- **Geist and Geist Mono** (SIL OFL 1.1, Vercel): the terminal's typeface,
  `apps/terminal/fonts/` with its licence `Geist-OFL.txt`.
- **lrclib.net**: the lock screen fetches synced lyrics from its public API
  at runtime. No lyrics are stored in the repository.
- **Droppy** (getdroppy.app): design reference for the notch and lock screen.
  No code or artwork copied.
- **liquid-gel** (pearOS, GPL-3.0): reference for the glass plugin
  (`plugins/solyra-glass`, GPL-3.0, kept separate from the MIT-derived
  terminal).

## Terminal icons

`apps/solyra-term/assets/icons/*.svg` are copied from zeron
(`crates/ui/assets/icons`, github.com/zeronsh/zeron @ 850238f, MIT). They are
Solar glyphs (CC BY 4.0, 480 Design) plus the harness marks (Claude, OpenAI,
OpenCode), which identify those products and belong to their owners.
`split-rows.svg` is `split-columns.svg` rotated 90 degrees.

## Debian 13 + Cutefish desktop stack (consolidated)

- **Cutefish subtrees** (`os/cutefish/*`): pinned upstream Cutefish repositories
  (primarily BSD-style / GPL per subtree; see each directory's `LICENSE` and
  `os/cutefish/UPSTREAM.md`).
- **`ext-background-effect-v1`**: upstream Wayland protocol XML used for
  standard client backdrop blur, retaining its upstream copyright and licence.
- **Cupertino** (`third-party/cupertino/`): vendored upstream Cupertino code
  under its own GPL/MPL notices; used as the basis for Cupertino Settings.
- **Reef, Darling, Wine, DXVK, VKD3D-Proton, umu/Proton**: external
  compatibility layers installed from their respective upstream suites/packages
  under their own licences (not vendored in this repository).
- **GPUI Notes** (`apps/nexiloop-notes/`): native Rust + GPUI Markdown editor;
  crate licences are recorded in `apps/nexiloop-notes/Cargo.lock`.
- **Artwork and fonts**: Apple and pearOS artwork, fonts and code are not
  redistributed.
