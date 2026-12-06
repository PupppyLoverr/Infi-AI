use crate::hardware::HardwareProfile;
use serde::{Deserialize, Serialize};
use std::fs;
use std::io::{Read, Write};
use std::net::{SocketAddr, TcpStream};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::Duration;

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ModelOption {
    pub id: String,
    pub name: String,
    pub subtitle: String,
    pub harness_id: String,
    pub context_options: Vec<u32>,
    pub default_context: u32,
    pub effort_options: Vec<String>,
    pub default_effort: String,
    pub est_ram_mb: u64,
    pub file_size_mb: u64,
    pub quant: String,
    pub is_local: bool,
    pub path: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct HarnessOption {
    pub id: String,
    pub name: String,
    pub icon: String,
    pub is_local: bool,
    pub available: bool,
    pub status: String,
    pub models: Vec<ModelOption>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ActiveSelection {
    pub harness_id: String,
    pub model_id: String,
    pub context_window: u32,
    pub effort: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct DiscoveryReport {
    pub harnesses: Vec<HarnessOption>,
    pub active: ActiveSelection,
    pub local_models_dir: String,
    pub local_model_bytes: u64,
}

pub fn models_dir() -> PathBuf {
    let base = std::env::var("XDG_DATA_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|_| {
            PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()))
                .join(".local/share")
        });
    base.join("nexiloop/intelligence/models")
}

pub fn discover_harnesses(
    hw: &HardwareProfile,
    allow_cli_harnesses: bool,
    preferred: Option<&ActiveSelection>,
) -> DiscoveryReport {
    let mut harnesses = Vec::new();
    let mdir = models_dir();
    let (local_models, total_bytes) = scan_local_gguf(&mdir, hw);

    let has_llama = bin_exists("llama-server") || bin_exists("llama-cli");
    if !local_models.is_empty() || has_llama {
        harnesses.push(HarnessOption {
            id: "local-gguf".into(),
            name: "Local".into(),
            icon: "cpu-linear".into(),
            is_local: true,
            available: !local_models.is_empty(),
            status: if local_models.is_empty() {
                "Runtime ready · no GGUF model installed".into()
            } else {
                format!("{} local model(s) · 100% offline", local_models.len())
            },
            models: local_models,
        });
    }

    // Ollama local daemon (strictly loopback 127.0.0.1:11434)
    if bin_exists("ollama") || loopback_open(11434) {
        let omodels = query_ollama_models(hw);
        harnesses.push(HarnessOption {
            id: "ollama".into(),
            name: "Ollama".into(),
            icon: "server-minimalistic-linear".into(),
            is_local: true,
            available: !omodels.is_empty(),
            status: if omodels.is_empty() {
                "Installed · start ollama or pull a model".into()
            } else {
                format!("{} local model(s) via Ollama", omodels.len())
            },
            models: omodels,
        });
    }

    // LM Studio / llama-server OpenAI-compatible loopback
    if loopback_open(1234) {
        harnesses.push(HarnessOption {
            id: "lmstudio".into(),
            name: "LM Studio".into(),
            icon: "layers-minimalistic-linear".into(),
            is_local: true,
            available: true,
            status: "Local server listening on 127.0.0.1:1234".into(),
            models: vec![ModelOption {
                id: "local-loaded".into(),
                name: "Loaded Local Model".into(),
                subtitle: "Active model served by LM Studio on loopback".into(),
                harness_id: "lmstudio".into(),
                context_options: ctx_options(hw.max_safe_context),
                default_context: hw.max_safe_context.min(8192),
                effort_options: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
                default_effort: "medium".into(),
                est_ram_mb: 2048,
                file_size_mb: 0,
                quant: "GGUF".into(),
                is_local: true,
                path: None,
            }],
        });
    }

    // Installed CLI agent harnesses (Modified Option A: auto-detected when installed)
    if allow_cli_harnesses {
        let cli_defs: &[(&str, &str, &str, &[(&str, &str, &str, u32)])] = &[
            (
                "claude",
                "Claude",
                "claude",
                &[
                    ("claude-sonnet", "Claude Sonnet", "Balanced intelligence & speed for everyday tasks", 200_000),
                    ("claude-opus", "Claude Opus", "Frontier intelligence for complex architecture & agents", 200_000),
                    ("claude-haiku", "Claude Haiku", "Fastest for quick answers & UI generation", 200_000),
                ],
            ),
            (
                "codex",
                "Codex",
                "codex",
                &[
                    ("codex-default", "Codex Default", "Latest workhorse model for coding & OS workflows", 200_000),
                    ("codex-mini", "Codex Mini", "Fast lightweight reasoning", 128_000),
                ],
            ),
            (
                "opencode",
                "OpenCode",
                "opencode",
                &[("opencode-default", "OpenCode Active", "Uses your configured OpenCode provider & model", 128_000)],
            ),
            (
                "aider",
                "Aider",
                "aider",
                &[("aider-default", "Aider Active", "Uses your configured Aider repository harness", 128_000)],
            ),
            (
                "goose",
                "Goose",
                "goose",
                &[("goose-default", "Goose Active", "Local/MCP developer agent harness", 128_000)],
            ),
        ];

        for (id, name, bin, models) in cli_defs {
            if bin_exists(bin) {
                let mlist = models
                    .iter()
                    .map(|(mid, mname, sub, max_ctx)| ModelOption {
                        id: (*mid).into(),
                        name: (*mname).into(),
                        subtitle: (*sub).into(),
                        harness_id: (*id).into(),
                        context_options: vec![32_768, 65_536, *max_ctx],
                        default_context: *max_ctx,
                        effort_options: vec!["low".into(), "medium".into(), "high".into(), "max".into()],
                        default_effort: "medium".into(),
                        est_ram_mb: 0,
                        file_size_mb: 0,
                        quant: "Harness".into(),
                        is_local: false,
                        path: None,
                    })
                    .collect();
                harnesses.push(HarnessOption {
                    id: (*id).into(),
                    name: (*name).into(),
                    icon: "bolt-linear".into(),
                    is_local: false,
                    available: true,
                    status: format!("Installed CLI harness ({bin})"),
                    models: mlist,
                });
            }
        }
    }

    // Always include built-in Instant (Zero-Model) offline mode so OS works with 0 MB weights
    harnesses.push(HarnessOption {
        id: "instant-local".into(),
        name: "Instant (Zero-Model)".into(),
        icon: "widget-2-linear".into(),
        is_local: true,
        available: true,
        status: "Always ready · 0 MB weights · <15 ms native Canvases".into(),
        models: vec![ModelOption {
            id: "instant-v1".into(),
            name: "nL Instant Router".into(),
            subtitle: "Zero-latency live diagnostics, Git diffs, storage & OS controls offline".into(),
            harness_id: "instant-local".into(),
            context_options: vec![4096],
            default_context: 4096,
            effort_options: vec!["off".into()],
            default_effort: "off".into(),
            est_ram_mb: 0,
            file_size_mb: 0,
            quant: "Native".into(),
            is_local: true,
            path: None,
        }],
    });

    // Selection priority per user rule:
    // 1) User's explicit selection if still available
    // 2) Local model (GGUF/Ollama/LM Studio) if installed
    // 3) Any installed CLI harness if no local model is present
    // 4) Instant (Zero-Model) fallback
    let active = choose_active(&harnesses, preferred);

    DiscoveryReport {
        harnesses,
        active,
        local_models_dir: mdir.display().to_string(),
        local_model_bytes: total_bytes,
    }
}

fn choose_active(harnesses: &[HarnessOption], preferred: Option<&ActiveSelection>) -> ActiveSelection {
    if let Some(pref) = preferred {
        if let Some(h) = harnesses.iter().find(|h| h.id == pref.harness_id && h.available) {
            if h.models.iter().any(|m| m.id == pref.model_id) {
                return pref.clone();
            }
        }
    }
    // Prefer local models first
    for h in harnesses.iter().filter(|h| h.is_local && h.id != "instant-local" && h.available) {
        if let Some(m) = h.models.first() {
            return ActiveSelection {
                harness_id: h.id.clone(),
                model_id: m.id.clone(),
                context_window: m.default_context,
                effort: m.default_effort.clone(),
            };
        }
    }
    // Otherwise any installed harness
    for h in harnesses.iter().filter(|h| !h.is_local && h.available) {
        if let Some(m) = h.models.first() {
            return ActiveSelection {
                harness_id: h.id.clone(),
                model_id: m.id.clone(),
                context_window: m.default_context,
                effort: m.default_effort.clone(),
            };
        }
    }
    // Fallback to zero-model instant router
    ActiveSelection {
        harness_id: "instant-local".into(),
        model_id: "instant-v1".into(),
        context_window: 4096,
        effort: "off".into(),
    }
}

fn scan_local_gguf(dir: &Path, hw: &HardwareProfile) -> (Vec<ModelOption>, u64) {
    let mut out = Vec::new();
    let mut total_bytes = 0u64;
    let Ok(rd) = fs::read_dir(dir) else {
        return (out, total_bytes);
    };
    for entry in rd.flatten() {
        let p = entry.path();
        if p.extension().and_then(|s| s.to_str()) == Some("gguf") {
            let size = entry.metadata().map(|m| m.len()).unwrap_or(0);
            total_bytes += size;
            let size_mb = size / (1024 * 1024);
            let fname = p
                .file_stem()
                .and_then(|s| s.to_str())
                .unwrap_or("local-model")
                .to_string();
            let est_ram = (size_mb as f64 * 1.35) as u64 + 256;
            let quant = detect_quant(&fname);
            out.push(ModelOption {
                id: fname.clone(),
                name: prettify_model_name(&fname),
                subtitle: format!("Local GGUF · {size_mb} MB on disk · ~{est_ram} MB RAM"),
                harness_id: "local-gguf".into(),
                context_options: ctx_options(hw.max_safe_context),
                default_context: hw.max_safe_context.min(8192),
                effort_options: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
                default_effort: "medium".into(),
                est_ram_mb: est_ram,
                file_size_mb: size_mb,
                quant,
                is_local: true,
                path: Some(p.display().to_string()),
            });
        }
    }
    out.sort_by(|a, b| a.name.cmp(&b.name));
    (out, total_bytes)
}

fn query_ollama_models(hw: &HardwareProfile) -> Vec<ModelOption> {
    let Ok(body) = loopback_http("127.0.0.1:11434", "GET", "/api/tags", None) else {
        return Vec::new();
    };
    let Ok(val) = serde_json::from_str::<serde_json::Value>(&body) else {
        return Vec::new();
    };
    let mut out = Vec::new();
    if let Some(arr) = val.get("models").and_then(|v| v.as_array()) {
        for item in arr {
            if let Some(name) = item.get("name").and_then(|v| v.as_str()) {
                let size_mb = item.get("size").and_then(|v| v.as_u64()).unwrap_or(0) / (1024 * 1024);
                let est_ram = (size_mb as f64 * 1.3) as u64 + 256;
                out.push(ModelOption {
                    id: name.into(),
                    name: name.into(),
                    subtitle: format!("Ollama local · {size_mb} MB · ~{est_ram} MB RAM"),
                    harness_id: "ollama".into(),
                    context_options: ctx_options(hw.max_safe_context),
                    default_context: hw.max_safe_context.min(8192),
                    effort_options: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
                    default_effort: "medium".into(),
                    est_ram_mb: est_ram,
                    file_size_mb: size_mb,
                    quant: "Ollama".into(),
                    is_local: true,
                    path: None,
                });
            }
        }
    }
    out
}

/// Run a prompt through the selected harness with cancellation support.
pub fn infer(
    selection: &ActiveSelection,
    prompt: &str,
    cancelled: &Arc<AtomicBool>,
) -> Result<String, String> {
    if cancelled.load(Ordering::Relaxed) {
        return Err("cancelled".into());
    }
    match selection.harness_id.as_str() {
        "ollama" => {
            let payload = serde_json::json!({
                "model": selection.model_id,
                "prompt": prompt,
                "stream": false,
                "options": { "num_ctx": selection.context_window }
            });
            let resp = loopback_http(
                "127.0.0.1:11434",
                "POST",
                "/api/generate",
                Some(&payload.to_string()),
            )?;
            let val: serde_json::Value =
                serde_json::from_str(&resp).map_err(|e| format!("invalid ollama response: {e}"))?;
            Ok(val
                .get("response")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_string())
        }
        "local-gguf" => {
            let mpath = models_dir().join(format!("{}.gguf", selection.model_id));
            if !mpath.exists() {
                return Err(format!("local model not found at {}", mpath.display()));
            }
            if !bin_exists("llama-cli") {
                return Err("llama-cli not installed; install llama.cpp or use Ollama".into());
            }
            let out = Command::new("llama-cli")
                .args([
                    "-m",
                    &mpath.display().to_string(),
                    "-c",
                    &selection.context_window.to_string(),
                    "-n",
                    "384",
                    "--no-display-prompt",
                    "-p",
                    prompt,
                ])
                .output()
                .map_err(|e| format!("failed to run llama-cli: {e}"))?;
            if cancelled.load(Ordering::Relaxed) {
                return Err("cancelled".into());
            }
            if !out.status.success() {
                return Err(String::from_utf8_lossy(&out.stderr).trim().to_string());
            }
            Ok(String::from_utf8_lossy(&out.stdout).trim().to_string())
        }
        "claude" | "codex" | "opencode" | "aider" | "goose" => {
            let bin = selection.harness_id.as_str();
            let mut cmd = Command::new(bin);
            match bin {
                "claude" => {
                    cmd.args(["-p", prompt]);
                }
                "codex" => {
                    cmd.args(["exec", prompt]);
                }
                "opencode" => {
                    cmd.args(["run", prompt]);
                }
                "aider" => {
                    cmd.args(["--message", prompt, "--yes-always"]);
                }
                "goose" => {
                    cmd.args(["run", "-t", prompt]);
                }
                _ => {}
            }
            let out = cmd
                .output()
                .map_err(|e| format!("failed to run {bin}: {e}"))?;
            if cancelled.load(Ordering::Relaxed) {
                return Err("cancelled".into());
            }
            if !out.status.success() {
                return Err(String::from_utf8_lossy(&out.stderr).trim().to_string());
            }
            Ok(String::from_utf8_lossy(&out.stdout).trim().to_string())
        }
        _ => Ok(format!(
            "nL Instant mode active (no external LLM loaded). Try asking for 'system diagnostics', 'storage', 'git diff', 'processes', or 'appearance tuner' — or provision a local GGUF model in Settings -> nL Intelligence."
        )),
    }
}

fn ctx_options(max_safe: u32) -> Vec<u32> {
    [4096u32, 8192, 16384, 32768]
        .into_iter()
        .filter(|c| *c <= max_safe.max(4096))
        .collect()
}

fn detect_quant(name: &str) -> String {
    let up = name.to_uppercase();
    for q in ["Q4_K_M", "Q4_K_S", "Q5_K_M", "Q6_K", "Q8_0", "IQ4_XS", "F16"] {
        if up.contains(q) {
            return q.into();
        }
    }
    "GGUF".into()
}

fn prettify_model_name(stem: &str) -> String {
    stem.replace(['-', '_'], " ")
        .split_whitespace()
        .take(4)
        .collect::<Vec<_>>()
        .join(" ")
}

pub fn bin_exists(name: &str) -> bool {
    let Some(path) = std::env::var_os("PATH") else {
        return false;
    };
    std::env::split_paths(&path).any(|dir| dir.join(name).is_file())
}

fn loopback_open(port: u16) -> bool {
    let addr = SocketAddr::from(([127, 0, 0, 1], port));
    TcpStream::connect_timeout(&addr, Duration::from_millis(80)).is_ok()
}

fn loopback_http(
    addr: &str,
    method: &str,
    path: &str,
    body: Option<&str>,
) -> Result<String, String> {
    let sock: SocketAddr = addr.parse().map_err(|e| format!("{e}"))?;
    if !sock.ip().is_loopback() {
        return Err("refusing non-loopback local runtime HTTP call".into());
    }
    let mut stream =
        TcpStream::connect_timeout(&sock, Duration::from_millis(400)).map_err(|e| e.to_string())?;
    stream.set_read_timeout(Some(Duration::from_secs(60))).ok();
    let payload = body.unwrap_or("");
    let req = if body.is_some() {
        format!(
            "{method} {path} HTTP/1.1\r\nHost: {addr}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{payload}",
            payload.len()
        )
    } else {
        format!("{method} {path} HTTP/1.1\r\nHost: {addr}\r\nConnection: close\r\n\r\n")
    };
    stream.write_all(req.as_bytes()).map_err(|e| e.to_string())?;
    let mut raw = String::new();
    stream.read_to_string(&mut raw).map_err(|e| e.to_string())?;
    let body_part = raw
        .split_once("\r\n\r\n")
        .map(|(_, b)| b)
        .unwrap_or(&raw);
    Ok(body_part.to_string())
}
