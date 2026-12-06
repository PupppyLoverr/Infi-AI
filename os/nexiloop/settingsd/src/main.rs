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
/// Cutefish's own shell settings, which the compositor's menu bar and dock read (preferencesFile("shell")).
fn cutefish_shell_conf() -> PathBuf {
    config_home().join("cutefish/shell.conf")
}

/// One call into a Cutefish service.
#[derive(Debug, Clone, PartialEq)]
pub enum Action {
    Call { dest: &'static str, path: &'static str, iface: &'static str, method: &'static str, arg: Arg },
    Shell { section: &'static str, key: &'static str, value: String },
    /// A key in Cutefish's own ~/.config/cutefish/shell.conf (B7/J12: Cutefish stays the source of truth).
    Cutefish { section: &'static str, key: &'static str, value: String },
    /// The weather widget's place: ~/.config/nexiloop/weather.conf, then a fetch (nexiloop-weather.service).
    Weather { place: String, latitude: f64, longitude: f64 },
}

#[derive(Debug, Clone, PartialEq)]
pub enum Arg {
    B(bool),
    I(i32),
    D(f64),
    S(String),
    /// setFocusFilter(criticalDuringFocus, allowed application ids)
    Focus(bool, Vec<String>),
    /// setApplicationMode(application id, 0 banners | 1 Centre only | 2 off)
    Mode(String, i32),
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
const LOCK_LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance", "lyrics", "playing-next", "full-art"];
/// island.conf keys with a fixed set of values, kept under the same name.
const ISLAND_CHOICES: &[(&str, &[&str])] = &[
    ("IdleShape", &["auto", "squircle", "dot", "hardware", "hidden"]),
    ("Material", &["black", "glass", "acrylic"]),
    ("GlassTone", &["auto", "light", "dark"]),
    ("OpenOn", &["hover", "click"]),
    // The notch's look (Settings > Notch > Appearance).
    ("Theme", &["material", "midnight", "graphite", "light", "accent", "glass", "auto"]),
    ("Accent", &["blue", "purple", "pink", "red", "orange", "yellow", "green", "teal", "graphite", "wallpaper"]),
    ("Roundness", &["square", "soft", "round", "full"]),
    ("Size", &["compact", "regular", "large"]),
    ("AnimationSpeed", &["slow", "normal", "fast", "off"]),
    ("TabLabels", &["hover", "always", "never"]),
];
/// island.conf switches and the shell.conf name each lands under.
const ISLAND_SWITCHES: &[(&str, &str)] = &[
    ("Enabled", "Enabled"), ("ExpandOnDrag", "ExpandOnDrag"), ("HideInFullscreen", "HideInFullscreen"),
    ("Sounds", "Sounds"), ("Haptics", "Haptics"), ("HUD", "HUD"), ("LyricsOnline", "LyricsOnline"),
    ("Pomodoro.AutoBreak", "Pomodoro.AutoBreak"), ("Pomodoro.Sound", "Pomodoro.Sound"),
    ("ShowTabs", "ShowTabs"), ("MirrorFlip", "MirrorFlip"),
];
/// island.conf numbers: key, shell.conf name, range.
const ISLAND_NUMBERS: &[(&str, &str, f64, f64)] = &[
    ("Pomodoro.Focus", "Pomodoro.Focus", 1.0, 180.0),
    ("Pomodoro.Break", "Pomodoro.Break", 1.0, 60.0),
    ("AI.Refresh", "AIRefreshMinutes", 1.0, 120.0),
];
/// island.conf comma lists.
const ISLAND_LISTS: &[(&str, &str)] = &[
    ("Dashboard", "Dashboard"), ("Catalog", "Catalog"), ("Shelf.Tracked", "ShelfTracked"),
    ("Shelf.Pinned", "ShelfPinned"), ("AI.Providers", "AIProviders"), ("WorldClocks", "WorldClocks"),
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
            // nexiloop's Appearance detail (Control Center / Settings): materials and the notch.
            if let Some(m) = get("material").filter(|m| ["normal", "acrylic", "glass"].contains(m)) {
                out.push(shell("Appearance", "Material", m));
            }
            if let Some(level) = get("glass_level").and_then(|v| v.parse::<f64>().ok()) {
                out.push(shell("Appearance", "GlassLevel", format!("{:.2}", level.clamp(0.0, 1.0))));
                out.push(dock("setGlassTint", Arg::D(level.clamp(0.0, 1.0))));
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
            // Desktop & Dock > Dock layout (W01): the macOS dock or the Windows 12 style taskbar.
            if let Some(l) = get("Layout").filter(|l| ["macos", "taskbar"].contains(l)) {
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
            // Desktop & Dock > Big clock on the desktop (W09).
            if let Some(v) = on("BigClock") {
                out.push(shell("Desktop", "BigClock", v.to_string()));
            }
            // Desktop & Dock > Rounded screen corners (the compositor's ScreenCorners, off by default).
            if let Some(v) = on("ScreenCorners") {
                out.push(shell("Appearance", "ScreenCorners", v.to_string()));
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
            // The menu bar's status items are read from Cutefish's shell.conf under these names.
            for (key, cutefish) in [("show.wifi", "ShowWiFi"), ("show.battery", "ShowBattery"), ("show.sound", "ShowSound"), ("show.bluetooth", "ShowBluetooth")] {
                if let Some(v) = on(key) {
                    out.push(Action::Cutefish { section: "MenuBar", key: cutefish, value: v.to_string() });
                }
            }
            // The nL menu's mark or the user's picture (J8: [MenuBar] Logo).
            if let Some(v) = on("logo.avatar") {
                out.push(shell("MenuBar", "Logo", if v { "avatar" } else { "nexiloop" }));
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
            for key in ["Depth", "MotionArt", "ShowLyricsLocked", "ShowQueueLocked", "ShowControlsLocked"] {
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
            for (key, target) in ISLAND_SWITCHES {
                if let Some(v) = on(key) {
                    out.push(shell("Island", target, v.to_string()));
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
            const NOTIFICATION: &str = "org.cutefish.Notification";
            let call = |method, arg| Action::Call { dest: NOTIFICATION, path: "/Notification", iface: NOTIFICATION, method, arg };
            if let Some(dnd) = on("do_not_disturb") {
                out.push(call("setDoNotDisturb", Arg::B(dnd)));
            }
            // The Focus filter (P5): what still shows a banner while Focus is on. apply_file hands
            // over every Focus key when any of them changed, so the list here is complete.
            if values.keys().any(|k| is_focus_key(k)) {
                let critical = on("critical_during_dnd").unwrap_or(true);
                let allowed: Vec<String> = values
                    .iter()
                    .filter_map(|(k, v)| {
                        let id = k.strip_prefix("app.")?.strip_suffix(".during_focus")?;
                        (conf::switch(v) == Some(true) && valid_app_id(id)).then(|| id.to_string())
                    })
                    .collect();
                out.push(call("setFocusFilter", Arg::Focus(critical, allowed)));
            }
            // Per application: Allow off is "off", alert style None is "Notification Centre only".
            let mut apps: BTreeMap<&str, i32> = BTreeMap::new();
            for k in values.keys() {
                let Some((id, field)) = k.strip_prefix("app.").and_then(|r| r.rsplit_once('.')) else { continue };
                if !valid_app_id(id) || !(field == "allow" || field == "alert_style") {
                    continue;
                }
                let allow = values.get(&format!("app.{id}.allow")).and_then(|v| conf::switch(v)).unwrap_or(true);
                let quiet = values.get(&format!("app.{id}.alert_style")).map(|s| s.trim() == "none").unwrap_or(false);
                apps.insert(id, if !allow { 2 } else if quiet { 1 } else { 0 });
            }
            for (id, mode) in apps {
                out.push(call("setApplicationMode", Arg::Mode(id.to_string(), mode)));
            }
        }
        "compositor.json" => {
            if let Some(d) = get("material_density").and_then(|v| v.parse::<f64>().ok()) {
                let level = d.clamp(0.0, 1.0);
                out.push(shell("Appearance", "GlassLevel", format!("{level:.2}")));
                out.push(dock("setGlassTint", Arg::D(level)));
            }
            // nexiloop Liquid Glass dials (J8): Settings > Appearance > Materials.
            for (key, name) in [("glass_rim", "Rim"), ("glass_vibrancy", "Vibrancy"), ("glass_specular", "Specular")] {
                if let Some(v) = get(key).and_then(|v| v.parse::<f64>().ok()) {
                    out.push(shell("Appearance", name, format!("{:.2}", v.clamp(0.0, 1.0))));
                }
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
            // Input sources: the first system layout becomes the keyboard's layout ("fr(nodeadkeys)" is
            // the compositor's "fr-nodeadkeys"). Decoded (.json) layouts stay Cupertino's own.
            if let Some(first) = get("input_sources").and_then(first_xkb_source) {
                out.push(k("setLayout", Arg::S(first)));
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
        "island.conf" => {
            for (key, ini) in [("enabled", "Enabled"), ("hud", "HUD")] {
                if let Some(v) = on(key) {
                    out.push(shell("Island", ini, v.to_string()));
                }
            }
        }
        _ => {}
    }
    out
}

/// The first xkb layout of a Cupertino `input_sources` list, as the compositor names it: "layout" or
/// "layout-variant". Commas inside a variant's parentheses do not split; `decoded:` entries are skipped.
fn first_xkb_source(list: &str) -> Option<String> {
    let mut depth = 0usize;
    let mut start = 0usize;
    let mut parts = Vec::new();
    for (i, c) in list.char_indices() {
        match c {
            '(' => depth += 1,
            ')' => depth = depth.saturating_sub(1),
            ',' if depth == 0 => {
                parts.push(&list[start..i]);
                start = i + 1;
            }
            _ => {}
        }
    }
    parts.push(&list[start..]);
    parts.into_iter().map(str::trim).filter(|p| !p.is_empty() && !p.starts_with("decoded:")).find_map(|p| {
        let (layout, variant) = match p.split_once('(') {
            Some((l, v)) => (l.trim(), v.trim_end_matches(')').trim()),
            None => (p, ""),
        };
        let ok = |t: &str| !t.is_empty() && t.chars().all(|c| c.is_ascii_alphanumeric() || c == '_');
        if !ok(layout) || !(variant.is_empty() || ok(variant)) {
            return None;
        }
        Some(if variant.is_empty() { layout.to_string() } else { format!("{layout}-{variant}") })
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

fn run(bus: Option<&Connection>, action: &Action) -> Result<(), String> {
    match action {
        Action::Shell { section, key, value } => conf::ini_set(&shell_conf(), section, key, value).map(|_| ()).map_err(|e| e.to_string()),
        Action::Cutefish { section, key, value } => {
            conf::ini_set(&cutefish_shell_conf(), section, key, value).map(|_| ()).map_err(|e| e.to_string())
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
                Arg::Focus(critical, allowed) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(*critical, allowed)),
                Arg::Mode(id, mode) => bus.call_method(Some(*dest), *path, Some(*iface), *method, &(id.as_str(), *mode)),
            };
            r.map(|_| ()).map_err(|e| format!("{dest} {method}: {e}"))
        }
    }
}

/// `critical_during_dnd` and `app.<id>.during_focus`: the keys of the Focus filter.
fn is_focus_key(key: &str) -> bool {
    key == "critical_during_dnd" || (key.starts_with("app.") && key.ends_with(".during_focus"))
}

/// An application id notifications.conf can name (cupertino-defaults' `valid_app_id`).
fn valid_app_id(id: &str) -> bool {
    !id.is_empty() && id.len() <= 255 && id.trim() == id && !id.ends_with('.') && !id.chars().any(|c| c.is_control() || c == '=' || c == '#')
}

fn apply_file(bus: Option<&Connection>, name: &str, last: &mut HashMap<String, BTreeMap<String, String>>) {
    let values = if name.ends_with(".json") { read_json_flat(&cupertino(name)) } else { conf::read_flat(&cupertino(name)) };
    let previous = last.get(name).cloned().unwrap_or_default();
    // Only what changed since the last read, so a Cutefish-side change is not overwritten by stale values.
    let changed: BTreeMap<String, String> = values.iter().filter(|(k, v)| previous.get(*k) != Some(*v)).map(|(k, v)| (k.clone(), v.clone())).collect();
    if changed.is_empty() {
        return;
    }
    // Magnification needs both of its keys.
    let mut input = changed.clone();
    // The Focus filter is set whole: every Focus key when one of them changed or went away; an
    // application's mode needs both its Allow and alert-style keys.
    if name == "notifications.conf" {
        let focus = |m: &BTreeMap<String, String>| m.iter().filter(|(k, _)| is_focus_key(k)).map(|(k, v)| (k.clone(), v.clone())).collect::<BTreeMap<_, _>>();
        if focus(&values) != focus(&previous) {
            input.extend(focus(&values));
            input.entry("critical_during_dnd".to_string()).or_insert_with(|| values.get("critical_during_dnd").cloned().unwrap_or_else(|| "on".into()));
        }
        for (k, _) in changed.iter() {
            if let Some((id, field)) = k.strip_prefix("app.").and_then(|r| r.rsplit_once('.')) {
                if field == "allow" || field == "alert_style" {
                    for other in ["allow", "alert_style"] {
                        let key = format!("app.{id}.{other}");
                        if let Some(v) = values.get(&key) {
                            input.entry(key).or_insert_with(|| v.clone());
                        }
                    }
                }
            }
        }
        // An Allow or alert style taken away returns the application to banners.
        for (k, _) in previous.iter().filter(|(k, _)| !values.contains_key(*k)) {
            if let Some((id, field)) = k.strip_prefix("app.").and_then(|r| r.rsplit_once('.')) {
                if field == "allow" || field == "alert_style" {
                    input.entry(format!("app.{id}.allow")).or_insert_with(|| values.get(&format!("app.{id}.allow")).cloned().unwrap_or_else(|| "on".into()));
                }
            }
        }
    }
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
    loop {
        std::thread::sleep(Duration::from_millis(400));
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

    #[test]
    fn glass_dials_and_menu_logo_land_in_shell_conf() {
        let a = translate("compositor.json", &map(&[("glass_rim", "0.25"), ("glass_vibrancy", "1"), ("glass_specular", "3")]));
        assert!(a.contains(&shell("Appearance", "Rim", "0.25")));
        assert!(a.contains(&shell("Appearance", "Vibrancy", "1.00")));
        assert!(a.contains(&shell("Appearance", "Specular", "1.00")));
        let a = translate("menubar.conf", &map(&[("logo.avatar", "on")]));
        assert!(a.contains(&shell("MenuBar", "Logo", "avatar")));
        let a = translate("menubar.conf", &map(&[("logo.avatar", "off")]));
        assert!(a.contains(&shell("MenuBar", "Logo", "nexiloop")));
    }

    #[test]
    fn menu_bar_items_land_in_cutefish_shell_conf() {
        let a = translate("menubar.conf", &map(&[("show.wifi", "off"), ("show.sound", "on"), ("show.bluetooth", "on"), ("show.battery", "off")]));
        for (k, v) in [("ShowWiFi", "false"), ("ShowSound", "true"), ("ShowBluetooth", "true"), ("ShowBattery", "false")] {
            assert!(a.iter().any(|x| matches!(x, Action::Cutefish { section: "MenuBar", key, value } if *key == k && value == v)), "{k}={v} in {a:?}");
        }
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
        assert!(translate("lock.conf", &map(&[("MediaLayout", "spin"), ("Wallpaper", "relative.jpg")])).is_empty());
    }

    #[test]
    fn weather_place_and_big_clock() {
        let a = translate("island.conf", &map(&[("WeatherPlace", "Sydney")]));
        assert!(a.contains(&Action::Weather { place: "Sydney".into(), latitude: -33.87, longitude: 151.21 }), "{a:?}");
        assert!(translate("island.conf", &map(&[("WeatherPlace", "Atlantis")])).iter().all(|x| !matches!(x, Action::Weather { .. })));
        let d = translate("dock.conf", &map(&[("BigClock", "on")]));
        assert!(d.contains(&shell("Desktop", "BigClock", "true")), "{d:?}");
        let c = translate("dock.conf", &map(&[("ScreenCorners", "off")]));
        assert!(c.contains(&shell("Appearance", "ScreenCorners", "false")), "{c:?}");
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

    /// Adapted from H's pane_bridge_tests: every file Cupertino Settings writes drives something, and a
    /// second pass over unchanged files does nothing.
    #[test]
    fn notifications_conf_sets_the_focus_filter_and_application_modes() {
        let a = translate("notifications.conf", &map(&[
            ("critical_during_dnd", "off"),
            ("app.org.example.Mail.during_focus", "on"),
            ("app.chat.during_focus", "off"),
            ("app.bad=id.during_focus", "on"),
            ("app.chat.allow", "off"),
            ("app.org.example.News.alert_style", "none"),
            ("app.org.example.Mail.alert_style", "banners"),
        ]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setFocusFilter", arg: Arg::Focus(false, l), .. } if l == &vec!["org.example.Mail".to_string()])), "{a:?}");
        let mode = |id: &str, m: i32| a.iter().any(|x| matches!(x, Action::Call { method: "setApplicationMode", arg: Arg::Mode(i, n), .. } if i == id && *n == m));
        assert!(mode("chat", 2) && mode("org.example.News", 1) && mode("org.example.Mail", 0), "{a:?}");
        // Nothing about Focus or applications: no Focus call.
        let b = translate("notifications.conf", &map(&[("do_not_disturb", "on")]));
        assert_eq!(b.len(), 1, "{b:?}");
    }

    #[test]
    fn every_settings_file_reaches_the_desktop() {
        let fixtures: &[(&str, &[(&str, &str)])] = &[
            ("appearance.conf", &[("accent", "green"), ("mode", "dark"), ("material", "glass"), ("font", "Inter")]),
            ("dock.conf", &[("tile_size", "52"), ("autohide", "off"), ("position", "bottom"), ("ScreenCorners", "on")]),
            ("menubar.conf", &[("show.wifi", "on"), ("clock.show_seconds", "off")]),
            ("accessibility.conf", &[("reduce_transparency", "on")]),
            ("lock.conf", &[("layout", "editorial")]),
            ("island.conf", &[("WeatherPlace", "Sydney")]),
            ("notifications.conf", &[("do_not_disturb", "on")]),
            ("compositor.json", &[("material_density", "0.5"), ("edge_tiling", "on")]),
            ("keyboard.conf", &[("repeat_delay", "300"), ("repeat_interval", "30")]),
            ("power.conf", &[("display_sleep_ac", "600")]),
            ("control-panel.conf", &[("controls", "wifi, bluetooth, focus")]),
            ("agents.conf", &[("computer_use", "on"), ("show_activity", "on")]),
        ];
        for (file, pairs) in fixtures {
            assert!(!translate(file, &map(pairs)).is_empty(), "{file} drives nothing");
        }
        assert!(translate("unknown.conf", &map(&[("x", "1")])).is_empty());
    }

    #[test]
    fn an_unchanged_file_is_not_applied_twice() {
        let dir = std::env::temp_dir().join(format!("nexiloop-settingsd-bridge-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(dir.join("cupertino")).unwrap();
        std::env::set_var("XDG_CONFIG_HOME", &dir);
        std::fs::write(dir.join("cupertino/agents.conf"), "computer_use = on\nshow_activity = off\n").unwrap();
        let mut last = HashMap::new();
        apply_file(None, "agents.conf", &mut last);
        let shell = dir.join("nexiloop/shell.conf");
        let first = std::fs::read_to_string(&shell).unwrap();
        assert!(first.contains("ComputerUse=true") || first.contains("ComputerUse = true"), "{first}");
        // A change made on the desktop's side survives a pass in which Settings changed nothing.
        std::fs::write(&shell, first.replace("ShowActivity=false", "ShowActivity=true")).unwrap();
        apply_file(None, "agents.conf", &mut last);
        assert!(std::fs::read_to_string(&shell).unwrap().contains("ShowActivity=true"));
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn keyboard_input_sources_set_the_compositor_layout() {
        let k = |a: &Action| matches!(a, Action::Call { method: "setLayout", .. });
        let a = translate("keyboard.conf", &map(&[("input_sources", "fr(nodeadkeys), us")]));
        assert!(a.iter().any(|x| k(x) && matches!(x, Action::Call { arg: Arg::S(s), .. } if s == "fr-nodeadkeys")), "{a:?}");
        let a = translate("keyboard.conf", &map(&[("input_sources", "decoded:~/layouts/ABC.json, de")]));
        assert!(a.iter().any(|x| matches!(x, Action::Call { method: "setLayout", arg: Arg::S(s), .. } if s == "de")), "{a:?}");
        assert_eq!(first_xkb_source("us"), Some("us".into()));
        assert_eq!(first_xkb_source("gb(extd,x)"), None);
        assert_eq!(first_xkb_source("decoded:a.json"), None);
        assert!(!translate("keyboard.conf", &map(&[("input_sources", "; rm -rf")])).iter().any(k));
    }
}
