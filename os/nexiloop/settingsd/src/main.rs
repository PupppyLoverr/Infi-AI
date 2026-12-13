//! nexiloop-settingsd (spec §2.2 X2, §6.12): Cupertino Settings on the Cutefish desktop.
//!
//! Cupertino Settings writes its panes' `.conf` files under `~/.config/cupertino/` and asks
//! `org.cupertino.Session1` / `org.cupertino.NotificationCenter1` for the rest. This daemon serves those two
//! names on the session bus and turns every change into Cutefish's own settings through Cutefish's own
//! services (`org.cutefish.Services` Appearance/Brightness, `org.cutefish.Dock`, `org.cutefish.MenuBar`,
//! `org.cutefish.Notification`), so Cutefish stays the source of truth and its config files are written by
//! Cutefish. nexiloop's own keys (material, glass level, notch material, island, lock layout) go to
//! `~/.config/nexiloop/shell.conf`, which the compositor fork reloads on change.
//!
//! `nexiloop-settingsd --once` applies the current files and exits (the bridge tests use it);
//! `nexiloop-settingsd --map` prints the mapping table.

mod conf;
mod displays;

use std::collections::{BTreeMap, HashMap};
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::{Duration, SystemTime};
use zbus::blocking::{connection, Connection};
use zbus::interface;
use zbus::zvariant::OwnedValue;

fn home() -> PathBuf {
    PathBuf::from(std::env::var_os("HOME").unwrap_or_default())
}
fn config_home() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".config"))
}
fn cupertino(name: &str) -> PathBuf {
    config_home().join("cupertino").join(name)
}
fn shell_conf() -> PathBuf {
    config_home().join("nexiloop/shell.conf")
}

/// One call into a Cutefish service.
#[derive(Debug, Clone, PartialEq)]
pub enum Action {
    Call { dest: &'static str, path: &'static str, iface: &'static str, method: &'static str, arg: Arg },
    Shell { section: &'static str, key: &'static str, value: String },
    /// A key in one of Cutefish's own files under ~/.config/cutefish/ (e.g. the menu bar's controls
    /// in services.conf, which the compositor's menu bar reads), for settings Cutefish has no
    /// D-Bus setter for. Ported from the nexiloop-debian-cutefish branch's Cutefish backend (J12/B7).
    Cutefish { file: &'static str, section: &'static str, key: &'static str, value: String },
    /// The weather widget's place: ~/.config/nexiloop/weather.conf, then a fetch (nexiloop-weather.service).
    Weather { place: String, latitude: f64, longitude: f64 },
}

#[derive(Debug, Clone, PartialEq)]
pub enum Arg {
    B(bool),
    I(i32),
    D(f64),
    S(String),
    // A string array (D-Bus "as").
    L(Vec<String>),
}

const SERVICES: &str = "org.cutefish.Services";
const APPEARANCE_PATH: &str = "/org/cutefish/Services/Appearance";
const APPEARANCE: &str = "org.cutefish.Services.Appearance";

fn appearance(method: &'static str, arg: Arg) -> Action {
    Action::Call { dest: SERVICES, path: APPEARANCE_PATH, iface: APPEARANCE, method, arg }
}
fn dock(method: &'static str, arg: Arg) -> Action {
    Action::Call { dest: "org.cutefish.Dock", path: "/Dock", iface: "org.cutefish.Dock", method, arg }
}
fn shell(section: &'static str, key: &'static str, value: impl Into<String>) -> Action {
    Action::Shell { section, key, value: value.into() }
}

/// Settings > Notch > Weather's places (cupertino-defaults WEATHER_PLACES).
const WEATHER_PLACES: &[(&str, f64, f64)] = &[
    ("Melbourne", -37.81, 144.96), ("Sydney", -33.87, 151.21), ("Brisbane", -27.47, 153.03), ("Perth", -31.95, 115.86),
    ("Adelaide", -34.93, 138.60), ("Canberra", -35.28, 149.13), ("Hobart", -42.88, 147.33), ("Darwin", -12.46, 130.84),
    ("Auckland", -36.85, 174.76), ("Singapore", 1.35, 103.82), ("Tokyo", 35.68, 139.69), ("Delhi", 28.61, 77.21),
    ("Mumbai", 19.08, 72.88), ("Bengaluru", 12.97, 77.59), ("Dubai", 25.20, 55.27), ("London", 51.51, -0.13),
    ("Paris", 48.86, 2.35), ("Berlin", 52.52, 13.40), ("New York", 40.71, -74.01), ("San Francisco", 37.77, -122.42),
    ("Los Angeles", 34.05, -118.24), ("Toronto", 43.65, -79.38),
];

/// Cupertino's accent names → Cutefish's accent index (toolkit `kAccents`: blue red green purple pink orange grey).
fn accent_index(name: &str) -> Option<i32> {
    Some(match name {
        "blue" | "multicolor" => 0,
        "red" => 1,
        "green" => 2,
        "purple" => 3,
        "pink" => 4,
        "orange" | "yellow" => 5,
        "graphite" => 6,
        _ => return None,
    })
}

/// The no-music lock layouts (and the first music ones, still accepted as Layout).
const LOCK_LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance", "big", "banner", "corner", "card", "lyrics", "playing-next", "full-art"];
/// island.conf keys with a fixed set of values, kept under the same name.
const ISLAND_CHOICES: &[(&str, &[&str])] = &[
    ("IdleShape", &["auto", "squircle", "dot", "hardware"]),
    ("Material", &["black", "glass", "acrylic", "frosted"]),
    ("GlassTone", &["auto", "light", "dark"]),
    ("OpenOn", &["hover", "click"]),
    ("Accent", &["none", "blue", "indigo", "purple", "pink", "red", "orange", "yellow", "green", "teal"]),
    ("Tint", &["black", "graphite", "midnight", "plum", "forest", "espresso", "ocean"]),
    ("Corners", &["squircle", "soft", "sharp"]),
    ("Icons", &["auto", "linear", "bold"]),
    ("IdleSize", &["small", "regular", "large"]),
    ("WidgetColors", &["colour", "accent", "mono"]),
];
/// island.conf switches and the shell.conf name each lands under.
const ISLAND_SWITCHES: &[(&str, &str)] = &[
    ("Enabled", "Enabled"), ("ExpandOnDrag", "ExpandOnDrag"), ("HideInFullscreen", "HideInFullscreen"),
    ("Sounds", "Sounds"), ("Glow", "Glow"), ("Haptics", "Haptics"), ("HUD", "HUD"), ("LyricsOnline", "LyricsOnline"),
    ("Pomodoro.AutoBreak", "Pomodoro.AutoBreak"), ("Pomodoro.Sound", "Pomodoro.Sound"),
];
/// island.conf numbers: key, shell.conf name, range.
const ISLAND_NUMBERS: &[(&str, &str, f64, f64)] = &[
    ("Pomodoro.Focus", "Pomodoro.Focus", 1.0, 180.0),
    ("Pomodoro.Break", "Pomodoro.Break", 1.0, 60.0),
    ("AI.Refresh", "AIRefreshMinutes", 1.0, 120.0),
    ("GlassStrength", "GlassStrength", 0.0, 100.0),
    ("FrostStrength", "FrostStrength", 0.0, 100.0),
];
/// island.conf comma lists.
const ISLAND_LISTS: &[(&str, &str)] = &[
    ("Dashboard", "Dashboard"), ("Catalog", "Catalog"), ("Shelf.Tracked", "ShelfTracked"),
    ("Shelf.Pinned", "ShelfPinned"), ("AI.Providers", "AIProviders"),
];

/// The translation table, one Cupertino file at a time. Pure: the tests run it without a bus.
pub fn translate(file: &str, values: &BTreeMap<String, String>) -> Vec<Action> {
    let mut out = Vec::new();
    let get = |k: &str| values.get(k).map(String::as_str);
    let on = |k: &str| get(k).and_then(conf::switch);
    match file {
        "appearance.conf" => {
            if let Some(i) = get("accent").and_then(accent_index) {
                out.push(appearance("setAccentColor", Arg::I(i)));
            }
            if let Some(auto) = on("auto") {
                // Cutefish: 0 = manual, 1 = sunset to sunrise
                out.push(appearance("setDarkModeSchedule", Arg::I(if auto { 1 } else { 0 })));
            }
            if let Some(mode) = get("mode") {
                out.push(appearance("setDarkMode", Arg::B(mode == "dark")));
            }
            // The window lights (os/nexiloop/window-controls): on unless turned off.
            if let Some(v) = on("colored_window_controls") {
                out.push(appearance("setColoredWindowControls", Arg::B(v)));
            }
            // nexiloop's Appearance detail (Control Center / Settings): materials and the notch.
            if let Some(m) = get("material").filter(|m| ["normal", "acrylic", "glass"].contains(m)) {
                out.push(shell("Appearance", "Material", m));
            }
            if let Some(level) = get("glass_level").and_then(|v| v.parse::<f64>().ok()) {
                out.push(shell("Appearance", "GlassLevel", format!("{:.2}", level.clamp(0.0, 1.0))));
                out.push(dock("setGlassTint", Arg::D(level.clamp(0.0, 1.0))));
            }
            // How strong the two glass materials are across the shell, 0..100.
            for (key, target) in [("glass_strength", "GlassStrength"), ("frost_strength", "FrostStrength")] {
                if let Some(v) = get(key).and_then(|v| v.parse::<f64>().ok()) {
                    out.push(shell("Appearance", target, format!("{:.0}", v.clamp(0.0, 100.0))));
                }
            }
            // Rounded screen corners (off by default).
            if let Some(v) = on("screen_corners") {
                out.push(shell("Appearance", "ScreenCorners", v.to_string()));
            }
            // The glass knobs (J8): rim, vibrancy and highlight, each 0..1.
            for (key, target) in [("glass_rim", "Rim"), ("glass_vibrancy", "Vibrancy"), ("glass_specular", "Specular")] {
                if let Some(v) = get(key).and_then(|v| v.parse::<f64>().ok()) {
                    out.push(shell("Appearance", target, format!("{:.2}", v.clamp(0.0, 1.0))));
                }
            }
            if let Some(n) = get("notch_material").filter(|m| ["black", "glass"].contains(m)) {
                out.push(shell("Island", "NotchMaterial", n));
            }
            if let Some(font) = get("font") {
                out.push(shell("Appearance", "Font", font));
                out.push(appearance("setSystemFont", Arg::S(font.to_string())));
            }
        }
        "dock.conf" => {
            if let Some(size) = get("tile_size").and_then(|v| v.parse::<f64>().ok()) {
                out.push(dock("setIconSize", Arg::I(size.round().clamp(16.0, 128.0) as i32)));
            }
            match (on("magnification"), get("large_size").and_then(|v| v.parse::<f64>().ok())) {
                (Some(false), _) => out.push(dock("setMagnifiedIconSize", Arg::I(0))),
                (Some(true), size) => out.push(dock("setMagnifiedIconSize", Arg::I(size.unwrap_or(96.0).round().clamp(16.0, 128.0) as i32))),
                _ => {}
            }
            if let Some(hide) = on("autohide") {
                out.push(dock("setVisibility", Arg::I(if hide { 1 } else { 0 })));
            }
            if let Some(pos) = get("position") {
                let d = match pos { "left" => Some(0), "bottom" => Some(1), "right" => Some(2), _ => None };
                if let Some(d) = d {
                    out.push(dock("setDirection", Arg::I(d)));
                }
            }
            if let Some(min) = on("minimize_to_app") {
                out.push(dock("setMinimizedArea", Arg::B(!min)));
            }
            if let Some(style) = get("style") {
                out.push(dock("setStyle", Arg::I(if style == "docked" { 1 } else { 0 })));
            }
            // Desktop & Dock > Desktop layout: the macOS dock (default), the Windows 11 taskbar or the
            // dock-only layout ("unified"; "taskbar" is its old name).
            if let Some(l) = get("Layout").filter(|l| ["macos", "windows", "unified", "taskbar"].contains(l)) {
                out.push(shell("Dock", "Layout", l));
            }
            if let Some(a) = get("TaskbarAlign").filter(|a| ["center", "left"].contains(a)) {
                out.push(shell("Dock", "TaskbarAlign", a));
            }
            for key in ["TaskbarWidgets", "TaskbarStocks"] {
                if let Some(v) = get(key) {
                    let items: Vec<&str> = v.split(',').map(str::trim).filter(|x| !x.is_empty()).collect();
                    out.push(shell("Dock", key, items.join(",")));
                }
            }
            if let Some(v) = get("DesktopWidgets") {
                let items: Vec<&str> = v.split(',').map(str::trim).filter(|x| !x.is_empty()).collect();
                out.push(shell("Desktop", "Widgets", items.join(",")));
            }
            if let Some(v) = get("DesktopWidgetSize").filter(|v| ["small", "medium", "large"].contains(v)) {
                out.push(shell("Desktop", "WidgetSize", v));
            }
            // Desktop & Dock > Big clock on the desktop (W09).
            if let Some(v) = on("BigClock") {
                out.push(shell("Desktop", "BigClock", v.to_string()));
            }
            for key in ["TaskbarTray", "TaskbarClock"] {
                if let Some(v) = on(key) {
                    out.push(shell("Dock", key, v.to_string()));
                }
            }
            // Desktop & Dock > Stage Manager (also the Control Center tile).
            if let Some(stage) = on("stage_manager") {
                out.push(shell("WindowManager", "StageManager", stage.to_string()));
            }
        }
        "menubar.conf" => {
            if let Some(show) = on("show.battery_percentage").or(on("battery.percentage")) {
                out.push(Action::Call { dest: "org.cutefish.MenuBar", path: "/MenuBar", iface: "org.cutefish.MenuBar", method: "setBatteryPercentage", arg: Arg::B(show) });
            }
            for (key, item) in [("show.wifi", "Wifi"), ("show.battery", "Battery"), ("show.focus", "Focus"), ("show.bluetooth", "Bluetooth"), ("show.clock", "Clock")] {
                if let Some(v) = on(key) {
                    out.push(shell("MenuBar", leak(format!("Show{item}")), v.to_string()));
                }
            }
            // Cutefish's menu bar reads its controls from ~/.config/cutefish/services.conf
            // [MenuBar] ShowWiFi/ShowBattery/ShowSound/ShowBluetooth (menu_bar.cpp kControlKeys).
            for (key, target) in [("show.wifi", "ShowWiFi"), ("show.battery", "ShowBattery"), ("show.sound", "ShowSound"), ("show.bluetooth", "ShowBluetooth")] {
                if let Some(v) = on(key) {
                    out.push(Action::Cutefish { file: "services.conf", section: "MenuBar", key: target, value: v.to_string() });
                }
            }
            if let Some(logo) = get("logo").filter(|l| ["nexiloop", "avatar"].contains(l)) {
                out.push(shell("MenuBar", "Logo", logo));
            }
            if let Some(v) = on("clock.show_seconds") {
                out.push(shell("MenuBar", "ClockSeconds", v.to_string()));
            }
            if let Some(v) = on("clock.show_date") {
                out.push(shell("MenuBar", "ClockDate", v.to_string()));
            }
        }
        "accessibility.conf" => {
            if let Some(v) = on("reduce_transparency") {
                out.push(appearance("setReduceTransparency", Arg::B(v)));
                if v {
                    out.push(shell("Appearance", "Material", "normal"));
                }
            }
        }
        "lock.conf" => {
            // Lock Screen pane (master plan §4.4); "layout" is the older lower-case key.
            if let Some(layout) = get("Layout").or(get("layout")).filter(|l| LOCK_LAYOUTS.contains(l)) {
                out.push(shell("Lock", "Layout", layout));
            }
            if let Some(m) = get("MediaLayout").filter(|m| ["depth", "full-art", "lyrics", "playing-next", "off"].contains(m)) {
                out.push(shell("Lock", "MediaLayout", m));
            }
            if let Some(c) = get("ClockStyle").filter(|c| ["line", "large"].contains(c)) {
                out.push(shell("Lock", "ClockStyle", c));
            }
            if let Some(w) = get("Wallpaper").filter(|w| w.is_empty() || w.starts_with('/')) {
                out.push(shell("Lock", "Wallpaper", w));
            }
            if let Some(w) = get("ClockWeight").filter(|w| ["auto", "light", "regular", "bold"].contains(w)) {
                out.push(shell("Lock", "ClockWeight", w));
            }
            if let Some(t) = get("TimeFormat").filter(|t| ["24", "12"].contains(t)) {
                out.push(shell("Lock", "TimeFormat", t));
            }
            if let Some(b) = get("WallpaperBlur").and_then(|b| b.parse::<u32>().ok()) {
                out.push(shell("Lock", "WallpaperBlur", b.min(100).to_string()));
            }
            for key in ["Depth", "MotionArt", "ShowLyricsLocked", "ShowQueueLocked", "ShowControlsLocked", "ShowDate", "ShowGreeting", "ShowWidgets"] {
                if let Some(v) = on(key) {
                    out.push(shell("Lock", key, v.to_string()));
                }
            }
        }
        "island.conf" => {
            if let Some(&(place, latitude, longitude)) =
                get("WeatherPlace").and_then(|v| WEATHER_PLACES.iter().find(|(p, _, _)| *p == v))
            {
                out.push(Action::Weather { place: place.to_string(), latitude, longitude });
            }
            // Notch pane (§4.4): each key lands in shell.conf [Island] under the name the notch reads.
            for (key, choices) in ISLAND_CHOICES {
                if let Some(v) = get(key).filter(|v| choices.contains(v)) {
                    out.push(shell("Island", key, v));
                }
            }
            // The Control Center writes the lower-case keys; this arm used to be a second,
            // unreachable `island.conf` match, so those switches never reached the notch.
            for (key, target) in ISLAND_SWITCHES.iter().copied().chain([("enabled", "Enabled"), ("hud", "HUD")]) {
                if let Some(v) = on(key) {
                    out.push(shell("Island", target, v.to_string()));
                }
            }
            for (key, ini) in [("enabled", "Enabled"), ("hud", "HUD")] {
                if let Some(v) = on(key) {
                    out.push(shell("Island", ini, v.to_string()));
                }
            }
            for (key, target, lo, hi) in ISLAND_NUMBERS {
                if let Some(n) = get(key).and_then(|v| v.parse::<f64>().ok()).filter(|n| (*lo..=*hi).contains(n)) {
                    out.push(shell("Island", target, format!("{n}")));
                }
            }
            for (key, target) in ISLAND_LISTS {
                if let Some(v) = get(key) {
                    let items: Vec<&str> = v.split(',').map(str::trim).filter(|x| !x.is_empty()).collect();
                    out.push(shell("Island", target, items.join(",")));
                }
            }
            if let Some(r) = get("NotchRect").filter(|r| r.is_empty() || r.split(',').all(|n| n.trim().parse::<f64>().is_ok())) {
                out.push(shell("Island", "NotchRect", r));
            }
        }
        "notifications.conf" => {
            if let Some(dnd) = on("do_not_disturb") {
                out.push(Action::Call { dest: "org.cutefish.Notification", path: "/Notification", iface: "org.cutefish.Notification", method: "setDoNotDisturb", arg: Arg::B(dnd) });
            }
            // Focus: the applications (desktop ids or lower-case names) whose banners still show
            // while Do Not Disturb is on.
            if let Some(list) = get("focus_allowed") {
                let keys: Vec<String> = list.split(',').map(str::trim).filter(|k| !k.is_empty()).map(String::from).collect();
                out.push(Action::Call { dest: "org.cutefish.Notification", path: "/Notification", iface: "org.cutefish.Notification", method: "setFocusAllowed", arg: Arg::L(keys) });
            }
        }
        "compositor.json" => {
            if let Some(d) = get("material_density").and_then(|v| v.parse::<f64>().ok()) {
                let level = d.clamp(0.0, 1.0);
                out.push(shell("Appearance", "GlassLevel", format!("{level:.2}")));
                out.push(dock("setGlassTint", Arg::D(level)));
            }
            if let Some(v) = on("edge_tiling") {
                out.push(shell("WM", "DragToSnap", v.to_string()));
            }
            if let Some(v) = on("tile_margins") {
                out.push(shell("WM", "TileMargins", v.to_string()));
            }
            if let Some(size) = get("cursor_size").and_then(|v| v.parse::<f64>().ok()) {
                out.push(appearance("setCursorSize", Arg::I(size.round().clamp(16.0, 96.0) as i32)));
            }
            if let Some(path) = get("wallpaper").filter(|p| p.starts_with('/')) {
                out.push(appearance("setWallpaper", Arg::S(path.to_string())));
            }
            if let Some(v) = get("hot_corner_size").and_then(|v| v.parse::<f64>().ok()) {
                out.push(shell("WM", "HotCornerSize", format!("{v}")));
            }
            if let Some(v) = on("menu_bar_auto_hide") {
                out.push(shell("MenuBar", "AutoHide", v.to_string()));
            }
        }
        "keyboard.conf" => {
            // Cupertino keeps whole milliseconds; a delay of 0 is its "Off" position.
            let k = |m: &'static str, a: Arg| Action::Call { dest: "org.cutefish.Keyboard1", path: "/org/cutefish/Keyboard1", iface: "org.cutefish.Keyboard1", method: m, arg: a };
            let ms = |key: &str| get(key).and_then(|v| v.parse::<i32>().ok()).filter(|v| (0..=5000).contains(v));
            if let Some(delay) = ms("repeat_delay") {
                out.push(k("setRepeatEnabled", Arg::B(delay > 0)));
                if delay > 0 {
                    out.push(k("setRepeatDelay", Arg::I(delay)));
                }
            }
            if let Some(interval) = ms("repeat_interval").filter(|v| *v > 0) {
                out.push(k("setRepeatInterval", Arg::I(interval)));
            }
            if let Some(name) = get("input_sources").and_then(first_xkb_layout) {
                out.push(k("setLayout", Arg::S(name)));
            } else if let Some(raw) = get("layouts").or_else(|| get("layout")) {
                let cleaned: String = raw
                    .split(',')
                    .map(str::trim)
                    .filter(|s| !s.is_empty() && s.bytes().all(|b| b.is_ascii_alphanumeric() || matches!(b, b'_' | b'-' | b'(' | b')' | b'+')))
                    .collect::<Vec<_>>()
                    .join(",");
                if !cleaned.is_empty() {
                    out.push(k("setLayouts", Arg::S(cleaned)));
                }
            }
        }
        "power.conf" => {
            let p = |m: &'static str, a: Arg| Action::Call { dest: SERVICES, path: "/org/cutefish/Services/Power", iface: "org.cutefish.Services.Power", method: m, arg: a };
            // Cupertino stores minutes ("never" = 0); Cutefish seconds with -1 = never.
            let secs = |v: &str| -> Option<i32> { if v == "never" || v == "0" { Some(-1) } else { v.parse::<i32>().ok().map(|m| m * 60) } };
            if let Some(s) = get("display_sleep_ac").and_then(secs) {
                out.push(p("setACScreenOff", Arg::I(s)));
            }
            if let Some(s) = get("display_sleep_battery").and_then(secs) {
                out.push(p("setBatteryScreenOff", Arg::I(s)));
            }
            if let Some(v) = get("system_sleep_ac") {
                out.push(p("setACPreventSleep", Arg::B(v == "never" || v == "0")));
            }
        }
        "control-panel.conf" => {
            if let Some(list) = get("controls") {
                out.push(shell("ControlCenter", "Tiles", list.replace(' ', "")));
            }
        }
        "agents.conf" => {
            // Control Center > Appearance > Agents.
            for (key, ini) in [("computer_use", "ComputerUse"), ("show_activity", "ShowActivity")] {
                if let Some(v) = on(key) {
                    out.push(shell("Agents", ini, v.to_string()));
                }
            }
        }
        _ => {}
    }
    out
}

/// "fr(nodeadkeys)" -> "fr-nodeadkeys"; "us" -> "us"; decoded or malformed entries are skipped.
fn first_xkb_layout(list: &str) -> Option<String> {
    list.split(',').map(str::trim).find_map(|id| {
        if id.is_empty() || id.starts_with("decoded:") {
            return None;
        }
        let ok = |t: &str| !t.is_empty() && t.chars().all(|c| c.is_ascii_alphanumeric() || "_-".contains(c));
        match id.split_once('(') {
            Some((l, v)) => {
                let v = v.strip_suffix(')')?;
                (ok(l) && ok(v)).then(|| format!("{l}-{v}"))
            }
            None => ok(id).then(|| id.to_string()),
        }
    })
}

fn leak(s: String) -> &'static str {
    Box::leak(s.into_boxed_str())
}

pub const WATCHED: &[&str] = &["appearance.conf", "dock.conf", "menubar.conf", "accessibility.conf", "lock.conf", "notifications.conf", "island.conf", "compositor.json", "power.conf", "control-panel.conf", "agents.conf", "keyboard.conf"];

/// compositor.json's scalar members as flat strings ("true"/"false", numbers, strings).
fn read_json_flat(path: &std::path::Path) -> BTreeMap<String, String> {
    let mut out = BTreeMap::new();
    let Ok(text) = std::fs::read_to_string(path) else { return out };
    if let Ok(serde_json::Value::Object(map)) = serde_json::from_str::<serde_json::Value>(&text) {
        for (k, v) in map {
            let s = match v {
                serde_json::Value::Bool(b) => b.to_string(),
                serde_json::Value::Number(n) => n.to_string(),
                serde_json::Value::String(s) => s,
                _ => continue,
            };
            out.insert(k, s);
        }
    }
    out
}

// ---------------------------------------------------------------- window lights

/// The stylesheets nexiloop-window-controls ships, one per GTK major version.
const WINDOW_CONTROLS_CSS: &str = "/usr/share/nexiloop/window-controls";

fn services_conf() -> PathBuf {
    config_home().join("cutefish/services.conf")
}

/// Whether the Appearance service has never been told about the window lights: its services.conf has no
/// `[Appearance] ColoredWindowControls`, so Cutefish's own default (plates) would win over nexiloop's (lights).
pub fn window_lights_unset(services_conf: &str) -> bool {
    let mut section = String::new();
    for line in services_conf.lines() {
        let line = line.trim();
        if line.starts_with('[') && line.ends_with(']') {
            section = line[1..line.len() - 1].to_string();
        } else if section == "Appearance" {
            if let Some((k, _)) = line.split_once('=') {
                if k.trim() == "ColoredWindowControls" {
                    return false;
                }
            }
        }
    }
    true
}

/// `gtk.css` with nexiloop's window-lights stylesheet imported: right after the @import lines that lead it (Cutefish's
/// own comes first and GTK drops an @import that follows a rule). None when it is already there.
pub fn with_window_lights_import(css: &str, gtk_dir: &str) -> Option<String> {
    let line = format!("@import url(\"file://{WINDOW_CONTROLS_CSS}/{gtk_dir}.css\");");
    if css.lines().any(|l| l.trim() == line) {
        return None;
    }
    let lines: Vec<&str> = css.lines().collect();
    let at = lines.iter().take_while(|l| l.trim_start().starts_with("@import")).count();
    let mut out: Vec<&str> = lines[..at].to_vec();
    out.push(&line);
    out.extend_from_slice(&lines[at..]);
    Some(out.join("\n") + "\n")
}

/// Turns the lights on for a user Cutefish has never asked, and keeps the GTK stylesheets importing them.
fn ensure_window_lights(bus: Option<&Connection>) {
    if std::path::Path::new(WINDOW_CONTROLS_CSS).is_dir() {
        for dir in ["gtk-3.0", "gtk-4.0"] {
            let path = config_home().join(dir).join("gtk.css");
            let css = std::fs::read_to_string(&path).unwrap_or_default();
            if let Some(text) = with_window_lights_import(&css, dir) {
                let _ = std::fs::create_dir_all(path.parent().unwrap());
                match conf::atomic_write(&path, &text) {
                    Ok(()) => eprintln!("settingsd: {dir}/gtk.css imports the window lights"),
                    Err(e) => eprintln!("settingsd: {dir}/gtk.css: {e}"),
                }
            }
        }
    }
    let services = std::fs::read_to_string(services_conf()).unwrap_or_default();
    if window_lights_unset(&services) {
        let action = appearance("setColoredWindowControls", Arg::B(true));
        match run(bus, &action) {
            Ok(()) => eprintln!("settingsd: window lights on (nexiloop default)"),
            Err(e) => eprintln!("settingsd: window lights: {e}"),
        }
    }
}

fn run(bus: Option<&Connection>, action: &Action) -> Result<(), String> {
    match action {
        Action::Shell { section, key, value } => conf::ini_set(&shell_conf(), section, key, value).map(|_| ()).map_err(|e| e.to_string()),
        Action::Cutefish { file, section, key, value } => {
            conf::ini_set(&config_home().join("cutefish").join(file), section, key, value).map(|_| ()).map_err(|e| e.to_string())
        }
        Action::Weather { place, latitude, longitude } => {
            let path = config_home().join("nexiloop/weather.conf");
            let text = format!("place={place}\nlatitude={latitude:.2}\nlongitude={longitude:.2}\n");
            if std::fs::read_to_string(&path).ok().as_deref() == Some(text.as_str()) {
                return Ok(());
            }
            if let Some(dir) = path.parent() {
                std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
            }
            std::fs::write(&path, text).map_err(|e| e.to_string())?;
            // A fresh forecast for the new place now, not at the next half hour.
            let _ = std::process::Command::new("systemctl")
                .args(["--user", "start", "--no-block", "nexiloop-weather.service"])
                .status();
            Ok(())
        }
        Action::Call { dest, path, iface, method, arg } => {
            let bus = bus.ok_or("no session bus")?;
            let r = match arg {
                Arg::B(v) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(*v,)),
                Arg::I(v) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(*v,)),
                Arg::D(v) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(*v,)),
                Arg::S(v) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(v.as_str(),)),
                Arg::L(v) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(v,)),
            };
            r.map(|_| ()).map_err(|e| format!("{dest} {method}: {e}"))
        }
    }
}

/// The [Lock] section the login screen reads for this user: every lock.conf value the shell accepts.
pub fn lock_style_text(values: &BTreeMap<String, String>) -> String {
    let mut text = String::from("[Lock]\n");
    for action in translate("lock.conf", values) {
        if let Action::Shell { section: "Lock", key, value } = action {
            if !value.contains('\n') {
                text.push_str(&format!("{key}={value}\n"));
            }
        }
    }
    text
}

/// The login screen runs as another user and cannot read this home, so the lock style is also
/// written to /var/lib/nexiloop/lock-style/<user>.conf (a sticky directory; the shell only
/// trusts a file its user owns). Missing directory or name: nothing is published.
fn publish_lock_style(values: &BTreeMap<String, String>) {
    let dir = PathBuf::from(std::env::var_os("NEXILOOP_LOCK_STYLE_DIR").unwrap_or_else(|| "/var/lib/nexiloop/lock-style".into()));
    let Some(user) = std::env::var("USER").ok().filter(|u| !u.is_empty() && !u.contains('/') && !u.starts_with('.')) else {
        return;
    };
    if !dir.is_dir() {
        return;
    }
    let path = dir.join(format!("{user}.conf"));
    let temporary = dir.join(format!(".{user}.conf.new"));
    // Others can create names here: a new file only, never through a link somebody left.
    use std::io::Write;
    use std::os::unix::fs::OpenOptionsExt;
    let _ = std::fs::remove_file(&temporary);
    let written = std::fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .mode(0o644)
        .open(&temporary)
        .and_then(|mut file| file.write_all(lock_style_text(values).as_bytes()))
        .and_then(|()| std::fs::rename(&temporary, &path));
    if let Err(e) = written {
        let _ = std::fs::remove_file(&temporary);
        eprintln!("settingsd: lock style for the login screen: {e}");
    }
}

fn apply_file(bus: Option<&Connection>, name: &str, last: &mut HashMap<String, BTreeMap<String, String>>) {
    let values = if name.ends_with(".json") { read_json_flat(&cupertino(name)) } else { conf::read_flat(&cupertino(name)) };
    if name == "lock.conf" && last.get(name) != Some(&values) {
        publish_lock_style(&values);
    }
    let previous = last.get(name).cloned().unwrap_or_default();
    // Only what changed since the last read, so a Cutefish-side change is not overwritten by stale values.
    let changed: BTreeMap<String, String> = values.iter().filter(|(k, v)| previous.get(*k) != Some(*v)).map(|(k, v)| (k.clone(), v.clone())).collect();
    if changed.is_empty() {
        return;
    }
    // Magnification needs both of its keys.
    let mut input = changed.clone();
    for pair in [("magnification", "large_size"), ("large_size", "magnification")] {
        if input.contains_key(pair.0) {
            if let Some(v) = values.get(pair.1) {
                input.entry(pair.1.to_string()).or_insert_with(|| v.clone());
            }
        }
    }
    for action in translate(name, &input) {
        match run(bus, &action) {
            Ok(()) => eprintln!("settingsd: {name}: {action:?}"),
            Err(e) => eprintln!("settingsd: {name}: {e}"),
        }
    }
    last.insert(name.to_string(), values);
}

// ---------------------------------------------------------------- org.cupertino.Session1

struct Session {
    bus: Arc<Mutex<Option<Connection>>>,
}

fn cutefish_dark(bus: &Connection) -> Option<bool> {
    let reply = bus.call_method(Some(SERVICES), APPEARANCE_PATH, Some("org.freedesktop.DBus.Properties"), "Get", &(APPEARANCE, "isDarkMode")).ok()?;
    let v: OwnedValue = reply.body().deserialize().ok()?;
    bool::try_from(v).ok()
}

#[interface(name = "org.cupertino.Session1")]
impl Session {
    #[zbus(property)]
    fn appearance(&self) -> String {
        let dark = self.bus.lock().unwrap().as_ref().and_then(cutefish_dark).unwrap_or(false);
        if dark { "dark".into() } else { "light".into() }
    }

    fn set_appearance(&self, name: &str) -> zbus::fdo::Result<()> {
        let action = appearance("setDarkMode", Arg::B(name == "dark"));
        run(self.bus.lock().unwrap().as_ref(), &action).map_err(zbus::fdo::Error::Failed)
    }

    #[zbus(property)]
    fn accessibility(&self) -> HashMap<String, String> {
        conf::read_flat(&cupertino("accessibility.conf")).into_iter().collect()
    }

    /// The server is the only writer of accessibility.conf; the change reaches Cutefish through the watcher.
    fn set_accessibility(&self, key: &str, value: &str) -> zbus::fdo::Result<()> {
        if key.is_empty() || key.contains(['\n', '=']) || value.contains('\n') {
            return Err(zbus::fdo::Error::InvalidArgs("bad key or value".into()));
        }
        let path = cupertino("accessibility.conf");
        let mut all = conf::read_flat(&path);
        all.insert(key.to_string(), value.to_string());
        conf::write_flat(&path, &all).map_err(|e| zbus::fdo::Error::Failed(e.to_string()))
    }

    #[zbus(property)]
    fn mice(&self) -> Vec<(String, String, u32, bool)> {
        mice()
    }
}

/// Pointing devices from /proc/bus/input/devices (name, no stored resolution).
fn mice() -> Vec<(String, String, u32, bool)> {
    let text = std::fs::read_to_string("/proc/bus/input/devices").unwrap_or_default();
    let mut out = Vec::new();
    for block in text.split("\n\n") {
        let name = block.lines().find_map(|l| l.strip_prefix("N: Name=")).map(|n| n.trim_matches('"').to_string());
        let handlers = block.lines().find_map(|l| l.strip_prefix("H: Handlers=")).unwrap_or("");
        if let Some(name) = name {
            if handlers.split_whitespace().any(|h| h.starts_with("mouse")) {
                out.push((crate::conf_key(&name), name, 0, false));
            }
        }
    }
    out
}

fn conf_key(name: &str) -> String {
    name.chars().map(|c| if c.is_ascii_alphanumeric() { c.to_ascii_lowercase() } else { '_' }).collect()
}

// ---------------------------------------------------------------- org.cupertino.NotificationCenter1

struct Centre {
    bus: Arc<Mutex<Option<Connection>>>,
}

#[interface(name = "org.cupertino.NotificationCenter1")]
impl Centre {
    fn set_do_not_disturb(&self, on: bool) -> zbus::fdo::Result<()> {
        let action = Action::Call { dest: "org.cutefish.Notification", path: "/Notification", iface: "org.cutefish.Notification", method: "setDoNotDisturb", arg: Arg::B(on) };
        run(self.bus.lock().unwrap().as_ref(), &action).map_err(zbus::fdo::Error::Failed)
    }

    /// Cutefish has no timed Do Not Disturb; "1h" and friends turn it on (Focus in the island turns it off).
    fn set_do_not_disturb_for(&self, id: &str) -> zbus::fdo::Result<()> {
        self.set_do_not_disturb(!id.is_empty() && id != "off")
    }

    #[zbus(property)]
    fn do_not_disturb(&self) -> bool {
        let bus = self.bus.lock().unwrap();
        bus.as_ref()
            .and_then(|b| b.call_method(Some("org.cutefish.Notification"), "/Notification", Some("org.freedesktop.DBus.Properties"), "Get", &("org.cutefish.Notification", "doNotDisturb")).ok())
            .and_then(|r| r.body().deserialize::<OwnedValue>().ok())
            .and_then(|v| bool::try_from(v).ok())
            .unwrap_or(false)
    }
}

fn mtimes() -> Vec<Option<SystemTime>> {
    WATCHED.iter().map(|n| std::fs::metadata(cupertino(n)).and_then(|m| m.modified()).ok()).collect()
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args.iter().any(|a| a == "--map") {
        for file in WATCHED {
            println!("{file}");
        }
        return;
    }
    let once = args.iter().any(|a| a == "--once");
    let calls = Connection::session().ok();
    let shared = Arc::new(Mutex::new(Connection::session().ok()));
    let mut last = HashMap::new();
    ensure_window_lights(calls.as_ref());
    for name in WATCHED {
        apply_file(calls.as_ref(), name, &mut last);
    }
    if once {
        return;
    }
    let _server = connection::Builder::session()
        .and_then(|b| b.name("org.cupertino.Session1"))
        .and_then(|b| b.serve_at("/org/cupertino/Session1", Session { bus: shared.clone() }))
        .and_then(|b| b.name("org.cupertino.NotificationCenter1"))
        .and_then(|b| b.serve_at("/org/cupertino/NotificationCenter1", Centre { bus: shared.clone() }))
        .and_then(|b| b.name("org.cupertino.Displays1"))
        .and_then(|b| b.serve_at("/org/cupertino/Displays1", displays::Displays))
        .and_then(|b| b.build());
    match &_server {
        Ok(_) => eprintln!("settingsd: serving org.cupertino.Session1, NotificationCenter1 and Displays1"),
        Err(e) => eprintln!("settingsd: could not own the Cupertino names: {e}"),
    }
    let mut seen = mtimes();
    let mut ticks: u32 = 0;
    loop {
        std::thread::sleep(Duration::from_millis(400));
        // The Appearance service may start after us or rewrite gtk.css: look again every 30 s.
        ticks = ticks.wrapping_add(1);
        if ticks % 75 == 0 {
            ensure_window_lights(calls.as_ref());
        }
        let now = mtimes();
        if now != seen {
            for (i, name) in WATCHED.iter().enumerate() {
                if now[i] != seen[i] {
                    apply_file(calls.as_ref(), name, &mut last);
                }
            }
            seen = now;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn map(pairs: &[(&str, &str)]) -> BTreeMap<String, String> {
        pairs.iter().map(|(k, v)| (k.to_string(), v.to_string())).collect()
    }

    // H6 (adapted from the antigravity branch's pane_bridge_tests): every pane settingsd watches
    // turns a typical Cupertino conf into at least one Cutefish action.
    #[test]
    fn every_watched_pane_reaches_cutefish() {
        let fixtures: &[(&str, &[(&str, &str)])] = &[
            ("appearance.conf", &[("mode", "dark"), ("accent", "green"), ("material", "glass")]),
            ("dock.conf", &[("tile_size", "52"), ("position", "bottom"), ("autohide", "off")]),
            ("menubar.conf", &[("show.battery_percentage", "on"), ("logo", "avatar")]),
            ("accessibility.conf", &[("reduce_transparency", "on")]),
            ("lock.conf", &[("ClockStyle", "large")]),
            ("notifications.conf", &[("do_not_disturb", "on")]),
            ("island.conf", &[("enabled", "off"), ("hud", "on")]),
            ("compositor.json", &[("edge_tiling", "on"), ("cursor_size", "24")]),
            ("power.conf", &[("display_sleep_ac", "10")]),
            ("control-panel.conf", &[("controls", "wifi, bluetooth")]),
            ("agents.conf", &[("computer_use", "on")]),
            ("keyboard.conf", &[("repeat_delay", "300"), ("repeat_interval", "30")]),
        ];
        assert_eq!(fixtures.len(), WATCHED.len());
        for (file, pairs) in fixtures {
            assert!(WATCHED.contains(file), "{file} not watched");
            let a = translate(file, &map(pairs));
            assert!(!a.is_empty(), "{file} produced no action");
        }
        let island = translate("island.conf", &map(&[("enabled", "off"), ("hud", "on")]));
        assert!(island.contains(&shell("Island", "Enabled", "false")), "{island:?}");
        assert!(island.contains(&shell("Island", "HUD", "true")), "{island:?}");
    }

    #[test]
    fn keyboard_input_sources_set_the_compositor_layout() {
        let a = translate("keyboard.conf", &map(&[("input_sources", "decoded:/x.json, fr(nodeadkeys), us")]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setLayout", arg: Arg::S(s), .. } if s == "fr-nodeadkeys")), "{a:?}");
        assert_eq!(first_xkb_layout("us, de"), Some("us".into()));
        assert_eq!(first_xkb_layout("fr(, de"), Some("de".into()));
        assert_eq!(first_xkb_layout("a b"), None);
    }

    #[test]
    fn focus_allowed_apps_reach_the_notification_server() {
        let a = translate("notifications.conf", &map(&[("do_not_disturb", "on"), ("focus_allowed", "org.example.Chat, mail ,")]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setFocusAllowed", arg: Arg::L(v), .. } if v == &vec!["org.example.Chat".to_string(), "mail".to_string()])), "{a:?}");
    }

    // J12/B7 (adapted from the nexiloop-debian-cutefish branch's four Cutefish-backend tests).
    #[test]
    fn menu_bar_controls_reach_cutefish_services_conf() {
        let a = translate("menubar.conf", &map(&[("show.wifi", "off"), ("show.sound", "on"), ("show.bluetooth", "off"), ("show.battery", "on")]));
        for (k, v) in [("ShowWiFi", "false"), ("ShowSound", "true"), ("ShowBluetooth", "false"), ("ShowBattery", "true")] {
            assert!(a.iter().any(|x| matches!(x, Action::Cutefish { file: "services.conf", section: "MenuBar", key, value } if *key == k && value == v)), "{k}={v} in {a:?}");
        }
    }

    #[test]
    fn battery_percentage_goes_through_cutefish_menu_bar_service() {
        let a = translate("menubar.conf", &map(&[("show.battery_percentage", "on")]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { dest: "org.cutefish.MenuBar", method: "setBatteryPercentage", arg: Arg::B(true), .. })));
    }

    #[test]
    fn dock_size_position_autohide_and_magnification_reach_cutefish_dock() {
        let a = translate("dock.conf", &map(&[("tile_size", "54"), ("position", "left"), ("autohide", "on"), ("magnification", "on"), ("large_size", "90")]));
        assert!(a.contains(&dock("setIconSize", Arg::I(54))));
        assert!(a.contains(&dock("setDirection", Arg::I(0))));
        assert!(a.contains(&dock("setVisibility", Arg::I(1))));
        assert!(a.contains(&dock("setMagnifiedIconSize", Arg::I(90))));
    }

    #[test]
    fn dark_mode_accent_and_reduce_transparency_use_cutefish_appearance() {
        let a = translate("appearance.conf", &map(&[("mode", "dark"), ("accent", "blue")]));
        assert!(a.contains(&appearance("setDarkMode", Arg::B(true))));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setAccentColor", .. })));
        let r = translate("accessibility.conf", &map(&[("reduce_transparency", "on")]));
        assert!(r.contains(&appearance("setReduceTransparency", Arg::B(true))));
    }

    #[test]
    fn cutefish_action_edits_only_its_key() {
        let dir = std::env::temp_dir().join(format!("nxsd-cf-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(dir.join("cutefish")).unwrap();
        std::fs::write(dir.join("cutefish/services.conf"), "[MenuBar]\nShowWiFi=true\n[Other]\nKeep=1\n").unwrap();
        std::env::set_var("XDG_CONFIG_HOME", &dir);
        run(None, &Action::Cutefish { file: "services.conf", section: "MenuBar", key: "ShowWiFi", value: "false".into() }).unwrap();
        run(None, &Action::Cutefish { file: "services.conf", section: "MenuBar", key: "ShowSound", value: "true".into() }).unwrap();
        std::env::remove_var("XDG_CONFIG_HOME");
        let text = std::fs::read_to_string(dir.join("cutefish/services.conf")).unwrap();
        assert!(text.contains("ShowWiFi=false") && text.contains("ShowSound=true") && text.contains("Keep=1"), "{text}");
    }

    #[test]
    fn window_lights_default_on_and_follow_appearance_conf() {
        assert!(window_lights_unset(""));
        assert!(window_lights_unset("[Appearance]\nDarkMode=false\n[Other]\nColoredWindowControls=false\n"));
        assert!(!window_lights_unset("[Appearance]\nColoredWindowControls=false\n"));
        assert!(!window_lights_unset("[Appearance]\nDarkMode=true\nColoredWindowControls = true\n"));
        let a = translate("appearance.conf", &map(&[("colored_window_controls", "off")]));
        assert!(a.contains(&appearance("setColoredWindowControls", Arg::B(false))));
        let a = translate("appearance.conf", &map(&[("colored_window_controls", "on")]));
        assert!(a.contains(&appearance("setColoredWindowControls", Arg::B(true))));
    }

    #[test]
    fn gtk_css_imports_the_window_lights_after_cutefish() {
        let ours = "@import url(\"file:///usr/share/nexiloop/window-controls/gtk-3.0.css\");";
        assert_eq!(with_window_lights_import("", "gtk-3.0").unwrap(), format!("{ours}\n"));
        let cutefish = "@import url(\"file:///usr/share/cutefish-services/gtk/gtk-3.0.css\");";
        let css = format!("{cutefish}\nlabel {{ color: red; }}\n");
        assert_eq!(
            with_window_lights_import(&css, "gtk-3.0").unwrap(),
            format!("{cutefish}\n{ours}\nlabel {{ color: red; }}\n")
        );
        let done = format!("{cutefish}\n{ours}\n");
        assert_eq!(with_window_lights_import(&done, "gtk-3.0"), None);
        assert!(with_window_lights_import("", "gtk-4.0").unwrap().contains("window-controls/gtk-4.0.css"));
    }

    #[test]
    fn dock_pane_drives_the_cutefish_dock() {
        let a = translate("dock.conf", &map(&[("tile_size", "48"), ("autohide", "on"), ("position", "left"), ("magnification", "on"), ("large_size", "96")]));
        assert!(a.contains(&dock("setIconSize", Arg::I(48))));
        assert!(a.contains(&dock("setVisibility", Arg::I(1))));
        assert!(a.contains(&dock("setDirection", Arg::I(0))));
        assert!(a.contains(&dock("setMagnifiedIconSize", Arg::I(96))));
    }

    #[test]
    fn appearance_pane_drives_cutefish_and_shell_conf() {
        let g = translate("appearance.conf", &map(&[("glass_rim", "0.4"), ("glass_vibrancy", "3"), ("glass_specular", "x")]));
        assert!(g.contains(&shell("Appearance", "Rim", "0.40")));
        assert!(g.contains(&shell("Appearance", "Vibrancy", "1.00")));
        assert!(!g.iter().any(|a| *a == shell("Appearance", "Specular", "x")));
        assert!(translate("appearance.conf", &map(&[("screen_corners", "on")])).contains(&shell("Appearance", "ScreenCorners", "true")));
        let l = translate("menubar.conf", &map(&[("logo", "avatar")]));
        assert!(l.contains(&shell("MenuBar", "Logo", "avatar")));
        assert!(translate("menubar.conf", &map(&[("logo", "picture")])).is_empty());
        let a = translate("appearance.conf", &map(&[("accent", "purple"), ("material", "acrylic"), ("glass_level", "0.5"), ("notch_material", "glass")]));
        assert!(a.contains(&appearance("setAccentColor", Arg::I(3))));
        assert!(a.contains(&shell("Appearance", "Material", "acrylic")));
        assert!(a.contains(&shell("Appearance", "GlassLevel", "0.50")));
        assert!(a.contains(&shell("Island", "NotchMaterial", "glass")));
        let g = translate("agents.conf", &BTreeMap::from([("computer_use".to_string(), "off".to_string()), ("show_activity".to_string(), "on".to_string())]));
        assert!(g.contains(&shell("Agents", "ComputerUse", "false")));
        assert!(g.contains(&shell("Agents", "ShowActivity", "true")));
        let d = translate("dock.conf", &BTreeMap::from([("stage_manager".to_string(), "on".to_string())]));
        assert!(d.contains(&shell("WindowManager", "StageManager", "true")));
    }

    #[test]
    fn reduce_transparency_makes_materials_normal() {
        let a = translate("accessibility.conf", &map(&[("reduce_transparency", "on")]));
        assert!(a.contains(&appearance("setReduceTransparency", Arg::B(true))));
        assert!(a.contains(&shell("Appearance", "Material", "normal")));
    }

    #[test]
    fn compositor_json_drives_glass_snap_and_wallpaper() {
        let a = translate("compositor.json", &map(&[("material_density", "0.5"), ("edge_tiling", "true"), ("wallpaper", "/usr/share/backgrounds/cutefishos/nexiloop-sunset-street.jpg")]));
        assert!(a.contains(&shell("Appearance", "GlassLevel", "0.50")));
        assert!(a.contains(&shell("WM", "DragToSnap", "true")));
        assert!(a.contains(&appearance("setWallpaper", Arg::S("/usr/share/backgrounds/cutefishos/nexiloop-sunset-street.jpg".into()))));
    }

    #[test]
    fn power_minutes_become_cutefish_seconds() {
        let a = translate("power.conf", &map(&[("display_sleep_ac", "10"), ("display_sleep_battery", "never")]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setACScreenOff", arg: Arg::I(600), .. })));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setBatteryScreenOff", arg: Arg::I(-1), .. })));
    }

    #[test]
    fn keyboard_repeat_drives_cutefish_keyboard() {
        let k = |m: &str, a: Arg| Action::Call { dest: "org.cutefish.Keyboard1", path: "/org/cutefish/Keyboard1", iface: "org.cutefish.Keyboard1", method: Box::leak(m.to_string().into_boxed_str()), arg: a };
        let a = translate("keyboard.conf", &map(&[("repeat_delay", "250"), ("repeat_interval", "30")]));
        assert_eq!(a, vec![k("setRepeatEnabled", Arg::B(true)), k("setRepeatDelay", Arg::I(250)), k("setRepeatInterval", Arg::I(30))]);
        let off = translate("keyboard.conf", &map(&[("repeat_delay", "0"), ("repeat_interval", "83")]));
        assert_eq!(off, vec![k("setRepeatEnabled", Arg::B(false)), k("setRepeatInterval", Arg::I(83))]);
        let lay = translate("keyboard.conf", &map(&[("layouts", "us, gb, de(nodeadkeys)")]));
        assert_eq!(lay, vec![k("setLayouts", Arg::S("us,gb,de(nodeadkeys)".into()))]);
        assert!(translate("keyboard.conf", &map(&[("layouts", ";rm -rf /")])).is_empty());
    }

    #[test]
    fn frosted_notch_material_is_forwarded_unchanged() {
        let actions = translate("island.conf", &map(&[("Material", "frosted")]));
        assert!(matches!(actions.as_slice(), [Action::Shell { section: "Island", key: "Material", value }] if value == "frosted"));
    }

    #[test]
    fn notch_pane_keys_land_in_island_section() {
        let a = translate("island.conf", &map(&[("Enabled", "on"), ("IdleShape", "dot"), ("Material", "glass"), ("GlassTone", "light"),
            ("OpenOn", "hover"), ("ExpandOnDrag", "off"), ("HideInFullscreen", "on"), ("Sounds", "off"), ("HUD", "on"),
            ("Dashboard", "media, calendar ,weather"), ("Catalog", "media,calendar"), ("LyricsOnline", "off"),
            ("Pomodoro.Focus", "30"), ("Pomodoro.Break", "10"), ("Pomodoro.AutoBreak", "off"), ("Pomodoro.Sound", "on"),
            ("Shelf.Tracked", "~/Downloads"), ("Shelf.Pinned", ""), ("AI.Providers", "claude,grok"), ("AI.Refresh", "5"),
            ("NotchRect", "860,0,200,32")]));
        for (k, v) in [("Enabled", "true"), ("IdleShape", "dot"), ("Material", "glass"), ("GlassTone", "light"), ("OpenOn", "hover"),
            ("ExpandOnDrag", "false"), ("HideInFullscreen", "true"), ("Sounds", "false"), ("HUD", "true"),
            ("Dashboard", "media,calendar,weather"), ("Catalog", "media,calendar"), ("LyricsOnline", "false"),
            ("Pomodoro.Focus", "30"), ("Pomodoro.Break", "10"), ("Pomodoro.AutoBreak", "false"), ("Pomodoro.Sound", "true"),
            ("ShelfTracked", "~/Downloads"), ("ShelfPinned", ""), ("AIProviders", "claude,grok"), ("AIRefreshMinutes", "5"),
            ("NotchRect", "860,0,200,32")] {
            assert!(a.iter().any(|x| matches!(x, Action::Shell { section: "Island", key, value } if *key == k && value == v)), "{k}={v} in {a:?}");
        }
        let t = translate("island.conf", &map(&[("Accent", "teal"), ("Tint", "midnight"), ("Glow", "on"), ("Corners", "soft"),
            ("Icons", "linear"), ("IdleSize", "large"), ("WidgetColors", "mono")]));
        for (k, v) in [("Accent", "teal"), ("Tint", "midnight"), ("Glow", "true"), ("Corners", "soft"), ("Icons", "linear"),
            ("IdleSize", "large"), ("WidgetColors", "mono")] {
            assert!(t.iter().any(|x| matches!(x, Action::Shell { section: "Island", key, value } if *key == k && value == v)), "{k}={v} in {t:?}");
        }
        assert!(translate("island.conf", &map(&[("Accent", "#zzz"), ("Corners", "round")])).is_empty());
        assert!(translate("island.conf", &map(&[("IdleShape", "star"), ("Pomodoro.Focus", "999"), ("NotchRect", "a,b")])).is_empty());
    }

    #[test]
    fn lock_pane_keys_land_in_lock_section() {
        let a = translate("lock.conf", &map(&[("Layout", "glance"), ("MediaLayout", "lyrics"), ("Depth", "off"), ("MotionArt", "on"),
            ("ClockStyle", "large"), ("Wallpaper", "/usr/share/backgrounds/x.jpg"), ("ShowLyricsLocked", "off"),
            ("ShowQueueLocked", "on"), ("ShowControlsLocked", "on")]));
        assert!(a.contains(&shell("Lock", "Layout", "glance")));
        assert!(a.contains(&shell("Lock", "MediaLayout", "lyrics")));
        assert!(a.contains(&shell("Lock", "Depth", "false")));
        assert!(a.contains(&shell("Lock", "MotionArt", "true")));
        assert!(a.contains(&shell("Lock", "ClockStyle", "large")));
        assert!(a.contains(&shell("Lock", "Wallpaper", "/usr/share/backgrounds/x.jpg")));
        assert!(a.contains(&shell("Lock", "ShowLyricsLocked", "false")));
        assert!(translate("lock.conf", &map(&[("layout", "depth")])).contains(&shell("Lock", "Layout", "depth")));
        // What the login screen is given: the accepted values only.
        assert_eq!(lock_style_text(&map(&[("Layout", "card"), ("ClockStyle", "large"), ("MediaLayout", "nonsense")])), "[Lock]\nLayout=card\nClockStyle=large\n");
        assert!(translate("lock.conf", &map(&[("MediaLayout", "spin"), ("Wallpaper", "relative.jpg")])).is_empty());
    }

    #[test]
    fn weather_place_and_big_clock() {
        let a = translate("island.conf", &map(&[("WeatherPlace", "Sydney")]));
        assert!(a.contains(&Action::Weather { place: "Sydney".into(), latitude: -33.87, longitude: 151.21 }), "{a:?}");
        assert!(translate("island.conf", &map(&[("WeatherPlace", "Atlantis")])).iter().all(|x| !matches!(x, Action::Weather { .. })));
        let d = translate("dock.conf", &map(&[("BigClock", "on")]));
        assert!(d.contains(&shell("Desktop", "BigClock", "true")), "{d:?}");
    }

    #[test]
    fn dock_layout_and_taskbar_keys() {
        let a = translate("dock.conf", &map(&[("Layout", "taskbar"), ("TaskbarAlign", "left"), ("TaskbarWidgets", "weather, media"),
            ("TaskbarStocks", "MSFT,AAPL"), ("TaskbarTray", "on"), ("TaskbarClock", "off")]));
        assert!(a.contains(&shell("Dock", "Layout", "taskbar")));
        assert!(a.contains(&shell("Dock", "TaskbarAlign", "left")));
        assert!(a.contains(&shell("Dock", "TaskbarWidgets", "weather,media")));
        assert!(a.contains(&shell("Dock", "TaskbarStocks", "MSFT,AAPL")));
        assert!(a.contains(&shell("Dock", "TaskbarTray", "true")));
        assert!(a.contains(&shell("Dock", "TaskbarClock", "false")));
    }

    #[test]
    fn unknown_values_are_ignored() {
        assert!(translate("dock.conf", &map(&[("position", "top")])).is_empty());
        assert!(translate("appearance.conf", &map(&[("material", "chrome")])).is_empty());
    }
}
