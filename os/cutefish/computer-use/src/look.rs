// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! nexiloop look tools (§6.15): the agent reads and changes how the desktop looks through the
//! same Cutefish services and files Settings uses, every change undoable; hiding or showing a
//! shell element asks the user on the Dynamic Island first and critical elements are refused;
//! ask_user puts a question on the island.

use std::path::PathBuf;
use std::process::Command;
use std::thread::sleep;
use std::time::{Duration, Instant};

use serde_json::{json, Map, Value};

const APPEARANCE: (&str, &str, &str) =
    ("org.cutefish.Services", "/org/cutefish/Services/Appearance", "org.cutefish.Services.Appearance");
const DOCK: (&str, &str, &str) = ("org.cutefish.Dock", "/Dock", "org.cutefish.Dock");
const MENUBAR: (&str, &str, &str) = ("org.cutefish.MenuBar", "/MenuBar", "org.cutefish.MenuBar");
const ISLAND: (&str, &str, &str) = ("org.nexiloop.Island", "/Island", "org.nexiloop.Island");

pub const ACCENTS: &[&str] = &["blue", "red", "green", "purple", "pink", "orange", "grey"];
const MATERIALS: &[&str] = &["normal", "acrylic", "glass"];
const LOCK_LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance", "lyrics", "playing-next"];
const DOCK_POSITIONS: &[&str] = &["left", "bottom", "right"];
const DOCK_STYLES: &[&str] = &["floating", "docked"];
const MENU_LOGOS: &[&str] = &["nexiloop", "avatar"];
/// The Liquid Glass dials: look key, shell.conf [Appearance] key, default.
const GLASS_DIALS: &[(&str, &str, f64)] =
    &[("appearance.glass_rim", "Rim", 1.0), ("appearance.glass_vibrancy", "Vibrancy", 0.5), ("appearance.glass_specular", "Specular", 0.5)];

/// Elements the agent may never hide: what the user needs to see what an agent does, to stop it,
/// or to get back into the computer.
pub const CRITICAL: &[&str] = &["menubar", "lock-screen", "approvals", "island", "control-center", "power-menu", "notifications"];
/// Elements that can be hidden and shown, each with what it does.
pub const ELEMENTS: &[(&str, &str)] = &[
    ("dock", "The Dock (hidden: it slides in at the screen edge)"),
    ("menubar.battery-percentage", "The battery percentage in the menu bar"),
    ("menubar.focus", "The Focus item in the menu bar"),
];

/// One key of the look: its schema and where it lives.
struct Key {
    name: &'static str,
    description: &'static str,
    schema: fn() -> Value,
}

fn enumeration(values: &[&str]) -> Value {
    json!({ "type": "string", "enum": values })
}

const KEYS: &[Key] = &[
    Key { name: "appearance.dark", description: "Dark mode", schema: || json!({ "type": "boolean" }) },
    Key { name: "appearance.accent", description: "Accent colour", schema: || enumeration(ACCENTS) },
    Key { name: "appearance.wallpaper", description: "Wallpaper, an absolute image path", schema: || json!({ "type": "string" }) },
    Key { name: "appearance.material", description: "Shell material: Normal, Acrylic or Liquid Glass", schema: || enumeration(MATERIALS) },
    Key { name: "appearance.glass_level", description: "Glass tint, 0 to 1 (audited target 0.5)", schema: || json!({ "type": "number", "minimum": 0, "maximum": 1 }) },
    Key { name: "appearance.glass_rim", description: "Liquid Glass lit edge, 0 to 1 (default 1)", schema: || json!({ "type": "number", "minimum": 0, "maximum": 1 }) },
    Key { name: "appearance.glass_vibrancy", description: "Liquid Glass vibrancy (saturation of what shows through), 0 to 1 (default 0.5)", schema: || json!({ "type": "number", "minimum": 0, "maximum": 1 }) },
    Key { name: "appearance.glass_specular", description: "Liquid Glass highlight on the lens lip, 0 to 1 (default 0.5)", schema: || json!({ "type": "number", "minimum": 0, "maximum": 1 }) },
    Key { name: "menubar.logo", description: "The menu bar's first item: the nL mark or the user's picture", schema: || enumeration(MENU_LOGOS) },
    Key { name: "dock.icon_size", description: "Dock icon size in pixels", schema: || json!({ "type": "integer", "minimum": 24, "maximum": 128 }) },
    Key { name: "dock.position", description: "Where the Dock sits", schema: || enumeration(DOCK_POSITIONS) },
    Key { name: "dock.style", description: "Floating capsule or docked bar", schema: || enumeration(DOCK_STYLES) },
    Key { name: "lock.layout", description: "Lock screen layout", schema: || enumeration(LOCK_LAYOUTS) },
    Key {
        name: "appearance.scene",
        description: "Decoration scene on the desktop (a scene folder name: winter, autumn, night, ocean, forest, or your own in ~/.local/share/nexiloop/scenes; \"none\" for none). Scenes are declarative JSON + SVG + particles.",
        schema: || json!({ "type": "string" }),
    },
];

/// Folders a scene may come from, the user's first.
fn scene_roots() -> Vec<PathBuf> {
    let data = std::env::var("XDG_DATA_HOME").map(PathBuf::from).unwrap_or_else(|_| home().join(".local/share"));
    vec![data.join("nexiloop/scenes"), PathBuf::from("/usr/share/nexiloop/scenes")]
}

/// A scene name the compositor will accept: a plain folder name with a scene.json, or none.
pub fn check_scene(name: &str) -> Result<(), String> {
    if name.is_empty() || name == "none" {
        return Ok(());
    }
    if name.contains('/') || name.starts_with('.') {
        return Err(format!("\"{name}\" is not a scene name"));
    }
    if scene_roots().iter().any(|root| root.join(name).join("scene.json").is_file()) {
        Ok(())
    } else {
        Err(format!("No scene called \"{name}\""))
    }
}

/// Named looks, each a set of keys applied (and undone) together.
pub fn skins() -> Vec<(&'static str, Value)> {
    let wall = |name: &str| format!("/usr/share/backgrounds/cutefishos/{name}");
    vec![
        ("Forest", json!({ "appearance.dark": true, "appearance.accent": "green", "appearance.material": "glass", "appearance.glass_level": 0.55, "appearance.wallpaper": wall("nexiloop-wave.jpg") })),
        ("Ocean", json!({ "appearance.dark": false, "appearance.accent": "blue", "appearance.material": "glass", "appearance.glass_level": 0.5, "appearance.wallpaper": wall("nexiloop-sea-sunset.png") })),
        ("Sunset", json!({ "appearance.dark": false, "appearance.accent": "orange", "appearance.material": "acrylic", "appearance.glass_level": 0.45, "appearance.wallpaper": wall("nexiloop-sunset-street.jpg") })),
        ("Graphite", json!({ "appearance.dark": true, "appearance.accent": "grey", "appearance.material": "normal", "appearance.glass_level": 0.6, "appearance.wallpaper": wall("nexiloop-abstract.jpg") })),
    ]
}

fn home() -> PathBuf {
    PathBuf::from(std::env::var_os("HOME").unwrap_or_default())
}

fn cutefish_shell_conf() -> PathBuf {
    home().join(".config/cutefish/shell.conf")
}

fn nexiloop_shell_conf() -> PathBuf {
    home().join(".config/nexiloop/shell.conf")
}

/// nexiloop: Control Center > Appearance > Agents > "Agents can use this computer"
/// (shell.conf [Agents] ComputerUse, written by nexiloop-settingsd). On unless turned off.
pub fn agents_allowed() -> bool {
    ini_get(&nexiloop_shell_conf(), "Agents", "ComputerUse").map_or(true, |v| v.trim() != "false")
}

fn undo_file() -> PathBuf {
    home().join(".local/state/nexiloop/look-undo.json")
}

// ---- INI files: the flat [Section] Key=Value files Cutefish and the nexiloop shell read ----

pub fn ini_get(path: &PathBuf, section: &str, key: &str) -> Option<String> {
    let text = std::fs::read_to_string(path).ok()?;
    let mut inside = false;
    for line in text.lines() {
        let line = line.trim();
        if line.starts_with('[') {
            inside = line == format!("[{section}]");
        } else if inside {
            if let Some((k, v)) = line.split_once('=') {
                if k.trim() == key {
                    return Some(v.trim().to_string());
                }
            }
        }
    }
    None
}

pub fn ini_set(path: &PathBuf, section: &str, key: &str, value: &str) -> Result<(), String> {
    let text = std::fs::read_to_string(path).unwrap_or_default();
    let mut out = Vec::new();
    let (mut inside, mut done, mut seen) = (false, false, false);
    for line in text.lines() {
        let trimmed = line.trim();
        if trimmed.starts_with('[') {
            if inside && !done {
                out.push(format!("{key}={value}"));
                done = true;
            }
            inside = trimmed == format!("[{section}]");
            seen |= inside;
        } else if inside && !done && trimmed.split_once('=').is_some_and(|(k, _)| k.trim() == key) {
            out.push(format!("{key}={value}"));
            done = true;
            continue;
        }
        out.push(line.to_string());
    }
    if !done {
        if !seen {
            out.push(format!("[{section}]"));
        }
        out.push(format!("{key}={value}"));
    }
    if let Some(parent) = path.parent() {
        std::fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let tmp = path.with_extension("tmp");
    std::fs::write(&tmp, out.join("\n") + "\n").map_err(|e| e.to_string())?;
    std::fs::rename(&tmp, path).map_err(|e| e.to_string())
}

// ---- D-Bus through busctl: no D-Bus crate in this server, and busctl is always there ----

fn busctl_call(target: (&str, &str, &str), method: &str, signature: &str, args: &[String]) -> Result<Value, String> {
    let mut command = Command::new("busctl");
    command.args(["--user", "--json=short", "call", target.0, target.1, target.2, method]);
    if !signature.is_empty() {
        command.arg(signature).args(args);
    }
    let output = command.output().map_err(|e| format!("busctl: {e}"))?;
    if !output.status.success() {
        return Err(format!("{method}: {}", String::from_utf8_lossy(&output.stderr).trim()));
    }
    let stdout = String::from_utf8_lossy(&output.stdout);
    Ok(serde_json::from_str::<Value>(stdout.trim()).map(|v| v["data"].clone()).unwrap_or(Value::Null))
}

fn busctl_property(target: (&str, &str, &str), property: &str) -> Option<Value> {
    let output = Command::new("busctl")
        .args(["--user", "--json=short", "get-property", target.0, target.1, target.2, property])
        .output()
        .ok()?;
    if !output.status.success() {
        return None;
    }
    serde_json::from_slice::<Value>(&output.stdout).ok().map(|v| v["data"].clone())
}

fn want_str<'a>(value: &'a Value, allowed: &[&str], key: &str) -> Result<&'a str, String> {
    let s = value.as_str().ok_or(format!("{key} takes a string"))?;
    if !allowed.is_empty() && !allowed.contains(&s) {
        return Err(format!("{key} is one of {}", allowed.join(", ")));
    }
    Ok(s)
}

/// The key's value now.
pub fn get(key: &str) -> Result<Value, String> {
    let c = cutefish_shell_conf();
    let n = nexiloop_shell_conf();
    Ok(match key {
        "appearance.dark" => busctl_property(APPEARANCE, "isDarkMode").unwrap_or(Value::Null),
        "appearance.accent" => busctl_property(APPEARANCE, "accentColor")
            .and_then(|v| v.as_i64())
            .and_then(|i| ACCENTS.get(i as usize).map(|s| json!(s)))
            .unwrap_or(Value::Null),
        "appearance.wallpaper" => busctl_property(APPEARANCE, "wallpaper").unwrap_or(Value::Null),
        "appearance.material" => json!(ini_get(&n, "Appearance", "Material").unwrap_or_else(|| "glass".into())),
        "appearance.glass_level" => json!(ini_get(&n, "Appearance", "GlassLevel").and_then(|v| v.parse::<f64>().ok()).unwrap_or(0.5)),
        k if GLASS_DIALS.iter().any(|(name, ..)| *name == k) => {
            let (_, conf_key, default) = GLASS_DIALS.iter().find(|(name, ..)| *name == k).unwrap();
            json!(ini_get(&n, "Appearance", conf_key).and_then(|v| v.parse::<f64>().ok()).unwrap_or(*default))
        }
        "menubar.logo" => json!(ini_get(&n, "MenuBar", "Logo").filter(|v| MENU_LOGOS.contains(&v.as_str())).unwrap_or_else(|| "nexiloop".into())),
        "dock.icon_size" => ini_get(&c, "Dock", "IconSize").and_then(|v| v.parse::<i64>().ok()).map(|v| json!(v)).unwrap_or(Value::Null),
        "dock.position" => ini_get(&c, "Dock", "Direction")
            .and_then(|v| v.parse::<usize>().ok())
            .and_then(|i| DOCK_POSITIONS.get(i).map(|s| json!(s)))
            .unwrap_or(json!("bottom")),
        "dock.style" => ini_get(&c, "Dock", "Style")
            .and_then(|v| v.parse::<usize>().ok())
            .and_then(|i| DOCK_STYLES.get(i).map(|s| json!(s)))
            .unwrap_or(json!("floating")),
        "lock.layout" => json!(ini_get(&c, "Lock", "Layout").unwrap_or_else(|| "classic".into())),
        "appearance.scene" => json!(ini_get(&n, "Appearance", "Scene").filter(|v| !v.is_empty()).unwrap_or_else(|| "none".into())),
        _ => return Err(format!("Unknown key \"{key}\"; look_schema lists them.")),
    })
}

/// Sets the key, through the same service or file Settings uses.
pub fn set_raw(key: &str, value: &Value) -> Result<(), String> {
    let n = nexiloop_shell_conf();
    let c = cutefish_shell_conf();
    match key {
        "appearance.dark" => {
            let b = value.as_bool().ok_or("appearance.dark takes true or false")?;
            busctl_call(APPEARANCE, "setDarkMode", "b", &[b.to_string()])?;
        }
        "appearance.accent" => {
            let s = want_str(value, ACCENTS, key)?;
            let i = ACCENTS.iter().position(|a| *a == s).unwrap();
            busctl_call(APPEARANCE, "setAccentColor", "i", &[i.to_string()])?;
        }
        "appearance.wallpaper" => {
            let s = want_str(value, &[], key)?;
            if !s.starts_with('/') || !std::path::Path::new(s).is_file() {
                return Err(format!("No image at {s}"));
            }
            busctl_call(APPEARANCE, "setWallpaper", "s", &[s.to_string()])?;
        }
        "appearance.material" => ini_set(&n, "Appearance", "Material", want_str(value, MATERIALS, key)?)?,
        "appearance.glass_level" => {
            let level = value.as_f64().ok_or("appearance.glass_level takes a number")?.clamp(0.0, 1.0);
            ini_set(&n, "Appearance", "GlassLevel", &format!("{level:.2}"))?;
            let _ = busctl_call(DOCK, "setGlassTint", "d", &[format!("{level:.2}")]);
        }
        k if GLASS_DIALS.iter().any(|(name, ..)| *name == k) => {
            let (_, conf_key, _) = GLASS_DIALS.iter().find(|(name, ..)| *name == k).unwrap();
            let v = value.as_f64().ok_or_else(|| format!("{k} takes a number from 0 to 1"))?.clamp(0.0, 1.0);
            ini_set(&n, "Appearance", conf_key, &format!("{v:.2}"))?;
        }
        "menubar.logo" => ini_set(&n, "MenuBar", "Logo", want_str(value, MENU_LOGOS, key)?)?,
        "dock.icon_size" => {
            let size = value.as_i64().ok_or("dock.icon_size takes a whole number")?.clamp(24, 128);
            busctl_call(DOCK, "setIconSize", "i", &[size.to_string()])?;
        }
        "dock.position" => {
            let s = want_str(value, DOCK_POSITIONS, key)?;
            let i = DOCK_POSITIONS.iter().position(|a| *a == s).unwrap();
            busctl_call(DOCK, "setDirection", "i", &[i.to_string()])?;
            ini_set(&c, "Dock", "Direction", &i.to_string())?;
        }
        "dock.style" => {
            let s = want_str(value, DOCK_STYLES, key)?;
            let i = DOCK_STYLES.iter().position(|a| *a == s).unwrap();
            busctl_call(DOCK, "setStyle", "i", &[i.to_string()])?;
            ini_set(&c, "Dock", "Style", &i.to_string())?;
        }
        "lock.layout" => ini_set(&c, "Lock", "Layout", want_str(value, LOCK_LAYOUTS, key)?)?,
        "appearance.scene" => {
            let s = want_str(value, &[], key)?;
            check_scene(s)?;
            ini_set(&n, "Appearance", "Scene", if s == "none" { "" } else { s })?;
        }
        _ => return Err(format!("Unknown key \"{key}\"; look_schema lists them.")),
    }
    Ok(())
}

fn push_undo(label: &str, before: Map<String, Value>) {
    let path = undo_file();
    let mut stack: Vec<Value> = std::fs::read_to_string(&path).ok().and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default();
    stack.push(json!({ "label": label, "before": before }));
    if stack.len() > 50 {
        stack.remove(0);
    }
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    let _ = std::fs::write(&path, serde_json::to_string_pretty(&stack).unwrap_or_default());
}

/// Sets several keys as one change the agent (or the user) can undo.
pub fn set_many(label: &str, values: &Map<String, Value>) -> Result<String, String> {
    let mut before = Map::new();
    for key in values.keys() {
        before.insert(key.clone(), get(key)?);
    }
    let mut done: Vec<String> = Vec::new();
    for (key, value) in values {
        if let Err(e) = set_raw(key, value) {
            // Put back what already changed, so a failed change leaves nothing half done.
            for k in &done {
                let _ = set_raw(k, &before[k.as_str()]);
            }
            return Err(format!("{key}: {e}"));
        }
        done.push(key.clone());
    }
    push_undo(label, before);
    Ok(format!("Set {}. undo restores the previous values.", done.join(", ")))
}

pub fn undo() -> Result<String, String> {
    let path = undo_file();
    let mut stack: Vec<Value> = std::fs::read_to_string(&path).ok().and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default();
    let entry = stack.pop().ok_or("Nothing to undo.")?;
    let mut restored = Vec::new();
    for (key, value) in entry["before"].as_object().into_iter().flatten() {
        if value.is_null() {
            continue;
        }
        // An element the agent hid or showed (with the user's approval) goes back as it was.
        if let Some(element) = key.strip_prefix("element:") {
            apply_element(element, value.as_bool().unwrap_or(true))?;
            restored.push(key.clone());
            continue;
        }
        set_raw(key, value)?;
        restored.push(key.clone());
    }
    let _ = std::fs::write(&path, serde_json::to_string_pretty(&stack).unwrap_or_default());
    Ok(format!("Undid \"{}\": restored {}.", entry["label"].as_str().unwrap_or("change"), restored.join(", ")))
}

pub fn schema() -> Value {
    let mut keys = Map::new();
    for key in KEYS {
        let mut s = (key.schema)();
        s["description"] = json!(key.description);
        keys.insert(key.name.to_string(), s);
    }
    json!({
        "keys": keys,
        "skins": skins().into_iter().map(|(name, values)| json!({ "name": name, "sets": values })).collect::<Vec<_>>(),
        "elements": ELEMENTS.iter().map(|(name, what)| json!({ "name": name, "what": what })).collect::<Vec<_>>(),
        "critical": CRITICAL,
    })
}

/// Asks the user on the Dynamic Island (agent approvals come first there) and waits for the answer.
pub fn ask_island(agent: &str, action: &str, detail: &str, timeout: Duration) -> Result<Option<bool>, String> {
    let id = busctl_call(ISLAND, "requestApproval", "sss", &[agent.to_string(), action.to_string(), detail.to_string()])?;
    let id = id.get(0).and_then(Value::as_u64).ok_or("The island gave no request id.")?;
    let deadline = Instant::now() + timeout;
    while Instant::now() < deadline {
        let answer = busctl_call(ISLAND, "approvalAnswer", "u", &[id.to_string()])?;
        match answer.get(0).and_then(Value::as_i64) {
            Some(1) => return Ok(Some(true)),
            Some(0) => return Ok(Some(false)),
            _ => sleep(Duration::from_millis(250)),
        }
    }
    Ok(None)
}

/// An agent's activity is namespaced by the agent, so two agents never clear each other's.
pub fn island_activity_id(agent: &str, id: &str) -> String {
    let clean = |s: &str| s.chars().filter(|c| c.is_ascii_alphanumeric() || matches!(c, '-' | '_' | '.')).collect::<String>();
    format!("agent:{}:{}", clean(agent), clean(id))
}

/// "#rrggbb" or "rrggbb" to the island's 0xRRGGBB; the island's own accent when absent.
pub fn island_color(color: Option<&str>) -> Result<u32, String> {
    let Some(color) = color else { return Ok(0) };
    let hex = color.trim().trim_start_matches('#');
    if hex.len() != 6 {
        return Err(format!("\"{color}\" is not a #rrggbb colour."));
    }
    u32::from_str_radix(hex, 16).map_err(|_| format!("\"{color}\" is not a #rrggbb colour."))
}

/// Shows (or updates) a live activity on the Dynamic Island: Grok's setActivity/setProgress.
pub fn island_post(agent: &str, id: &str, label: &str, detail: &str, color: Option<&str>, progress: Option<f64>) -> Result<String, String> {
    let key = island_activity_id(agent, id);
    let color = island_color(color)?;
    busctl_call(ISLAND, "setActivity", "sssu", &[key.clone(), label.to_string(), detail.to_string(), color.to_string()])?;
    if let Some(progress) = progress {
        busctl_call(ISLAND, "setProgress", "sd", &[key.clone(), progress.clamp(0.0, 1.0).to_string()])?;
    }
    Ok(format!("The island shows \"{label}\" ({key})."))
}

/// Removes an activity this agent posted, or shows a short toast instead.
pub fn island_clear(agent: &str, id: &str) -> Result<String, String> {
    let key = island_activity_id(agent, id);
    busctl_call(ISLAND, "clearActivity", "s", &[key.clone()])?;
    Ok(format!("Cleared {key} from the island."))
}

pub fn island_toast(title: &str, detail: &str) -> Result<String, String> {
    busctl_call(ISLAND, "toast", "ss", &[title.to_string(), detail.to_string()])?;
    Ok("The island showed the toast.".into())
}

fn apply_element(element: &str, visible: bool) -> Result<(), String> {
    match element {
        "dock" => {
            busctl_call(DOCK, "setVisibility", "i", &[if visible { "0" } else { "1" }.to_string()])?;
        }
        "menubar.battery-percentage" => {
            busctl_call(MENUBAR, "setBatteryPercentage", "b", &[visible.to_string()])?;
        }
        "menubar.focus" => ini_set(&cutefish_shell_conf(), "MenuBar", "ShowFocus", &visible.to_string())?,
        other => return Err(format!("Unknown element \"{other}\"")),
    }
    Ok(())
}

pub fn set_element(agent: &str, element: &str, visible: bool) -> Result<String, String> {
    if CRITICAL.contains(&element) {
        return Err(format!("\"{element}\" is critical to using and stopping the computer and cannot be hidden by an agent."));
    }
    if !ELEMENTS.iter().any(|(name, _)| *name == element) {
        return Err(format!("Unknown element \"{element}\"; look_schema lists them."));
    }
    let verb = if visible { "Show" } else { "Hide" };
    match ask_island(agent, &format!("{verb} {element}"), "An agent wants to change the desktop.", Duration::from_secs(60))? {
        Some(true) => {}
        Some(false) => return Err("The user declined.".into()),
        None => return Err("The user did not answer within a minute.".into()),
    }
    apply_element(element, visible)?;
    let mut before = Map::new();
    before.insert(format!("element:{element}"), Value::Bool(!visible));
    push_undo(&format!("{verb} {element}"), before);
    Ok(format!("{verb} {element}: done, with the user's approval."))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn island_activities_are_namespaced_and_coloured() {
        assert_eq!(island_activity_id("Claude Code", "build/1"), "agent:ClaudeCode:build1");
        assert_ne!(island_activity_id("a", "x"), island_activity_id("b", "x"));
        assert_eq!(island_color(None).unwrap(), 0);
        assert_eq!(island_color(Some("#ff8800")).unwrap(), 0xff8800);
        assert_eq!(island_color(Some("0a0B0c")).unwrap(), 0x0a0b0c);
        assert!(island_color(Some("red")).is_err());
        assert!(island_color(Some("#12345")).is_err());
    }

    #[test]
    fn ini_set_replaces_adds_and_creates_sections() {
        let dir = std::env::temp_dir().join(format!("look-test-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let p = dir.join("shell.conf");
        std::fs::write(&p, "[Dock]\nIconSize=54\n[Lock]\nLayout=classic\n").unwrap();
        ini_set(&p, "Lock", "Layout", "depth").unwrap();
        ini_set(&p, "Dock", "Style", "1").unwrap();
        ini_set(&p, "Appearance", "Material", "glass").unwrap();
        assert_eq!(ini_get(&p, "Lock", "Layout").as_deref(), Some("depth"));
        assert_eq!(ini_get(&p, "Dock", "IconSize").as_deref(), Some("54"));
        assert_eq!(ini_get(&p, "Dock", "Style").as_deref(), Some("1"));
        assert_eq!(ini_get(&p, "Appearance", "Material").as_deref(), Some("glass"));
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn critical_elements_are_refused_before_asking() {
        for element in ["menubar", "lock-screen", "approvals", "island", "control-center"] {
            let err = set_element("test", element, false).unwrap_err();
            assert!(err.contains("critical"), "{element}: {err}");
        }
        assert!(set_element("test", "nonsense", false).unwrap_err().contains("Unknown"));
    }

    #[test]
    fn schema_lists_keys_skins_and_critical() {
        let s = schema();
        assert!(s["keys"]["appearance.accent"]["enum"].as_array().unwrap().len() == ACCENTS.len());
        assert_eq!(s["skins"].as_array().unwrap().len(), 4);
        assert!(s["critical"].as_array().unwrap().iter().any(|c| c == "lock-screen"));
    }

    #[test]
    fn scene_names_stay_plain() {
        assert!(check_scene("none").is_ok());
        assert!(check_scene("").is_ok());
        assert!(check_scene("../etc").is_err());
        assert!(check_scene("/usr/share/nexiloop/scenes/winter").is_err());
        assert!(check_scene(".hidden").is_err());
        assert!(check_scene("no-such-scene-anywhere").is_err());
    }

    #[test]
    fn values_are_checked() {
        assert!(set_raw("appearance.accent", &json!("magenta")).unwrap_err().contains("one of"));
        assert!(set_raw("lock.layout", &json!(3)).is_err());
        assert!(set_raw("nope", &json!(1)).unwrap_err().contains("Unknown key"));
    }
}
