//! Safe CLI invocation and cancellation for Terminal Agent Mode.
//! Builds direct `Command::new` argv arrays (no `sh -lc` interpolation), probes
//! installed `claude`/`codex` flags dynamically via `--help`, and tracks a
//! monotonic generation counter + active child PID for clean cancellation.

use std::{
    path::PathBuf,
    process::{Command, Stdio},
    sync::{
        Arc, Mutex, OnceLock,
        atomic::{AtomicU64, Ordering},
    },
};

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct AgentRequest {
    pub prompt: String,
    pub model: String,
    pub effort: String,
    pub auto: bool,
    /// "auto" (vouy, then claude, then codex), or one of them.
    pub provider: String,
    /// The workspace the agent works in; empty for the app's own directory.
    pub cwd: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum AgentInvocation {
    Exec { program: PathBuf, args: Vec<String> },
    LocalFallback(String),
}

#[derive(Default)]
pub struct AgentRuntime {
    generation: AtomicU64,
    active_pid: Mutex<Option<u32>>,
}

impl AgentRuntime {
    pub fn new() -> Arc<Self> {
        Arc::new(Self::default())
    }

    /// Advance the generation and terminate any running child process.
    pub fn cancel_current(&self) -> u64 {
        let next = self.generation.fetch_add(1, Ordering::SeqCst) + 1;
        let pid = self.active_pid.lock().ok().and_then(|mut g| g.take());
        if let Some(pid) = pid {
            terminate_pid(pid);
        }
        next
    }

    pub fn is_current(&self, gen_id: u64) -> bool {
        self.generation.load(Ordering::SeqCst) == gen_id
    }

    pub fn set_active_pid(&self, pid: Option<u32>) {
        if let Ok(mut guard) = self.active_pid.lock() {
            *guard = pid;
        }
    }

    pub fn clear_pid_if_matches(&self, pid: u32) {
        if let Ok(mut guard) = self.active_pid.lock() {
            if *guard == Some(pid) {
                *guard = None;
            }
        }
    }
}

#[cfg(unix)]
fn terminate_pid(pid: u32) {
    if let Ok(raw) = i32::try_from(pid) {
        if raw > 0 {
            unsafe {
                let _ = libc::kill(raw, libc::SIGTERM);
            }
        }
    }
}

#[cfg(not(unix))]
fn terminate_pid(_pid: u32) {}

pub fn normalize_model(model: &str) -> Option<&'static str> {
    let lower = model.trim().to_ascii_lowercase();
    // nexiloop: the picker offers neutral tiers; the CLI's own aliases follow.
    if lower == "most capable" {
        return Some("opus");
    }
    if lower == "balanced" {
        return Some("sonnet");
    }
    if lower == "fastest" {
        return Some("haiku");
    }
    if lower.contains("opus") {
        Some("opus")
    } else if lower.contains("sonnet") {
        Some("sonnet")
    } else if lower.contains("haiku") {
        Some("haiku")
    } else {
        None
    }
}

pub fn normalize_effort(effort: &str) -> &'static str {
    let lower = effort.trim().to_ascii_lowercase();
    if lower == "low" {
        "low"
    } else if lower == "high" {
        "high"
    } else {
        "medium"
    }
}

fn find_in_path(bin: &str) -> Option<PathBuf> {
    let path_var = std::env::var_os("PATH")?;
    for dir in std::env::split_paths(&path_var) {
        let candidate = dir.join(bin);
        if candidate.is_file() {
            return Some(candidate);
        }
    }
    None
}

fn probe_help(program: &PathBuf, subcmd: Option<&str>) -> String {
    let mut cmd = Command::new(program);
    if let Some(sub) = subcmd {
        cmd.arg(sub);
    }
    cmd.arg("--help");
    match cmd.output() {
        Ok(o) => {
            let mut s = String::from_utf8_lossy(&o.stdout).into_owned();
            s.push_str(&String::from_utf8_lossy(&o.stderr));
            s
        }
        Err(_) => String::new(),
    }
}

fn claude_help_cached(program: &PathBuf) -> &'static str {
    static CACHE: OnceLock<String> = OnceLock::new();
    CACHE.get_or_init(|| probe_help(program, None)).as_str()
}

fn codex_help_cached(program: &PathBuf) -> &'static str {
    static CACHE: OnceLock<String> = OnceLock::new();
    CACHE
        .get_or_init(|| probe_help(program, Some("exec")))
        .as_str()
}

pub fn build_claude_args(req: &AgentRequest, help_text: &str) -> Vec<String> {
    let mut args = vec!["-p".to_string(), req.prompt.clone()];
    if help_text.contains("--model") {
        if let Some(m) = normalize_model(&req.model) {
            args.push("--model".to_string());
            args.push(m.to_string());
        } else if !req.model.trim().is_empty() {
            args.push("--model".to_string());
            args.push(req.model.trim().to_string());
        }
    }
    if help_text.contains("--effort") {
        args.push("--effort".to_string());
        args.push(normalize_effort(&req.effort).to_string());
    }
    if help_text.contains("--permission-mode") {
        args.push("--permission-mode".to_string());
        args.push(if req.auto { "acceptEdits" } else { "default" }.to_string());
    }
    args
}

pub fn build_codex_args(req: &AgentRequest, help_text: &str) -> Vec<String> {
    let mut args = vec!["exec".to_string()];
    if help_text.contains("--model") || help_text.contains("-m,") {
        if !req.model.trim().is_empty() {
            args.push("--model".to_string());
            args.push(
                normalize_model(&req.model)
                    .unwrap_or(req.model.trim())
                    .to_string(),
            );
        }
    }
    if req.auto && help_text.contains("--full-auto") {
        args.push("--full-auto".to_string());
    }
    if help_text.contains("--config") || help_text.contains("-c,") {
        args.push("-c".to_string());
        args.push(format!(
            "model_reasoning_effort=\"{}\"",
            normalize_effort(&req.effort)
        ));
    }
    args.push(req.prompt.clone());
    args
}

/// vouy's headless single-shot mode (`vouy ask`, VOUY_GUIDE.md).
pub fn build_vouy_args(req: &AgentRequest) -> Vec<String> {
    let mut args = vec!["ask".to_string(), "--quiet".to_string(), "--no-color".to_string()];
    // The picker's generic names ("Default", "Fastest", ...) leave vouy on its configured model.
    if !req.model.trim().is_empty() && normalize_model(&req.model).is_none() && req.model.trim() != "Default" {
        args.push("--model".to_string());
        args.push(req.model.trim().to_string());
    }
    args.push("--effort".to_string());
    args.push(normalize_effort(&req.effort).to_string());
    args.push(if req.auto { "--auto" } else { "--ask" }.to_string());
    args.push("--".to_string());
    args.push(req.prompt.clone());
    args
}

pub fn resolve_invocation(req: &AgentRequest) -> AgentInvocation {
    let wants = |name: &str| req.provider == name || req.provider.is_empty() || req.provider == "auto";
    if wants("vouy") {
        if let Some(vouy) = find_in_path("vouy") {
            return AgentInvocation::Exec { args: build_vouy_args(req), program: vouy };
        }
    }
    if !wants("claude") && !wants("codex") {
        return AgentInvocation::LocalFallback(
            "vouy is not installed. Install it from the Store (or vo.uy), or pick another agent in Terminal Settings."
                .to_string(),
        );
    }
    if let Some(claude) = find_in_path("claude").filter(|_| wants("claude")) {
        let help = claude_help_cached(&claude);
        return AgentInvocation::Exec {
            args: build_claude_args(req, help),
            program: claude,
        };
    }
    if let Some(codex) = find_in_path("codex").filter(|_| wants("codex")) {
        let help = codex_help_cached(&codex);
        return AgentInvocation::Exec {
            args: build_codex_args(req, help),
            program: codex,
        };
    }
    AgentInvocation::LocalFallback(
        "No agent is installed. Install vouy from the Store (or vo.uy), or the claude or codex CLI, then ask again."
            .to_string(),
    )
}

pub fn run_request(runtime: &AgentRuntime, gen_id: u64, req: &AgentRequest) -> Option<String> {
    if !runtime.is_current(gen_id) {
        return None;
    }
    match resolve_invocation(req) {
        AgentInvocation::LocalFallback(msg) => {
            if runtime.is_current(gen_id) {
                Some(msg)
            } else {
                None
            }
        }
        AgentInvocation::Exec { program, args } => {
            let mut command = Command::new(&program);
            if !req.cwd.is_empty() && std::path::Path::new(&req.cwd).is_dir() {
                command.current_dir(&req.cwd);
            }
            let child = match command
                .args(&args)
                .stdin(Stdio::null())
                .stdout(Stdio::piped())
                .stderr(Stdio::piped())
                .spawn()
            {
                Ok(c) => c,
                Err(e) => {
                    return runtime
                        .is_current(gen_id)
                        .then(|| format!("Agent error: {e}"));
                }
            };
            let pid = child.id();
            runtime.set_active_pid(Some(pid));
            if !runtime.is_current(gen_id) {
                terminate_pid(pid);
                runtime.clear_pid_if_matches(pid);
                return None;
            }
            let out = child.wait_with_output();
            runtime.clear_pid_if_matches(pid);
            if !runtime.is_current(gen_id) {
                return None;
            }
            let text = match out {
                Ok(o) => {
                    let s = String::from_utf8_lossy(&o.stdout).trim().to_string();
                    if s.is_empty() {
                        String::from_utf8_lossy(&o.stderr).trim().to_string()
                    } else {
                        s
                    }
                }
                Err(e) => format!("Agent error: {e}"),
            };
            Some(if text.is_empty() {
                "Done.".to_string()
            } else {
                text
            })
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn claude_args_wire_model_effort_and_auto_when_supported() {
        let req = AgentRequest {
            prompt: "hello $(rm -rf /)".into(),
            model: "Most capable".into(),
            effort: "High".into(),
            auto: true,
            provider: "auto".into(),
            cwd: String::new(),
        };
        let help = "Usage: claude [options]\n  --model <m>\n  --effort <e>\n  --permission-mode <mode>\n";
        let args = build_claude_args(&req, help);
        assert_eq!(
            args,
            vec![
                "-p",
                "hello $(rm -rf /)",
                "--model",
                "opus",
                "--effort",
                "high",
                "--permission-mode",
                "acceptEdits",
            ]
        );
    }

    #[test]
    fn claude_args_respect_manual_mode_and_missing_flags() {
        let req = AgentRequest {
            prompt: "summarize".into(),
            model: "Haiku 5.5".into(),
            effort: "Low".into(),
            auto: false,
            provider: "auto".into(),
            cwd: String::new(),
        };
        let help = "Usage: claude [options]\n  --model <m>\n  --permission-mode <mode>\n";
        let args = build_claude_args(&req, help);
        assert_eq!(
            args,
            vec![
                "-p",
                "summarize",
                "--model",
                "haiku",
                "--permission-mode",
                "default",
            ]
        );
    }

    #[test]
    fn codex_args_wire_flags_cleanly() {
        let req = AgentRequest {
            prompt: "fix tests".into(),
            model: "Sonnet 5.5".into(),
            effort: "Medium".into(),
            auto: true,
            provider: "auto".into(),
            cwd: String::new(),
        };
        let help = "Usage: codex exec\n  --model <m>\n  --full-auto\n  --config <kv>\n";
        let args = build_codex_args(&req, help);
        assert_eq!(
            args,
            vec![
                "exec",
                "--model",
                "sonnet",
                "--full-auto",
                "-c",
                "model_reasoning_effort=\"medium\"",
                "fix tests",
            ]
        );
    }

    #[test]
    fn stale_generation_is_discarded_after_cancel() {
        let rt = AgentRuntime::new();
        let g1 = rt.cancel_current();
        assert!(rt.is_current(g1));
        let g2 = rt.cancel_current();
        assert!(!rt.is_current(g1));
        assert!(rt.is_current(g2));
        let req = AgentRequest {
            prompt: "ignored".into(),
            model: "Most capable".into(),
            effort: "High".into(),
            auto: false,
            provider: "auto".into(),
            cwd: String::new(),
        };
        assert_eq!(run_request(&rt, g1, &req), None);
    }

    #[test]
    fn vouy_runs_headless_with_effort_and_permissions() {
        let req = AgentRequest {
            prompt: "fix the build".into(),
            model: "Default".into(),
            effort: "High".into(),
            auto: false,
            provider: "vouy".into(),
            cwd: String::new(),
        };
        assert_eq!(
            build_vouy_args(&req),
            ["ask", "--quiet", "--no-color", "--effort", "high", "--ask", "--", "fix the build"]
        );
    }
}
