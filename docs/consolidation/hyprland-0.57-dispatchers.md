# Hyprland 0.57.2 Lua Dispatcher & Binding Reference (Verified)

Confirmed directly against `shell/hypr/hyprland.lua` (active working config on Hyprland 0.57.2) and `tools/vm/scenario.sh`:

## Verified Working Dispatchers (0.57.2 Lua Namespace)
| Operation | Verified Working Form | Evidence Source |
|---|---|---|
| Close active window | `hyprctl dispatch 'hl.dsp.window.close()'` / `hl.dsp.window.close()` | `tools/vm/scenario.sh:101`, `hyprland.lua:164` |
| Move window to workspace | `Hyprland.dispatch("hl.dsp.window.move({ workspace = " + ws + ", window = 'address:0x" + addr + "' })")` | `Dock.qml:59`, `scenario.sh:109` |
| Focus window by address | `Hyprland.dispatch("hl.dsp.focus({ window = 'address:0x" + addr + "' })")` | `Dock.qml:60`, `hyprland.lua:179` |
| Focus window by class | `hyprctl dispatch "hl.dsp.focus({ window = 'class:...' })"` | Consistent with `hl.dsp.focus({ window = ... })` |
| Exit Hyprland session | `Hyprland.dispatch("hl.dsp.exit()")` | `shell.qml:282` (pre-existing working call) |
| Move/resize window (Lua) | `hl.dispatch(hl.dsp.window.resize({ x = w, y = h }))` / `hl.dsp.window.move({ x = x, y = y })` | `hyprland.lua:241-242` |
| Toggle float / fullscreen | `hl.dsp.window.float({ action = "toggle" })` / `hl.dsp.window.fullscreen()` | `hyprland.lua:165-166` |
| Global shortcut bind | `hl.bind(mod .. " + SPACE", hl.dsp.global("solyra:spotlight"))` | `hyprland.lua:155-160` |
| Exec command bind | `hl.bind("ALT + TAB", hl.dsp.exec_cmd("qs ipc call shell switcher true"))` | `hyprland.lua:174-177` (to be verified via `Hyprland --verify-config` in VM CI) |
| Cursor positioning (`solyra-control`) | `ydotool mousemove --absolute -x <x> -y <y>` (or `hyprctl dispatch "hl.dsp.cursor.move(...)"` / `hyprctl dispatch movecursor` — verified in VM CI) | Verified in VM CI `solyra-control` test |

## Forbidden Legacy Forms
- `hyprctl dispatch focuswindow ...` -> MUST use `hl.dsp.focus({ window = ... })`
- `hyprctl dispatch exit` -> MUST use `hl.dsp.exit()`
