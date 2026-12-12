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

The lights are shapes, not just discs: **close = softly rounded red square (12 px, r 3), minimize = rounded amber triangle (14 x 12, apex down, r 1.6), zoom = green circle (14 px)**, in 22 px cells (8 px between shapes), top-left like macOS. Glyphs (x, dash, expand / restore brackets) show inside each shape while the pointer is on the group; unfocused windows show grey shapes. All shapes are centred on whole pixels in the 14 px box so they stay crisp at 1x and 2x.

The artwork is our own: procedurally drawn shapes and stroked glyphs, no images or symbols taken
from any other system. See `docs/grok-handoff/status.md` (window lights) for how the values differ
from macOS's.
