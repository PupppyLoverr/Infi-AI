# nexiloop window controls

One spec for every window's close / minimize / zoom lights on nexiloopOS.

- `spec.json` — the values (diameter, cell, gap, colours, glyph strokes, long-press time).
- `gen.py` — writes everything below from it; `gen.py --check` fails when any output is stale
  (the deb build runs it).

| Output | Used by |
|---|---|
| `os/cutefish/toolkit/src/ui/window_controls_spec.h` | libcutefish-toolkit `window_controls::paint` (toolkit CSD headers, dialogs) and the compositor's server-side frames (Wayland SSD, XWayland, Qt via xdg-decoration) |
| `share/gtk-3.0.css`, `share/gtk-4.0.css`, `share/glyphs/light-*.svg` | GTK 3, GTK 4 and libadwaita header bars, imported from `~/.config/gtk-*/gtk.css`; each light is one svg per state (active / hover with glyph / inactive grey) because a square and a triangle can't be CSS boxes |
| `share/chromium-initial-preferences.json` | `/etc/chromium/{initial_preferences,master_preferences}`: `custom_chrome_frame=false`, so Chromium (and Electron apps that follow it) use the system title bar, i.e. our server-side lights |
| `share/settings.ini`, `share/90_nexiloop-window-controls.gschema.override` | GTK / GSettings button layout `close,minimize,maximize:` |
| `apps/terminal/ui/components/lights_spec.luau` | nexiloop Terminal's own lights |

The classic lights are **red close, yellow minimize and green maximize/restore discs**,
14 px in 22 px cells (8 px apart), in the upper-left. Hover shows the group’s x,
dash and expand/restore glyphs; inactive windows use grey discs. The artwork is
original, procedurally drawn, and does not use files from another system.

Settings → Appearance → **Window Control Style** offers **Classic Traffic
Lights** and **Plain Linux**. Both use the upper-left header area. The
setting's stored name remains
`[Appearance] ColoredWindowControls` in `cutefish/services.conf`.

GTK 3/4 style imports share the same generated layout in either mode. The
legacy Cupertino choice is read only for profiles with no native choice; once
saved, the native Appearance setting wins at every login.
