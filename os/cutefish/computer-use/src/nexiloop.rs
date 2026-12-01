// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

//! nexiloopOS desktop customisation, skins, declarative Skia decoration scenes,
//! approval-gated visibility controls, multi-step transactional undo, and
//! isolated nested Agent Desktop MCP tools added to `cutefish-computer-use`.

use serde_json::{json, Map, Value};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::time::{SystemTime, UNIX_EPOCH};

const ALLOWED_MATERIALS: &[&str] = &["normal", "acrylic", "glass"];
const ALLOWED_SURFACES: &[&str] = &["topBar", "dock", "controlCenter", "finder", "notch", "overlays"];
const ALLOWED_ACCENTS: &[&str] = &["blue", "red", "green", "purple", "pink", "orange", "grey"];
const ALLOWED_LOCK_LAYOUTS: &[&str] = &["depth", "lyrics", "queue", "classic", "editorial", "glance"];
const ALLOWED_BAR_STYLES: &[&str] = &["menubar", "compact", "hidden"];
const ALLOWED_DOCK_POSITIONS: &[&str] = &["bottom", "left", "right"];

/// Elements that can NEVER be hidden by an agent (hard security/safety boundary).
const CRITICAL_ELEMENTS: &[&str] = &[
    "power",
    "lock",
    "lock_screen",
    "stop_agent",
    "stop_recording",
    "polkit",
    "security_prompt",
    "approval_prompt",
];

/// Consequential elements that require explicit single-use user approval before hiding.
const CONSEQUENTIAL_ELEMENTS: &[&str] = &["top_bar", "menu_bar", "dock", "notch"];

#[derive(Debug, Clone)]
pub struct StatePaths {
    pub config_root: PathBuf,
    pub state_root: PathBuf,
    pub share_root: PathBuf,
}

impl StatePaths {
    pub fn from_env() -> Self {
        let home = std::env::var_os("HOME")
            .map(PathBuf::from)
            .unwrap_or_else(|| PathBuf::from("/tmp"));
        let config_root = std::env::var_os("XDG_CONFIG_HOME")
            .map(PathBuf::from)
            .unwrap_or_else(|| home.join(".config"));
        let state_root = std::env::var_os("XDG_STATE_HOME")
            .map(PathBuf::from)
            .unwrap_or_else(|| home.join(".local/state"));
        Self {
            config_root,
            state_root,
            share_root: PathBuf::from("/usr/share/nexiloop"),
        }
    }

    pub fn look_json(&self) -> PathBuf {
        self.config_root.join("nexiloop/look.json")
    }

    pub fn solyra_look_json(&self) -> PathBuf {
        self.config_root.join("solyra/look.json")
    }

    pub fn cutefish_shell_conf(&self) -> PathBuf {
        self.config_root.join("cutefish/shell.conf")
    }

    pub fn scene_json(&self) -> PathBuf {
        self.config_root.join("nexiloop/active-scene.json")
    }

    pub fn history_json(&self) -> PathBuf {
        self.state_root.join("nexiloop/customisation-history.json")
    }

    pub fn approvals_dir(&self) -> PathBuf {
        self.state_root.join("nexiloop/approvals")
    }

    pub fn questions_dir(&self) -> PathBuf {
        self.state_root.join("nexiloop/questions")
    }
}

pub fn extra_tools() -> Vec<Value> {
    vec![
        json!({
            "name": "desktop_look_schema",
            "description": "Returns the allowed nexiloopOS look tokens, materials (normal/acrylic/glass), per-surface override keys, accents, lock layouts, and declarative scene schema.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "desktop_get_look",
            "description": "Returns the active nexiloopOS desktop appearance, Cutefish material overrides, active skin/scene, and undo depth.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "desktop_set_look",
            "description": "Applies validated nexiloopOS appearance changes (appearanceMode, componentAppearance, dark, accentName, glass, barStyle, dockPosition, dockMagnify, lockLayout, reduceTransparency, stageManager) atomically with verification and multi-step undo.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "patch": { "type": "object", "description": "Validated look token patch." },
                    "summary": { "type": "string", "description": "Short human-readable description for undo history." },
                    "approval_id": { "type": "string", "description": "Single-use approval token ID if a consequential change was gated." }
                },
                "required": ["patch"]
            }
        }),
        json!({
            "name": "desktop_set_element_visibility",
            "description": "Hides or shows a shell element. Critical safety/security elements (power, lock, stop_agent, polkit) are unconditionally refused; consequential elements (top_bar, dock, notch) require explicit user approval.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "element": { "type": "string" },
                    "visible": { "type": "boolean" },
                    "approval_id": { "type": "string" }
                },
                "required": ["element", "visible"]
            }
        }),
        json!({
            "name": "desktop_apply_skin",
            "description": "Applies a curated nexiloopOS skin (such as 'forest' or 'default') across desktop surfaces and declarative Skia decorations.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "skin": { "type": "string", "description": "Skin ID (e.g. 'forest', 'default')." },
                    "surfaces": { "type": "array", "items": { "type": "string" }, "description": "Optional subset of surfaces to skin." }
                },
                "required": ["skin"]
            }
        }),
        json!({
            "name": "desktop_set_scene",
            "description": "Installs a declarative Skia decoration scene (schema 'nexiloop.scene.v1': gradients, mist, SVG silhouettes, particles — zero executable code) rendered directly by nexiloop-compositor.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "scene": { "type": "object" }
                },
                "required": ["scene"]
            }
        }),
        json!({
            "name": "desktop_undo_look",
            "description": "Reverts the last transactional desktop appearance/skin/scene change and verifies disk readback.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "desktop_ask_user",
            "description": "Displays a structured prompt in the Notch / shell approval queue asking the user to choose or approve an action.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "title": { "type": "string" },
                    "message": { "type": "string" },
                    "options": { "type": "array", "items": { "type": "string" } }
                },
                "required": ["title", "message"]
            }
        }),
        json!({
            "name": "agent_desktop_launch",
            "description": "Starts an isolated nested nexiloop-compositor Agent Desktop instance on its own Wayland socket so agents operate without disturbing the user's pointer or active windows.",
            "inputSchema": {
                "type": "object",
                "properties": {
                    "width": { "type": "integer", "minimum": 640, "maximum": 3840, "default": 1280 },
                    "height": { "type": "integer", "minimum": 480, "maximum": 2160, "default": 800 }
                }
            }
        }),
    ]
}

pub fn is_nexiloop_tool(name: &str) -> bool {
    matches!(
        name,
        "desktop_look_schema"
            | "desktop_get_look"
            | "desktop_set_look"
            | "desktop_set_element_visibility"
            | "desktop_apply_skin"
            | "desktop_set_scene"
            | "desktop_undo_look"
            | "desktop_ask_user"
            | "agent_desktop_launch"
    )
}

pub fn is_read_only(name: &str) -> bool {
    matches!(name, "desktop_look_schema" | "desktop_get_look")
}

fn now_id(prefix: &str) -> String {
    let nanos = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos();
    format!("{prefix}-{:x}", nanos & 0xffff_ffff_ffff)
}

fn atomic_write(path: &Path, bytes: &[u8]) -> Result<(), String> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| format!("create dir failed: {e}"))?;
    }
    let tmp = path.with_extension("tmp-nxp");
    fs::write(&tmp, bytes).map_err(|e| format!("write failed: {e}"))?;
    fs::rename(&tmp, path).map_err(|e| format!("rename failed: {e}"))?;
    Ok(())
}

fn default_look() -> Map<String, Value> {
    let mut comp = Map::new();
    for s in ALLOWED_SURFACES {
        comp.insert((*s).into(), json!("inherit"));
    }
    let mut m = Map::new();
    m.insert("appearanceMode".into(), json!("glass"));
    m.insert("componentAppearance".into(), Value::Object(comp));
    m.insert("dark".into(), json!(true));
    m.insert("accentName".into(), json!("blue"));
    m.insert("glass".into(), json!(50));
    m.insert("barStyle".into(), json!("menubar"));
    m.insert("dockPosition".into(), json!("bottom"));
    m.insert("dockMagnify".into(), json!(true));
    m.insert("dockAutoHide".into(), json!(false));
    m.insert("lockLayout".into(), json!("depth"));
    m.insert("reduceTransparency".into(), json!(false));
    m.insert("increasedContrast".into(), json!(false));
    m.insert("stageManager".into(), json!(false));
    m.insert("activeSkin".into(), json!("default"));
    m
}

fn read_look(paths: &StatePaths) -> Map<String, Value> {
    let mut base = default_look();
    for p in [paths.look_json(), paths.solyra_look_json()] {
        if let Ok(text) = fs::read_to_string(&p) {
            if let Ok(Value::Object(obj)) = serde_json::from_str::<Value>(&text) {
                for (k, v) in obj {
                    base.insert(k, v);
                }
                break;
            }
        }
    }
    base
}

fn sync_cutefish_shell_conf(paths: &StatePaths, look: &Map<String, Value>) -> Result<(), String> {
    let mut sections: BTreeMap<String, BTreeMap<String, String>> = BTreeMap::new();
    if let Ok(existing) = fs::read_to_string(paths.cutefish_shell_conf()) {
        let mut cur = "General".to_string();
        for raw in existing.lines() {
            let line = raw.trim();
            if line.starts_with('[') && line.ends_with(']') {
                cur = line[1..line.len() - 1].trim().to_string();
            } else if let Some((k, v)) = line.split_once('=') {
                sections
                    .entry(cur.clone())
                    .or_default()
                    .insert(k.trim().to_string(), v.trim().to_string());
            }
        }
    }
    if let Some(m) = look.get("appearanceMode").and_then(Value::as_str) {
        sections.entry("Material".into()).or_default().insert("Mode".into(), m.into());
    }
    if let Some(g) = look.get("glass").and_then(Value::as_u64) {
        sections.entry("Material".into()).or_default().insert("GlassIntensity".into(), g.to_string());
    }
    if let Some(b) = look.get("barStyle").and_then(Value::as_str) {
        sections.entry("MenuBar".into()).or_default().insert("Style".into(), b.into());
    }
    if let Some(d) = look.get("dockPosition").and_then(Value::as_str) {
        sections.entry("Dock".into()).or_default().insert("Direction".into(), d.into());
    }
    if let Some(l) = look.get("lockLayout").and_then(Value::as_str) {
        sections.entry("LockScreen".into()).or_default().insert("Layout".into(), l.into());
    }
    if let Some(sm) = look.get("stageManager").and_then(Value::as_bool) {
        sections.entry("WindowManager".into()).or_default().insert("StageManager".into(), sm.to_string());
    }
    if let Some(Value::Object(comp)) = look.get("componentAppearance") {
        for (k, v) in comp {
            if let Some(sv) = v.as_str() {
                sections.entry("MaterialOverrides".into()).or_default().insert(k.clone(), sv.into());
            }
        }
    }
    let mut out = String::new();
    for (sec, kv) in sections {
        out.push_str(&format!("[{sec}]\n"));
        for (k, v) in kv {
            out.push_str(&format!("{k}={v}\n"));
        }
        out.push('\n');
    }
    atomic_write(&paths.cutefish_shell_conf(), out.as_bytes())
}

fn validate_patch(patch: &Map<String, Value>) -> Result<(), String> {
    if patch.is_empty() {
        return Err("Patch must contain at least one allowed look key.".into());
    }
    for (k, v) in patch {
        match k.as_str() {
            "appearanceMode" => {
                let s = v.as_str().ok_or("appearanceMode must be a string")?;
                if !ALLOWED_MATERIALS.contains(&s) {
                    return Err(format!("Invalid appearanceMode '{s}'"));
                }
            }
            "componentAppearance" => {
                let obj = v.as_object().ok_or("componentAppearance must be an object")?;
                for (surf, mode) in obj {
                    if !ALLOWED_SURFACES.contains(&surf.as_str()) {
                        return Err(format!("Unknown surface override '{surf}'"));
                    }
                    let ms = mode.as_str().ok_or("surface override must be a string")?;
                    if ms != "inherit" && !ALLOWED_MATERIALS.contains(&ms) {
                        return Err(format!("Invalid material '{ms}' for surface '{surf}'"));
                    }
                }
            }
            "dark" | "dockMagnify" | "dockAutoHide" | "reduceTransparency" | "increasedContrast"
            | "stageManager" | "hideNotch" => {
                if !v.is_boolean() {
                    return Err(format!("Key '{k}' must be a boolean"));
                }
            }
            "glass" => {
                let n = v.as_u64().ok_or("glass must be an integer 0..=100")?;
                if n > 100 {
                    return Err("glass must be in 0..=100".into());
                }
            }
            "accentName" => {
                let s = v.as_str().ok_or("accentName must be a string")?;
                if !ALLOWED_ACCENTS.contains(&s) {
                    return Err(format!("Invalid accentName '{s}'"));
                }
            }
            "barStyle" => {
                let s = v.as_str().ok_or("barStyle must be a string")?;
                if !ALLOWED_BAR_STYLES.contains(&s) {
                    return Err(format!("Invalid barStyle '{s}'"));
                }
            }
            "dockPosition" => {
                let s = v.as_str().ok_or("dockPosition must be a string")?;
                if !ALLOWED_DOCK_POSITIONS.contains(&s) {
                    return Err(format!("Invalid dockPosition '{s}'"));
                }
            }
            "lockLayout" => {
                let s = v.as_str().ok_or("lockLayout must be a string")?;
                if !ALLOWED_LOCK_LAYOUTS.contains(&s) {
                    return Err(format!("Invalid lockLayout '{s}'"));
                }
            }
            "activeSkin" => {
                let s = v.as_str().ok_or("activeSkin must be a string")?;
                if s.is_empty() || s.len() > 32 || !s.chars().all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_') {
                    return Err(format!("Invalid activeSkin '{s}'"));
                }
            }
            other => {
                return Err(format!("Rejected unknown or protected key '{other}'."));
            }
        }
    }
    Ok(())
}

fn check_or_issue_approval(
    paths: &StatePaths,
    approval_id: Option<&str>,
    summary: &str,
    reason: &str,
    proposed: Value,
) -> Result<Option<Value>, String> {
    if let Some(id) = approval_id {
        let token_path = paths.approvals_dir().join(format!("{id}.json"));
        if let Ok(text) = fs::read_to_string(&token_path) {
            if let Ok(mut tok) = serde_json::from_str::<Value>(&text) {
                let approved = tok["verdict"].as_str() == Some("approved");
                let used = tok["used"].as_bool().unwrap_or(false);
                if approved && !used {
                    tok["used"] = json!(true);
                    let _ = atomic_write(&token_path, serde_json::to_string_pretty(&tok).unwrap().as_bytes());
                    return Ok(None);
                }
                return Err(format!("Approval token '{id}' is denied, pending, or already consumed."));
            }
        }
        return Err(format!("Unknown approval token '{id}'."));
    }

    let id = now_id("apr");
    let token_path = paths.approvals_dir().join(format!("{id}.json"));
    let req = json!({
        "approvalId": id,
        "status": "approval_required",
        "verdict": "pending",
        "used": false,
        "tier": "consequential",
        "tierReason": reason,
        "summary": summary,
        "proposed": proposed
    });
    atomic_write(&token_path, serde_json::to_string_pretty(&req).unwrap().as_bytes())?;
    // Notify live forked Cutefish compositor Notch (Priority-5 Approval banner) when running in a session.
    notify_island_dbus(&[
        "PresentApproval",
        "sssss",
        &id,
        "nexiloop-agent",
        summary,
        reason,
        &token_path.to_string_lossy(),
    ]);
    Ok(Some(json!({
        "ok": false,
        "status": "approval_required",
        "approvalId": req["approvalId"],
        "tokenFile": token_path.to_string_lossy(),
        "tier": "consequential",
        "tierReason": reason,
        "summary": summary
    })))
}

fn notify_island_dbus(args: &[&str]) {
    if std::env::var_os("DBUS_SESSION_BUS_ADDRESS").is_none() {
        return;
    }
    let _ = Command::new("busctl")
        .args(["--user", "call", "org.nexiloop.Island", "/Island", "org.nexiloop.Island"])
        .args(args)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn();
}

fn validate_declarative_scene(scene: &Value) -> Result<(), String> {
    let obj = scene.as_object().ok_or("Scene must be a JSON object")?;
    if obj.get("schema").and_then(Value::as_str) != Some("nexiloop.scene.v1") {
        return Err("Scene schema must be 'nexiloop.scene.v1'.".into());
    }
    // Enforce zero executable code: reject script/js/qml/command keys anywhere.
    let raw = serde_json::to_string(scene).unwrap_or_default().to_ascii_lowercase();
    for forbidden in ["\"script\"", "\"qml\"", "\"command\"", "\"exec\"", "javascript:"] {
        if raw.contains(forbidden) {
            return Err(format!("Declarative scenes cannot contain executable field {forbidden}."));
        }
    }
    let layers = obj
        .get("layers")
        .and_then(Value::as_array)
        .ok_or("Scene must include a 'layers' array")?;
    if layers.len() > 16 {
        return Err("Scene may contain at most 16 layers.".into());
    }
    for layer in layers {
        let lt = layer
            .get("type")
            .and_then(Value::as_str)
            .ok_or("Each layer requires a string 'type'")?;
        if !matches!(lt, "gradient" | "mist" | "silhouette" | "particles" | "svg_path") {
            return Err(format!("Unsupported declarative layer type '{lt}'"));
        }
    }
    Ok(())
}

fn push_history(paths: &StatePaths, prev_look: &Map<String, Value>, summary: &str) -> Result<String, String> {
    let mut list: Vec<Value> = fs::read_to_string(paths.history_json())
        .ok()
        .and_then(|t| serde_json::from_str(&t).ok())
        .unwrap_or_default();
    let tx = now_id("tx");
    list.push(json!({
        "transactionId": tx,
        "summary": summary,
        "previousLook": Value::Object(prev_look.clone())
    }));
    if list.len() > 50 {
        let drop_n = list.len() - 50;
        list.drain(0..drop_n);
    }
    atomic_write(&paths.history_json(), serde_json::to_string_pretty(&list).unwrap().as_bytes())?;
    Ok(tx)
}

fn commit_look(paths: &StatePaths, new_look: &Map<String, Value>) -> Result<(), String> {
    let prev_look_bytes = fs::read(paths.look_json()).ok();
    let prev_shell_bytes = fs::read(paths.cutefish_shell_conf()).ok();
    let payload = serde_json::to_string_pretty(&Value::Object(new_look.clone())).unwrap() + "\n";

    let write_res = atomic_write(&paths.look_json(), payload.as_bytes())
        .and_then(|_| {
            let _ = atomic_write(&paths.solyra_look_json(), payload.as_bytes());
            sync_cutefish_shell_conf(paths, new_look)
        })
        .and_then(|_| {
            let readback = fs::read_to_string(paths.look_json())
                .map_err(|e| format!("readback failed: {e}"))?;
            let parsed: Value = serde_json::from_str(&readback)
                .map_err(|e| format!("readback parse failed: {e}"))?;
            if parsed != Value::Object(new_look.clone()) {
                return Err("readback mismatch".into());
            }
            Ok(())
        });

    if let Err(err) = write_res {
        if let Some(b) = prev_look_bytes {
            let _ = atomic_write(&paths.look_json(), &b);
        }
        if let Some(b) = prev_shell_bytes {
            let _ = atomic_write(&paths.cutefish_shell_conf(), &b);
        }
        return Err(format!("Transactional write failed and rolled back: {err}"));
    }
    Ok(())
}

pub fn call_with_paths(paths: &StatePaths, name: &str, args: &Value) -> Result<Value, String> {
    match name {
        "desktop_look_schema" => Ok(json!({
            "materials": ALLOWED_MATERIALS,
            "surfaces": ALLOWED_SURFACES,
            "accents": ALLOWED_ACCENTS,
            "barStyles": ALLOWED_BAR_STYLES,
            "dockPositions": ALLOWED_DOCK_POSITIONS,
            "lockLayouts": ALLOWED_LOCK_LAYOUTS,
            "criticalElementsRefused": CRITICAL_ELEMENTS,
            "consequentialElementsApprovalGated": CONSEQUENTIAL_ELEMENTS,
            "sceneSchema": "nexiloop.scene.v1",
            "sceneLayerTypes": ["gradient", "mist", "silhouette", "particles", "svg_path"]
        })),
        "desktop_get_look" => {
            let look = read_look(paths);
            let hist_len = fs::read_to_string(paths.history_json())
                .ok()
                .and_then(|t| serde_json::from_str::<Vec<Value>>(&t).ok())
                .map(|v| v.len())
                .unwrap_or(0);
            let active_scene = fs::read_to_string(paths.scene_json())
                .ok()
                .and_then(|t| serde_json::from_str::<Value>(&t).ok());
            Ok(json!({
                "ok": true,
                "look": Value::Object(look),
                "activeScene": active_scene,
                "undoDepth": hist_len
            }))
        }
        "desktop_set_look" => {
            let patch = args
                .get("patch")
                .and_then(Value::as_object)
                .ok_or("Missing object 'patch'")?;
            validate_patch(patch)?;
            let summary = args
                .get("summary")
                .and_then(Value::as_str)
                .unwrap_or("Update desktop look");
            let approval_id = args.get("approval_id").and_then(Value::as_str);

            if patch.get("barStyle").and_then(Value::as_str) == Some("hidden") {
                if let Some(gate) = check_or_issue_approval(
                    paths,
                    approval_id,
                    "Hide top bar",
                    "Hiding the desktop top bar removes primary menu and system status navigation.",
                    Value::Object(patch.clone()),
                )? {
                    return Ok(gate);
                }
            }

            let prev = read_look(paths);
            let mut next = prev.clone();
            for (k, v) in patch {
                if k == "componentAppearance" {
                    let mut comp = next
                        .get("componentAppearance")
                        .and_then(Value::as_object)
                        .cloned()
                        .unwrap_or_default();
                    if let Some(po) = v.as_object() {
                        for (sk, sv) in po {
                            comp.insert(sk.clone(), sv.clone());
                        }
                    }
                    next.insert(k.clone(), Value::Object(comp));
                } else {
                    next.insert(k.clone(), v.clone());
                }
            }
            let tx = push_history(paths, &prev, summary)?;
            commit_look(paths, &next)?;
            Ok(json!({
                "ok": true,
                "transactionId": tx,
                "verified": true,
                "look": Value::Object(next)
            }))
        }
        "desktop_set_element_visibility" => {
            let elem = args
                .get("element")
                .and_then(Value::as_str)
                .ok_or("Missing 'element'")?
                .trim()
                .to_ascii_lowercase();
            let visible = args
                .get("visible")
                .and_then(Value::as_bool)
                .ok_or("Missing boolean 'visible'")?;
            if !visible && CRITICAL_ELEMENTS.contains(&elem.as_str()) {
                return Err(format!(
                    "Refused: '{elem}' is a critical safety/security element and cannot be hidden."
                ));
            }
            if !visible && CONSEQUENTIAL_ELEMENTS.contains(&elem.as_str()) {
                let approval_id = args.get("approval_id").and_then(Value::as_str);
                if let Some(gate) = check_or_issue_approval(
                    paths,
                    approval_id,
                    &format!("Hide {elem}"),
                    &format!("Hiding '{elem}' changes primary desktop navigation and requires user consent."),
                    json!({ "element": elem, "visible": false }),
                )? {
                    return Ok(gate);
                }
            }
            let mut patch = Map::new();
            match elem.as_str() {
                "top_bar" | "menu_bar" => {
                    patch.insert("barStyle".into(), json!(if visible { "menubar" } else { "hidden" }));
                }
                "dock" => {
                    patch.insert("dockAutoHide".into(), json!(!visible));
                }
                "notch" => {
                    patch.insert("hideNotch".into(), json!(!visible));
                }
                _ => return Err(format!("Unsupported visibility target '{elem}'.")),
            }
            let prev = read_look(paths);
            let mut next = prev.clone();
            for (k, v) in patch {
                next.insert(k, v);
            }
            let tx = push_history(paths, &prev, &format!("Set {elem} visible={visible}"))?;
            commit_look(paths, &next)?;
            Ok(json!({ "ok": true, "transactionId": tx, "element": elem, "visible": visible }))
        }
        "desktop_apply_skin" => {
            let skin = args.get("skin").and_then(Value::as_str).ok_or("Missing 'skin'")?.trim();
            let prev = read_look(paths);
            let mut next = prev.clone();
            if skin.eq_ignore_ascii_case("default") {
                next.insert("activeSkin".into(), json!("default"));
                next.insert("accentName".into(), json!("blue"));
                let _ = fs::remove_file(paths.scene_json());
                notify_island_dbus(&["ClearScene"]);
            } else if skin.eq_ignore_ascii_case("forest") {
                next.insert("activeSkin".into(), json!("forest"));
                next.insert("accentName".into(), json!("green"));
                let scene_src = paths.share_root.join("skins/forest/scene.json");
                let scene = if let Ok(text) = fs::read_to_string(&scene_src) {
                    serde_json::from_str::<Value>(&text).unwrap_or_else(|_| default_forest_scene())
                } else {
                    default_forest_scene()
                };
                validate_declarative_scene(&scene)?;
                atomic_write(&paths.scene_json(), serde_json::to_string_pretty(&scene).unwrap().as_bytes())?;
                let sp = paths.scene_json().to_string_lossy().to_string();
                notify_island_dbus(&["ApplyScene", "s", &sp]);
            } else {
                return Err(format!("Unknown skin '{skin}'. Supported: default, forest."));
            }
            let tx = push_history(paths, &prev, &format!("Apply skin '{skin}'"))?;
            commit_look(paths, &next)?;
            notify_island_dbus(&["ReloadLook"]);
            Ok(json!({ "ok": true, "transactionId": tx, "skin": skin, "look": Value::Object(next) }))
        }
        "desktop_set_scene" => {
            let scene = args.get("scene").ok_or("Missing 'scene' object")?;
            validate_declarative_scene(scene)?;
            atomic_write(&paths.scene_json(), serde_json::to_string_pretty(scene).unwrap().as_bytes())?;
            let sp = paths.scene_json().to_string_lossy().to_string();
            notify_island_dbus(&["ApplyScene", "s", &sp]);
            Ok(json!({ "ok": true, "schema": "nexiloop.scene.v1", "path": sp }))
        }
        "desktop_undo_look" => {
            let mut list: Vec<Value> = fs::read_to_string(paths.history_json())
                .ok()
                .and_then(|t| serde_json::from_str(&t).ok())
                .unwrap_or_default();
            let last = list.pop().ok_or("No appearance history to undo.")?;
            let prev_obj = last["previousLook"]
                .as_object()
                .cloned()
                .ok_or("Corrupted history entry.")?;
            commit_look(paths, &prev_obj)?;
            atomic_write(&paths.history_json(), serde_json::to_string_pretty(&list).unwrap().as_bytes())?;
            Ok(json!({
                "ok": true,
                "undoneTransactionId": last["transactionId"],
                "revertedSummary": last["summary"],
                "remainingHistory": list.len(),
                "look": Value::Object(prev_obj)
            }))
        }
        "desktop_ask_user" => {
            let title = args.get("title").and_then(Value::as_str).ok_or("Missing 'title'")?;
            let message = args.get("message").and_then(Value::as_str).ok_or("Missing 'message'")?;
            let options = args.get("options").cloned().unwrap_or_else(|| json!(["Allow", "Deny"]));
            let qid = now_id("ask");
            let path = paths.questions_dir().join(format!("{qid}.json"));
            let body = json!({
                "questionId": qid,
                "title": title,
                "message": message,
                "options": options,
                "status": "pending"
            });
            atomic_write(&path, serde_json::to_string_pretty(&body).unwrap().as_bytes())?;
            Ok(json!({ "ok": true, "questionId": body["questionId"], "file": path.to_string_lossy() }))
        }
        "agent_desktop_launch" => {
            let width = args.get("width").and_then(Value::as_u64).unwrap_or(1280).clamp(640, 3840);
            let height = args.get("height").and_then(Value::as_u64).unwrap_or(800).clamp(480, 2160);
            let socket = format!("wayland-nexiloop-agent-{}", now_id("d"));
            let child = Command::new("cutefish-compositor")
                .arg("--nested")
                .arg("--socket")
                .arg(&socket)
                .arg("--size")
                .arg(format!("{width}x{height}"))
                .stdin(Stdio::null())
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .spawn();
            match child {
                Ok(proc) => Ok(json!({
                    "ok": true,
                    "isolated": true,
                    "pid": proc.id(),
                    "waylandDisplay": socket,
                    "size": format!("{width}x{height}")
                })),
                Err(e) => Err(format!("Could not launch nested cutefish-compositor Agent Desktop: {e}")),
            }
        }
        _ => Err(format!("Unknown nexiloop tool '{name}'.")),
    }
}

fn default_forest_scene() -> Value {
    json!({
        "schema": "nexiloop.scene.v1",
        "id": "forest",
        "title": "Forest",
        "accentName": "green",
        "layers": [
            { "type": "gradient", "angleDeg": 180, "stops": [{ "pos": 0.0, "color": "#07120e" }, { "pos": 1.0, "color": "#06100c" }] },
            { "type": "mist", "count": 3, "color": "#1e4d3a", "opacity": 0.22 },
            { "type": "silhouette", "motif": "pine-ridge", "color": "#050d09", "heightFraction": 0.30 },
            { "type": "particles", "kind": "firefly", "count": 28, "color": "#d8ff8a" }
        ]
    })
}

pub fn call(name: &str, args: &Value) -> Result<Value, String> {
    let paths = StatePaths::from_env();
    call_with_paths(&paths, name, args)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_paths(tag: &str) -> StatePaths {
        let base = std::env::temp_dir().join(format!("nxp-cu-{tag}-{}", now_id("t")));
        StatePaths {
            config_root: base.join("config"),
            state_root: base.join("state"),
            share_root: base.join("share"),
        }
    }

    #[test]
    fn critical_elements_always_refused_and_consequential_gated() {
        let p = temp_paths("vis");
        // Critical safety elements refused unconditionally
        for crit in ["power", "lock", "stop_agent", "polkit"] {
            let res = call_with_paths(&p, "desktop_set_element_visibility", &json!({ "element": crit, "visible": false }));
            assert!(res.is_err(), "{crit} must be refused");
        }
        // Consequential element returns approval_required first
        let gated = call_with_paths(&p, "desktop_set_element_visibility", &json!({ "element": "top_bar", "visible": false })).unwrap();
        assert_eq!(gated["status"], "approval_required");
        let apr_id = gated["approvalId"].as_str().unwrap().to_string();
        let tok_file = PathBuf::from(gated["tokenFile"].as_str().unwrap());

        // Approve token, then execute once
        let mut tok: Value = serde_json::from_str(&fs::read_to_string(&tok_file).unwrap()).unwrap();
        tok["verdict"] = json!("approved");
        fs::write(&tok_file, serde_json::to_string(&tok).unwrap()).unwrap();

        let ok = call_with_paths(&p, "desktop_set_element_visibility", &json!({ "element": "top_bar", "visible": false, "approval_id": apr_id })).unwrap();
        assert_eq!(ok["ok"], true);

        // Replay of the exact same approval token must fail
        let replay = call_with_paths(&p, "desktop_set_element_visibility", &json!({ "element": "top_bar", "visible": false, "approval_id": apr_id }));
        assert!(replay.is_err());
    }

    #[test]
    fn look_apply_skin_declarative_scene_and_multi_step_undo() {
        let p = temp_paths("undo");
        let r1 = call_with_paths(
            &p,
            "desktop_set_look",
            &json!({ "patch": { "componentAppearance": { "controlCenter": "acrylic" }, "barStyle": "compact" }, "summary": "Acrylic CC + compact bar" }),
        )
        .unwrap();
        assert_eq!(r1["ok"], true);
        assert_eq!(r1["look"]["barStyle"], "compact");
        assert_eq!(r1["look"]["componentAppearance"]["controlCenter"], "acrylic");

        let r2 = call_with_paths(&p, "desktop_apply_skin", &json!({ "skin": "forest" })).unwrap();
        assert_eq!(r2["look"]["activeSkin"], "forest");
        assert!(p.scene_json().exists());

        // Reject executable fields in declarative scenes
        let bad = call_with_paths(
            &p,
            "desktop_set_scene",
            &json!({ "scene": { "schema": "nexiloop.scene.v1", "script": "rm -rf /", "layers": [] } }),
        );
        assert!(bad.is_err());

        // Undo skin -> back to compact bar
        let u1 = call_with_paths(&p, "desktop_undo_look", &json!({})).unwrap();
        assert_eq!(u1["look"]["activeSkin"], "default");
        assert_eq!(u1["look"]["barStyle"], "compact");

        // Undo look -> back to menubar + inherit
        let u2 = call_with_paths(&p, "desktop_undo_look", &json!({})).unwrap();
        assert_eq!(u2["look"]["barStyle"], "menubar");
        assert_eq!(u2["remainingHistory"], 0);
    }
}
