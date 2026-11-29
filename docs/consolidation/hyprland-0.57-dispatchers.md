# Hyprland 0.57 Lua Dispatchers Reference (Solyra OS)

Solyra runs on Hyprland 0.57 (`hyprland.lua`). Legacy Hyprland string dispatchers (`hyprctl dispatch focuswindow`, `hyprctl dispatch exit`, `hyprctl dispatch movecursor`) are forbidden across `shell/qs/` and `iso/airootfs/usr/local/bin/`.

| Action | Hyprland 0.57 Lua Dispatcher | Used In |
|---|---|---|
| Focus window by address | `hl.dsp.focus({ window = 'address:0x<hex>' })` | `AppSwitcher.qml`, `Dock.qml`, `solyra-control` |
| Focus window by class | `hl.dsp.focus({ window = 'class:<class>' })` | `solyra-control` |
| Exit Hyprland session | `hl.dsp.exit()` | `SessionAgent.qml`, `shell.qml` |
| Close active window | `hl.dsp.window.close()` | `shell.qml`, `hyprland.lua` |
| Fullscreen / Maximize | `hl.dsp.window.fullscreen()` / `hl.dsp.window.fullscreen({ mode = 'maximized' })` | `shell.qml`, `hyprland.lua` |
| Float toggle/enable/disable | `hl.dsp.window.float({ action = 'toggle'|'enable'|'disable', window = ... })` | `shell.qml`, `SnapLayouts.qml` |
| Center window | `hl.dsp.window.center({ window = ... })` | `shell.qml` |
| Move window / workspace | `hl.dsp.window.move({ workspace = ..., follow = false, window = ... })` | `Dock.qml`, `shell.qml`, `SnapLayouts.qml` |
| Resize window | `hl.dsp.window.resize({ x = w, y = h })` | `SnapLayouts.qml`, `hyprland.lua` |
| Move cursor | `hl.dsp.cursor.move({ x = x, y = y })` | `solyra-control` |

All dynamic window addresses MUST be validated against `/^[0-9a-fA-F]{1,16}$/` before interpolating into Lua strings.
