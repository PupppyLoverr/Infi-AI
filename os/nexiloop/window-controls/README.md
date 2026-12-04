# nexiloop window controls

One spec for every window's close / minimize / zoom lights on nexiloopOS.

- `spec.json` — the values (diameter, cell, gap, colours, glyph strokes, long-press time).
- `gen.py` — writes everything below from it; `gen.py --check` fails when any output is stale
  (the deb build runs it).

| Output | Used by |
|---|---|
| `os/cutefish/toolkit/src/ui/window_controls_spec.h` | libcutefish-toolkit `window_controls::paint` (toolkit CSD headers, dialogs) and the compositor's server-side frames (Wayland SSD, XWayland, Qt via xdg-decoration) |
| `share/gtk-3.0.css`, `share/gtk-4.0.css`, `share/glyphs/*.svg` | GTK 3, GTK 4 and libadwaita header bars, imported from `~/.config/gtk-*/gtk.css` |
| `share/settings.ini`, `share/90_nexiloop-window-controls.gschema.override` | GTK / GSettings button layout `close,minimize,maximize:` |
| `apps/terminal/ui/components/lights_spec.luau` | nexiloop Terminal's own lights |

The artwork is our own: procedurally drawn discs and stroked glyphs, no images or symbols taken
from any other system. See `docs/grok-handoff/status.md` (window lights) for how the values differ
from macOS's.
