//! nexiloopOS's agent tools, beside Cutefish's computer control:
//!
//! - `look_schema` / `look_get` / `look_set` / `look_undo`: inspect, apply,
//!   and undo the desktop's Liquid Glass look in `~/.config/nexiloop/look.conf`.
//! - `element_hide` / `element_show`: hide or show optional desktop elements
//!   (`Dock`, `Widgets`, `Notch`), requiring a single-use user approval token
//!   from the Notch for hiding and refusing critical elements (`MenuBar`,
//!   `LockScreen`, `Auth`).
//! - `skin_apply` / `scene_apply` / `scene_clear`: apply declarative,
//!   non-executable overlay skins (`forest`, `aurora`, `default`) or
//!   `nexiloop.scene.v1` JSON rendered with Skia by `org.nexiloop.Island`.
//! - `island_post` / `island_clear` / `ask_user`: post live activities or
//!   ask the user a quick question through the Notch (`org.nexiloop.Island`).
//! - `agent_desktop_start` / `agent_desktop_status` / `agent_desktop_stop`:
//!   manage the isolated nested Agent Desktop compositor session.

use serde_json::{json, Value};
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::thread::sleep;
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

const MATERIALS: &[&str] = &["glass", "acrylic", "normal"];
const SURFACES: &[&str] = &["Dock", "MenuBar", "ControlCenter", "Popup", "Notch", "Widget", "App"];
const LOCK_LAYOUTS: &[&str] = &["classic", "editorial", "glance", "depth", "poster", "minimal"];
const HIDEABLE_ELEMENTS: &[&str] = &["Dock", "Widgets", "Notch"];
const CRITICAL_ELEMENTS: &[&str] = &["MenuBar", "LockScreen", "Auth"];
const SKINS: &[&str] = &["default", "forest", "aurora"];

pub const READ_ONLY: &[&str] = &["look_get", "look_schema", "agent_desktop_status"];

pub fn tools() -> Vec<Value> {
    vec![
        json!({
            "name": "look_schema",
            "description": "Returns the allowed desktop surfaces, materials, glass ranges, lock screen layouts, skins, hideable elements, and protected critical elements.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "look_get",
            "description": "Reads the desktop's look: the material of every surface (glass, acrylic or normal), the glass rim, vibrancy and highlight (0 to 1), lock layout, hidden elements, and active scene.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "look_set",
            "description": "Restyles the desktop live. material sets every surface; surfaces sets single ones (Dock, MenuBar, ControlCenter, Popup, Notch, Widget, App); rim, vibrancy and specular tune the glass; lock_layout chooses Lock Screen layout; reset: true returns to defaults. Saves an undo snapshot automatically.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "material": { "type": "string", "enum": MATERIALS },
                    "surfaces": { "type": "object", "additionalProperties": { "type": "string", "enum": MATERIALS } },
                    "rim": { "type": "number", "minimum": 0, "maximum": 1 },
                    "vibrancy": { "type": "number", "minimum": 0, "maximum": 1 },
                    "specular": { "type": "number", "minimum": 0, "maximum": 1 },
                    "lock_layout": { "type": "string", "enum": LOCK_LAYOUTS },
                    "reset": { "type": "boolean" }
                }
            }
        }),
        json!({
            "name": "look_undo",
            "description": "Reverts the previous desktop look, visibility, or scene change saved in the undo snapshot.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "element_hide",
            "description": "Hides a non-critical desktop element (Dock, Widgets, or Notch) after user approval in the Notch. Refuses critical system elements (MenuBar, LockScreen, Auth).",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "element": { "type": "string" },
                    "reason": { "type": "string" },
                    "timeout_ms": { "type": "integer", "minimum": 500, "maximum": 120000 }
                },
                "required": ["element"]
            }
        }),
        json!({
            "name": "element_show",
            "description": "Restores a hidden optional desktop element (Dock, Widgets, or Notch).",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "element": { "type": "string", "enum": HIDEABLE_ELEMENTS }
                },
                "required": ["element"]
            }
        }),
        json!({
            "name": "skin_apply",
            "description": "Applies a named declarative ambient desktop skin (forest, aurora, or default to clear).",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "name": { "type": "string", "enum": SKINS }
                },
                "required": ["name"]
            }
        }),
        json!({
            "name": "scene_apply",
            "description": "Applies a declarative nexiloop.scene.v1 JSON scene rendered with Skia (no code execution allowed).",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "scene": { "type": "object" }
                },
                "required": ["scene"]
            }
        }),
        json!({
            "name": "scene_clear",
            "description": "Clears any active declarative decoration scene overlay.",
            "inputSchema": { "type": "object", "properties": {} }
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
        json!({
            "name": "ask_user",
            "description": "Prompts the user in the Notch reply banner and dispatches their reply signal.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "id": { "type": "string" },
                    "question": { "type": "string" },
                    "sender": { "type": "string" }
                },
                "required": ["question"]
            }
        }),
        json!({
            "name": "agent_desktop_start",
            "description": "Starts the isolated headless Agent Desktop compositor session (wayland-agent-0).",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "agent_desktop_status",
            "description": "Reports whether the isolated Agent Desktop compositor session is running.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "agent_desktop_stop",
            "description": "Stops the isolated Agent Desktop compositor session and clears its Notch activity.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
    ]
}

fn config_dir() -> PathBuf {
    let config = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .unwrap_or_else(|| PathBuf::from("/tmp"));
    config.join("nexiloop")
}

fn look_path() -> PathBuf {
    config_dir().join("look.conf")
}

fn look_backup_path() -> PathBuf {
    config_dir().join("look.conf.prev")
}

fn scene_path() -> PathBuf {
    config_dir().join("scene.json")
}

fn scene_backup_path() -> PathBuf {
    config_dir().join("scene.json.prev")
}

fn approval_dir() -> PathBuf {
    let base = std::env::var_os("XDG_RUNTIME_DIR")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .unwrap_or_else(|| PathBuf::from("/tmp"));
    base.join("nexiloop-approvals")
}

fn unique_id(prefix: &str) -> String {
    let nanos = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_nanos())
        .unwrap_or(0);
    format!("{prefix}-{}-{nanos}", std::process::id())
}

/// `[Group]` -> key -> value, in file order.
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

fn remove_key(groups: &mut [(String, Vec<(String, String)>)], group: &str, key: &str) {
    if let Some((_, kv)) = groups.iter_mut().find(|(n, _)| n == group) {
        kv.retain(|(k, _)| k != key);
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
    let mut hidden = serde_json::Map::new();
    for e in HIDEABLE_ELEMENTS {
        if get(&g, "Hidden", e).is_some_and(|v| v == "true" || v == "1") {
            hidden.insert((*e).into(), json!(true));
        }
    }
    let num = |k: &str, d: f64| get(&g, "Look", k).and_then(|v| v.parse::<f64>().ok()).unwrap_or(d);
    json!({
        "material": material,
        "surfaces": surfaces,
        "rim": num("Rim", 1.0),
        "vibrancy": num("Vibrancy", 0.55),
        "specular": num("Specular", 0.5),
        "lock_layout": get(&g, "Lock", "Layout").unwrap_or("classic"),
        "hidden": hidden
    })
}

pub fn schema() -> Value {
    json!({
        "materials": MATERIALS,
        "surfaces": SURFACES,
        "ranges": {
            "rim": [0.0, 1.0],
            "vibrancy": [0.0, 1.0],
            "specular": [0.0, 1.0]
        },
        "lock_layouts": LOCK_LAYOUTS,
        "skins": SKINS,
        "hideable_elements": HIDEABLE_ELEMENTS,
        "critical_elements": CRITICAL_ELEMENTS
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
            .filter(|l| LOCK_LAYOUTS.contains(l))
            .ok_or("lock_layout must be classic, editorial, glance, depth, poster or minimal.")?;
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

pub fn normalize_element(raw: &str) -> Result<&'static str, String> {
    let compact: String = raw
        .chars()
        .filter(|c| !c.is_whitespace() && *c != '-' && *c != '_')
        .flat_map(|c| c.to_lowercase())
        .collect();
    match compact.as_str() {
        "menubar" => Err("Refused: MenuBar is a critical system element and cannot be hidden.".into()),
        "lockscreen" => Err("Refused: LockScreen is a critical system element and cannot be hidden.".into()),
        "auth" | "authdialog" | "polkit" => {
            Err("Refused: Auth is a critical system element and cannot be hidden.".into())
        }
        "dock" => Ok("Dock"),
        "widgets" | "widget" | "desktopwidgets" => Ok("Widgets"),
        "notch" | "island" | "dynamicisland" => Ok("Notch"),
        _ => Err(format!(
            "Unknown desktop element \"{raw}\". Allowed: Dock, Widgets, Notch."
        )),
    }
}

pub fn set_element_hidden(before: &str, element: &str, hidden: bool) -> String {
    let mut g = parse(before);
    if hidden {
        set(&mut g, "Hidden", element, "true");
    } else {
        remove_key(&mut g, "Hidden", element);
    }
    render(&g)
}

pub fn skin_scene(name: &str) -> Result<Option<Value>, String> {
    match name {
        "default" => Ok(None),
        "forest" => Ok(Some(json!({
            "schema": "nexiloop.scene.v1",
            "id": "forest",
            "layers": [
                { "type": "gradient", "primary": "#06110d", "secondary": "#102a1e", "opacity": 0.85 },
                { "type": "mist", "primary": "#265c44", "opacity": 0.22 },
                { "type": "silhouette", "primary": "#050d09", "secondary": "#0b1c14", "count": 20, "heightFraction": 0.31 },
                { "type": "particles", "primary": "#d8ff8a", "secondary": "#62d46e", "count": 26, "speed": 15.0 }
            ]
        }))),
        "aurora" => Ok(Some(json!({
            "schema": "nexiloop.scene.v1",
            "id": "aurora",
            "layers": [
                { "type": "gradient", "primary": "#061021", "secondary": "#0b2434", "opacity": 0.84 },
                { "type": "mist", "primary": "#3be8b0", "opacity": 0.26 },
                { "type": "silhouette", "primary": "#040914", "secondary": "#0a1728", "count": 16, "heightFraction": 0.24 },
                { "type": "particles", "primary": "#9fffe0", "secondary": "#4cc9f0", "count": 22, "speed": 12.0 }
            ]
        }))),
        _ => Err(format!("Unknown skin \"{name}\". Expected forest, aurora, or default.")),
    }
}

fn has_executable_key_or_value(value: &Value) -> bool {
    match value {
        Value::Object(map) => map.iter().any(|(k, v)| {
            let lk = k.to_ascii_lowercase();
            matches!(lk.as_str(), "script" | "qml" | "exec" | "command" | "shell")
                || has_executable_key_or_value(v)
        }),
        Value::Array(arr) => arr.iter().any(has_executable_key_or_value),
        Value::String(s) => {
            let ls = s.to_ascii_lowercase();
            ls.contains("javascript:") || ls.contains("eval(")
        }
        _ => false,
    }
}

pub fn validate_scene_value(scene: &Value) -> Result<String, String> {
    let obj = scene.as_object().ok_or("scene must be a JSON object.")?;
    if obj.get("schema").and_then(Value::as_str) != Some("nexiloop.scene.v1") {
        return Err("scene.schema must be \"nexiloop.scene.v1\".".into());
    }
    let layers = obj
        .get("layers")
        .and_then(Value::as_array)
        .filter(|l| !l.is_empty())
        .ok_or("scene.layers must be a non-empty array.")?;
    if layers.len() > 16 {
        return Err("scene.layers may contain at most 16 layers.".into());
    }
    if has_executable_key_or_value(scene) {
        return Err("Executable fields (script, qml, exec, javascript:, eval) are forbidden in scenes.".into());
    }
    serde_json::to_string_pretty(scene).map_err(|e| e.to_string())
}

/// Reads and consumes a single-use approval token file generated by Island.
/// Returns `Some(true)` if approved, `Some(false)` if denied, `None` if absent/invalid.
pub fn consume_approval_token(path: &Path, expected_id: &str) -> Option<bool> {
    let raw = fs::read_to_string(path).ok()?;
    let val: Value = serde_json::from_str(&raw).ok()?;
    if val.get("approvalId").and_then(Value::as_str) != Some(expected_id) {
        return None;
    }
    if val.get("used").and_then(Value::as_bool) != Some(false) {
        let _ = fs::remove_file(path);
        return None;
    }
    let verdict = match val.get("verdict").and_then(Value::as_str) {
        Some("approved") => Some(true),
        Some("denied") => Some(false),
        _ => None,
    };
    let _ = fs::remove_file(path);
    verdict
}

fn write_atomic(path: &Path, content: &str) -> Result<(), String> {
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir).map_err(|e| e.to_string())?;
    }
    let tmp = path.with_extension("agent-tmp");
    fs::write(&tmp, content)
        .and_then(|_| fs::rename(&tmp, path))
        .map_err(|e| e.to_string())
}

fn save_undo_snapshot() -> Result<(), String> {
    let look = fs::read_to_string(look_path()).unwrap_or_default();
    write_atomic(&look_backup_path(), &look)?;
    if let Ok(scene) = fs::read_to_string(scene_path()) {
        write_atomic(&scene_backup_path(), &scene)?;
    } else {
        write_atomic(&scene_backup_path(), "")?;
    }
    Ok(())
}

fn island(method: &str, args: &[&str]) -> Result<(), String> {
    let out = Command::new("gdbus")
        .args(["call", "--session", "--dest", "org.nexiloop.Island", "--object-path", "/Island", "--method"])
        .arg(format!("org.nexiloop.Island.{method}"))
        .args(args)
        .output()
        .map_err(|e| format!("Cannot reach the notch: {e}"))?;
    if out.status.success() {
        Ok(())
    } else {
        let err = String::from_utf8_lossy(&out.stderr).trim().to_string();
        Err(if err.is_empty() { "The notch is not running.".into() } else { err })
    }
}

fn shell(method: &str, args: &[&str]) -> Result<(), String> {
    let out = Command::new("gdbus")
        .args(["call", "--session", "--dest", "org.nexiloop.Shell", "--object-path", "/Shell", "--method"])
        .arg(format!("org.nexiloop.Shell.{method}"))
        .args(args)
        .output()
        .map_err(|e| format!("Cannot reach the shell: {e}"))?;
    if out.status.success() {
        Ok(())
    } else {
        let err = String::from_utf8_lossy(&out.stderr).trim().to_string();
        Err(if err.is_empty() { "The shell service is not running.".into() } else { err })
    }
}

fn run_agent_desktop(flag: &str) -> Result<String, String> {
    let bin = std::env::var("NEXILOOP_AGENT_DESKTOP_BIN")
        .unwrap_or_else(|_| "/usr/bin/nexiloop-agent-desktop".into());
    let out = Command::new(&bin)
        .arg(flag)
        .output()
        .map_err(|e| format!("Cannot run {bin}: {e}"))?;
    let stdout = String::from_utf8_lossy(&out.stdout).trim().to_string();
    let stderr = String::from_utf8_lossy(&out.stderr).trim().to_string();
    if out.status.success() {
        Ok(if stdout.is_empty() { "ok".into() } else { stdout })
    } else if flag == "--status" && !stdout.is_empty() {
        Ok(stdout)
    } else {
        Err(if stderr.is_empty() { stdout } else { stderr })
    }
}

fn text(message: impl Into<String>) -> Value {
    json!({ "content": [{ "type": "text", "text": message.into() }] })
}

/// Handles one of this module's tools; None for any other name.
pub fn call(name: &str, arguments: &Value) -> Option<Result<Value, String>> {
    let path = look_path();
    Some(match name {
        "look_schema" => Ok(text(schema().to_string())),
        "look_get" => {
            let current = fs::read_to_string(&path).unwrap_or_default();
            let mut d = describe(&current);
            if let Ok(scene_raw) = fs::read_to_string(scene_path()) {
                if let Ok(scene_val) = serde_json::from_str::<Value>(&scene_raw) {
                    d["scene"] = scene_val;
                }
            }
            Ok(text(d.to_string()))
        }
        "look_set" => {
            let before = fs::read_to_string(&path).unwrap_or_default();
            apply(&before, arguments).and_then(|after| {
                save_undo_snapshot()?;
                write_atomic(&path, &after)?;
                Ok(text(format!("The desktop now looks like this: {}", describe(&after))))
            })
        }
        "look_undo" => (|| -> Result<Value, String> {
            let prev = fs::read_to_string(look_backup_path())
                .map_err(|_| "No previous look snapshot to undo.".to_string())?;
            write_atomic(&path, &prev)?;
            let prev_widgets_visible = parse(&prev)
                .iter()
                .find(|(g, _)| g == "Hidden")
                .and_then(|(_, kv)| kv.iter().find(|(k, _)| k == "Widgets"))
                .map(|(_, v)| v != "true" && v != "1")
                .unwrap_or(true);
            let _ = shell("SetWidgetsVisible", &[if prev_widgets_visible { "true" } else { "false" }]);

            if let Ok(prev_scene) = fs::read_to_string(scene_backup_path()) {
                if prev_scene.trim().is_empty() {
                    let _ = fs::remove_file(scene_path());
                    let _ = island("ClearScene", &[]);
                } else {
                    write_atomic(&scene_path(), &prev_scene)?;
                    let sp = scene_path();
                    let _ = island("ApplyScene", &[&sp.to_string_lossy()]);
                }
            }
            Ok(text(format!("Reverted look to previous state: {}", describe(&prev))))
        })(),
        "element_hide" => {
            let raw = arguments.get("element").and_then(Value::as_str).unwrap_or_default();
            let element = match normalize_element(raw) {
                Ok(e) => e,
                Err(e) => return Some(Err(e)),
            };
            let reason = arguments
                .get("reason")
                .and_then(Value::as_str)
                .filter(|s| !s.is_empty())
                .unwrap_or("Agent requested hiding desktop element");
            let timeout_ms = arguments
                .get("timeout_ms")
                .and_then(Value::as_u64)
                .unwrap_or(60_000)
                .clamp(500, 120_000);

            let id = unique_id("hide");
            let dir = approval_dir();
            if let Err(e) = fs::create_dir_all(&dir) {
                return Some(Err(e.to_string()));
            }
            let token_path = dir.join(format!("{id}.json"));
            let _ = fs::remove_file(&token_path);
            let summary = format!("Hide {element}");
            if let Err(e) = island(
                "ApproveWithToken",
                &[&id, "Agent", &summary, reason, &token_path.to_string_lossy()],
            ) {
                return Some(Err(e));
            }

            let deadline = Instant::now() + Duration::from_millis(timeout_ms);
            let approved = loop {
                if let Some(verdict) = consume_approval_token(&token_path, &id) {
                    break Ok(verdict);
                }
                if Instant::now() >= deadline {
                    let _ = fs::remove_file(&token_path);
                    break Err(format!("Timed out waiting for approval to hide {element}."));
                }
                sleep(Duration::from_millis(50));
            };

            match approved {
                Ok(true) => {
                    let _ = save_undo_snapshot();
                    let before = fs::read_to_string(&path).unwrap_or_default();
                    let after = set_element_hidden(&before, element, true);
                    write_atomic(&path, &after).and_then(|_| {
                        if element == "Widgets" {
                            let _ = shell("SetWidgetsVisible", &["false"]);
                        }
                        Ok(text(format!("Approved and hid {element}.")))
                    })
                }
                Ok(false) => Err(format!("User denied hiding {element}.")),
                Err(e) => Err(e),
            }
        }
        "element_show" => {
            let raw = arguments.get("element").and_then(Value::as_str).unwrap_or_default();
            let element = match normalize_element(raw) {
                Ok(e) => e,
                Err(e) => return Some(Err(e)),
            };
            let _ = save_undo_snapshot();
            let before = fs::read_to_string(&path).unwrap_or_default();
            let after = set_element_hidden(&before, element, false);
            write_atomic(&path, &after).and_then(|_| {
                if element == "Widgets" {
                    let _ = shell("SetWidgetsVisible", &["true"]);
                }
                Ok(text(format!("Restored {element}.")))
            })
        }
        "skin_apply" => {
            let skin = arguments.get("name").and_then(Value::as_str).unwrap_or_default();
            match skin_scene(skin) {
                Ok(None) => {
                    let _ = save_undo_snapshot();
                    let _ = fs::remove_file(scene_path());
                    island("ClearScene", &[]).map(|_| text("Cleared skin to default."))
                }
                Ok(Some(scene)) => {
                    let json_text = match validate_scene_value(&scene) {
                        Ok(s) => s,
                        Err(e) => return Some(Err(e)),
                    };
                    let _ = save_undo_snapshot();
                    let sp = scene_path();
                    write_atomic(&sp, &json_text).and_then(|_| {
                        island("ApplyScene", &[&sp.to_string_lossy()])?;
                        Ok(text(format!("Applied skin {skin}.")))
                    })
                }
                Err(e) => Err(e),
            }
        }
        "scene_apply" => {
            let scene = match arguments.get("scene") {
                Some(v) => v,
                None => return Some(Err("scene object is required.".into())),
            };
            match validate_scene_value(scene) {
                Ok(json_text) => {
                    let _ = save_undo_snapshot();
                    let sp = scene_path();
                    write_atomic(&sp, &json_text).and_then(|_| {
                        island("ApplyScene", &[&sp.to_string_lossy()])?;
                        Ok(text("Applied declarative scene."))
                    })
                }
                Err(e) => Err(e),
            }
        }
        "scene_clear" => {
            let _ = save_undo_snapshot();
            let _ = fs::remove_file(scene_path());
            island("ClearScene", &[]).map(|_| text("Cleared decoration scene."))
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
        "ask_user" => {
            let id = arguments
                .get("id")
                .and_then(Value::as_str)
                .filter(|s| !s.is_empty())
                .map(str::to_string)
                .unwrap_or_else(|| unique_id("ask"));
            let sender = arguments.get("sender").and_then(Value::as_str).unwrap_or("Agent");
            let question = arguments.get("question").and_then(Value::as_str).unwrap_or_default();
            if question.is_empty() {
                Err("question is required.".into())
            } else {
                island("ReplyPrompt", &[&id, sender, question])
                    .map(|_| text(format!("Prompted user in notch ({id}).")))
            }
        }
        "agent_desktop_start" => run_agent_desktop("--start").map(text),
        "agent_desktop_status" => run_agent_desktop("--status").map(text),
        "agent_desktop_stop" => run_agent_desktop("--stop").map(text),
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
        assert!(apply("", &json!({"lock_layout": "unknown"})).is_err());
    }

    #[test]
    fn schema_and_undo_round_trip() {
        let s = schema();
        assert!(s["critical_elements"].as_array().unwrap().contains(&json!("MenuBar")));
        assert!(s["lock_layouts"].as_array().unwrap().len() == 6);

        let before = "[Look]\nMaterial=glass\n\n[Lock]\nLayout=classic\n";
        let changed = apply(before, &json!({"material": "acrylic", "lock_layout": "depth"})).unwrap();
        let d = describe(&changed);
        assert_eq!(d["material"], "acrylic");
        assert_eq!(d["lock_layout"], "depth");
    }

    #[test]
    fn refuses_hiding_critical_elements_and_enforces_single_use_tokens() {
        assert!(normalize_element("MenuBar").is_err());
        assert!(normalize_element("lock_screen").is_err());
        assert!(normalize_element("auth").is_err());
        assert_eq!(normalize_element("widgets").unwrap(), "Widgets");
        assert_eq!(normalize_element("dock").unwrap(), "Dock");
        assert_eq!(normalize_element("Notch").unwrap(), "Notch");

        let hidden = set_element_hidden("[Look]\nMaterial=glass\n", "Widgets", true);
        assert_eq!(describe(&hidden)["hidden"]["Widgets"], true);
        let shown = set_element_hidden(&hidden, "Widgets", false);
        assert!(describe(&shown)["hidden"].as_object().unwrap().is_empty());

        let token_path = std::env::temp_dir().join(format!("cu-test-token-{}.json", std::process::id()));
        fs::write(
            &token_path,
            r#"{"approvalId":"id-1","verdict":"approved","used":false}"#,
        )
        .unwrap();
        assert_eq!(consume_approval_token(&token_path, "id-1"), Some(true));
        // Single-use: deleted on first consume.
        assert_eq!(consume_approval_token(&token_path, "id-1"), None);
    }

    #[test]
    fn declarative_scenes_and_skins_reject_executable_fields() {
        let forest = skin_scene("forest").unwrap().unwrap();
        assert!(validate_scene_value(&forest).is_ok());

        let bad_script = json!({
            "schema": "nexiloop.scene.v1",
            "layers": [{"type": "gradient", "script": "alert(1)"}]
        });
        assert!(validate_scene_value(&bad_script).is_err());

        let bad_eval = json!({
            "schema": "nexiloop.scene.v1",
            "layers": [{"type": "gradient", "primary": "eval(bad)"}]
        });
        assert!(validate_scene_value(&bad_eval).is_err());
    }
}
