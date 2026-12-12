use crate::canvas::LiveSystemSnapshot;
use crate::memory::{unix_now, write_atomic};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum PolicyTier {
    ReadOnly,
    ReversibleWrite,
    PrivilegedConfirm,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct UndoRecord {
    pub id: String,
    pub action: String,
    pub target_path: String,
    pub previous_content: Option<String>,
    pub timestamp: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ActionOutcome {
    pub ok: bool,
    pub tier: PolicyTier,
    pub message: String,
    pub data: Value,
    pub undo_id: Option<String>,
    pub requires_approval: bool,
}

const ALLOWED_APPS: &[&str] = &[
    "cutefish-system-monitor",
    "cutefish-disk-utility",
    "cutefish-filemanager",
    "cutefish-calculator",
    "cutefish-text-editor",
    "cupertino-settings",
    "nexiloop-terminal",
    "hifi",
    "nexiloop-ask",
    "nexiloop-notes",
];

pub struct CapabilityBroker {
    state_dir: PathBuf,
    approved_roots: Vec<PathBuf>,
}

impl CapabilityBroker {
    pub fn new(state_dir: PathBuf) -> Self {
        let home = PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()));
        Self {
            state_dir,
            approved_roots: vec![home.clone(), PathBuf::from("/tmp")],
        }
    }

    pub fn registered_actions() -> HashSet<String> {
        [
            "system.diagnostics",
            "system.storage",
            "system.processes",
            "git.status",
            "git.diff",
            "files.search",
            "settings.get",
            "settings.set_dark_mode",
            "settings.set_notch_material",
            "settings.set_volume",
            "settings.open_pane",
            "app.launch",
            "agent.delegate",
            "undo.last",
        ]
        .into_iter()
        .map(String::from)
        .collect()
    }

    pub fn tier_of(base_action: &str) -> Option<PolicyTier> {
        match base_action {
            "system.diagnostics"
            | "system.storage"
            | "system.processes"
            | "git.status"
            | "git.diff"
            | "files.search"
            | "settings.get"
            | "settings.open_pane" => Some(PolicyTier::ReadOnly),
            "settings.set_dark_mode"
            | "settings.set_notch_material"
            | "settings.set_volume"
            | "app.launch"
            | "undo.last" => Some(PolicyTier::ReversibleWrite),
            "agent.delegate" => Some(PolicyTier::PrivilegedConfirm),
            _ => None,
        }
    }

    /// Wrap untrusted file/terminal output so prompt injection cannot masquerade as instructions.
    pub fn fence_untrusted(source: &str, text: &str) -> String {
        let sanitized = text.replace("</untrusted_data>", "[/untrusted_data]");
        format!("<untrusted_data source=\"{source}\">\n{sanitized}\n</untrusted_data>")
    }

    pub fn execute(&self, action: &str, arg: &Value) -> ActionOutcome {
        let (base, suffix) = match action.split_once(':') {
            Some((b, s)) => (b, Some(s)),
            None => (action, None),
        };
        let Some(tier) = Self::tier_of(base) else {
            return ActionOutcome {
                ok: false,
                tier: PolicyTier::PrivilegedConfirm,
                message: format!("denied unregistered capability '{base}'"),
                data: Value::Null,
                undo_id: None,
                requires_approval: false,
            };
        };

        match base {
            "system.diagnostics" | "system.storage" | "system.processes" => {
                let snap = collect_live_snapshot(None);
                ActionOutcome {
                    ok: true,
                    tier,
                    message: "collected live system metrics".into(),
                    data: serde_json::to_value(snap).unwrap_or(Value::Null),
                    undo_id: None,
                    requires_approval: false,
                }
            }
            "git.status" | "git.diff" => {
                let dir = arg
                    .get("cwd")
                    .and_then(Value::as_str)
                    .map(PathBuf::from)
                    .unwrap_or_else(|| std::env::current_dir().unwrap_or_else(|_| PathBuf::from(".")));
                let snap = collect_live_snapshot(Some(&dir));
                ActionOutcome {
                    ok: true,
                    tier,
                    message: format!("git branch {}", snap.git_branch),
                    data: json!({
                        "branch": snap.git_branch,
                        "status": snap.git_status_lines,
                        "diff_stat": Self::fence_untrusted("git.diff", &snap.git_diff_stat),
                    }),
                    undo_id: None,
                    requires_approval: false,
                }
            }
            "files.search" => {
                let raw_root = arg.get("root").and_then(Value::as_str).unwrap_or(".");
                let query = arg.get("query").and_then(Value::as_str).unwrap_or("");
                match self.safe_search_files(Path::new(raw_root), query) {
                    Ok(hits) => ActionOutcome {
                        ok: true,
                        tier,
                        message: format!("found {} matching files", hits.len()),
                        data: json!({ "files": hits }),
                        undo_id: None,
                        requires_approval: false,
                    },
                    Err(err) => ActionOutcome {
                        ok: false,
                        tier,
                        message: err,
                        data: Value::Null,
                        undo_id: None,
                        requires_approval: false,
                    },
                }
            }
            "settings.set_dark_mode" => {
                let dark = arg.get("value").and_then(Value::as_bool).unwrap_or(true);
                self.write_cupertino_reversible(
                    "appearance.conf",
                    "theme",
                    if dark { "dark" } else { "light" },
                    base,
                )
            }
            "settings.set_notch_material" => {
                let raw = arg.get("value").and_then(Value::as_str).unwrap_or("Black");
                let norm = match raw.to_lowercase().as_str() {
                    "liquid glass" | "glass" => "glass",
                    "acrylic" => "acrylic",
                    "frosted glass" | "frosted" => "frosted",
                    _ => "black",
                };
                self.write_cupertino_reversible("island.conf", "Material", norm, base)
            }
            "settings.set_volume" => {
                let pct = arg
                    .get("value")
                    .and_then(Value::as_f64)
                    .unwrap_or(50.0)
                    .clamp(0.0, 100.0) as u32;
                let _ = Command::new("wpctl")
                    .args(["set-volume", "@DEFAULT_AUDIO_SINK@", &format!("{pct}%")])
                    .status();
                ActionOutcome {
                    ok: true,
                    tier,
                    message: format!("set volume to {pct}%"),
                    data: json!({ "volume": pct }),
                    undo_id: None,
                    requires_approval: false,
                }
            }
            "settings.open_pane" => {
                let pane = suffix
                    .or_else(|| arg.get("pane").and_then(Value::as_str))
                    .unwrap_or("appearance");
                let _ = Command::new("cupertino-settings").arg(pane).spawn();
                ActionOutcome {
                    ok: true,
                    tier,
                    message: format!("opened Settings pane '{pane}'"),
                    data: json!({ "pane": pane }),
                    undo_id: None,
                    requires_approval: false,
                }
            }
            "app.launch" => {
                let app = suffix
                    .or_else(|| arg.get("app").and_then(Value::as_str))
                    .unwrap_or("");
                if !ALLOWED_APPS.contains(&app) {
                    return ActionOutcome {
                        ok: false,
                        tier,
                        message: format!("application '{app}' is not in the allowlist"),
                        data: Value::Null,
                        undo_id: None,
                        requires_approval: false,
                    };
                }
                let _ = Command::new(app).spawn();
                ActionOutcome {
                    ok: true,
                    tier,
                    message: format!("launched {app}"),
                    data: json!({ "app": app }),
                    undo_id: None,
                    requires_approval: false,
                }
            }
            "undo.last" => match self.undo_last() {
                Ok(Some(rec)) => ActionOutcome {
                    ok: true,
                    tier,
                    message: format!("rolled back '{}' ({})", rec.action, rec.target_path),
                    data: serde_json::to_value(rec).unwrap_or(Value::Null),
                    undo_id: None,
                    requires_approval: false,
                },
                Ok(None) => ActionOutcome {
                    ok: false,
                    tier,
                    message: "no reversible actions to undo".into(),
                    data: Value::Null,
                    undo_id: None,
                    requires_approval: false,
                },
                Err(e) => ActionOutcome {
                    ok: false,
                    tier,
                    message: format!("undo failed: {e}"),
                    data: Value::Null,
                    undo_id: None,
                    requires_approval: false,
                },
            },
            "agent.delegate" => {
                // Privileged multi-step delegation requires click-only approval in Grok's notch
                let detail = arg
                    .get("goal")
                    .and_then(Value::as_str)
                    .unwrap_or("Run isolated Agent Desktop task");
                let _ = Command::new("gdbus")
                    .args([
                        "call",
                        "--session",
                        "--dest",
                        "org.nexiloop.Island",
                        "--object-path",
                        "/Island",
                        "--method",
                        "org.nexiloop.Island.requestApproval",
                        "nL Intelligence",
                        "Agent Desktop Task",
                        detail,
                    ])
                    .output();
                ActionOutcome {
                    ok: true,
                    tier,
                    message: "awaiting click-only user approval in the notch".into(),
                    data: json!({ "goal": detail, "sandbox": "nexiloop-agent-desktop" }),
                    undo_id: None,
                    requires_approval: true,
                }
            }
            _ => ActionOutcome {
                ok: false,
                tier,
                message: "unsupported action".into(),
                data: Value::Null,
                undo_id: None,
                requires_approval: false,
            },
        }
    }

    fn safe_search_files(&self, root: &Path, query: &str) -> Result<Vec<String>, String> {
        let raw = root.to_string_lossy();
        if raw.contains("..") {
            return Err("path traversal '..' is forbidden".into());
        }
        let canon = fs::canonicalize(root).map_err(|e| format!("invalid path: {e}"))?;
        let blocked = [".ssh", ".gnupg", "/etc/shadow", "/etc/gshadow"];
        let cstr = canon.to_string_lossy();
        if blocked.iter().any(|b| cstr.contains(b)) {
            return Err(format!("access to sensitive path '{}' is denied", cstr));
        }
        if !self.approved_roots.iter().any(|r| {
            fs::canonicalize(r)
                .map(|cr| canon.starts_with(&cr))
                .unwrap_or(false)
        }) {
            return Err(format!("path '{}' is outside approved roots", cstr));
        }
        let q = query.to_lowercase();
        let mut hits = Vec::new();
        if let Ok(rd) = fs::read_dir(&canon) {
            for e in rd.flatten() {
                let name = e.file_name().to_string_lossy().to_string();
                if q.is_empty() || name.to_lowercase().contains(&q) {
                    hits.push(e.path().display().to_string());
                    if hits.len() >= 50 {
                        break;
                    }
                }
            }
        }
        Ok(hits)
    }

    fn write_cupertino_reversible(
        &self,
        conf_file: &str,
        key: &str,
        value: &str,
        action: &str,
    ) -> ActionOutcome {
        let home = PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()));
        let path = home.join(".config/cupertino").join(conf_file);
        let prev = fs::read_to_string(&path).ok();
        let mut lines: Vec<String> = prev
            .as_deref()
            .unwrap_or("")
            .lines()
            .map(String::from)
            .collect();
        let mut replaced = false;
        for line in &mut lines {
            if line.split_once('=').is_some_and(|(name, _)| name.trim().eq_ignore_ascii_case(key)) {
                *line = format!("{key}={value}");
                replaced = true;
            }
        }
        if !replaced {
            lines.push(format!("{key}={value}"));
        }
        let next = format!("{}\n", lines.join("\n"));
        if let Err(e) = write_atomic(&path, &next) {
            return ActionOutcome {
                ok: false,
                tier: PolicyTier::ReversibleWrite,
                message: format!("failed to write {}: {e}", path.display()),
                data: Value::Null,
                undo_id: None,
                requires_approval: false,
            };
        }
        let undo_id = self.push_undo(UndoRecord {
            id: format!("undo-{}", unix_now()),
            action: action.into(),
            target_path: path.display().to_string(),
            previous_content: prev,
            timestamp: unix_now(),
        });
        ActionOutcome {
            ok: true,
            tier: PolicyTier::ReversibleWrite,
            message: format!("updated {conf_file}: {key}={value}"),
            data: json!({ "file": conf_file, "key": key, "value": value }),
            undo_id: Some(undo_id),
            requires_approval: false,
        }
    }

    fn undo_log_path(&self) -> PathBuf {
        self.state_dir.join("undo-log.json")
    }

    fn push_undo(&self, rec: UndoRecord) -> String {
        let id = rec.id.clone();
        let mut list: Vec<UndoRecord> = fs::read_to_string(self.undo_log_path())
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
            .unwrap_or_default();
        list.push(rec);
        if list.len() > 50 {
            let drain = list.len() - 50;
            list.drain(0..drain);
        }
        let _ = write_atomic(
            &self.undo_log_path(),
            &serde_json::to_string_pretty(&list).unwrap_or_default(),
        );
        id
    }

    pub fn undo_last(&self) -> std::io::Result<Option<UndoRecord>> {
        let mut list: Vec<UndoRecord> = fs::read_to_string(self.undo_log_path())
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
            .unwrap_or_default();
        let Some(rec) = list.pop() else {
            return Ok(None);
        };
        let target = PathBuf::from(&rec.target_path);
        match &rec.previous_content {
            Some(content) => write_atomic(&target, content)?,
            None => {
                if target.exists() {
                    fs::remove_file(&target)?;
                }
            }
        }
        write_atomic(
            &self.undo_log_path(),
            &serde_json::to_string_pretty(&list).unwrap_or_default(),
        )?;
        Ok(Some(rec))
    }
}

pub fn collect_live_snapshot(git_dir: Option<&Path>) -> LiveSystemSnapshot {
    let hostname = fs::read_to_string("/etc/hostname")
        .unwrap_or_else(|_| "nexiloop".into())
        .trim()
        .to_string();
    let kernel = fs::read_to_string("/proc/sys/kernel/osrelease")
        .unwrap_or_else(|_| "Linux".into())
        .trim()
        .to_string();
    let uptime_secs = fs::read_to_string("/proc/uptime")
        .ok()
        .and_then(|s| s.split_whitespace().next()?.parse::<f64>().ok())
        .unwrap_or(0.0) as u64;
    let uptime_human = format!("{}h {}m", uptime_secs / 3600, (uptime_secs % 3600) / 60);
    let load_avg = fs::read_to_string("/proc/loadavg")
        .ok()
        .map(|s| s.split_whitespace().take(3).collect::<Vec<_>>().join(" "))
        .unwrap_or_else(|| "0.00 0.00 0.00".into());

    let (mem_total_kb, mem_avail_kb) = {
        let text = fs::read_to_string("/proc/meminfo").unwrap_or_default();
        let mut t = 4096 * 1024u64;
        let mut a = 2048 * 1024u64;
        for line in text.lines() {
            if let Some(r) = line.strip_prefix("MemTotal:") {
                if let Some(v) = r.split_whitespace().next().and_then(|x| x.parse().ok()) {
                    t = v;
                }
            } else if let Some(r) = line.strip_prefix("MemAvailable:") {
                if let Some(v) = r.split_whitespace().next().and_then(|x| x.parse().ok()) {
                    a = v;
                }
            }
        }
        (t, a)
    };
    let mem_total_mb = mem_total_kb / 1024;
    let mem_used_mb = mem_total_kb.saturating_sub(mem_avail_kb) / 1024;
    let mem_percent = if mem_total_mb > 0 {
        (mem_used_mb as f64 / mem_total_mb as f64) * 100.0
    } else {
        0.0
    };

    let (disk_used_gb, disk_total_gb, disk_percent) = read_root_disk();

    let home = PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()));
    let dark_mode = fs::read_to_string(home.join(".config/cupertino/appearance.conf"))
        .map(|s| s.contains("theme=dark"))
        .unwrap_or(false);
    let notch_material = fs::read_to_string(home.join(".config/cupertino/island.conf"))
        .ok()
        .and_then(|s| {
            s.lines()
                .filter_map(|line| line.split_once('='))
                .filter(|(name, _)| name.trim().eq_ignore_ascii_case("Material"))
                .map(|(_, value)| value.trim().trim_matches('"').to_owned())
                .last()
        })
        .map(|m| match m.as_str() {
            "glass" => "Liquid Glass".into(),
            "acrylic" => "Acrylic".into(),
            "frosted" => "Frosted Glass".into(),
            _ => "Black".into(),
        })
        .unwrap_or_else(|| "Black".into());

    let (git_branch, git_status_lines, git_diff_stat) = read_git_info(git_dir);
    let top_processes = read_top_processes();

    LiveSystemSnapshot {
        hostname,
        kernel,
        uptime_human,
        cpu_percent: ((load_avg.split_whitespace().next().and_then(|v| v.parse::<f64>().ok()).unwrap_or(0.2) * 25.0).clamp(1.0, 99.0)),
        mem_used_mb,
        mem_total_mb,
        mem_percent,
        load_avg,
        disk_used_gb,
        disk_total_gb,
        disk_percent,
        dark_mode,
        notch_material,
        volume_percent: 65.0,
        git_branch,
        git_status_lines,
        git_diff_stat,
        top_processes,
    }
}

fn read_root_disk() -> (f64, f64, f64) {
    let Ok(out) = Command::new("df").args(["-B1", "/"]).output() else {
        return (0.0, 0.0, 0.0);
    };
    let text = String::from_utf8_lossy(&out.stdout);
    if let Some(line) = text.lines().nth(1) {
        let cols: Vec<&str> = line.split_whitespace().collect();
        if cols.len() >= 5 {
            let total = cols[1].parse::<f64>().unwrap_or(0.0);
            let used = cols[2].parse::<f64>().unwrap_or(0.0);
            let pct = if total > 0.0 { used / total * 100.0 } else { 0.0 };
            return (used / 1e9, total / 1e9, pct);
        }
    }
    (0.0, 0.0, 0.0)
}

fn read_git_info(dir: Option<&Path>) -> (String, Vec<String>, String) {
    let cwd = dir
        .map(PathBuf::from)
        .unwrap_or_else(|| std::env::current_dir().unwrap_or_else(|_| PathBuf::from(".")));
    let branch = Command::new("git")
        .current_dir(&cwd)
        .args(["rev-parse", "--abbrev-ref", "HEAD"])
        .output()
        .ok()
        .filter(|o| o.status.success())
        .map(|o| String::from_utf8_lossy(&o.stdout).trim().to_string())
        .unwrap_or_default();
    if branch.is_empty() {
        return (String::new(), Vec::new(), "Not inside a Git repository".into());
    }
    let status = Command::new("git")
        .current_dir(&cwd)
        .args(["status", "--short"])
        .output()
        .ok()
        .map(|o| {
            String::from_utf8_lossy(&o.stdout)
                .lines()
                .map(String::from)
                .collect::<Vec<_>>()
        })
        .unwrap_or_default();
    let diff = Command::new("git")
        .current_dir(&cwd)
        .args(["diff", "--stat"])
        .output()
        .ok()
        .map(|o| String::from_utf8_lossy(&o.stdout).trim().to_string())
        .unwrap_or_default();
    (
        branch,
        status,
        if diff.is_empty() {
            "Working tree clean".into()
        } else {
            diff
        },
    )
}

fn read_top_processes() -> Vec<(String, u64, String)> {
    let mut procs = Vec::new();
    let Ok(rd) = fs::read_dir("/proc") else {
        return procs;
    };
    for e in rd.flatten() {
        let pid = e.file_name().to_string_lossy().to_string();
        if !pid.chars().all(|c| c.is_ascii_digit()) {
            continue;
        }
        let Ok(status) = fs::read_to_string(e.path().join("status")) else {
            continue;
        };
        let mut name = String::new();
        let mut rss_kb = 0u64;
        for line in status.lines() {
            if let Some(n) = line.strip_prefix("Name:") {
                name = n.trim().to_string();
            } else if let Some(r) = line.strip_prefix("VmRSS:") {
                rss_kb = r
                    .split_whitespace()
                    .next()
                    .and_then(|v| v.parse().ok())
                    .unwrap_or(0);
            }
        }
        if !name.is_empty() && rss_kb > 0 {
            procs.push((name, rss_kb / 1024, pid));
        }
    }
    procs.sort_by(|a, b| b.1.cmp(&a.1));
    procs.truncate(12);
    procs
}
