# Third-party notices

## Solar icons

The notch and shell glyphs in `os/nexiloop/island/assets/icons/solar` come from **Solar** by
[480 Design](https://www.figma.com/community/file/1166831539721848736), under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Credit and changes are in
`os/nexiloop/island/THIRD_PARTY_NOTICES.md`, with the licence text beside them.

## Design references (no code or artwork copied)

- pearOS (`pearOS-archlinux/pkgbuilds`): dock measurements, the Tahoe dock
  skin's glass recipe and its prism shader's parameters, used as numbers.
- Droppy (`1of1Adam/Droppy`): notch, HUD and lock-screen layout measurements.
- Apple's published macOS 26 screenshots: the look of Liquid Glass.

## Terminal and runtime

- **zgx** and **zgx-terminal** (MIT, zeronsh): the terminal UI and emulator
  glue (`alacritty_terminal` Apache-2.0, `portable-pty` MIT). Pinned at
  `699ae02e`. The chat engine follows zeron's (MIT) documented stream-json
  recipe; no zeron UI (GPUI) code is used.
- **zgx terminal example** (MIT, Copyright (c) 2026 zgx contributors):
  `apps/terminal/` (nexiloop Terminal) is zgx's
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

The full licence audit is `docs/LICENCE-AUDIT.md`.
