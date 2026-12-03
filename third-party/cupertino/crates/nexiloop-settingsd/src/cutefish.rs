//! The Cutefish backend: Cupertino Settings' choices written where the
//! Cutefish stack reads them, so Cutefish stays the source of truth.
//!
//! - `~/.config/cutefish/shell.conf`: `[Dock]` (IconSize, Direction,
//!   Visibility, MagnifiedIconSize) and `[MenuBar]` (ShowWiFi, ShowBattery,
//!   ShowSound, ShowBluetooth, BatteryPercentage), read live by the
//!   compositor's dock and menu bar;
//! - `~/.config/nexiloop/look.conf`: `[Look]` Material and `[Surfaces]`
//!   Notch, read live by the shell (`shell/nexiloop/look.cpp`) and by apps
//!   through `nexiloop-wl-glass`;
//! - dark mode, accent and Reduce Transparency through Cutefish's own
//!   service, `org.cutefish.Services /org/cutefish/Services/Appearance`.

use std::collections::HashMap;
use std::fs;
use std::path::{Path, PathBuf};

/// Whether this session runs Cutefish's compositor.
pub fn active() -> bool {
    let desktop = std::env::var("XDG_CURRENT_DESKTOP").unwrap_or_default();
    desktop.split(':').any(|d| d.eq_ignore_ascii_case("cutefish")) || std::env::var_os("NEXILOOP_CUTEFISH").is_some()
}

/// An INI file in the dialect Cutefish's `base::Settings` reads: `[Group]`
/// headers and `key=value` lines, kept in order, others' keys untouched.
#[derive(Default, Debug, Clone, PartialEq)]
pub struct Ini {
    groups: Vec<(String, Vec<(String, String)>)>,
}

impl Ini {
    pub fn parse(text: &str) -> Ini {
        let mut ini = Ini::default();
        let mut group = String::from("General");
        for line in text.lines() {
            let line = line.trim();
            if line.is_empty() || line.starts_with(';') || line.starts_with('#') {
                continue;
            }
            if let Some(g) = line.strip_prefix('[').and_then(|l| l.strip_suffix(']')) {
                group = g.to_string();
                ini.group_mut(&group);
                continue;
            }
            if let Some((k, v)) = line.split_once('=') {
                ini.set(&group, k.trim(), v.trim());
            }
        }
        ini
    }

    fn group_mut(&mut self, name: &str) -> &mut Vec<(String, String)> {
        if let Some(i) = self.groups.iter().position(|(g, _)| g == name) {
            return &mut self.groups[i].1;
        }
        self.groups.push((name.to_string(), Vec::new()));
        &mut self.groups.last_mut().unwrap().1
    }

    pub fn get(&self, group: &str, key: &str) -> Option<&str> {
        self.groups
            .iter()
            .find(|(g, _)| g == group)
            .and_then(|(_, kv)| kv.iter().find(|(k, _)| k == key))
            .map(|(_, v)| v.as_str())
    }

    pub fn set(&mut self, group: &str, key: &str, value: &str) {
        let kv = self.group_mut(group);
        match kv.iter_mut().find(|(k, _)| k == key) {
            Some(entry) => entry.1 = value.to_string(),
            None => kv.push((key.to_string(), value.to_string())),
        }
    }

    pub fn remove(&mut self, group: &str, key: &str) {
        if let Some((_, kv)) = self.groups.iter_mut().find(|(g, _)| g == group) {
            kv.retain(|(k, _)| k != key);
        }
    }

    pub fn render(&self) -> String {
        let mut out = String::new();
        for (g, kv) in &self.groups {
            if kv.is_empty() {
                continue;
            }
            if !out.is_empty() {
                out.push('\n');
            }
            out.push_str(&format!("[{g}]\n"));
            for (k, v) in kv {
                out.push_str(&format!("{k}={v}\n"));
            }
        }
        out
    }
}

fn config_home() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .unwrap_or_else(|| PathBuf::from("/tmp"))
}

pub fn shell_conf() -> PathBuf {
    config_home().join("cutefish").join("shell.conf")
}

pub fn look_conf() -> PathBuf {
    config_home().join("nexiloop").join("look.conf")
}

/// Applies `edits` (group, key, Some(value) or None to remove) to the file,
/// writing (atomically) only when something changed.
pub fn edit(path: &Path, edits: &[(&str, &str, Option<String>)]) -> std::io::Result<bool> {
    let before = fs::read_to_string(path).unwrap_or_default();
    let mut ini = Ini::parse(&before);
    for (g, k, v) in edits {
        match v {
            Some(v) => ini.set(g, k, v),
            None => ini.remove(g, k),
        }
    }
    let after = ini.render();
    if after == before || (Ini::parse(&before) == ini && !before.is_empty()) {
        return Ok(false);
    }
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir)?;
    }
    let tmp = path.with_extension("conf.nexiloop-tmp");
    fs::write(&tmp, after)?;
    fs::rename(&tmp, path)?;
    Ok(true)
}

fn on(v: Option<&String>) -> Option<bool> {
    match v.map(|s| s.trim().to_ascii_lowercase()) {
        Some(s) if s == "true" || s == "1" || s == "yes" || s == "on" => Some(true),
        Some(s) if s == "false" || s == "0" || s == "no" || s == "off" => Some(false),
        _ => None,
    }
}

fn b(v: bool) -> Option<String> {
    Some(if v { "true" } else { "false" }.into())
}

/// Cupertino's dock.conf → Cutefish's [Dock].
pub fn dock_edits(c: &HashMap<String, String>) -> Vec<(&'static str, &'static str, Option<String>)> {
    let mut e = Vec::new();
    let size = c.get("tile_size").and_then(|s| s.parse::<f64>().ok()).map(|s| s.round().clamp(16.0, 128.0) as i64);
    if let Some(size) = size {
        e.push(("Dock", "IconSize", Some(size.to_string())));
    }
    if let Some(pos) = c.get("position") {
        let direction = match pos.as_str() {
            "left" => 0,
            "right" => 2,
            _ => 1,
        };
        e.push(("Dock", "Direction", Some(direction.to_string())));
    }
    if let Some(hide) = on(c.get("autohide")) {
        // macOS hides the dock until the pointer reaches the edge.
        e.push(("Dock", "Visibility", Some(if hide { "1" } else { "0" }.into())));
    }
    if let Some(mag) = on(c.get("magnification")) {
        let base = size.unwrap_or(54);
        let big = c.get("magnified_size").and_then(|s| s.parse::<f64>().ok()).map(|s| s.round() as i64);
        e.push(("Dock", "MagnifiedIconSize", Some(if mag { big.unwrap_or(base * 3 / 2).to_string() } else { "0".into() })));
    }
    if let Some(min) = on(c.get("minimize_into_app")) {
        // Into the app icon means no separate minimised section.
        e.push(("Dock", "MinimizedArea", b(!min)));
    }
    e
}

/// Cupertino's menubar.conf → Cutefish's [MenuBar].
pub fn menubar_edits(c: &HashMap<String, String>) -> Vec<(&'static str, &'static str, Option<String>)> {
    let mut e = Vec::new();
    for (key, cutefish) in [
        ("show.wifi", "ShowWiFi"),
        ("show.battery", "ShowBattery"),
        ("show.sound", "ShowSound"),
        ("show.bluetooth", "ShowBluetooth"),
        ("battery.show_percentage", "BatteryPercentage"),
    ] {
        if let Some(v) = on(c.get(key)) {
            e.push(("MenuBar", cutefish, b(v)));
        }
    }
    e
}

/// Cupertino's nexiloop.conf (Appearance → Material, Notch material) → look.conf.
pub fn look_edits(c: &HashMap<String, String>, reduce_transparency: bool) -> Vec<(&'static str, &'static str, Option<String>)> {
    let mut e = Vec::new();
    let material = if reduce_transparency {
        Some("normal".to_string())
    } else {
        c.get("material").filter(|m| ["normal", "acrylic", "glass"].contains(&m.as_str())).cloned()
    };
    if let Some(m) = material {
        e.push(("Look", "Material", Some(m)));
    }
    if let Some(l) = c.get("lock_layout").filter(|l| ["classic", "editorial", "glance", "depth", "poster", "minimal"].contains(&l.as_str())) {
        e.push(("Lock", "Layout", Some(l.clone())));
    }
    match c.get("notch_material").map(String::as_str) {
        Some("inherit") => e.push(("Surfaces", "Notch", None)),
        Some(n @ ("normal" | "acrylic" | "glass")) => e.push(("Surfaces", "Notch", Some(n.to_string()))),
        _ => {}
    }
    e
}

/// Cupertino accent names → Cutefish's accent index (blue, red, green,
/// purple, pink, orange, grey).
pub fn accent_index(name: &str) -> Option<i32> {
    Some(match name {
        "multicolor" | "blue" => 0,
        "red" => 1,
        "green" => 2,
        "purple" => 3,
        "pink" => 4,
        "orange" | "yellow" => 5,
        "graphite" | "grey" | "gray" => 6,
        _ => return None,
    })
}

const SERVICE: &str = "org.cutefish.Services";
const PATH: &str = "/org/cutefish/Services/Appearance";
const INTERFACE: &str = "org.cutefish.Services.Appearance";

fn appearance_call<B: serde::ser::Serialize + zbus::zvariant::DynamicType>(method: &str, body: &B) -> bool {
    let Ok(conn) = zbus::blocking::Connection::session() else { return false };
    conn.call_method(Some(SERVICE), PATH, Some(INTERFACE), method, body).is_ok()
}

pub fn set_dark(dark: bool) -> bool {
    appearance_call("setDarkMode", &(dark,))
}

pub fn set_accent(index: i32) -> bool {
    appearance_call("setAccentColor", &(index,))
}

pub fn set_reduce_transparency(on: bool) -> bool {
    appearance_call("setReduceTransparency", &(on,))
}

pub fn is_dark() -> Option<bool> {
    let conn = zbus::blocking::Connection::session().ok()?;
    let proxy = zbus::blocking::Proxy::new(&conn, SERVICE, PATH, INTERFACE).ok()?;
    proxy.get_property::<bool>("isDarkMode").ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn map(pairs: &[(&str, &str)]) -> HashMap<String, String> {
        pairs.iter().map(|(k, v)| (k.to_string(), v.to_string())).collect()
    }

    #[test]
    fn ini_keeps_other_keys_and_order() {
        let mut ini = Ini::parse("[Dock]\nIconSize=54\nStyle=0\n\n[Other]\nx=1\n");
        ini.set("Dock", "IconSize", "64");
        ini.set("MenuBar", "ShowWiFi", "false");
        assert_eq!(ini.render(), "[Dock]\nIconSize=64\nStyle=0\n\n[Other]\nx=1\n\n[MenuBar]\nShowWiFi=false\n");
        ini.remove("Other", "x");
        assert_eq!(ini.get("Other", "x"), None);
    }

    #[test]
    fn dock_maps_to_cutefish_keys() {
        let e = dock_edits(&map(&[("tile_size", "60"), ("position", "left"), ("autohide", "true"), ("magnification", "true")]));
        assert!(e.contains(&("Dock", "IconSize", Some("60".into()))));
        assert!(e.contains(&("Dock", "Direction", Some("0".into()))));
        assert!(e.contains(&("Dock", "Visibility", Some("1".into()))));
        assert!(e.contains(&("Dock", "MagnifiedIconSize", Some("90".into()))));
        let off = dock_edits(&map(&[("magnification", "false")]));
        assert!(off.contains(&("Dock", "MagnifiedIconSize", Some("0".into()))));
    }

    #[test]
    fn menubar_and_look() {
        let e = menubar_edits(&map(&[("show.wifi", "false"), ("show.battery", "true")]));
        assert_eq!(e, vec![("MenuBar", "ShowWiFi", Some("false".into())), ("MenuBar", "ShowBattery", Some("true".into()))]);
        let l = look_edits(&map(&[("material", "acrylic"), ("notch_material", "inherit")]), false);
        assert_eq!(l, vec![("Look", "Material", Some("acrylic".into())), ("Surfaces", "Notch", None)]);
        let r = look_edits(&map(&[("material", "glass")]), true);
        assert_eq!(r[0], ("Look", "Material", Some("normal".into())));
        assert_eq!(accent_index("purple"), Some(3));
        assert_eq!(accent_index("nope"), None);
    }

    #[test]
    fn edit_writes_only_on_change() {
        let dir = std::env::temp_dir().join(format!("nexiloop-settingsd-test-{}", std::process::id()));
        let path = dir.join("shell.conf");
        let _ = fs::remove_dir_all(&dir);
        assert!(edit(&path, &[("Dock", "IconSize", Some("60".into()))]).unwrap());
        assert!(!edit(&path, &[("Dock", "IconSize", Some("60".into()))]).unwrap());
        assert_eq!(fs::read_to_string(&path).unwrap(), "[Dock]\nIconSize=60\n");
        let _ = fs::remove_dir_all(&dir);
    }
}
