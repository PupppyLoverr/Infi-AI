use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::HashSet;

pub const CANVAS_SCHEMA_VERSION: &str = "nl.canvas.v1";
const MAX_DEPTH: usize = 12;
const MAX_NODES: usize = 200;

const ALLOWED_COMPONENTS: &[&str] = &[
    "stack",
    "grid",
    "split",
    "card",
    "tabs",
    "accordion",
    "divider",
    "heading",
    "text",
    "metric",
    "ring_gauge",
    "progress_bar",
    "chart",
    "table",
    "list",
    "badge",
    "code_block",
    "diff_view",
    "image_preview",
    "button",
    "toggle",
    "slider",
    "stepper",
    "segmented_control",
    "text_input",
    "search_bar",
    "select",
    "checkbox",
    "confirm_panel",
];

const FORBIDDEN_ACTION_SUBSTRINGS: &[&str] = &[
    "sh -c",
    "bash -c",
    "eval ",
    "exec(",
    "$(",
    "`",
    "rm -rf",
    "; ",
    "&&",
    "||",
    "|",
    "../",
];

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CanvasSpec {
    pub schema: String,
    pub id: String,
    pub title: String,
    #[serde(default)]
    pub subtitle: String,
    #[serde(default = "default_surface")]
    pub surface: String, // "notch" | "sheet" | "window"
    #[serde(default = "default_state")]
    pub state: String, // "ready" | "loading" | "empty" | "error" | "cancelled"
    #[serde(default = "default_provenance")]
    pub provenance: String, // "live" | "ai" | "mixed"
    #[serde(default)]
    pub poll_ms: u32,
    #[serde(default)]
    pub root: CanvasNode,
}

fn default_surface() -> String {
    "notch".into()
}
fn default_state() -> String {
    "ready".into()
}
fn default_provenance() -> String {
    "live".into()
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct CanvasNode {
    #[serde(rename = "type")]
    pub kind: String,
    #[serde(default)]
    pub id: Option<String>,
    #[serde(default)]
    pub props: Value,
    #[serde(default)]
    pub provenance: Option<String>, // "live" | "ai"
    #[serde(default)]
    pub action: Option<String>,
    #[serde(default)]
    pub children: Vec<CanvasNode>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ValidationResult {
    pub valid: bool,
    pub node_count: usize,
    pub errors: Vec<String>,
}

pub fn validate_canvas(spec: &CanvasSpec, allowed_actions: &HashSet<String>) -> ValidationResult {
    let mut errors = Vec::new();
    if spec.schema != CANVAS_SCHEMA_VERSION {
        errors.push(format!(
            "unsupported schema '{}', expected '{}'",
            spec.schema, CANVAS_SCHEMA_VERSION
        ));
    }
    if spec.id.trim().is_empty() || spec.id.len() > 96 {
        errors.push("canvas id must be 1..96 characters".into());
    }
    if spec.title.trim().is_empty() || spec.title.len() > 120 {
        errors.push("canvas title must be 1..120 characters".into());
    }
    if !matches!(spec.surface.as_str(), "notch" | "sheet" | "window") {
        errors.push(format!("invalid surface '{}'", spec.surface));
    }
    if !matches!(
        spec.state.as_str(),
        "ready" | "loading" | "empty" | "error" | "cancelled"
    ) {
        errors.push(format!("invalid state '{}'", spec.state));
    }
    if spec.poll_ms > 0 && spec.poll_ms < 500 {
        errors.push("poll_ms below 500ms is disallowed to protect CPU budget".into());
    }

    let mut count = 0usize;
    validate_node(&spec.root, 0, &mut count, allowed_actions, &mut errors);

    ValidationResult {
        valid: errors.is_empty(),
        node_count: count,
        errors,
    }
}

fn validate_node(
    node: &CanvasNode,
    depth: usize,
    count: &mut usize,
    allowed_actions: &HashSet<String>,
    errors: &mut Vec<String>,
) {
    *count += 1;
    if *count > MAX_NODES {
        errors.push(format!("canvas exceeds max node limit ({MAX_NODES})"));
        return;
    }
    if depth > MAX_DEPTH {
        errors.push(format!("canvas exceeds max nesting depth ({MAX_DEPTH})"));
        return;
    }
    if !ALLOWED_COMPONENTS.contains(&node.kind.as_str()) {
        errors.push(format!("unknown component type '{}'", node.kind));
    }
    if let Some(prov) = &node.provenance {
        if !matches!(prov.as_str(), "live" | "ai") {
            errors.push(format!("invalid node provenance '{prov}'"));
        }
    }
    if let Some(act) = &node.action {
        for bad in FORBIDDEN_ACTION_SUBSTRINGS {
            if act.contains(bad) {
                errors.push(format!("forbidden shell/code token '{bad}' in action '{act}'"));
            }
        }
        let base_action = act.split(':').next().unwrap_or(act);
        if !allowed_actions.is_empty() && !allowed_actions.contains(base_action) {
            errors.push(format!("unregistered action capability '{base_action}'"));
        }
    }
    if node.kind == "slider" {
        let min = node.props.get("min").and_then(Value::as_f64).unwrap_or(0.0);
        let max = node.props.get("max").and_then(Value::as_f64).unwrap_or(100.0);
        if !(min.is_finite() && max.is_finite() && max > min) {
            errors.push("slider requires finite min < max".into());
        }
    }
    if node.kind == "image_preview" {
        if let Some(src) = node.props.get("src").and_then(Value::as_str) {
            if src.starts_with("http://") || src.starts_with("https://") || src.contains("..") {
                errors.push(format!("disallowed image_preview src '{src}'"));
            }
        }
    }
    for child in &node.children {
        validate_node(child, depth + 1, count, allowed_actions, errors);
        if *count > MAX_NODES {
            break;
        }
    }
}

/// Deterministic, zero-model instant Canvases (<15ms, 0 MB LLM RAM) bound to genuine live OS data.
pub fn build_instant_canvas(
    query: &str,
    live: &LiveSystemSnapshot,
) -> Option<CanvasSpec> {
    let q = query.to_lowercase();
    if q.contains("system")
        || q.contains("cpu")
        || q.contains("ram")
        || q.contains("memory")
        || q.contains("diag")
        || q.contains("health")
        || q.contains("cockpit")
    {
        return Some(system_cockpit_canvas(live));
    }
    if q.contains("storage") || q.contains("disk") || q.contains("space") {
        return Some(storage_analyzer_canvas(live));
    }
    if q.contains("git") || q.contains("branch") || q.contains("diff") || q.contains("repo") {
        return Some(git_diff_canvas(live));
    }
    if q.contains("appearance")
        || q.contains("dark")
        || q.contains("theme")
        || q.contains("notch")
        || q.contains("volume")
        || q.contains("audio")
        || q.contains("tuner")
        || q.contains("night")
    {
        return Some(appearance_tuner_canvas(live));
    }
    if q.contains("process") || q.contains("top") || q.contains("task") {
        return Some(process_monitor_canvas(live));
    }
    None
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct LiveSystemSnapshot {
    pub hostname: String,
    pub kernel: String,
    pub uptime_human: String,
    pub cpu_percent: f64,
    pub mem_used_mb: u64,
    pub mem_total_mb: u64,
    pub mem_percent: f64,
    pub load_avg: String,
    pub disk_used_gb: f64,
    pub disk_total_gb: f64,
    pub disk_percent: f64,
    pub dark_mode: bool,
    pub notch_material: String,
    pub volume_percent: f64,
    pub git_branch: String,
    pub git_status_lines: Vec<String>,
    pub git_diff_stat: String,
    pub top_processes: Vec<(String, u64, String)>, // (name, rss_mb, pid)
}

pub fn system_cockpit_canvas(s: &LiveSystemSnapshot) -> CanvasSpec {
    CanvasSpec {
        schema: CANVAS_SCHEMA_VERSION.into(),
        id: "instant-system-cockpit".into(),
        title: "System Diagnostics".into(),
        subtitle: format!("{} · {} · Up {}", s.hostname, s.kernel, s.uptime_human),
        surface: "notch".into(),
        state: "ready".into(),
        provenance: "live".into(),
        poll_ms: 2000,
        root: CanvasNode {
            kind: "stack".into(),
            id: Some("root".into()),
            props: json!({"direction": "vertical", "gap": 10}),
            provenance: Some("live".into()),
            action: None,
            children: vec![
                CanvasNode {
                    kind: "grid".into(),
                    id: Some("rings".into()),
                    props: json!({"columns": 3, "gap": 10}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![
                        CanvasNode {
                            kind: "ring_gauge".into(),
                            id: Some("cpu-ring".into()),
                            props: json!({"label": "CPU", "value": s.cpu_percent, "max": 100.0, "unit": "%", "color": "#30D158"}),
                            provenance: Some("live".into()),
                            action: None,
                            children: vec![],
                        },
                        CanvasNode {
                            kind: "ring_gauge".into(),
                            id: Some("mem-ring".into()),
                            props: json!({"label": "Memory", "value": s.mem_percent, "max": 100.0, "unit": "%", "detail": format!("{} / {} MB", s.mem_used_mb, s.mem_total_mb), "color": "#0A84FF"}),
                            provenance: Some("live".into()),
                            action: None,
                            children: vec![],
                        },
                        CanvasNode {
                            kind: "ring_gauge".into(),
                            id: Some("disk-ring".into()),
                            props: json!({"label": "Root Disk", "value": s.disk_percent, "max": 100.0, "unit": "%", "detail": format!("{:.1} / {:.1} GB", s.disk_used_gb, s.disk_total_gb), "color": "#66E1C4"}),
                            provenance: Some("live".into()),
                            action: None,
                            children: vec![],
                        },
                    ],
                },
                CanvasNode {
                    kind: "metric".into(),
                    id: Some("load".into()),
                    props: json!({"label": "Load Average", "value": s.load_avg, "badge": "LIVE"}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![],
                },
                CanvasNode {
                    kind: "stack".into(),
                    id: Some("actions".into()),
                    props: json!({"direction": "horizontal", "gap": 8}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![
                        CanvasNode {
                            kind: "button".into(),
                            id: Some("refresh".into()),
                            props: json!({"label": "Refresh", "style": "secondary", "icon": "refresh-linear"}),
                            provenance: Some("live".into()),
                            action: Some("system.diagnostics".into()),
                            children: vec![],
                        },
                        CanvasNode {
                            kind: "button".into(),
                            id: Some("open-monitor".into()),
                            props: json!({"label": "System Monitor", "style": "primary", "icon": "cpu-linear"}),
                            provenance: Some("live".into()),
                            action: Some("app.launch:cutefish-system-monitor".into()),
                            children: vec![],
                        },
                    ],
                },
            ],
        },
    }
}

pub fn storage_analyzer_canvas(s: &LiveSystemSnapshot) -> CanvasSpec {
    CanvasSpec {
        schema: CANVAS_SCHEMA_VERSION.into(),
        id: "instant-storage-analyzer".into(),
        title: "Storage Inspector".into(),
        subtitle: format!("{:.1} GB used of {:.1} GB", s.disk_used_gb, s.disk_total_gb),
        surface: "notch".into(),
        state: "ready".into(),
        provenance: "live".into(),
        poll_ms: 0,
        root: CanvasNode {
            kind: "stack".into(),
            id: Some("root".into()),
            props: json!({"direction": "vertical", "gap": 10}),
            provenance: Some("live".into()),
            action: None,
            children: vec![
                CanvasNode {
                    kind: "progress_bar".into(),
                    id: Some("root-bar".into()),
                    props: json!({"label": "Root Filesystem (/)", "value": s.disk_percent, "max": 100.0, "color": "#66E1C4"}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![],
                },
                CanvasNode {
                    kind: "button".into(),
                    id: Some("open-disk".into()),
                    props: json!({"label": "Open Disk Utility", "style": "primary"}),
                    provenance: Some("live".into()),
                    action: Some("app.launch:cutefish-disk-utility".into()),
                    children: vec![],
                },
            ],
        },
    }
}

pub fn git_diff_canvas(s: &LiveSystemSnapshot) -> CanvasSpec {
    let rows: Vec<Value> = s
        .git_status_lines
        .iter()
        .take(20)
        .map(|l| json!([l.get(0..2).unwrap_or("??").trim(), l.get(3..).unwrap_or(l).trim()]))
        .collect();
    CanvasSpec {
        schema: CANVAS_SCHEMA_VERSION.into(),
        id: "instant-git-diff".into(),
        title: "Repository Inspector".into(),
        subtitle: format!("Branch: {}", if s.git_branch.is_empty() { "detached" } else { &s.git_branch }),
        surface: "sheet".into(),
        state: "ready".into(),
        provenance: "live".into(),
        poll_ms: 0,
        root: CanvasNode {
            kind: "stack".into(),
            id: Some("root".into()),
            props: json!({"direction": "vertical", "gap": 10}),
            provenance: Some("live".into()),
            action: None,
            children: vec![
                CanvasNode {
                    kind: "table".into(),
                    id: Some("status-table".into()),
                    props: json!({"columns": ["State", "Path"], "rows": rows, "searchable": true}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![],
                },
                CanvasNode {
                    kind: "diff_view".into(),
                    id: Some("diff-stat".into()),
                    props: json!({"title": "Diff Summary", "content": s.git_diff_stat}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![],
                },
            ],
        },
    }
}

pub fn appearance_tuner_canvas(s: &LiveSystemSnapshot) -> CanvasSpec {
    CanvasSpec {
        schema: CANVAS_SCHEMA_VERSION.into(),
        id: "instant-appearance-tuner".into(),
        title: "Quick OS Tuner".into(),
        subtitle: "Live bi-directional controls (reversible with Undo)".into(),
        surface: "notch".into(),
        state: "ready".into(),
        provenance: "live".into(),
        poll_ms: 0,
        root: CanvasNode {
            kind: "stack".into(),
            id: Some("root".into()),
            props: json!({"direction": "vertical", "gap": 10}),
            provenance: Some("live".into()),
            action: None,
            children: vec![
                CanvasNode {
                    kind: "toggle".into(),
                    id: Some("dark-mode".into()),
                    props: json!({"label": "Dark Mode", "value": s.dark_mode}),
                    provenance: Some("live".into()),
                    action: Some("settings.set_dark_mode".into()),
                    children: vec![],
                },
                CanvasNode {
                    kind: "segmented_control".into(),
                    id: Some("notch-mat".into()),
                    props: json!({
                        "label": "Notch Material",
                        "options": ["Black", "Liquid Glass", "Acrylic", "Frosted Glass"],
                        "value": if s.notch_material.is_empty() { "Black" } else { &s.notch_material }
                    }),
                    provenance: Some("live".into()),
                    action: Some("settings.set_notch_material".into()),
                    children: vec![],
                },
                CanvasNode {
                    kind: "slider".into(),
                    id: Some("vol-slider".into()),
                    props: json!({"label": "System Volume", "min": 0.0, "max": 100.0, "step": 1.0, "value": s.volume_percent, "unit": "%"}),
                    provenance: Some("live".into()),
                    action: Some("settings.set_volume".into()),
                    children: vec![],
                },
                CanvasNode {
                    kind: "stack".into(),
                    id: Some("tuner-btns".into()),
                    props: json!({"direction": "horizontal", "gap": 8}),
                    provenance: Some("live".into()),
                    action: None,
                    children: vec![
                        CanvasNode {
                            kind: "button".into(),
                            id: Some("open-settings".into()),
                            props: json!({"label": "All Settings", "style": "secondary"}),
                            provenance: Some("live".into()),
                            action: Some("settings.open_pane:appearance".into()),
                            children: vec![],
                        },
                        CanvasNode {
                            kind: "button".into(),
                            id: Some("undo-last".into()),
                            props: json!({"label": "Undo Last Change", "style": "secondary"}),
                            provenance: Some("live".into()),
                            action: Some("undo.last".into()),
                            children: vec![],
                        },
                    ],
                },
            ],
        },
    }
}

pub fn process_monitor_canvas(s: &LiveSystemSnapshot) -> CanvasSpec {
    let rows: Vec<Value> = s
        .top_processes
        .iter()
        .map(|(name, rss, pid)| json!([pid, name, format!("{rss} MB")]))
        .collect();
    CanvasSpec {
        schema: CANVAS_SCHEMA_VERSION.into(),
        id: "instant-process-monitor".into(),
        title: "Active Processes".into(),
        subtitle: format!("Memory: {} / {} MB", s.mem_used_mb, s.mem_total_mb),
        surface: "sheet".into(),
        state: "ready".into(),
        provenance: "live".into(),
        poll_ms: 2500,
        root: CanvasNode {
            kind: "stack".into(),
            id: Some("root".into()),
            props: json!({"direction": "vertical", "gap": 10}),
            provenance: Some("live".into()),
            action: None,
            children: vec![CanvasNode {
                kind: "table".into(),
                id: Some("proc-table".into()),
                props: json!({"columns": ["PID", "Process", "RSS"], "rows": rows, "searchable": true}),
                provenance: Some("live".into()),
                action: None,
                children: vec![],
            }],
        },
    }
}
