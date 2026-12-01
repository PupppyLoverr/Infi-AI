//! `nexiloop-settingsd`: bridges Cupertino Settings (`~/.config/cupertino/*.conf`
//! and `org.cupertino.Session1`) onto Cutefish's native configuration files
//! (`~/.config/cutefish/shell.conf`, `~/.config/cutefish/services.conf`) and
//! `~/.config/nexiloop/look.json` (plus `~/.config/solyra/look.json` mirror).
//!
//! Covers all 16 core Settings panes + Mac Apps, Windows Apps, and Default Apps:
//!  1. Appearance      2. Desktop & Dock   3. Control Center   4. Menu Bar
//!  5. Wallpaper       6. Displays         7. Wi-Fi            8. Bluetooth
//!  9. Sound          10. Battery         11. Accessibility   12. Lock Screen
//! 13. Notifications  14. Focus           15. Keyboard        16. General
//! 17. Mac Apps       18. Windows Apps    19. Default Apps

use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, HashMap};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub const ALL_PANES: &[&str] = &[
    "appearance",
    "desktop-dock",
    "control-center",
    "menu-bar",
    "wallpaper",
    "displays",
    "wifi",
    "bluetooth",
    "sound",
    "battery",
    "accessibility",
    "lock-screen",
    "notifications",
    "focus",
    "keyboard",
    "general",
    "mac-apps",
    "windows-apps",
    "default-apps",
];

#[derive(Debug, Clone)]
pub struct BridgePaths {
    pub config_root: PathBuf,
}

impl BridgePaths {
    pub fn from_env() -> Self {
        let root = std::env::var_os("XDG_CONFIG_HOME")
            .map(PathBuf::from)
            .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
            .unwrap_or_else(|| PathBuf::from("/tmp"));
        Self { config_root: root }
    }

    pub fn new(config_root: impl Into<PathBuf>) -> Self {
        Self {
            config_root: config_root.into(),
        }
    }

    pub fn cupertino_file(&self, name: &str) -> PathBuf {
        self.config_root.join("cupertino").join(name)
    }

    pub fn cutefish_shell_conf(&self) -> PathBuf {
        self.config_root.join("cutefish").join("shell.conf")
    }

    pub fn cutefish_services_conf(&self) -> PathBuf {
        self.config_root.join("cutefish").join("services.conf")
    }

    pub fn nexiloop_look_json(&self) -> PathBuf {
        self.config_root.join("nexiloop").join("look.json")
    }

    pub fn solyra_look_json(&self) -> PathBuf {
        self.config_root.join("solyra").join("look.json")
    }

    pub fn default_apps_json(&self) -> PathBuf {
        self.config_root.join("nexiloop").join("default-apps.json")
    }
}

pub fn read_kv(path: &Path) -> HashMap<String, String> {
    let mut out = HashMap::new();
    let Ok(text) = fs::read_to_string(path) else {
        return out;
    };
    let mut section = String::new();
    for raw in text.lines() {
        let line = raw.split('#').next().unwrap_or("").trim();
        if line.is_empty() {
            continue;
        }
        if line.starts_with('[') && line.ends_with(']') {
            section = line[1..line.len() - 1].trim().to_string();
            continue;
        }
        if let Some((k, v)) = line.split_once('=') {
            let key = k.trim();
            let val = v.trim().to_string();
            out.insert(key.to_string(), val.clone());
            if !section.is_empty() {
                out.insert(format!("{section}/{key}"), val);
            }
        }
    }
    out
}

pub fn atomic_write(path: &Path, bytes: &[u8]) -> io::Result<()> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let tmp = path.with_extension("tmp-settingsd");
    fs::write(&tmp, bytes)?;
    fs::rename(&tmp, path)
}

/// Read an INI file (`[Section]` + `Key=Value`) into an ordered map so Cutefish's
/// `base::Settings` reads exact sections cleanly without losing unmanaged keys.
pub fn read_ini(path: &Path) -> BTreeMap<String, BTreeMap<String, String>> {
    let mut sections: BTreeMap<String, BTreeMap<String, String>> = BTreeMap::new();
    let Ok(text) = fs::read_to_string(path) else {
        return sections;
    };
    let mut cur = "General".to_string();
    for raw in text.lines() {
        let line = raw.trim();
        if line.is_empty() || line.starts_with('#') || line.starts_with(';') {
            continue;
        }
        if line.starts_with('[') && line.ends_with(']') {
            cur = line[1..line.len() - 1].trim().to_string();
            sections.entry(cur.clone()).or_default();
        } else if let Some((k, v)) = line.split_once('=') {
            sections
                .entry(cur.clone())
                .or_default()
                .insert(k.trim().to_string(), v.trim().to_string());
        }
    }
    sections
}

pub fn write_ini(path: &Path, sections: &BTreeMap<String, BTreeMap<String, String>>) -> io::Result<()> {
    let mut out = String::new();
    for (sec, kv) in sections {
        if kv.is_empty() {
            continue;
        }
        out.push_str(&format!("[{sec}]\n"));
        for (k, v) in kv {
            out.push_str(&format!("{k}={v}\n"));
        }
        out.push('\n');
    }
    atomic_write(path, out.as_bytes())
}

fn parse_bool(v: Option<&String>) -> Option<bool> {
    match v.map(|s| s.trim().to_ascii_lowercase()).as_deref() {
        Some("true" | "on" | "yes" | "1") => Some(true),
        Some("false" | "off" | "no" | "0") => Some(false),
        _ => None,
    }
}

fn accent_to_cutefish_index(name: &str) -> &'static str {
    match name.trim().to_ascii_lowercase().as_str() {
        "red" | "coral" => "1",
        "green" | "forest" => "2",
        "purple" => "3",
        "pink" => "4",
        "orange" | "amber" => "5",
        "grey" | "gray" | "graphite" => "6",
        _ => "0", // blue
    }
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct SyncReport {
    pub updated_shell_conf: bool,
    pub updated_services_conf: bool,
    pub updated_look_json: bool,
    pub updated_default_apps: bool,
    pub panes_synced: Vec<String>,
}

/// Synchronize all Cupertino Settings config files into Cutefish's native
/// `shell.conf`, `services.conf`, and nexiloopOS's `look.json` / `default-apps.json`.
pub fn sync_all_panes(paths: &BridgePaths) -> io::Result<SyncReport> {
    let mut report = SyncReport::default();
    let mut shell_ini = read_ini(&paths.cutefish_shell_conf());
    let mut services_ini = read_ini(&paths.cutefish_services_conf());
    let orig_shell = shell_ini.clone();
    let orig_services = services_ini.clone();

    let mut look: Map<String, Value> = fs::read_to_string(paths.nexiloop_look_json())
        .ok()
        .and_then(|s| serde_json::from_str::<Value>(&s).ok())
        .and_then(|v| v.as_object().cloned())
        .unwrap_or_default();
    let orig_look = look.clone();

    let set_ini = |ini: &mut BTreeMap<String, BTreeMap<String, String>>, sec: &str, k: &str, v: String| {
        ini.entry(sec.to_string()).or_default().insert(k.to_string(), v);
    };

    // 1. Appearance
    let app = read_kv(&paths.cupertino_file("appearance.conf"));
    if !app.is_empty() {
        report.panes_synced.push("appearance".into());
        if let Some(theme) = app.get("theme").or_else(|| app.get("appearance")) {
            let dark = theme.eq_ignore_ascii_case("dark");
            set_ini(&mut services_ini, "Appearance", "DarkMode", dark.to_string());
            look.insert("dark".into(), json!(dark));
        }
        if let Some(accent) = app.get("accent") {
            set_ini(&mut services_ini, "Appearance", "AccentColor", accent_to_cutefish_index(accent).into());
            look.insert("accentName".into(), json!(accent.to_lowercase()));
        }
        if let Some(mat) = app.get("material").or_else(|| app.get("appearanceMode")) {
            let mode = mat.to_lowercase();
            set_ini(&mut shell_ini, "Material", "Mode", mode.clone());
            look.insert("appearanceMode".into(), json!(mode));
        }
        if let Some(font) = app.get("font") {
            set_ini(&mut services_ini, "Appearance", "Font", font.clone());
        }
        if let Some(size) = app.get("font_size") {
            set_ini(&mut services_ini, "Appearance", "FontSize", size.clone());
        }
        if let Some(icon) = app.get("icon_theme") {
            set_ini(&mut services_ini, "Appearance", "IconTheme", icon.clone());
        }
        if let Some(glass) = app.get("glass").and_then(|v| v.parse::<u8>().ok()) {
            set_ini(&mut shell_ini, "Material", "GlassIntensity", glass.to_string());
            look.insert("glass".into(), json!(glass));
        }
    }

    // 2. Desktop & Dock
    let dock = read_kv(&paths.cupertino_file("dock.conf"));
    if !dock.is_empty() {
        report.panes_synced.push("desktop-dock".into());
        if let Some(pos) = dock.get("position") {
            set_ini(&mut shell_ini, "Dock", "Direction", pos.to_lowercase());
            look.insert("dockPosition".into(), json!(pos.to_lowercase()));
        }
        if let Some(hide) = parse_bool(dock.get("autohide")) {
            set_ini(&mut shell_ini, "Dock", "Visibility", if hide { "autohide" } else { "always" }.into());
            look.insert("dockAutoHide".into(), json!(hide));
        }
        if let Some(mag) = parse_bool(dock.get("magnification")) {
            set_ini(&mut shell_ini, "Dock", "Magnification", mag.to_string());
            look.insert("dockMagnify".into(), json!(mag));
        }
        if let Some(sz) = dock.get("icon_size") {
            set_ini(&mut shell_ini, "Dock", "IconSize", sz.clone());
        }
        if let Some(stage) = parse_bool(dock.get("stage_manager")) {
            set_ini(&mut shell_ini, "WindowManager", "StageManager", stage.to_string());
            look.insert("stageManager".into(), json!(stage));
        }
        if let Some(layout) = dock.get("layout_style") {
            set_ini(&mut shell_ini, "Dock", "LayoutStyle", layout.to_lowercase());
            look.insert("layoutStyle".into(), json!(layout.to_lowercase()));
        }
    }

    // 3. Control Center
    let cc = read_kv(&paths.cupertino_file("control-center.conf"));
    if !cc.is_empty() {
        report.panes_synced.push("control-center".into());
        if let Some(mat) = cc.get("material") {
            set_ini(&mut shell_ini, "ControlCenter", "Material", mat.to_lowercase());
            let mut comp = look
                .get("componentAppearance")
                .and_then(|v| v.as_object())
                .cloned()
                .unwrap_or_default();
            comp.insert("controlCenter".into(), json!(mat.to_lowercase()));
            look.insert("componentAppearance".into(), Value::Object(comp));
        }
        if let Some(notch_mat) = cc.get("notch_material") {
            set_ini(&mut shell_ini, "Island", "Material", notch_mat.to_lowercase());
            let mut comp = look
                .get("componentAppearance")
                .and_then(|v| v.as_object())
                .cloned()
                .unwrap_or_default();
            comp.insert("notch".into(), json!(notch_mat.to_lowercase()));
            look.insert("componentAppearance".into(), Value::Object(comp));
        }
        if let Some(agents) = parse_bool(cc.get("agents_enabled")) {
            set_ini(&mut shell_ini, "Agents", "Enabled", agents.to_string());
        }
    }

    // 4. Menu Bar
    let mb = read_kv(&paths.cupertino_file("menubar.conf"));
    if !mb.is_empty() {
        report.panes_synced.push("menu-bar".into());
        if let Some(style) = mb.get("style") {
            set_ini(&mut shell_ini, "MenuBar", "Style", style.to_lowercase());
            look.insert("barStyle".into(), json!(style.to_lowercase()));
        }
        if let Some(c24) = parse_bool(mb.get("clock_24h")) {
            set_ini(&mut shell_ini, "MenuBar", "Clock24Hour", c24.to_string());
            look.insert("clock24h".into(), json!(c24));
        }
        if let Some(dt) = parse_bool(mb.get("show_date")) {
            set_ini(&mut shell_ini, "MenuBar", "ShowDate", dt.to_string());
            look.insert("showDate".into(), json!(dt));
        }
        if let Some(sec) = parse_bool(mb.get("show_seconds")) {
            set_ini(&mut shell_ini, "MenuBar", "ShowSeconds", sec.to_string());
            look.insert("showSeconds".into(), json!(sec));
        }
    }

    // 5. Wallpaper
    let wp = read_kv(&paths.cupertino_file("wallpaper.conf"));
    if !wp.is_empty() {
        report.panes_synced.push("wallpaper".into());
        if let Some(path) = wp.get("path") {
            set_ini(&mut services_ini, "Wallpaper", "Path", path.clone());
            look.insert("wallpaperPath".into(), json!(path));
        }
    }

    // 6. Displays
    let disp = read_kv(&paths.cupertino_file("displays.conf"));
    if !disp.is_empty() {
        report.panes_synced.push("displays".into());
        if let Some(scale) = disp.get("scale") {
            set_ini(&mut services_ini, "Display", "Scale", scale.clone());
        }
        if let Some(ns) = parse_bool(disp.get("night_shift")) {
            set_ini(&mut services_ini, "Display", "NightShift", ns.to_string());
            look.insert("nightShift".into(), json!(ns));
        }
    }

    // 7–10. Hardware panes (Wi-Fi, Bluetooth, Sound, Battery)
    for (file, pane, sec, key) in [
        ("wifi.conf", "wifi", "Network", "WifiEnabled"),
        ("bluetooth.conf", "bluetooth", "Bluetooth", "Powered"),
        ("sound.conf", "sound", "Audio", "OutputVolume"),
        ("battery.conf", "battery", "Power", "Profile"),
    ] {
        let kv = read_kv(&paths.cupertino_file(file));
        if !kv.is_empty() {
            report.panes_synced.push(pane.into());
            for (k, v) in kv {
                set_ini(&mut services_ini, sec, &format!("{key}_{k}"), v);
            }
        }
    }

    // 11. Accessibility
    let acc = read_kv(&paths.cupertino_file("accessibility.conf"));
    if !acc.is_empty() {
        report.panes_synced.push("accessibility".into());
        if let Some(rt) = parse_bool(acc.get("reduce_transparency")) {
            set_ini(&mut shell_ini, "Accessibility", "ReduceTransparency", rt.to_string());
            look.insert("reduceTransparency".into(), json!(rt));
        }
        if let Some(rm) = parse_bool(acc.get("reduce_motion")) {
            set_ini(&mut shell_ini, "Accessibility", "ReduceMotion", rm.to_string());
            look.insert("reduceMotion".into(), json!(rm));
        }
        if let Some(ic) = parse_bool(acc.get("increase_contrast")) {
            set_ini(&mut shell_ini, "Accessibility", "IncreaseContrast", ic.to_string());
            look.insert("increasedContrast".into(), json!(ic));
        }
    }

    // 12. Lock Screen
    let lock = read_kv(&paths.cupertino_file("lock-screen.conf"));
    if !lock.is_empty() {
        report.panes_synced.push("lock-screen".into());
        if let Some(layout) = lock.get("layout") {
            set_ini(&mut shell_ini, "LockScreen", "Layout", layout.to_lowercase());
            look.insert("lockLayout".into(), json!(layout.to_lowercase()));
        }
        if let Some(timeout) = lock.get("idle_timeout_sec") {
            set_ini(&mut services_ini, "Power", "LockTimeoutSec", timeout.clone());
        }
    }

    // 13–16. Notifications, Focus, Keyboard, General
    for (file, pane, sec) in [
        ("notifications.conf", "notifications", "Notifications"),
        ("focus.conf", "focus", "Focus"),
        ("keyboard.conf", "keyboard", "Keyboard"),
        ("general.conf", "general", "General"),
    ] {
        let kv = read_kv(&paths.cupertino_file(file));
        if !kv.is_empty() {
            report.panes_synced.push(pane.into());
            for (k, v) in kv {
                set_ini(&mut shell_ini, sec, &k, v);
            }
        }
    }

    // 17–18. Mac Apps & Windows Apps compatibility layer preferences
    for (file, pane, sec) in [
        ("mac-apps.conf", "mac-apps", "MacApps"),
        ("windows-apps.conf", "windows-apps", "WindowsApps"),
    ] {
        let kv = read_kv(&paths.cupertino_file(file));
        if !kv.is_empty() {
            report.panes_synced.push(pane.into());
            for (k, v) in kv {
                set_ini(&mut services_ini, sec, &k, v);
            }
        }
    }

    // 19. Default Apps (Terminal swap: solyra-term vs cutefish-terminal, Browser: ask vs firefox, Files: cutefish-filemanager)
    let def_apps = read_kv(&paths.cupertino_file("default-apps.conf"));
    if !def_apps.is_empty() {
        report.panes_synced.push("default-apps".into());
        let mut obj = Map::new();
        let term = def_apps
            .get("terminal")
            .cloned()
            .unwrap_or_else(|| "solyra-term".to_string());
        let browser = def_apps
            .get("browser")
            .cloned()
            .unwrap_or_else(|| "nexiloop-ask".to_string());
        let files = def_apps
            .get("files")
            .cloned()
            .unwrap_or_else(|| "cutefish-filemanager".to_string());
        set_ini(&mut services_ini, "DefaultApps", "Terminal", term.clone());
        set_ini(&mut services_ini, "DefaultApps", "Browser", browser.clone());
        set_ini(&mut services_ini, "DefaultApps", "Files", files.clone());
        obj.insert("terminal".into(), json!(term));
        obj.insert("browser".into(), json!(browser));
        obj.insert("files".into(), json!(files));
        let text = serde_json::to_string_pretty(&Value::Object(obj)).unwrap_or_default() + "\n";
        atomic_write(&paths.default_apps_json(), text.as_bytes())?;
        report.updated_default_apps = true;
    }

    if shell_ini != orig_shell {
        write_ini(&paths.cutefish_shell_conf(), &shell_ini)?;
        report.updated_shell_conf = true;
    }
    if services_ini != orig_services {
        write_ini(&paths.cutefish_services_conf(), &services_ini)?;
        report.updated_services_conf = true;
    }
    if look != orig_look {
        let text = serde_json::to_string_pretty(&Value::Object(look)).unwrap_or_default() + "\n";
        atomic_write(&paths.nexiloop_look_json(), text.as_bytes())?;
        let _ = atomic_write(&paths.solyra_look_json(), text.as_bytes());
        report.updated_look_json = true;
    }

    Ok(report)
}
