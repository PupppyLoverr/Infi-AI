//! The universal harness bridge: finds what can answer on this machine and runs one turn on it.
//!
//! Local first: a running Ollama, llama.cpp `llama-server` or LM Studio, or a `.gguf` file that a
//! managed `llama-server` loads on demand (and unloads after it has been idle). Without a local
//! model, any installed agent CLI answers: Claude Code (`claude -p`, stream-json, as zeron drives
//! it), Codex (`codex exec --json`), opencode (`opencode run`), Gemini CLI, aider (ask mode) and
//! goose, plus custom commands from the config. Every run streams text through `on_delta` and stops
//! when `cancel` is set (the child is killed, or the local request is dropped).

use crate::gguf;
use crate::http;
use serde::Serialize;
use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Read};
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{Duration, Instant};

pub const EFFORTS: [&str; 5] = ["off", "low", "medium", "high", "max"];

#[derive(Debug, Clone, Serialize, PartialEq)]
pub struct Model {
    pub id: String,
    pub name: String,
    /// Bytes on disk (local models).
    pub size: u64,
    pub quant: String,
    /// The largest context the model was trained for, 0 when the harness decides.
    pub context_max: u64,
    /// Context windows offered, bounded by RAM for local models.
    pub contexts: Vec<u64>,
    /// RAM at each offered context (local models), same order.
    pub ram: Vec<u64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub path: Option<String>,
}

#[derive(Debug, Clone, Serialize, PartialEq)]
pub struct Harness {
    pub id: String,
    pub name: String,
    /// "local" or "cli".
    pub kind: String,
    pub available: bool,
    pub detail: String,
    pub models: Vec<Model>,
    pub efforts: Vec<String>,
    pub context_control: bool,
}

fn on_path(program: &str) -> Option<PathBuf> {
    if program.contains('/') {
        let p = PathBuf::from(program);
        return p.is_file().then_some(p);
    }
    let path = std::env::var_os("PATH")?;
    let mut dirs: Vec<PathBuf> = std::env::split_paths(&path).collect();
    // CLIs installed per user (npm, pipx, cargo, bun) live outside the session PATH a service gets.
    if let Some(home) = std::env::var_os("HOME").map(PathBuf::from) {
        for d in [".local/bin", ".npm-global/bin", ".cargo/bin", ".bun/bin", ".opencode/bin", ".claude/local"] {
            dirs.push(home.join(d));
        }
    }
    dirs.into_iter().map(|d| d.join(program)).find(|p| p.is_file())
}

pub fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"))
}

pub fn models_dir() -> PathBuf {
    crate::config::data_dir().join("models")
}

/// Memory the machine has for a model: MemAvailable plus what page cache can give back, less 512 MB.
pub fn ram_budget() -> u64 {
    let text = std::fs::read_to_string("/proc/meminfo").unwrap_or_default();
    let field = |k: &str| {
        text.lines()
            .find(|l| l.starts_with(k))
            .and_then(|l| l.split_whitespace().nth(1))
            .and_then(|v| v.parse::<u64>().ok())
            .unwrap_or(0)
            * 1024
    };
    field("MemAvailable:").saturating_sub(512 << 20)
}

const CONTEXT_STEPS: [u64; 7] = [2048, 4096, 8192, 16384, 32768, 65536, 131072];

fn gguf_model(path: &Path, budget: u64) -> Option<Model> {
    let info = gguf::read(path).ok()?;
    let file = path.file_name()?.to_string_lossy().to_string();
    let trained = if info.context_length > 0 { info.context_length } else { 4096 };
    let mut contexts = vec![];
    let mut ram = vec![];
    for c in CONTEXT_STEPS {
        if c <= trained && (info.ram_estimate(c) <= budget || contexts.is_empty()) {
            contexts.push(c);
            ram.push(info.ram_estimate(c));
        }
    }
    Some(Model {
        id: path.to_string_lossy().to_string(),
        name: if info.name.is_empty() { file.trim_end_matches(".gguf").to_string() } else { info.name.clone() },
        size: info.file_size,
        quant: info.quant(&file),
        context_max: trained,
        contexts,
        ram,
        path: Some(path.to_string_lossy().to_string()),
    })
}

/// `.gguf` files in the usual places (ours, ~/models, llama.cpp's cache, LM Studio's), shards skipped.
pub fn find_gguf() -> Vec<PathBuf> {
    let h = home();
    let roots = [models_dir(), h.join("models"), h.join(".cache/llama.cpp"), h.join(".lmstudio/models"), h.join("Models")];
    let mut out = vec![];
    fn walk(d: &Path, depth: usize, out: &mut Vec<PathBuf>) {
        if depth > 4 || out.len() > 64 {
            return;
        }
        let Ok(rd) = std::fs::read_dir(d) else { return };
        for e in rd.flatten() {
            let p = e.path();
            if p.is_dir() {
                walk(&p, depth + 1, out);
            } else if p.extension().is_some_and(|x| x == "gguf") {
                let name = p.file_name().unwrap_or_default().to_string_lossy().to_lowercase();
                // Second and later shards, and vision projectors, are not models on their own.
                if !name.contains("mmproj") && !(name.contains("-of-") && !name.contains("00001-of-")) {
                    out.push(p);
                }
            }
        }
    }
    for r in roots {
        walk(&r, 0, &mut out);
    }
    out.sort();
    out.dedup();
    out
}

fn openai_models(port: u16) -> Option<Vec<Model>> {
    let r = http::get(port, "/v1/models", Duration::from_millis(400)).ok()?;
    if r.status != 200 {
        return None;
    }
    let v: Value = serde_json::from_str(&r.body).ok()?;
    Some(
        v["data"]
            .as_array()?
            .iter()
            .filter_map(|m| m["id"].as_str())
            .map(|id| Model {
                id: id.into(),
                name: id.rsplit('/').next().unwrap_or(id).trim_end_matches(".gguf").into(),
                size: 0,
                quant: gguf::quant_from_name(id).unwrap_or_default(),
                context_max: 0,
                contexts: vec![],
                ram: vec![],
                path: None,
            })
            .collect(),
    )
}

fn ollama_models() -> Option<Vec<Model>> {
    let r = http::get(11434, "/api/tags", Duration::from_millis(400)).ok()?;
    if r.status != 200 {
        return None;
    }
    let v: Value = serde_json::from_str(&r.body).ok()?;
    let budget = ram_budget();
    Some(
        v["models"]
            .as_array()?
            .iter()
            .filter_map(|m| {
                let id = m["name"].as_str()?.to_string();
                let size = m["size"].as_u64().unwrap_or(0);
                // Ollama sizes the KV cache itself; offer the windows whose cache plausibly fits.
                let contexts: Vec<u64> = CONTEXT_STEPS
                    .iter()
                    .copied()
                    .filter(|c| *c <= 32768 && size + c * 160 * 1024 <= budget.max(size + 2048 * 160 * 1024))
                    .collect();
                let ram = contexts.iter().map(|c| size + c * 160 * 1024).collect();
                Some(Model {
                    name: id.clone(),
                    quant: m["details"]["quantization_level"].as_str().unwrap_or("").into(),
                    id,
                    size,
                    context_max: 0,
                    contexts,
                    ram,
                    path: None,
                })
            })
            .collect(),
    )
}

fn cli(id: &str, name: &str, program: &str, models: &[&str], efforts: &[&str]) -> Harness {
    let found = on_path(program);
    Harness {
        id: id.into(),
        name: name.into(),
        kind: "cli".into(),
        available: found.is_some(),
        detail: found.map(|p| p.to_string_lossy().to_string()).unwrap_or_else(|| format!("{program} is not installed")),
        models: models
            .iter()
            .map(|m| Model {
                id: m.to_string(),
                name: if *m == "default" { "Default".into() } else { capitalise(m) },
                size: 0,
                quant: String::new(),
                context_max: 0,
                contexts: vec![],
                ram: vec![],
                path: None,
            })
            .collect(),
        efforts: efforts.iter().map(|s| s.to_string()).collect(),
        context_control: false,
    }
}

fn capitalise(s: &str) -> String {
    let mut c = s.chars();
    c.next().map(|f| f.to_uppercase().collect::<String>() + c.as_str()).unwrap_or_default()
}

/// Everything that can answer, installed or not, local first.
pub fn detect(custom: &[crate::config::CustomHarness]) -> Vec<Harness> {
    let mut out = vec![];
    let budget = ram_budget();
    let effort_all: Vec<String> = EFFORTS.iter().map(|s| s.to_string()).collect();
    match ollama_models() {
        Some(models) => out.push(Harness {
            id: "ollama".into(),
            name: "Ollama".into(),
            kind: "local".into(),
            available: !models.is_empty(),
            detail: if models.is_empty() { "running, no models pulled".into() } else { "running on 127.0.0.1:11434".into() },
            models,
            efforts: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
            context_control: true,
        }),
        None if on_path("ollama").is_some() => out.push(Harness {
            id: "ollama".into(),
            name: "Ollama".into(),
            kind: "local".into(),
            available: false,
            detail: "installed, not running (ollama serve)".into(),
            models: vec![],
            efforts: vec![],
            context_control: true,
        }),
        None => {}
    }
    let server = llama_server_binary();
    let ggufs: Vec<Model> = find_gguf().iter().filter_map(|p| gguf_model(p, budget)).collect();
    if !ggufs.is_empty() || server.is_some() {
        out.push(Harness {
            id: "llama".into(),
            name: "llama.cpp".into(),
            kind: "local".into(),
            available: server.is_some() && !ggufs.is_empty(),
            detail: match (&server, ggufs.is_empty()) {
                (None, _) => "llama-server is not installed (Settings › nL Intelligence › Runtime)".into(),
                (Some(_), true) => "no .gguf models yet".into(),
                (Some(p), false) => format!("loads models with {}", p.display()),
            },
            models: ggufs,
            efforts: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
            context_control: true,
        });
    }
    // A server someone already runs: llama-server's default port, then LM Studio's.
    for (port, id, name) in [(8080u16, "llama-running", "llama.cpp server"), (1234, "lmstudio", "LM Studio")] {
        if let Some(models) = openai_models(port) {
            out.push(Harness {
                id: id.into(),
                name: name.into(),
                kind: "local".into(),
                available: !models.is_empty(),
                detail: format!("running on 127.0.0.1:{port}"),
                models,
                efforts: vec!["off".into(), "low".into(), "medium".into(), "high".into()],
                context_control: false,
            });
        }
    }
    out.push(cli("claude", "Claude Code", "claude", &["default", "sonnet", "opus", "haiku"], &effort_all.iter().map(String::as_str).collect::<Vec<_>>()));
    out.push(cli("codex", "Codex", "codex", &["default"], &["off", "low", "medium", "high"]));
    out.push(cli("opencode", "opencode", "opencode", &["default"], &[]));
    out.push(cli("gemini", "Gemini CLI", "gemini", &["default"], &[]));
    out.push(cli("aider", "aider", "aider", &["default"], &[]));
    out.push(cli("goose", "goose", "goose", &["default"], &[]));
    for c in custom {
        let program = c.command.first().cloned().unwrap_or_default();
        let mut h = cli(&format!("custom:{}", c.id), &c.name, &program, &["default"], &[]);
        h.detail = format!("custom: {}", c.command.join(" "));
        out.push(h);
    }
    out
}

/// The harness and model used when the user has not picked one: the first local model that fits,
/// otherwise the first installed CLI.
pub fn default_choice(harnesses: &[Harness]) -> Option<(String, String)> {
    let local = harnesses.iter().filter(|h| h.available && h.kind == "local").find_map(|h| {
        // The smallest model that fits RAM is the safest default.
        let mut models: Vec<&Model> = h.models.iter().filter(|m| m.ram.is_empty() || m.ram[0] <= ram_budget()).collect();
        models.sort_by_key(|m| m.size);
        models.first().map(|m| (h.id.clone(), m.id.clone()))
    });
    local.or_else(|| {
        harnesses
            .iter()
            .find(|h| h.available && h.kind == "cli")
            .map(|h| (h.id.clone(), h.models.first().map(|m| m.id.clone()).unwrap_or_else(|| "default".into())))
    })
}

pub fn llama_server_binary() -> Option<PathBuf> {
    on_path("llama-server").or_else(|| {
        let p = crate::config::data_dir().join("runtime/llama-server");
        p.is_file().then_some(p)
    })
}

// ---- Runs --------------------------------------------------------------------------------------

#[derive(Debug, Clone, Default)]
pub struct RunRequest {
    pub harness: String,
    pub model: String,
    pub effort: String,
    pub context: u64,
    pub system: String,
    /// Earlier turns: ("user" | "assistant", text). Carried across a harness switch (hand-off).
    pub history: Vec<(String, String)>,
    pub prompt: String,
    pub custom_command: Vec<String>,
}

#[derive(Debug, Clone, Default)]
pub struct RunOutcome {
    pub text: String,
}

/// One prompt for harnesses that take a single message: system text, the conversation, the ask.
pub fn flatten(req: &RunRequest) -> String {
    let mut s = String::new();
    if !req.system.is_empty() {
        s.push_str(&req.system);
        s.push_str("\n\n");
    }
    if !req.history.is_empty() {
        s.push_str("Conversation so far:\n");
        for (role, text) in &req.history {
            s.push_str(if role == "user" { "User: " } else { "Assistant: " });
            s.push_str(text);
            s.push('\n');
        }
        s.push('\n');
    }
    s.push_str(&req.prompt);
    s
}

fn messages(req: &RunRequest) -> Vec<Value> {
    let mut m = vec![];
    if !req.system.is_empty() {
        m.push(json!({"role": "system", "content": req.system}));
    }
    for (role, text) in &req.history {
        m.push(json!({"role": role, "content": text}));
    }
    m.push(json!({"role": "user", "content": req.prompt}));
    m
}

pub fn run(req: &RunRequest, cancel: &Arc<AtomicBool>, on_delta: &mut dyn FnMut(&str)) -> Result<RunOutcome, String> {
    match req.harness.as_str() {
        "ollama" => run_ollama(req, cancel, on_delta),
        "llama" => {
            let port = managed_server(&req.model, req.context.max(2048), cancel)?;
            let r = run_openai(port, req, cancel, on_delta);
            touch_managed();
            r
        }
        "llama-running" => run_openai(8080, req, cancel, on_delta),
        "lmstudio" => run_openai(1234, req, cancel, on_delta),
        "claude" => {
            let mut args: Vec<String> = ["-p", "--output-format", "stream-json", "--verbose", "--include-partial-messages", "--permission-mode", "default"]
                .iter()
                .map(|s| s.to_string())
                .collect();
            if req.model != "default" && !req.model.is_empty() {
                args.extend(["--model".into(), req.model.clone()]);
            }
            if !req.effort.is_empty() && req.effort != "off" {
                args.extend(["--effort".into(), req.effort.clone()]);
            }
            if !req.system.is_empty() {
                args.extend(["--append-system-prompt".into(), req.system.clone()]);
            }
            let mut sub = req.clone();
            sub.system.clear();
            args.push(flatten(&sub));
            run_process("claude", &args, cancel, on_delta, Parser::Claude)
        }
        "codex" => {
            let mut args: Vec<String> = vec!["exec".into(), "--json".into(), "--skip-git-repo-check".into()];
            if req.model != "default" && !req.model.is_empty() {
                args.extend(["-m".into(), req.model.clone()]);
            }
            if !req.effort.is_empty() && req.effort != "off" {
                args.extend(["-c".into(), format!("model_reasoning_effort=\"{}\"", req.effort)]);
            }
            args.push(flatten(req));
            run_process("codex", &args, cancel, on_delta, Parser::Codex)
        }
        "opencode" => run_process("opencode", &["run".into(), flatten(req)], cancel, on_delta, Parser::Text),
        "gemini" => run_process("gemini", &["-p".into(), flatten(req)], cancel, on_delta, Parser::Text),
        "aider" => run_process(
            "aider",
            &["--chat-mode".into(), "ask".into(), "--no-git".into(), "--no-pretty".into(), "--yes-always".into(), "--message".into(), flatten(req)],
            cancel,
            on_delta,
            Parser::Text,
        ),
        "goose" => run_process("goose", &["run".into(), "--no-session".into(), "-t".into(), flatten(req)], cancel, on_delta, Parser::Text),
        h if h.starts_with("custom:") => {
            let Some((program, rest)) = req.custom_command.split_first() else {
                return Err("the custom harness has no command".into());
            };
            let prompt = flatten(req);
            let mut args: Vec<String> = rest.iter().map(|a| a.replace("{prompt}", &prompt)).collect();
            if !rest.iter().any(|a| a.contains("{prompt}")) {
                args.push(prompt);
            }
            run_process(program, &args, cancel, on_delta, Parser::Text)
        }
        other => Err(format!("unknown harness {other}")),
    }
}

fn run_ollama(req: &RunRequest, cancel: &Arc<AtomicBool>, on_delta: &mut dyn FnMut(&str)) -> Result<RunOutcome, String> {
    let mut body = json!({"model": req.model, "messages": messages(req), "stream": true});
    if req.context > 0 {
        body["options"] = json!({"num_ctx": req.context});
    }
    if !req.effort.is_empty() {
        // gpt-oss takes a level; other thinking models take true/false.
        body["think"] = if req.effort == "off" {
            json!(false)
        } else if req.model.contains("gpt-oss") {
            json!(req.effort.replace("max", "high"))
        } else {
            json!(true)
        };
    }
    let mut text = String::new();
    let mut error = None;
    let status = http::post_stream(11434, "/api/chat", &body.to_string(), cancel, |line| {
        if let Ok(v) = serde_json::from_str::<Value>(line) {
            if let Some(e) = v["error"].as_str() {
                error = Some(e.to_string());
                return false;
            }
            if let Some(d) = v["message"]["content"].as_str() {
                text.push_str(d);
                on_delta(d);
            }
            return !v["done"].as_bool().unwrap_or(false);
        }
        true
    })
    .map_err(|e| format!("Ollama: {e}"))?;
    if let Some(e) = error {
        // A model that does not think rejects `think`: once more without it.
        if e.contains("think") && body.get("think").is_some() {
            let mut r = req.clone();
            r.effort.clear();
            return run_ollama(&r, cancel, on_delta);
        }
        return Err(format!("Ollama: {e}"));
    }
    if cancel.load(Ordering::Relaxed) {
        return Err("cancelled".into());
    }
    if status != 200 {
        return Err(format!("Ollama answered {status}"));
    }
    Ok(RunOutcome { text })
}

fn run_openai(port: u16, req: &RunRequest, cancel: &Arc<AtomicBool>, on_delta: &mut dyn FnMut(&str)) -> Result<RunOutcome, String> {
    let mut body = json!({"model": req.model, "messages": messages(req), "stream": true});
    if !req.effort.is_empty() && req.effort != "off" {
        body["reasoning_effort"] = json!(req.effort.replace("max", "high"));
    }
    let mut text = String::new();
    let status = http::post_stream(port, "/v1/chat/completions", &body.to_string(), cancel, |line| {
        let Some(data) = line.strip_prefix("data:") else { return true };
        let data = data.trim();
        if data == "[DONE]" {
            return false;
        }
        if let Ok(v) = serde_json::from_str::<Value>(data) {
            if let Some(d) = v["choices"][0]["delta"]["content"].as_str() {
                text.push_str(d);
                on_delta(d);
            }
        }
        true
    })
    .map_err(|e| format!("local server: {e}"))?;
    if cancel.load(Ordering::Relaxed) {
        return Err("cancelled".into());
    }
    if status != 200 {
        return Err(format!("the local server answered {status}"));
    }
    Ok(RunOutcome { text })
}

#[derive(Clone, Copy)]
enum Parser {
    Claude,
    Codex,
    Text,
}

/// Text out of one line of a CLI's JSON stream; `final_text` is set by a closing event.
fn parse_line(parser: Parser, line: &str, streamed: bool, final_text: &mut Option<String>) -> Option<String> {
    match parser {
        Parser::Text => Some(format!("{}\n", strip_ansi(line))),
        Parser::Claude => {
            let v: Value = serde_json::from_str(line).ok()?;
            match v["type"].as_str()? {
                "stream_event" => {
                    let e = &v["event"];
                    if e["type"] == "content_block_delta" && e["delta"]["type"] == "text_delta" {
                        return e["delta"]["text"].as_str().map(str::to_string);
                    }
                    None
                }
                "assistant" if !streamed => {
                    let parts: Vec<&str> = v["message"]["content"]
                        .as_array()?
                        .iter()
                        .filter(|c| c["type"] == "text")
                        .filter_map(|c| c["text"].as_str())
                        .collect();
                    (!parts.is_empty()).then(|| parts.join(""))
                }
                "result" => {
                    *final_text = v["result"].as_str().map(str::to_string);
                    None
                }
                _ => None,
            }
        }
        Parser::Codex => {
            let v: Value = serde_json::from_str(line).ok()?;
            // codex exec --json: {"type":"item.completed","item":{"type":"agent_message","text":…}}
            if v["type"] == "item.completed" && v["item"]["type"] == "agent_message" {
                return v["item"]["text"].as_str().map(|s| format!("{s}\n"));
            }
            // Older builds: {"msg":{"type":"agent_message","message":…}}
            if v["msg"]["type"] == "agent_message" {
                return v["msg"]["message"].as_str().map(|s| format!("{s}\n"));
            }
            if v["type"] == "error" || v["msg"]["type"] == "error" {
                *final_text = Some(format!("Error: {}", v["message"].as_str().or(v["msg"]["message"].as_str()).unwrap_or("Codex failed")));
            }
            None
        }
    }
}

pub fn strip_ansi(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut chars = s.chars().peekable();
    while let Some(c) = chars.next() {
        if c == '\u{1b}' {
            if chars.peek() == Some(&'[') {
                chars.next();
                for d in chars.by_ref() {
                    if d.is_ascii_alphabetic() {
                        break;
                    }
                }
            }
        } else if c != '\r' {
            out.push(c);
        }
    }
    out
}

fn run_process(program: &str, args: &[String], cancel: &Arc<AtomicBool>, on_delta: &mut dyn FnMut(&str), parser: Parser) -> Result<RunOutcome, String> {
    let exe = on_path(program).ok_or_else(|| format!("{program} is not installed"))?;
    let mut child = Command::new(exe)
        .args(args)
        .current_dir(home())
        .env("NO_COLOR", "1")
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("{program}: {e}"))?;
    let stdout = child.stdout.take().ok_or("no output")?;
    let mut stderr = child.stderr.take();
    let child = Arc::new(Mutex::new(child));
    let watcher = {
        let child = child.clone();
        let cancel = cancel.clone();
        std::thread::spawn(move || loop {
            std::thread::sleep(Duration::from_millis(100));
            let mut c = child.lock().unwrap();
            if cancel.load(Ordering::Relaxed) {
                let _ = c.kill();
                return;
            }
            if matches!(c.try_wait(), Ok(Some(_))) {
                return;
            }
        })
    };
    let mut text = String::new();
    let mut final_text = None;
    let mut streamed = false;
    for line in BufReader::new(stdout).lines() {
        let Ok(line) = line else { break };
        if let Some(d) = parse_line(parser, &line, streamed, &mut final_text) {
            streamed = true;
            text.push_str(&d);
            on_delta(&d);
        }
    }
    let _ = watcher.join();
    let status = child.lock().unwrap().wait().map_err(|e| e.to_string())?;
    if cancel.load(Ordering::Relaxed) {
        return Err("cancelled".into());
    }
    if let Some(f) = final_text {
        if text.trim().is_empty() {
            on_delta(&f);
            text = f;
        }
    }
    if !status.success() && text.trim().is_empty() {
        let mut err = String::new();
        if let Some(e) = stderr.as_mut() {
            let _ = e.take(4096).read_to_string(&mut err);
        }
        let err = strip_ansi(err.trim());
        return Err(format!("{program} failed: {}", if err.is_empty() { status.to_string() } else { err }));
    }
    Ok(RunOutcome { text })
}

// ---- The managed llama-server -----------------------------------------------------------------

struct Managed {
    child: Child,
    model: String,
    context: u64,
    port: u16,
    used: Instant,
}

fn managed() -> &'static Mutex<Option<Managed>> {
    static M: OnceLock<Mutex<Option<Managed>>> = OnceLock::new();
    M.get_or_init(|| Mutex::new(None))
}

fn free_port() -> u16 {
    std::net::TcpListener::bind("127.0.0.1:0").and_then(|l| l.local_addr()).map(|a| a.port()).unwrap_or(18080)
}

fn touch_managed() {
    if let Some(m) = managed().lock().unwrap().as_mut() {
        m.used = Instant::now();
    }
}

/// Stops the managed server when it has been idle longer than `idle`. Returns true when it stopped.
pub fn reap_managed(idle: Duration) -> bool {
    let mut g = managed().lock().unwrap();
    if g.as_ref().is_some_and(|m| m.used.elapsed() > idle) {
        if let Some(mut m) = g.take() {
            let _ = m.child.kill();
            let _ = m.child.wait();
            return true;
        }
    }
    false
}

pub fn managed_loaded() -> Option<(String, u64, u32)> {
    let g = managed().lock().unwrap();
    g.as_ref().map(|m| (m.model.clone(), m.context, m.child.id()))
}

pub fn stop_managed() {
    if let Some(mut m) = managed().lock().unwrap().take() {
        let _ = m.child.kill();
        let _ = m.child.wait();
    }
}

fn managed_server(model: &str, context: u64, cancel: &AtomicBool) -> Result<u16, String> {
    let mut g = managed().lock().unwrap();
    if let Some(m) = g.as_mut() {
        if m.model == model && m.context == context && matches!(m.child.try_wait(), Ok(None)) {
            m.used = Instant::now();
            return Ok(m.port);
        }
        let _ = m.child.kill();
        let _ = m.child.wait();
        *g = None;
    }
    let exe = llama_server_binary().ok_or("llama-server is not installed")?;
    if !Path::new(model).is_file() {
        return Err(format!("{model} is not a model file"));
    }
    let port = free_port();
    let threads = std::thread::available_parallelism().map(|n| n.get()).unwrap_or(2).clamp(1, 8);
    let child = Command::new(exe)
        .args(["-m", model, "-c", &context.to_string(), "--host", "127.0.0.1", "--port", &port.to_string(), "-t", &threads.to_string()])
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map_err(|e| format!("llama-server: {e}"))?;
    *g = Some(Managed { child, model: model.into(), context, port, used: Instant::now() });
    drop(g);
    let start = Instant::now();
    while start.elapsed() < Duration::from_secs(180) {
        if cancel.load(Ordering::Relaxed) {
            stop_managed();
            return Err("cancelled".into());
        }
        if let Ok(r) = http::get(port, "/health", Duration::from_millis(500)) {
            if r.status == 200 {
                return Ok(port);
            }
        }
        if let Some(m) = managed().lock().unwrap().as_mut() {
            if !matches!(m.child.try_wait(), Ok(None)) {
                return Err("llama-server stopped while loading the model (not enough memory?)".into());
            }
        }
        std::thread::sleep(Duration::from_millis(250));
    }
    stop_managed();
    Err("the model took more than 3 minutes to load".into())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn claude_stream_json_is_parsed() {
        let mut fin = None;
        let delta = r#"{"type":"stream_event","event":{"type":"content_block_delta","delta":{"type":"text_delta","text":"Hel"}}}"#;
        assert_eq!(parse_line(Parser::Claude, delta, false, &mut fin).as_deref(), Some("Hel"));
        let whole = r#"{"type":"assistant","message":{"content":[{"type":"text","text":"Hello"}]}}"#;
        assert_eq!(parse_line(Parser::Claude, whole, true, &mut fin), None);
        assert_eq!(parse_line(Parser::Claude, whole, false, &mut fin).as_deref(), Some("Hello"));
        parse_line(Parser::Claude, r#"{"type":"result","result":"Hello"}"#, true, &mut fin);
        assert_eq!(fin.as_deref(), Some("Hello"));
    }

    #[test]
    fn codex_json_is_parsed() {
        let mut fin = None;
        let l = r#"{"type":"item.completed","item":{"id":"i1","type":"agent_message","text":"Done."}}"#;
        assert_eq!(parse_line(Parser::Codex, l, false, &mut fin).as_deref(), Some("Done.\n"));
        let old = r#"{"id":"0","msg":{"type":"agent_message","message":"Hi"}}"#;
        assert_eq!(parse_line(Parser::Codex, old, false, &mut fin).as_deref(), Some("Hi\n"));
        assert_eq!(parse_line(Parser::Codex, r#"{"type":"turn.started"}"#, false, &mut fin), None);
    }

    #[test]
    fn ansi_is_stripped_and_prompts_flatten() {
        assert_eq!(strip_ansi("\u{1b}[1;32mok\u{1b}[0m\r"), "ok");
        let r = RunRequest {
            system: "Be brief.".into(),
            history: vec![("user".into(), "hi".into()), ("assistant".into(), "hello".into())],
            prompt: "and now?".into(),
            ..Default::default()
        };
        let f = flatten(&r);
        assert!(f.starts_with("Be brief.") && f.contains("User: hi\nAssistant: hello") && f.ends_with("and now?"));
        assert_eq!(messages(&r).len(), 4);
    }

    #[test]
    fn local_models_win_the_default() {
        let model = |id: &str, size| Model { id: id.into(), name: id.into(), size, quant: String::new(), context_max: 0, contexts: vec![], ram: vec![], path: None };
        let h = |id: &str, kind: &str, available, models| Harness {
            id: id.into(), name: id.into(), kind: kind.into(), available, detail: String::new(), models, efforts: vec![], context_control: false,
        };
        let list = vec![
            h("claude", "cli", true, vec![model("default", 0)]),
            h("ollama", "local", true, vec![model("big", 9), model("small", 1)]),
        ];
        assert_eq!(default_choice(&list), Some(("ollama".into(), "small".into())));
        let list = vec![h("ollama", "local", false, vec![]), h("codex", "cli", true, vec![model("default", 0)])];
        assert_eq!(default_choice(&list), Some(("codex".into(), "default".into())));
        assert_eq!(default_choice(&[]), None);
    }
}
