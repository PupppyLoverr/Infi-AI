# Solyra OS Unified Design Token Contract

Single source of truth enforced across `shell/qs/Theme.qml`, `shell/qs/Glass.qml`, `apps/terminal/ui/glass.json`, and `third-party/cupertino/data/theme/tokens.json`.

| Token Category | Standard Value | Implementation Mapping |
|---|---|---|
| **UI Font** | `Geist` (`wBody: Font.Medium (500)`, `wTitle: Font.DemiBold (600)`, `wBold: Font.Bold (700)`) | `Theme.qml` (`font`, `wBody`, `wTitle`, `wBold`), `60-solyra-geist.conf` |
| **Mono Font** | `Geist Mono` | `Theme.qml` (`mono`), `apps/terminal` |
| **Numerals** | Tabular figures (`font.features: { "tnum": 1 }`) on all clocks, timers, counters, percentages | `Bar.qml`, `Dock.qml`, `Lock.qml`, `PomodoroWidget.qml`, `StorageCleanerWidget.qml`, `UsageWidget.qml` |
| **Window Radius** | `24px` (concentric across Hyprland, Terminal, Finder) | `hyprland.lua` `decoration.rounding = 24`, `apps/terminal` `window_radius = 24`, `cupertino-theme` |
| **Panel Radius** | `22-24px` (Control Center, Spotlight, Notification Center, SessionAgent, AppSwitcher, ScreenshotTool) | `ControlCenter.qml`, `Spotlight.qml`, `SessionAgent.qml`, `AppSwitcher.qml`, `OsdOverlay.qml` |
| **Dock Radius** | `20px` (macOS/Unity), `0px` (edge-to-edge Taskbar) | `Dock.qml` |
| **Tile / Card Radius** | `14-16px` (concentric with `8px` outer padding); full pill (`height / 2`) for chips/toggles | `ControlCenter.qml`, `ClipView.qml`, `ShelfView.qml` |
| **Spacing Grid** | `8px` base (`4px` micro, `8px` gutter, `12px` inner, `16px` section); integer coordinates on 64/76 CC grid | `ControlCenter.qml`, `Glass.qml` (`rimW: 1`) |
| **Glass Tier: `obsidian`** | `#000000` / `rgba(8,8,10,0.96)` + `rgba(255,255,255,0.12)` 1px rim | `Island.qml`, AirPods HUD, `Glass.qml` (`kind: "obsidian"`) |
| **Glass Tier: `module`** | Blur + adaptive dark scrim `rgba(16,18,24,0.52)` (Dark) or frosted `rgba(245,247,250,0.78)` w/ `#111318` ink (Light) | `Glass.qml` (`kind: "module"`), `ControlCenter.qml`, `Dock.qml` |
| **Glass Tier: `elevated`** | `rgba(24,26,34,0.68)` + `rgba(255,255,255,0.22)` hairline (>=4.5:1 WCAG AA contrast on `light-arch-4k.jpg` & `golden-valley-4k.jpg`) | `Glass.qml` (`kind: "elevated"`), CC Edit chips, Cancel/Done, tooltips |
| **Top Bar Legibility** | Transparent bar + `Shadowed {}` drop shadow on all menu bar labels & icons | `Bar.qml` |
| **Window Controls** | Top-left macOS traffic lights (`#FF5F57`, `#FEBC2E`, `#28C840`, `12px` dia, `8px` spacing, hover glyphs) | `apps/terminal/ui/components/lights.luau`, `cupertino-ui-controls/src/shell.rs` (`SidebarTop` CSD fallback), `apps/solyra-ui` |
| **Motion** | Dock spring `4.6 / 0.44`; CC/modals critically damped `damping: 1.0`; slides/fades `220ms OutCubic`; all gated by `!Theme.reduceMotion` | `DockItem.qml`, `ControlCenter.qml`, `Theme.qml` |
| **Dismissal Contract** | Every floating overlay closes on `Escape` and click-outside, restoring previous window focus | `ControlCenter.qml`, `Spotlight.qml`, `Island.qml`, `AppSwitcher.qml`, `SessionAgent.qml`, `ScreenshotTool.qml`, `StatusMenu.qml`, `NotificationCenter.qml` |
