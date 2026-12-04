//! Canvases that need no model: built from live data by the broker's read-only capabilities.
//! They answer common asks instantly and offline ("how's my disk?", "make it darker"), and turn a
//! file dropped on the notch into something useful (a chart of a CSV, a diff of a repository, the
//! errors in a log, the text of a document). Everything here is marked LIVE.

use crate::broker;
use serde_json::{json, Value};
use std::path::Path;

pub const UTILITIES: &[(&str, &str)] = &[
    ("diagnostics", "System diagnostics"),
    ("storage", "Storage"),
    ("git", "Git changes"),
    ("appearance", "Display & appearance"),
    ("cockpit", "Sound & processes"),
];

fn canvas(id: &str, title: &str, subtitle: &str, layout: &str, root: Value) -> Value {
    json!({"schema": crate::canvas::SCHEMA, "id": id, "title": title, "subtitle": subtitle, "layout": layout, "provenance": "live", "root": root})
}

pub fn human_bytes(b: u64) -> String {
    let units = ["B", "KB", "MB", "GB", "TB"];
    let mut v = b as f64;
    let mut i = 0;
    while v >= 1000.0 && i < units.len() - 1 {
        v /= 1000.0;
        i += 1;
    }
    if i == 0 {
        format!("{b} B")
    } else if v >= 100.0 {
        format!("{v:.0} {}", units[i])
    } else {
        format!("{v:.1} {}", units[i])
    }
}

fn duration(secs: u64) -> String {
    let (d, h, m) = (secs / 86_400, secs / 3600 % 24, secs / 60 % 60);
    if d > 0 {
        format!("{d}d {h}h")
    } else if h > 0 {
        format!("{h}h {m}m")
    } else {
        format!("{m}m")
    }
}

fn tone_for(fraction: f64) -> &'static str {
    if fraction > 0.9 {
        "danger"
    } else if fraction > 0.75 {
        "warning"
    } else {
        "success"
    }
}

pub fn diagnostics_canvas(d: &Value) -> Value {
    let mt = d["mem_total"].as_u64().unwrap_or(0);
    let mu = d["mem_used"].as_u64().unwrap_or(0);
    let st = d["swap_total"].as_u64().unwrap_or(0);
    let su = d["swap_used"].as_u64().unwrap_or(0);
    let cpu = d["cpu"].as_f64().unwrap_or(0.0);
    let mem = if mt > 0 { mu as f64 / mt as f64 } else { 0.0 };
    let load: Vec<String> = d["load"].as_array().map(|a| a.iter().filter_map(Value::as_f64).map(|x| format!("{x:.2}")).collect()).unwrap_or_default();
    let mut rows = vec![
        json!(["Kernel", d["kernel"].as_str().unwrap_or("")]),
        json!(["Processors", d["cpus"].as_u64().unwrap_or(1)]),
        json!(["Load (1, 5, 15 min)", load.join("  ")]),
        json!(["Up for", duration(d["uptime"].as_u64().unwrap_or(0))]),
    ];
    if st > 0 {
        rows.push(json!(["Swap", format!("{} of {}", human_bytes(su), human_bytes(st))]));
    }
    for t in d["temperatures"].as_array().into_iter().flatten().take(4) {
        rows.push(json!([t["zone"].as_str().unwrap_or("sensor"), format!("{:.0} °C", t["celsius"].as_f64().unwrap_or(0.0))]));
    }
    canvas(
        "util-diagnostics",
        "System diagnostics",
        "Live from /proc",
        "compact",
        json!({"type": "stack", "direction": "column", "gap": 10, "children": [
            {"type": "grid", "columns": 2, "children": [
                {"type": "ring_gauge", "label": "CPU", "value": cpu.clamp(0.0, 1.0), "display": format!("{:.0}%", cpu * 100.0), "tone": tone_for(cpu)},
                {"type": "ring_gauge", "label": "Memory", "value": mem.clamp(0.0, 1.0), "display": human_bytes(mu), "tone": tone_for(mem)},
            ]},
            {"type": "table", "columns": ["", ""], "rows": rows},
        ]}),
    )
}

pub fn storage_canvas(s: &Value) -> Value {
    let size = s["disk_size"].as_u64().unwrap_or(0);
    let used = s["disk_used"].as_u64().unwrap_or(0);
    let free = s["disk_free"].as_u64().unwrap_or(0);
    let frac = if size > 0 { used as f64 / size as f64 } else { 0.0 };
    let folders: Vec<&Value> = s["folders"].as_array().map(|a| a.iter().take(8).collect()).unwrap_or_default();
    let labels: Vec<String> = folders.iter().map(|f| f["name"].as_str().unwrap_or("").to_string()).collect();
    let values: Vec<f64> = folders.iter().map(|f| f["bytes"].as_u64().unwrap_or(0) as f64 / 1e6).collect();
    let items: Vec<Value> = folders
        .iter()
        .map(|f| json!({"title": f["name"], "trailing": human_bytes(f["bytes"].as_u64().unwrap_or(0))}))
        .collect();
    let mut children = vec![
        json!({"type": "progress_bar", "label": format!("{} used of {}", human_bytes(used), human_bytes(size)), "value": frac.clamp(0.0, 1.0), "tone": tone_for(frac)}),
        json!({"type": "metric", "label": "Free", "value": human_bytes(free), "tone": tone_for(frac)}),
    ];
    if !values.is_empty() && values.iter().any(|v| *v > 0.0) {
        children.push(json!({"type": "chart", "kind": "bar", "labels": labels, "series": [{"name": "MB", "values": values}]}));
        children.push(json!({"type": "list", "items": items}));
    }
    if !s["complete"].as_bool().unwrap_or(true) {
        children.push(json!({"type": "text", "text": "Large folder: sizes are partial.", "tone": "secondary"}));
    }
    canvas(
        "util-storage",
        "Storage",
        s["path"].as_str().unwrap_or(""),
        "compact",
        json!({"type": "stack", "direction": "column", "gap": 10, "children": children}),
    )
}

/// `git diff` text as diff_view lines, per file.
pub fn diff_lines(diff: &str) -> Vec<(String, Vec<Value>)> {
    let mut files: Vec<(String, Vec<Value>)> = vec![];
    for l in diff.lines() {
        if let Some(rest) = l.strip_prefix("diff --git ") {
            let name = rest.split(" b/").nth(1).unwrap_or(rest).to_string();
            files.push((name, vec![]));
            continue;
        }
        let Some((_, lines)) = files.last_mut() else { continue };
        if l.starts_with("index ") || l.starts_with("--- ") || l.starts_with("+++ ") || l.starts_with("new file") || l.starts_with("deleted file") {
            continue;
        }
        let kind = if l.starts_with("@@") {
            "hunk"
        } else if l.starts_with('+') {
            "add"
        } else if l.starts_with('-') {
            "del"
        } else {
            "ctx"
        };
        let text = if kind == "hunk" { l.to_string() } else { l.get(1..).unwrap_or("").to_string() };
        if lines.len() < 400 {
            lines.push(json!({"kind": kind, "text": text.chars().take(400).collect::<String>()}));
        }
    }
    files
}

pub fn git_canvas(status: &Value, diff: &Value) -> Value {
    let files = diff_lines(diff["diff"].as_str().unwrap_or(""));
    let changed: Vec<Value> = status["files"]
        .as_array()
        .into_iter()
        .flatten()
        .take(40)
        .map(|f| json!({"title": f["path"], "trailing": f["status"]}))
        .collect();
    let mut tabs = vec![json!({"type": "list", "items": changed})];
    let mut labels = vec!["Files".to_string()];
    for (name, lines) in files.into_iter().take(6) {
        let short = Path::new(&name).file_name().map(|n| n.to_string_lossy().to_string()).unwrap_or(name.clone());
        labels.push(short.chars().take(24).collect());
        tabs.push(json!({"type": "diff_view", "file": name, "lines": lines}));
    }
    let repo = status["repo"].as_str().unwrap_or("");
    canvas(
        "util-git",
        "Git changes",
        &format!("{} · {}", Path::new(repo).file_name().map(|n| n.to_string_lossy().to_string()).unwrap_or_default(), status["branch"].as_str().unwrap_or("")),
        "wide",
        json!({"type": "stack", "direction": "column", "gap": 8, "children": [
            {"type": "text", "text": if diff["stat"].as_str().unwrap_or("").is_empty() { "No uncommitted changes".to_string() } else { diff["stat"].as_str().unwrap_or("").to_string() }, "tone": "secondary"},
            {"type": "tabs", "labels": labels, "children": tabs},
        ]}),
    )
}

pub fn appearance_canvas(a: &Value) -> Value {
    let accent = a["accent"].as_str().unwrap_or("blue");
    let sel = broker::ACCENTS.iter().position(|x| *x == accent).unwrap_or(0);
    let mut children = vec![];
    if let Some(dark) = a["dark"].as_bool() {
        children.push(json!({"type": "toggle", "label": "Dark appearance", "value": dark, "action": {"capability": "appearance.set_dark", "args": {}}}));
        children.push(json!({"type": "segmented_control", "label": "Accent", "options": broker::ACCENTS, "selected": sel,
            "action": {"capability": "appearance.set_accent", "args": {}}}));
    } else {
        children.push(json!({"type": "text", "text": "The appearance service isn't running, so dark mode and accent can't be read.", "tone": "warning"}));
    }
    children.push(json!({"type": "slider", "label": "Glass", "min": 0, "max": 1, "step": 0.05, "value": a["glass"].as_f64().unwrap_or(0.5).clamp(0.0, 1.0),
        "action": {"capability": "appearance.set_glass", "args": {}}}));
    canvas(
        "util-appearance",
        "Display & appearance",
        "Changes apply now · Undo puts them back",
        "compact",
        json!({"type": "stack", "direction": "column", "gap": 10, "children": children}),
    )
}

pub fn cockpit_canvas(audio: Option<&Value>, procs: &Value) -> Value {
    let mut children = vec![];
    match audio {
        Some(a) => {
            children.push(json!({"type": "slider", "label": "Volume", "min": 0, "max": 1, "step": 0.05, "unit": "%",
                "value": a["volume"].as_f64().unwrap_or(0.0).clamp(0.0, 1.0), "action": {"capability": "audio.set_volume", "args": {}}}));
            children.push(json!({"type": "toggle", "label": "Mute", "value": a["muted"].as_bool().unwrap_or(false),
                "action": {"capability": "audio.set_mute", "args": {}}}));
        }
        None => children.push(json!({"type": "text", "text": "No sound output (PipeWire isn't running).", "tone": "warning"})),
    }
    let rows: Vec<Value> = procs["processes"]
        .as_array()
        .into_iter()
        .flatten()
        .take(8)
        .map(|p| json!([p["name"], human_bytes(p["rss"].as_u64().unwrap_or(0)), p["pid"]]))
        .collect();
    children.push(json!({"type": "table", "columns": ["Process", "Memory", "PID"], "rows": rows}));
    // One "Quit" per process of the user's: each asks again in the notch before it runs.
    let quits: Vec<Value> = procs["processes"]
        .as_array()
        .into_iter()
        .flatten()
        .filter(|p| p["mine"].as_bool().unwrap_or(false))
        .take(3)
        .map(|p| json!({"type": "button", "label": format!("Quit {}", p["name"].as_str().unwrap_or("")), "style": "destructive",
            "action": {"capability": "process.terminate", "args": {"pid": p["pid"]}}}))
        .collect();
    if !quits.is_empty() {
        children.push(json!({"type": "stack", "direction": "row", "gap": 6, "children": quits}));
    }
    canvas(
        "util-cockpit",
        "Sound & processes",
        "Live",
        "compact",
        json!({"type": "stack", "direction": "column", "gap": 10, "children": children}),
    )
}

/// The utility canvas called `name`, built now from live data.
pub fn build(name: &str, ctx: &broker::Context, arg: Option<&str>) -> Result<Value, String> {
    match name {
        "diagnostics" => Ok(diagnostics_canvas(&broker::diagnostics())),
        "storage" => Ok(storage_canvas(&broker::storage(&json!({}))?)),
        "git" => {
            let a = json!({"path": arg.unwrap_or("~")});
            Ok(git_canvas(&broker::git_status(&a)?, &broker::git_diff(&a)?))
        }
        "appearance" => Ok(appearance_canvas(&broker::appearance_state(ctx.bus))),
        "cockpit" => Ok(cockpit_canvas(broker::audio_state().ok().as_ref(), &broker::processes())),
        _ => Err(format!("no utility called {name}")),
    }
}

/// Picks a utility for an ask that needs no model, or None.
pub fn route(prompt: &str) -> Option<&'static str> {
    // Padded and without punctuation, so " ram " matches the word and not "program".
    let p = format!(" {} ", prompt.to_lowercase().chars().map(|c| if c.is_alphanumeric() || c == '\'' { c } else { ' ' }).collect::<String>());
    let has = |words: &[&str]| words.iter().any(|w| p.contains(w));
    // Questions that want reasoning go to the model even when they mention a keyword.
    if p.split_whitespace().count() > 14 || has(&[" why ", "explain", " write ", "summar", "help me"]) {
        return None;
    }
    if has(&["disk", "storage", "space left", "free space", "drive full"]) {
        Some("storage")
    } else if has(&["git diff", "git status", "uncommitted", "my changes", "repo changes", " diff "]) {
        Some("git")
    } else if has(&["dark mode", "light mode", "accent", "glass", "appearance", "brightness", "darker", "lighter"]) {
        Some("appearance")
    } else if has(&["volume", "mute", "sound", "audio", "process", "what's running", "task manager", "memory hog"]) {
        Some("cockpit")
    } else if has(&["diagnos", " cpu", " ram ", "memory", "temperature", "system status", "how's my computer", "health", "uptime", "load average"]) {
        Some("diagnostics")
    } else {
        None
    }
}

// ---- files dropped on the notch ----------------------------------------------------------------

/// A CSV (or TSV) as a table and, when a column is numeric, a chart.
pub fn csv_canvas(name: &str, text: &str) -> Value {
    let delim = if text.lines().next().map(|l| l.matches('\t').count() > l.matches(',').count()).unwrap_or(false) { '\t' } else { ',' };
    let rows: Vec<Vec<String>> = text.lines().filter(|l| !l.trim().is_empty()).take(501).map(|l| split_csv(l, delim)).collect();
    let Some((head, body)) = rows.split_first() else {
        return canvas("drop-csv", name, "Empty file", "compact", json!({"type": "text", "text": "The file is empty."}));
    };
    let cols = head.len().clamp(1, 12);
    let header: Vec<String> = head.iter().take(cols).cloned().collect();
    let body: Vec<Vec<String>> = body.iter().map(|r| (0..cols).map(|i| r.get(i).cloned().unwrap_or_default()).collect()).collect();
    let numeric: Vec<usize> = (0..cols)
        .filter(|&c| !body.is_empty() && body.iter().filter(|r| r[c].trim().parse::<f64>().is_ok()).count() * 10 >= body.len() * 9)
        .collect();
    let mut children = vec![json!({"type": "text", "text": format!("{} rows · {} columns", body.len(), cols), "tone": "secondary"})];
    if let Some(&first_num) = numeric.iter().find(|&&c| c != 0).or(numeric.first()) {
        let label_col = (0..cols).find(|c| !numeric.contains(c));
        let take: Vec<&Vec<String>> = body.iter().take(60).collect();
        let labels: Vec<String> = take.iter().enumerate().map(|(i, r)| label_col.map(|c| r[c].chars().take(16).collect()).unwrap_or_else(|| (i + 1).to_string())).collect();
        let series: Vec<Value> = numeric
            .iter()
            .filter(|c| **c == first_num || numeric.len() <= 4)
            .take(4)
            .map(|&c| json!({"name": header[c], "values": take.iter().map(|r| r[c].trim().parse::<f64>().unwrap_or(0.0)).collect::<Vec<_>>()}))
            .collect();
        children.push(json!({"type": "chart", "kind": if take.len() > 12 { "line" } else { "bar" }, "labels": labels, "series": series}));
        let vals: Vec<f64> = body.iter().filter_map(|r| r[first_num].trim().parse::<f64>().ok()).collect();
        if !vals.is_empty() {
            let sum: f64 = vals.iter().sum();
            let max = vals.iter().cloned().fold(f64::MIN, f64::max);
            let min = vals.iter().cloned().fold(f64::MAX, f64::min);
            children.push(json!({"type": "grid", "columns": 3, "children": [
                {"type": "metric", "label": format!("{} total", header[first_num]), "value": fmt_num(sum)},
                {"type": "metric", "label": "Average", "value": fmt_num(sum / vals.len() as f64)},
                {"type": "metric", "label": "Range", "value": format!("{} – {}", fmt_num(min), fmt_num(max))},
            ]}));
        }
    }
    let table_rows: Vec<Value> = body.iter().take(100).map(|r| json!(r)).collect();
    children.push(json!({"type": "table", "columns": header, "rows": table_rows, "sortable": true}));
    canvas("drop-csv", name, "Dropped file", "wide", json!({"type": "stack", "direction": "column", "gap": 10, "children": children}))
}

fn fmt_num(v: f64) -> String {
    if v.fract() == 0.0 && v.abs() < 1e12 {
        format!("{}", v as i64)
    } else {
        format!("{v:.2}")
    }
}

fn split_csv(line: &str, delim: char) -> Vec<String> {
    let mut out = vec![];
    let mut cur = String::new();
    let mut quoted = false;
    let mut chars = line.chars().peekable();
    while let Some(c) = chars.next() {
        match c {
            '"' if quoted && chars.peek() == Some(&'"') => {
                cur.push('"');
                chars.next();
            }
            '"' => quoted = !quoted,
            c if c == delim && !quoted => out.push(std::mem::take(&mut cur).trim().to_string()),
            c => cur.push(c),
        }
    }
    out.push(cur.trim().to_string());
    out
}

/// The errors and warnings in a log, counted, with the last ones listed.
pub fn log_canvas(name: &str, text: &str) -> Value {
    let lines: Vec<&str> = text.lines().collect();
    let is = |l: &str, words: &[&str]| {
        let u = l.to_lowercase();
        words.iter().any(|w| u.contains(w))
    };
    let errors: Vec<&str> = lines.iter().copied().filter(|l| is(l, &["error", "fatal", "panic", "failed", "exception", "segfault"])).collect();
    let warnings: Vec<&str> = lines.iter().copied().filter(|l| is(l, &["warn"]) && !is(l, &["error"])).collect();
    let items: Vec<Value> = errors.iter().rev().take(30).map(|l| json!({"title": l.trim().chars().take(160).collect::<String>()})).collect();
    let mut children = vec![json!({"type": "grid", "columns": 3, "children": [
        {"type": "metric", "label": "Lines", "value": lines.len().to_string()},
        {"type": "metric", "label": "Errors", "value": errors.len().to_string(), "tone": if errors.is_empty() { "success" } else { "danger" }},
        {"type": "metric", "label": "Warnings", "value": warnings.len().to_string(), "tone": if warnings.is_empty() { "success" } else { "warning" }},
    ]})];
    if items.is_empty() {
        children.push(json!({"type": "text", "text": "No errors found.", "tone": "success"}));
    } else {
        children.push(json!({"type": "list", "items": items}));
    }
    let tail: String = lines.iter().rev().take(20).rev().copied().collect::<Vec<_>>().join("\n");
    children.push(json!({"type": "accordion", "title": "Last 20 lines", "open": false, "children": [{"type": "code_block", "code": tail.chars().take(6000).collect::<String>()}]}));
    canvas("drop-log", name, "Dropped log", "wide", json!({"type": "stack", "direction": "column", "gap": 10, "children": children}))
}

/// The readable text of a document (plain text, Markdown, PDF through pdftotext when installed).
pub fn text_canvas(name: &str, text: &str, mime: &str) -> Value {
    let words = text.split_whitespace().count();
    let body: String = text.chars().take(6000).collect();
    canvas(
        "drop-text",
        name,
        &format!("{mime} · {words} words"),
        "wide",
        json!({"type": "stack", "direction": "column", "gap": 8, "children": [
            {"type": "code_block", "code": if body.is_empty() { "(no text found)".to_string() } else { body }, "language": "text"},
            {"type": "button", "label": "Remember the first line", "style": "secondary",
             "action": {"capability": "memory.remember", "args": {"text": text.lines().find(|l| !l.trim().is_empty()).unwrap_or("").chars().take(300).collect::<String>()}}},
        ]}),
    )
}

/// A canvas for a file or folder dropped on the notch, by what it is.
pub fn dropped(path: &str, ctx: &broker::Context) -> Result<Value, String> {
    let p = broker::path_in_home(path)?;
    let name = p.file_name().map(|n| n.to_string_lossy().to_string()).unwrap_or_default();
    if p.is_dir() {
        if p.join(".git").exists() {
            return build("git", ctx, Some(&p.to_string_lossy()));
        }
        return Ok(storage_canvas(&broker::storage(&json!({"path": p.to_string_lossy()}))?));
    }
    let info = broker::file_inspect(&json!({"path": p.to_string_lossy()}))?;
    let mime = info["mime"].as_str().unwrap_or("");
    let head = info["head"].as_str().unwrap_or("");
    let ext = p.extension().map(|e| e.to_string_lossy().to_lowercase()).unwrap_or_default();
    if ext == "csv" || ext == "tsv" || mime == "text/csv" {
        return Ok(csv_canvas(&name, head));
    }
    if ext == "log" || name.ends_with(".log.1") || head.lines().take(20).filter(|l| l.contains("ERROR") || l.contains("WARN") || l.contains("INFO")).count() >= 3 {
        return Ok(log_canvas(&name, head));
    }
    if ext == "diff" || ext == "patch" {
        let files = diff_lines(head);
        let first = files.into_iter().next();
        return Ok(canvas("drop-diff", &name, "Dropped patch", "wide", match first {
            Some((f, lines)) => json!({"type": "diff_view", "file": f, "lines": lines}),
            None => json!({"type": "code_block", "code": head.chars().take(6000).collect::<String>()}),
        }));
    }
    if mime == "application/pdf" {
        let text = broker::run("pdftotext", &["-l", "5", &p.to_string_lossy(), "-"], std::time::Duration::from_secs(10))
            .map_err(|_| "Reading PDFs needs poppler-utils (pdftotext)".to_string())?;
        return Ok(text_canvas(&name, &text, mime));
    }
    if mime.starts_with("image/") {
        return Ok(canvas("drop-image", &name, &format!("{mime} · {}", human_bytes(info["bytes"].as_u64().unwrap_or(0))), "compact",
            json!({"type": "image_preview", "path": p.to_string_lossy(), "caption": name})));
    }
    if mime.starts_with("text/") || mime.contains("json") || mime.contains("xml") {
        return Ok(text_canvas(&name, head, mime));
    }
    Ok(canvas("drop-file", &name, mime, "compact", json!({"type": "table", "columns": ["", ""], "rows": [
        ["Type", mime], ["Size", human_bytes(info["bytes"].as_u64().unwrap_or(0))], ["Where", p.parent().map(|d| d.to_string_lossy().to_string()).unwrap_or_default()],
    ]})))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::canvas::validate;

    fn valid(c: &Value) {
        if let Err(e) = validate(c, "live", &broker::registered) {
            panic!("{}: {:?}", serde_json::to_string_pretty(c).unwrap(), e);
        }
    }

    #[test]
    fn every_utility_canvas_validates() {
        valid(&diagnostics_canvas(&broker::diagnostics()));
        valid(&storage_canvas(&json!({"path": "/home/x", "disk_size": 100_000_000_000u64, "disk_used": 95_000_000_000u64, "disk_free": 5_000_000_000u64,
            "folders": [{"name": "Videos", "bytes": 40_000_000_000u64}, {"name": "Music", "bytes": 1000}], "complete": false})));
        let diff = "diff --git a/src/a.rs b/src/a.rs\nindex 1..2\n--- a/src/a.rs\n+++ b/src/a.rs\n@@ -1,2 +1,2 @@\n fn a() {}\n-old\n+new\n";
        valid(&git_canvas(&json!({"repo": "/home/x/p", "branch": "main", "files": [{"status": "M", "path": "src/a.rs"}]}), &json!({"diff": diff, "stat": "1 file changed"})));
        valid(&appearance_canvas(&json!({"dark": true, "accent": "green", "glass": 0.4})));
        valid(&appearance_canvas(&json!({"dark": null, "accent": null, "glass": 0.4})));
        valid(&cockpit_canvas(Some(&json!({"volume": 0.4, "muted": false})), &broker::processes()));
        valid(&cockpit_canvas(None, &json!({"processes": []})));
        valid(&csv_canvas("sales.csv", "month,revenue,cost\nJan,100,40\nFeb,\"1,20\",50\nMar,140,60\n"));
        valid(&csv_canvas("empty.csv", ""));
        valid(&log_canvas("app.log", "INFO start\nWARN slow\nERROR boom\nINFO end\n"));
        valid(&text_canvas("a.md", "# Title\nbody", "text/markdown"));
    }

    #[test]
    fn diff_and_csv_parsing() {
        let files = diff_lines("diff --git a/x b/x\n@@ -1 +1 @@\n-a\n+b\n ctx\n");
        assert_eq!(files[0].0, "x");
        let kinds: Vec<&str> = files[0].1.iter().map(|l| l["kind"].as_str().unwrap()).collect();
        assert_eq!(kinds, ["hunk", "del", "add", "ctx"]);
        assert_eq!(split_csv("a,\"b,c\",\"d\"\"e\"", ','), vec!["a", "b,c", "d\"e"]);
        let c = csv_canvas("t.csv", "name,score\nann,3\nbob,5\n");
        assert_eq!(c["root"]["children"][1]["type"], "chart");
    }

    #[test]
    fn routing() {
        assert_eq!(route("how much disk space do I have"), Some("storage"));
        assert_eq!(route("turn on dark mode"), Some("appearance"));
        assert_eq!(route("what's using my ram"), Some("diagnostics"));
        assert_eq!(route("set volume lower"), Some("cockpit"));
        assert_eq!(route("show my git diff"), Some("git"));
        assert_eq!(route("write a poem about the sea"), None);
        assert_eq!(route("explain why my cpu is high"), None);
        assert_eq!(human_bytes(1_500_000_000), "1.5 GB");
    }
}
