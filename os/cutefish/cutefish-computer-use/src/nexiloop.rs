//! nexiloopOS's agent tools, beside Cutefish's computer control:
//!
//! - `look_get` / `look_set`: the desktop's look (materials per surface, the
//!   glass rim, vibrancy and highlight), in `~/.config/nexiloop/look.conf`,
//!   which the shell and apps follow live. Restyling needs no screen access.
//! - `island_post` / `island_clear`: show what the agent is doing in the
//!   notch (org.nexiloop.Island), so the user sees it without a window.
//!
//! Only these keys are written, values are checked, and every change is
//! undoable with `look_set {"reset": true}`; nothing here runs code.

use serde_json::{json, Value};
use std::fs;
use std::path::PathBuf;
use std::process::Command;

const MATERIALS: &[&str] = &["glass", "acrylic", "normal"];
const SURFACES: &[&str] = &["Dock", "MenuBar", "ControlCenter", "Popup", "Notch", "Widget", "App"];

pub const READ_ONLY: &[&str] = &["look_get"];

pub fn tools() -> Vec<Value> {
    vec![
        json!({
            "name": "look_get",
            "description": "Reads the desktop's look: the material of every surface (glass, acrylic or normal), and the glass rim, vibrancy and highlight (0 to 1).",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "look_set",
            "description": "Restyles the desktop live. material sets every surface; surfaces sets single ones (Dock, MenuBar, ControlCenter, Popup, Notch, Widget, App); rim, vibrancy and specular tune the glass. reset: true returns to the defaults. Only what is given changes.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "material": { "type": "string", "enum": MATERIALS },
                    "surfaces": { "type": "object", "additionalProperties": { "type": "string", "enum": MATERIALS } },
                    "rim": { "type": "number", "minimum": 0, "maximum": 1 },
                    "vibrancy": { "type": "number", "minimum": 0, "maximum": 1 },
                    "specular": { "type": "number", "minimum": 0, "maximum": 1 },
                    "lock_layout": { "type": "string", "enum": ["classic", "editorial", "glance", "depth"] },
                    "reset": { "type": "boolean" }
                }
            }
        }),
        json!({
            "name": "island_post",
            "description": "Shows what you are doing in the notch at the top of the screen, as a live activity: a short title and a detail line. Post again with the same id to update it.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "id": { "type": "string" },
                    "title": { "type": "string" },
                    "detail": { "type": "string" }
                },
                "required": ["id", "title"]
            }
        }),
        json!({
            "name": "island_clear",
            "description": "Removes a live activity posted with island_post.",
            "inputSchema": { "type": "object", "properties": { "id": { "type": "string" } }, "required": ["id"] }
        }),
    ]
}

fn look_path() -> PathBuf {
    let config = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .unwrap_or_else(|| PathBuf::from("/tmp"));
    config.join("nexiloop/look.conf")
}

/// `[Group]` → key → value, in file order.
fn parse(text: &str) -> Vec<(String, Vec<(String, String)>)> {
    let mut groups: Vec<(String, Vec<(String, String)>)> = Vec::new();
    let mut current = String::from("General");
    for line in text.lines() {
        let line = line.trim();
        if line.is_empty() || line.starts_with(';') || line.starts_with('#') {
            continue;
        }
        if let Some(g) = line.strip_prefix('[').and_then(|l| l.strip_suffix(']')) {
            current = g.to_string();
            if !groups.iter().any(|(n, _)| *n == current) {
                groups.push((current.clone(), Vec::new()));
            }
            continue;
        }
        if let Some((k, v)) = line.split_once('=') {
            set(&mut groups, &current, k.trim(), v.trim());
        }
    }
    groups
}

fn set(groups: &mut Vec<(String, Vec<(String, String)>)>, group: &str, key: &str, value: &str) {
    let idx = match groups.iter().position(|(n, _)| n == group) {
        Some(i) => i,
        None => {
            groups.push((group.to_string(), Vec::new()));
            groups.len() - 1
        }
    };
    let kv = &mut groups[idx].1;
    match kv.iter_mut().find(|(k, _)| k == key) {
        Some(e) => e.1 = value.to_string(),
        None => kv.push((key.to_string(), value.to_string())),
    }
}

fn get<'a>(groups: &'a [(String, Vec<(String, String)>)], group: &str, key: &str) -> Option<&'a str> {
    groups.iter().find(|(n, _)| n == group)?.1.iter().find(|(k, _)| k == key).map(|(_, v)| v.as_str())
}

fn render(groups: &[(String, Vec<(String, String)>)]) -> String {
    let mut out = String::new();
    for (g, kv) in groups.iter().filter(|(_, kv)| !kv.is_empty()) {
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

pub fn describe(text: &str) -> Value {
    let g = parse(text);
    let material = get(&g, "Look", "Material").unwrap_or("glass").to_string();
    let mut surfaces = serde_json::Map::new();
    for s in SURFACES {
        let fallback = if *s == "Notch" { "normal" } else { material.as_str() };
        surfaces.insert((*s).into(), json!(get(&g, "Surfaces", s).unwrap_or(fallback)));
    }
    let num = |k: &str, d: f64| get(&g, "Look", k).and_then(|v| v.parse::<f64>().ok()).unwrap_or(d);
    json!({
        "material": material,
        "surfaces": surfaces,
        "rim": num("Rim", 1.0),
        "vibrancy": num("Vibrancy", 0.55),
        "specular": num("Specular", 0.5),
        "lock_layout": get(&g, "Lock", "Layout").unwrap_or("classic")
    })
}

/// The new look.conf text for `arguments`, or why they are not acceptable.
pub fn apply(before: &str, arguments: &Value) -> Result<String, String> {
    if arguments.get("reset").and_then(Value::as_bool) == Some(true) {
        return Ok(String::new());
    }
    let mut g = parse(before);
    if let Some(m) = arguments.get("material") {
        let m = m.as_str().filter(|m| MATERIALS.contains(m)).ok_or("material must be glass, acrylic or normal.")?;
        set(&mut g, "Look", "Material", m);
        // A material for everything clears single-surface overrides (the
        // notch keeps its own).
        if let Some((_, kv)) = g.iter_mut().find(|(n, _)| n == "Surfaces") {
            kv.retain(|(k, _)| k == "Notch");
        }
    }
    if let Some(map) = arguments.get("surfaces") {
        let map = map.as_object().ok_or("surfaces must be an object.")?;
        for (surface, m) in map {
            if !SURFACES.contains(&surface.as_str()) {
                return Err(format!("Unknown surface \"{surface}\"."));
            }
            let m = m.as_str().filter(|m| MATERIALS.contains(m)).ok_or("Each surface takes glass, acrylic or normal.")?;
            set(&mut g, "Surfaces", surface, m);
        }
    }
    if let Some(l) = arguments.get("lock_layout") {
        let l = l
            .as_str()
            .filter(|l| ["classic", "editorial", "glance", "depth"].contains(l))
            .ok_or("lock_layout must be classic, editorial, glance or depth.")?;
        set(&mut g, "Lock", "Layout", l);
    }
    for (arg, key) in [("rim", "Rim"), ("vibrancy", "Vibrancy"), ("specular", "Specular")] {
        if let Some(v) = arguments.get(arg) {
            let v = v.as_f64().filter(|v| (0.0..=1.0).contains(v)).ok_or(format!("{arg} must be between 0 and 1."))?;
            set(&mut g, "Look", key, &format!("{v:.3}"));
        }
    }
    Ok(render(&g))
}

fn island(method: &str, args: &[&str]) -> Result<(), String> {
    let status = Command::new("gdbus")
        .args(["call", "--session", "--dest", "org.nexiloop.Island", "--object-path", "/Island", "--method"])
        .arg(format!("org.nexiloop.Island.{method}"))
        .args(args)
        .output()
        .map_err(|e| format!("Cannot reach the notch: {e}"))?;
    if status.status.success() {
        Ok(())
    } else {
        Err("The notch is not running.".into())
    }
}

fn text(message: impl Into<String>) -> Value {
    json!({ "content": [{ "type": "text", "text": message.into() }] })
}

/// Handles one of this module's tools; None for any other name.
pub fn call(name: &str, arguments: &Value) -> Option<Result<Value, String>> {
    let path = look_path();
    Some(match name {
        "look_get" => {
            let current = fs::read_to_string(&path).unwrap_or_default();
            Ok(text(describe(&current).to_string()))
        }
        "look_set" => {
            let before = fs::read_to_string(&path).unwrap_or_default();
            apply(&before, arguments).and_then(|after| {
                if let Some(dir) = path.parent() {
                    fs::create_dir_all(dir).map_err(|e| e.to_string())?;
                }
                let tmp = path.with_extension("conf.agent-tmp");
                fs::write(&tmp, &after).and_then(|_| fs::rename(&tmp, &path)).map_err(|e| e.to_string())?;
                Ok(text(format!("The desktop now looks like this: {}", describe(&after))))
            })
        }
        "island_post" => {
            let id = arguments.get("id").and_then(Value::as_str).unwrap_or_default();
            let title = arguments.get("title").and_then(Value::as_str).unwrap_or_default();
            let detail = arguments.get("detail").and_then(Value::as_str).unwrap_or_default();
            if id.is_empty() || title.is_empty() {
                Err("id and title are needed.".into())
            } else {
                let agent_id = format!("agent-{id}");
                island("Post", &[&agent_id, title, detail]).map(|_| text("Shown in the notch."))
            }
        }
        "island_clear" => {
            let id = arguments.get("id").and_then(Value::as_str).unwrap_or_default();
            island("Clear", &[&format!("agent-{id}")]).map(|_| text("Cleared."))
        }
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn set_and_describe() {
        let after = apply("", &json!({"material": "acrylic", "rim": 0.5})).unwrap();
        assert_eq!(after, "[Look]\nMaterial=acrylic\nRim=0.500\n");
        let d = describe(&after);
        assert_eq!(d["surfaces"]["Dock"], "acrylic");
        assert_eq!(d["surfaces"]["Notch"], "normal");
        let more = apply(&after, &json!({"surfaces": {"Notch": "glass"}})).unwrap();
        assert_eq!(describe(&more)["surfaces"]["Notch"], "glass");
        // A new material for everything keeps the notch's own.
        let again = apply(&more, &json!({"material": "glass"})).unwrap();
        assert_eq!(describe(&again)["surfaces"]["Notch"], "glass");
        assert_eq!(apply(&again, &json!({"reset": true})).unwrap(), "");
    }

    #[test]
    fn refuses_bad_values() {
        assert!(apply("", &json!({"material": "chrome"})).is_err());
        assert!(apply("", &json!({"surfaces": {"Kernel": "glass"}})).is_err());
        assert!(apply("", &json!({"rim": 3})).is_err());
    }
}
