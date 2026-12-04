//! nl.canvas.v1: the declarative interface the assistant hands to the notch.
//!
//! A canvas is data, never code (the idea A2UI uses): every node names a type from the fixed
//! catalogue below, every control names a broker capability, and nothing is rendered until
//! [`validate`] has checked the whole tree. Invalid canvases are rejected whole, with the reasons.
//!
//! ```json
//! {"schema":"nl.canvas.v1","title":"Storage","layout":"compact","root":{"type":"stack","children":[…]}}
//! ```
//!
//! `validate` returns the canvas normalised: every node has an `id` (`n0`, `n1`, … in document
//! order unless the author set one), a `provenance` (`live` for data the daemon read from the
//! system, `ai` for anything a model wrote; children inherit), and controls keep their `action`
//! (`{"capability":"audio.set_volume","args":{…}}`), which only the daemon executes.

use serde_json::{json, Map, Value};
use std::collections::HashSet;

pub const SCHEMA: &str = "nl.canvas.v1";
pub const MAX_BYTES: usize = 256 * 1024;
pub const MAX_NODES: usize = 400;
pub const MAX_DEPTH: usize = 10;
pub const MAX_TEXT: usize = 8000;
pub const MAX_ROWS: usize = 500;
pub const MAX_POINTS: usize = 400;

/// Every node type the renderers know. Containers first.
pub const CATALOG: &[&str] = &[
    "stack", "grid", "split", "card", "tabs", "accordion", // containers
    "heading", "text", "metric", "ring_gauge", "progress_bar", "chart", "table", "list", "badge",
    "code_block", "diff_view", "image_preview", // display
    "button", "toggle", "slider", "stepper", "segmented_control", "text_input", "search_bar", "select",
    "checkbox", "confirm_panel", // controls
];

const CONTAINERS: &[&str] = &["stack", "grid", "split", "card", "tabs", "accordion"];
const CONTROLS: &[&str] = &[
    "button", "toggle", "slider", "stepper", "segmented_control", "text_input", "search_bar", "select", "checkbox",
    "confirm_panel",
];
const COMMON_FIELDS: &[&str] = &["type", "id", "provenance", "children", "action"];

/// The fields each type takes besides the common ones.
fn fields(kind: &str) -> &'static [&'static str] {
    match kind {
        "stack" => &["direction", "gap"],
        "grid" => &["columns"],
        "split" => &["ratio"],
        "card" => &["title"],
        "tabs" => &["labels", "selected"],
        "accordion" => &["title", "open"],
        "heading" => &["text", "level"],
        "text" => &["text", "tone"],
        "metric" => &["label", "value", "unit", "delta", "tone", "sparkline"],
        "ring_gauge" | "progress_bar" => &["label", "value", "display", "tone"],
        "chart" => &["kind", "labels", "series"],
        "table" => &["columns", "rows", "sortable"],
        "list" => &["items"],
        "badge" => &["text", "tone"],
        "code_block" => &["code", "language"],
        "diff_view" => &["file", "lines"],
        "image_preview" => &["path", "caption"],
        "button" => &["label", "style"],
        "toggle" | "checkbox" => &["label", "value"],
        "slider" | "stepper" => &["label", "min", "max", "value", "step", "unit"],
        "segmented_control" | "select" => &["options", "selected", "label"],
        "text_input" | "search_bar" => &["placeholder", "value"],
        "confirm_panel" => &["title", "detail", "confirm"],
        _ => &[],
    }
}

const TONES: &[&str] = &["primary", "secondary", "success", "warning", "danger", "accent"];

#[derive(Debug, Clone, PartialEq)]
pub struct CanvasError {
    pub path: String,
    pub message: String,
}

impl std::fmt::Display for CanvasError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}: {}", self.path, self.message)
    }
}

struct Checker<'a> {
    errors: Vec<CanvasError>,
    nodes: usize,
    ids: HashSet<String>,
    next_id: usize,
    capabilities: &'a dyn Fn(&str) -> bool,
}

impl Checker<'_> {
    fn err(&mut self, path: &str, message: impl Into<String>) {
        if self.errors.len() < 50 {
            self.errors.push(CanvasError { path: path.to_string(), message: message.into() });
        }
    }

    fn string(&mut self, node: &Map<String, Value>, path: &str, key: &str, required: bool) -> Option<String> {
        match node.get(key) {
            None | Some(Value::Null) => {
                if required {
                    self.err(path, format!("`{key}` is required"));
                }
                None
            }
            Some(Value::String(s)) => {
                if s.chars().count() > MAX_TEXT {
                    self.err(path, format!("`{key}` is longer than {MAX_TEXT} characters"));
                }
                Some(s.clone())
            }
            Some(_) => {
                self.err(path, format!("`{key}` must be a string"));
                None
            }
        }
    }

    fn number(&mut self, node: &Map<String, Value>, path: &str, key: &str, required: bool, lo: f64, hi: f64) -> Option<f64> {
        match node.get(key) {
            None | Some(Value::Null) => {
                if required {
                    self.err(path, format!("`{key}` is required"));
                }
                None
            }
            Some(v) => match v.as_f64() {
                Some(n) if n.is_finite() && n >= lo && n <= hi => Some(n),
                Some(n) => {
                    self.err(path, format!("`{key}` is {n}, outside {lo}..{hi}"));
                    None
                }
                None => {
                    self.err(path, format!("`{key}` must be a number"));
                    None
                }
            },
        }
    }

    fn boolean(&mut self, node: &Map<String, Value>, path: &str, key: &str) {
        if let Some(v) = node.get(key) {
            if !v.is_boolean() && !v.is_null() {
                self.err(path, format!("`{key}` must be true or false"));
            }
        }
    }

    fn one_of(&mut self, node: &Map<String, Value>, path: &str, key: &str, allowed: &[&str]) {
        if let Some(s) = self.string(node, path, key, false) {
            if !allowed.contains(&s.as_str()) {
                self.err(path, format!("`{key}` is \"{s}\", expected one of {}", allowed.join(", ")));
            }
        }
    }

    fn strings(&mut self, node: &Map<String, Value>, path: &str, key: &str, required: bool, max: usize) -> usize {
        match node.get(key) {
            None | Some(Value::Null) => {
                if required {
                    self.err(path, format!("`{key}` is required"));
                }
                0
            }
            Some(Value::Array(a)) => {
                if a.len() > max {
                    self.err(path, format!("`{key}` has {} entries, at most {max}", a.len()));
                }
                if a.iter().any(|v| !v.is_string() || v.as_str().unwrap_or("").chars().count() > MAX_TEXT) {
                    self.err(path, format!("`{key}` must hold strings"));
                }
                a.len()
            }
            Some(_) => {
                self.err(path, format!("`{key}` must be a list of strings"));
                0
            }
        }
    }

    fn numbers(&mut self, v: Option<&Value>, path: &str, key: &str) -> usize {
        match v {
            None | Some(Value::Null) => 0,
            Some(Value::Array(a)) => {
                if a.len() > MAX_POINTS {
                    self.err(path, format!("`{key}` has {} points, at most {MAX_POINTS}", a.len()));
                }
                if a.iter().any(|x| !x.as_f64().is_some_and(f64::is_finite)) {
                    self.err(path, format!("`{key}` must hold finite numbers"));
                }
                a.len()
            }
            Some(_) => {
                self.err(path, format!("`{key}` must be a list of numbers"));
                0
            }
        }
    }

    fn action(&mut self, node: &Map<String, Value>, path: &str, required: bool) {
        match node.get("action") {
            None | Some(Value::Null) => {
                if required {
                    self.err(path, "`action` is required on a control");
                }
            }
            Some(Value::Object(a)) => {
                for k in a.keys() {
                    if k != "capability" && k != "args" {
                        self.err(path, format!("`action` has an unknown field `{k}`"));
                    }
                }
                match a.get("capability").and_then(Value::as_str) {
                    Some(c) if (self.capabilities)(c) => {}
                    Some(c) => self.err(path, format!("`action.capability` \"{c}\" is not a broker capability")),
                    None => self.err(path, "`action.capability` is required"),
                }
                if let Some(args) = a.get("args") {
                    if !args.is_object() {
                        self.err(path, "`action.args` must be an object");
                    } else if serde_json::to_string(args).map(|s| s.len()).unwrap_or(0) > 8192 {
                        self.err(path, "`action.args` is larger than 8 KB");
                    }
                }
            }
            Some(_) => self.err(path, "`action` must be an object"),
        }
    }

    fn node(&mut self, value: &mut Value, path: &str, depth: usize, provenance: &str) {
        self.nodes += 1;
        if self.nodes == MAX_NODES + 1 {
            self.err(path, format!("more than {MAX_NODES} nodes"));
        }
        if self.nodes > MAX_NODES {
            return;
        }
        if depth > MAX_DEPTH {
            self.err(path, format!("nested deeper than {MAX_DEPTH}"));
            return;
        }
        let Some(node) = value.as_object_mut() else {
            self.err(path, "a node must be an object");
            return;
        };
        let kind = match node.get("type").and_then(Value::as_str) {
            Some(k) if CATALOG.contains(&k) => k.to_string(),
            Some(k) => {
                self.err(path, format!("unknown type \"{k}\""));
                return;
            }
            None => {
                self.err(path, "`type` is required");
                return;
            }
        };
        let path = format!("{path}<{kind}>");
        // Only the fields this type knows: nothing like `onload` or `script` slips through.
        for k in node.keys() {
            if !COMMON_FIELDS.contains(&k.as_str()) && !fields(&kind).contains(&k.as_str()) {
                self.err(&path, format!("unknown field `{k}` on {kind}"));
            }
        }
        // Identity and provenance, normalised.
        match node.get("id") {
            Some(Value::String(id)) if !id.is_empty() && id.len() <= 64 && id.chars().all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_') => {
                if !self.ids.insert(id.clone()) {
                    self.err(&path, format!("duplicate id \"{id}\""));
                }
            }
            None | Some(Value::Null) => {
                let mut id;
                loop {
                    id = format!("n{}", self.next_id);
                    self.next_id += 1;
                    if !self.ids.contains(&id) {
                        break;
                    }
                }
                self.ids.insert(id.clone());
                node.insert("id".into(), Value::String(id));
            }
            Some(_) => self.err(&path, "`id` must be up to 64 letters, digits, - or _"),
        }
        let prov = match node.get("provenance").and_then(Value::as_str) {
            Some(p @ ("live" | "ai")) => {
                // A model can never promote its own text to live data.
                if provenance == "ai" && p == "live" {
                    "ai".to_string()
                } else {
                    p.to_string()
                }
            }
            Some(other) => {
                self.err(&path, format!("`provenance` is \"{other}\", expected live or ai"));
                provenance.to_string()
            }
            None => provenance.to_string(),
        };
        node.insert("provenance".into(), Value::String(prov.clone()));

        let node_ro = node.clone();
        let n = &node_ro;
        match kind.as_str() {
            "stack" => {
                self.one_of(n, &path, "direction", &["row", "column"]);
                self.number(n, &path, "gap", false, 0.0, 48.0);
            }
            "grid" => {
                self.number(n, &path, "columns", true, 1.0, 6.0);
            }
            "split" => {
                self.number(n, &path, "ratio", false, 0.2, 0.8);
                let count = n.get("children").and_then(Value::as_array).map_or(0, Vec::len);
                if count != 2 {
                    self.err(&path, format!("a split holds exactly 2 children, not {count}"));
                }
            }
            "card" => {
                self.string(n, &path, "title", false);
            }
            "tabs" => {
                let labels = self.strings(n, &path, "labels", true, 8);
                let count = n.get("children").and_then(Value::as_array).map_or(0, Vec::len);
                if labels != count {
                    self.err(&path, format!("{labels} labels for {count} tabs"));
                }
                self.number(n, &path, "selected", false, 0.0, 7.0);
            }
            "accordion" => {
                self.string(n, &path, "title", true);
                self.boolean(n, &path, "open");
            }
            "heading" => {
                self.string(n, &path, "text", true);
                self.number(n, &path, "level", false, 1.0, 3.0);
            }
            "text" => {
                self.string(n, &path, "text", true);
                self.one_of(n, &path, "tone", TONES);
            }
            "metric" => {
                self.string(n, &path, "label", true);
                self.string(n, &path, "value", true);
                self.string(n, &path, "unit", false);
                self.string(n, &path, "delta", false);
                self.one_of(n, &path, "tone", TONES);
                self.numbers(n.get("sparkline"), &path, "sparkline");
            }
            "ring_gauge" | "progress_bar" => {
                self.string(n, &path, "label", true);
                self.number(n, &path, "value", true, 0.0, 1.0);
                self.string(n, &path, "display", false);
                self.one_of(n, &path, "tone", TONES);
            }
            "chart" => {
                self.one_of(n, &path, "kind", &["line", "bar", "area", "donut"]);
                if n.get("kind").is_none() {
                    self.err(&path, "`kind` is required");
                }
                self.strings(n, &path, "labels", false, MAX_POINTS);
                match n.get("series") {
                    Some(Value::Array(series)) if !series.is_empty() && series.len() <= 8 => {
                        for (i, s) in series.iter().enumerate() {
                            let sp = format!("{path}.series[{i}]");
                            match s.as_object() {
                                Some(o) => {
                                    self.string(o, &sp, "name", false);
                                    if self.numbers(o.get("values"), &sp, "values") == 0 {
                                        self.err(&sp, "`values` is required");
                                    }
                                }
                                None => self.err(&sp, "a series must be an object"),
                            }
                        }
                    }
                    _ => self.err(&path, "`series` must hold 1 to 8 series"),
                }
            }
            "table" => {
                let cols = self.strings(n, &path, "columns", true, 12);
                self.boolean(n, &path, "sortable");
                match n.get("rows") {
                    Some(Value::Array(rows)) => {
                        if rows.len() > MAX_ROWS {
                            self.err(&path, format!("{} rows, at most {MAX_ROWS}", rows.len()));
                        }
                        for (i, r) in rows.iter().enumerate().take(MAX_ROWS) {
                            match r.as_array() {
                                Some(cells) if cells.len() == cols && cells.iter().all(|c| c.is_string() || c.is_number()) => {}
                                _ => {
                                    self.err(&format!("{path}.rows[{i}]"), format!("a row is {cols} strings or numbers"));
                                    break;
                                }
                            }
                        }
                    }
                    _ => self.err(&path, "`rows` is required"),
                }
            }
            "list" => match n.get("items") {
                Some(Value::Array(items)) if items.len() <= MAX_ROWS => {
                    for (i, it) in items.iter().enumerate() {
                        let ip = format!("{path}.items[{i}]");
                        match it.as_object() {
                            Some(o) => {
                                self.string(o, &ip, "title", true);
                                self.string(o, &ip, "subtitle", false);
                                self.string(o, &ip, "trailing", false);
                            }
                            None => self.err(&ip, "an item must be an object"),
                        }
                    }
                }
                _ => self.err(&path, format!("`items` must hold at most {MAX_ROWS} items")),
            },
            "badge" => {
                self.string(n, &path, "text", true);
                self.one_of(n, &path, "tone", TONES);
            }
            "code_block" => {
                self.string(n, &path, "code", true);
                self.string(n, &path, "language", false);
            }
            "diff_view" => {
                self.string(n, &path, "file", false);
                match n.get("lines") {
                    Some(Value::Array(lines)) if lines.len() <= 2000 => {
                        for (i, l) in lines.iter().enumerate() {
                            let ok = l.as_object().is_some_and(|o| {
                                matches!(o.get("kind").and_then(Value::as_str), Some("add" | "del" | "ctx" | "hunk"))
                                    && o.get("text").is_some_and(Value::is_string)
                            });
                            if !ok {
                                self.err(&format!("{path}.lines[{i}]"), "a line is {kind: add|del|ctx|hunk, text}");
                                break;
                            }
                        }
                    }
                    _ => self.err(&path, "`lines` must hold at most 2000 lines"),
                }
            }
            "image_preview" => {
                if let Some(p) = self.string(n, &path, "path", true) {
                    if !image_path_allowed(&p) {
                        self.err(&path, "`path` must be a picture in the home folder or /usr/share");
                    }
                }
                self.string(n, &path, "caption", false);
            }
            "button" => {
                self.string(n, &path, "label", true);
                self.one_of(n, &path, "style", &["primary", "secondary", "destructive"]);
            }
            "toggle" | "checkbox" => {
                self.string(n, &path, "label", true);
                self.boolean(n, &path, "value");
            }
            "slider" | "stepper" => {
                self.string(n, &path, "label", true);
                let lo = self.number(n, &path, "min", true, -1e9, 1e9);
                let hi = self.number(n, &path, "max", true, -1e9, 1e9);
                if let (Some(lo), Some(hi)) = (lo, hi) {
                    if lo >= hi {
                        self.err(&path, "`min` must be below `max`");
                    } else {
                        self.number(n, &path, "value", true, lo, hi);
                    }
                }
                self.number(n, &path, "step", false, 0.0, 1e9);
                self.string(n, &path, "unit", false);
            }
            "segmented_control" | "select" => {
                let count = self.strings(n, &path, "options", true, 12);
                if count == 0 && n.get("options").is_some() {
                    self.err(&path, "`options` must not be empty");
                }
                self.number(n, &path, "selected", false, 0.0, (count.max(1) - 1) as f64);
                self.string(n, &path, "label", false);
            }
            "text_input" | "search_bar" => {
                self.string(n, &path, "placeholder", false);
                self.string(n, &path, "value", false);
            }
            "confirm_panel" => {
                self.string(n, &path, "title", true);
                self.string(n, &path, "detail", false);
                self.string(n, &path, "confirm", false);
            }
            _ => {}
        }
        if CONTROLS.contains(&kind.as_str()) {
            self.action(n, &path, true);
        } else if n.contains_key("action") {
            self.err(&path, "only controls carry an `action`");
        }
        let is_container = CONTAINERS.contains(&kind.as_str());
        match node.get_mut("children") {
            None | Some(Value::Null) => {
                if is_container && kind != "card" && kind != "accordion" {
                    self.err(&path, "a container needs `children`");
                }
            }
            Some(Value::Array(children)) => {
                if !is_container {
                    self.err(&path, "only containers hold `children`");
                    return;
                }
                if children.len() > 64 {
                    self.err(&path, "more than 64 children");
                }
                for (i, child) in children.iter_mut().enumerate() {
                    self.node(child, &format!("{path}[{i}]"), depth + 1, &prov);
                }
            }
            Some(_) => self.err(&path, "`children` must be a list"),
        }
    }
}

/// Pictures the notch may read: under the home folder or /usr/share, no `..`, a picture type.
pub fn image_path_allowed(p: &str) -> bool {
    let home = std::env::var("HOME").unwrap_or_default();
    let lower = p.to_ascii_lowercase();
    let picture = [".png", ".jpg", ".jpeg", ".webp", ".svg", ".gif"].iter().any(|e| lower.ends_with(e));
    let inside = (!home.is_empty() && p.starts_with(&format!("{home}/"))) || p.starts_with("/usr/share/");
    picture && inside && !p.split('/').any(|c| c == "..")
}

/// Checks a canvas and returns it normalised (ids, provenance), or every reason it was rejected.
/// `default_provenance` is `live` for canvases the daemon builds and `ai` for a model's.
pub fn validate(
    input: &Value,
    default_provenance: &str,
    capabilities: &dyn Fn(&str) -> bool,
) -> Result<Value, Vec<CanvasError>> {
    let size = serde_json::to_string(input).map(|s| s.len()).unwrap_or(usize::MAX);
    if size > MAX_BYTES {
        return Err(vec![CanvasError { path: "$".into(), message: format!("{size} bytes, at most {MAX_BYTES}") }]);
    }
    let mut canvas = input.clone();
    let mut c = Checker { errors: vec![], nodes: 0, ids: HashSet::new(), next_id: 0, capabilities };
    let Some(top) = canvas.as_object_mut() else {
        return Err(vec![CanvasError { path: "$".into(), message: "a canvas must be an object".into() }]);
    };
    match top.get("schema").and_then(Value::as_str) {
        Some(SCHEMA) => {}
        Some(other) => c.err("$", format!("`schema` is \"{other}\", expected {SCHEMA}")),
        None => c.err("$", format!("`schema` must be \"{SCHEMA}\"")),
    }
    for k in top.keys() {
        if !["schema", "id", "title", "subtitle", "layout", "provenance", "root", "source"].contains(&k.as_str()) {
            c.err("$", format!("unknown field `{k}`"));
        }
    }
    let top_ro = top.clone();
    c.string(&top_ro, "$", "title", true);
    c.string(&top_ro, "$", "subtitle", false);
    c.string(&top_ro, "$", "id", false);
    c.one_of(&top_ro, "$", "layout", &["compact", "wide"]);
    // The top-level provenance can only lower live to ai, never raise it.
    let prov = match (default_provenance, top.get("provenance").and_then(Value::as_str)) {
        ("ai", _) => "ai",
        (_, Some("ai")) => "ai",
        _ => "live",
    }
    .to_string();
    top.insert("provenance".into(), Value::String(prov.clone()));
    if !top.contains_key("layout") {
        top.insert("layout".into(), json!("compact"));
    }
    match top.get_mut("root") {
        Some(root) => c.node(root, "$.root", 0, &prov),
        None => c.err("$", "`root` is required"),
    }
    if c.errors.is_empty() {
        Ok(canvas)
    } else {
        Err(c.errors)
    }
}

/// The `nl-canvas` fenced blocks in a model's reply (```nl-canvas … ```), and the prose without them.
pub fn extract_blocks(reply: &str) -> (String, Vec<String>) {
    let mut prose = String::new();
    let mut blocks = Vec::new();
    let mut current: Option<String> = None;
    for line in reply.lines() {
        let t = line.trim();
        match &mut current {
            None if t.starts_with("```nl-canvas") || t == "```nl.canvas.v1" => current = Some(String::new()),
            None => {
                prose.push_str(line);
                prose.push('\n');
            }
            Some(_) if t == "```" => blocks.push(current.take().unwrap_or_default()),
            Some(b) => {
                b.push_str(line);
                b.push('\n');
            }
        }
    }
    (prose.trim().to_string(), blocks)
}

/// Looks a node up by id.
pub fn find_node<'a>(canvas: &'a Value, id: &str) -> Option<&'a Value> {
    fn walk<'a>(n: &'a Value, id: &str) -> Option<&'a Value> {
        if n.get("id").and_then(Value::as_str) == Some(id) {
            return Some(n);
        }
        n.get("children")?.as_array()?.iter().find_map(|c| walk(c, id))
    }
    walk(canvas.get("root")?, id)
}

/// A short description of the catalogue for a model's system prompt.
pub fn prompt_reference(capabilities: &[(&str, &str)]) -> String {
    let caps: Vec<String> = capabilities.iter().map(|(n, d)| format!("  {n}: {d}")).collect();
    format!(
        "To show an interface, add one fenced block ```nl-canvas with JSON: \
{{\"schema\":\"nl.canvas.v1\",\"title\":…,\"layout\":\"compact\"|\"wide\",\"root\":NODE}}. \
NODE is {{\"type\":…, …, \"children\":[NODE…]}} with type one of: {}. \
Containers: stack{{direction,gap}}, grid{{columns}}, split{{ratio}} (2 children), card{{title}}, tabs{{labels}}, accordion{{title,open}}. \
Display: heading{{text,level}}, text{{text,tone}}, metric{{label,value,unit,delta,sparkline:[n]}}, ring_gauge{{label,value 0..1}}, \
progress_bar{{label,value 0..1}}, chart{{kind:line|bar|area|donut,labels,series:[{{name,values}}]}}, table{{columns,rows}}, \
list{{items:[{{title,subtitle,trailing}}]}}, badge{{text,tone}}, code_block{{code,language}}, diff_view{{lines:[{{kind:add|del|ctx|hunk,text}}]}}. \
Controls need action {{\"capability\":NAME,\"args\":{{…}}}}: button{{label,style}}, toggle{{label,value}}, slider{{label,min,max,value,step}}, \
stepper, segmented_control{{options,selected}}, select, checkbox, text_input, search_bar, confirm_panel{{title,detail}}. \
Capabilities:\n{}\nNever invent capabilities; never claim data is live.",
        CATALOG.join(", "),
        caps.join("\n")
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    fn caps(c: &str) -> bool {
        ["audio.set_volume", "system.diagnostics"].contains(&c)
    }

    #[test]
    fn a_valid_canvas_is_normalised() {
        let c = json!({"schema": SCHEMA, "title": "T", "root": {"type": "stack", "children": [
            {"type": "metric", "label": "CPU", "value": "12", "unit": "%"},
            {"type": "slider", "label": "Volume", "min": 0, "max": 1, "value": 0.4,
             "action": {"capability": "audio.set_volume"}}
        ]}});
        let out = validate(&c, "live", &caps).unwrap();
        assert_eq!(out["root"]["id"], "n0");
        assert_eq!(out["root"]["children"][1]["id"], "n2");
        assert_eq!(out["root"]["children"][0]["provenance"], "live");
        assert_eq!(out["layout"], "compact");
        assert!(find_node(&out, "n2").is_some());
    }

    #[test]
    fn unknown_types_capabilities_and_fields_are_rejected() {
        let c = json!({"schema": SCHEMA, "title": "T", "script": "x", "root": {"type": "stack", "children": [
            {"type": "iframe", "src": "http://x"},
            {"type": "button", "label": "Run", "action": {"capability": "shell.exec", "args": {"cmd": "rm -rf ~"}}},
            {"type": "text", "text": "hi", "action": {"capability": "audio.set_volume"}}
        ]}});
        let errs = validate(&c, "ai", &caps).unwrap_err();
        let all: Vec<String> = errs.iter().map(ToString::to_string).collect();
        assert!(all.iter().any(|e| e.contains("unknown field `script`")), "{all:?}");
        assert!(all.iter().any(|e| e.contains("unknown type \"iframe\"")), "{all:?}");
        assert!(all.iter().any(|e| e.contains("shell.exec")), "{all:?}");
        assert!(all.iter().any(|e| e.contains("only controls carry")), "{all:?}");
    }

    #[test]
    fn a_model_cannot_claim_live_data() {
        let c = json!({"schema": SCHEMA, "title": "T", "provenance": "live",
            "root": {"type": "metric", "label": "CPU", "value": "1", "provenance": "live"}});
        let out = validate(&c, "ai", &caps).unwrap();
        assert_eq!(out["provenance"], "ai");
        assert_eq!(out["root"]["provenance"], "ai");
    }

    #[test]
    fn limits_hold() {
        let kids: Vec<Value> = (0..70).map(|_| json!({"type": "text", "text": "x"})).collect();
        let c = json!({"schema": SCHEMA, "title": "T", "root": {"type": "stack", "children": kids}});
        assert!(validate(&c, "ai", &caps).is_err());
        let mut deep = json!({"type": "text", "text": "x"});
        for _ in 0..20 {
            deep = json!({"type": "card", "children": [deep]});
        }
        let c = json!({"schema": SCHEMA, "title": "T", "root": deep});
        assert!(validate(&c, "ai", &caps).unwrap_err().iter().any(|e| e.message.contains("deeper")));
        let c = json!({"schema": SCHEMA, "title": "T", "root": {"type": "slider", "label": "v", "min": 1, "max": 0, "value": 0,
            "action": {"capability": "audio.set_volume"}}});
        assert!(validate(&c, "ai", &caps).is_err());
        let c = json!({"schema": SCHEMA, "title": "T", "root": {"type": "image_preview", "path": "/etc/shadow"}});
        assert!(validate(&c, "ai", &caps).is_err());
        let c = json!({"schema": "nl.canvas.v2", "title": "T", "root": {"type": "text", "text": "x"}});
        assert!(validate(&c, "ai", &caps).is_err());
        assert!(validate(&json!([1, 2]), "ai", &caps).is_err());
    }

    #[test]
    fn duplicate_ids_and_bad_rows_are_rejected() {
        let c = json!({"schema": SCHEMA, "title": "T", "root": {"type": "stack", "children": [
            {"type": "text", "id": "a", "text": "x"}, {"type": "text", "id": "a", "text": "y"},
            {"type": "table", "columns": ["a", "b"], "rows": [["1"]]}
        ]}});
        let errs = validate(&c, "ai", &caps).unwrap_err();
        assert!(errs.iter().any(|e| e.message.contains("duplicate id")));
        assert!(errs.iter().any(|e| e.message.contains("a row is 2")));
    }

    #[test]
    fn blocks_are_extracted_from_a_reply() {
        let (prose, blocks) = extract_blocks("Here you go.\n```nl-canvas\n{\"a\":1}\n```\nDone.");
        assert_eq!(prose, "Here you go.\nDone.");
        assert_eq!(blocks, vec!["{\"a\":1}\n"]);
    }
}
