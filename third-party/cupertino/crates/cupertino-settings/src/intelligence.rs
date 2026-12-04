//! nexiloop pane: nL Intelligence. It reads `~/.config/nexiloop/intelligence.conf` and the files of
//! `~/.local/share/nexiloop/intelligence`, and changes them only through `nl-intelligenced`, which
//! owns them (enable/disable, select, voice, provision, remove, forget, clear). Nothing here talks
//! to a model.

use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::Mutex;
use std::time::{Duration, Instant};

use serde_json::Value;

use crate::controls::{Control, Value as Input};
use crate::pane_more::More;
use crate::panes::{row, Backend, ControlId, Effect, Row, Section};

const PROGRAM: &str = "nl-intelligenced";
const CONF: Backend = Backend::Service("intelligence.conf");

/// The harnesses offered here: id as the service knows it, and the name shown. Local ones first.
pub const HARNESSES: [(&str, &str); 9] = [
    ("", "Automatic (best local)"),
    ("ollama", "Ollama"),
    ("llama", "Downloaded models (llama.cpp)"),
    ("lmstudio", "LM Studio"),
    ("claude", "Claude Code"),
    ("codex", "Codex"),
    ("opencode", "opencode"),
    ("aider", "aider"),
    ("goose", "goose"),
];

pub const EFFORTS: [&str; 5] = ["Off", "Low", "Medium", "High", "Max"];
pub const CONTEXTS: [u64; 6] = [2048, 4096, 8192, 16384, 32768, 65536];

/// A downloadable pack: id, name, what it is, its size and its file under the data folder.
pub struct Pack {
    pub id: &'static str,
    pub name: &'static str,
    pub detail: &'static str,
    pub bytes: u64,
    pub file: Option<&'static str>,
}

/// The same packs `nl-intelligenced packs` lists (provision.rs), and the two runtimes.
pub const PACKS: [Pack; 5] = [
    Pack { id: "lite", name: "Lite (1.5B)", detail: "Quick on any machine with 4 GB of memory", bytes: 1_120_000_000, file: Some("models/qwen2.5-1.5b-instruct-q4_k_m.gguf") },
    Pack { id: "balanced", name: "Balanced (3B)", detail: "Better answers; wants 8 GB of memory", bytes: 2_100_000_000, file: Some("models/qwen2.5-3b-instruct-q4_k_m.gguf") },
    Pack { id: "voice", name: "Offline Voice", detail: "Speech recognition for push-to-talk (English)", bytes: 43_550_000, file: Some("voice/ggml-tiny.en-q8_0.bin") },
    Pack { id: "runtime", name: "Local runtime", detail: "llama.cpp, which runs downloaded models", bytes: 0, file: None },
    Pack { id: "voice-runtime", name: "Voice runtime", detail: "whisper.cpp and espeak-ng", bytes: 0, file: None },
];

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"))
}

pub fn conf_path() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| home().join(".config"))
        .join("nexiloop/intelligence.conf")
}

pub fn data_dir() -> PathBuf {
    std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| home().join(".local/share"))
        .join("nexiloop/intelligence")
}

fn on_path(program: &str) -> Option<PathBuf> {
    std::env::var_os("PATH").and_then(|p| std::env::split_paths(&p).map(|d| d.join(program)).find(|f| f.is_file()))
}

/// The settings of `intelligence.conf` this pane shows.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Conf {
    pub enabled: bool,
    pub harness: String,
    pub model: String,
    pub effort: String,
    pub context: u64,
    pub voice: bool,
}

pub fn parse_conf(text: &str) -> Conf {
    let mut c = Conf { effort: "off".into(), context: 4096, ..Conf::default() };
    for line in text.lines() {
        let Some((k, v)) = line.split_once('=') else { continue };
        let (k, v) = (k.trim(), v.trim());
        match k {
            "enabled" => c.enabled = v == "true" || v == "1",
            "harness" => c.harness = v.into(),
            "model" => c.model = v.into(),
            "effort" => c.effort = v.into(),
            "context" => c.context = v.parse().unwrap_or(4096),
            "voice" => c.voice = v == "true" || v == "1",
            _ => {}
        }
    }
    c
}

/// Where a pack stands: installed, being downloaded (fraction and words), failed, or not there.
#[derive(Clone, Debug, PartialEq)]
pub enum PackState {
    Missing,
    Installed,
    Working(f64, String),
    Failed(String),
}

/// `fraction<TAB>detail` as provision.rs records it.
pub fn parse_status(text: &str) -> Option<(f64, String)> {
    let (f, d) = text.trim_end().split_once('\t')?;
    Some((f.trim().parse().ok()?, d.to_string()))
}

fn pack_state(p: &Pack, data: &Path) -> PackState {
    let installed = match (p.id, p.file) {
        (_, Some(f)) => data.join(f).is_file(),
        ("runtime", _) => {
            on_path("llama-server").is_some() || data.join("runtime/llama-server").exists()
        }
        _ => {
            ["whisper-cli", "whisper-cpp", "whisper.cpp", "whisper"].iter().any(|b| on_path(b).is_some())
                && (on_path("espeak-ng").is_some() || on_path("piper").is_some())
        }
    };
    let status = std::fs::read_to_string(data.join("provision").join(format!("{}.status", p.id)))
        .ok()
        .and_then(|t| parse_status(&t));
    match status {
        Some((f, d)) if f < 0.0 && !installed => PackState::Failed(d),
        Some((f, d)) if (0.0..1.0).contains(&f) && !installed => PackState::Working(f, d),
        _ if installed => PackState::Installed,
        _ => PackState::Missing,
    }
}

/// Memory of this computer: total and available, in bytes, from `/proc/meminfo`.
pub fn meminfo(text: &str) -> (u64, u64) {
    let get = |key: &str| {
        text.lines()
            .find_map(|l| l.strip_prefix(key))
            .and_then(|v| v.split_whitespace().next())
            .and_then(|v| v.parse::<u64>().ok())
            .map(|kb| kb * 1024)
            .unwrap_or(0)
    };
    (get("MemTotal:"), get("MemAvailable:"))
}

pub fn gb(bytes: u64) -> String {
    if bytes >= 1_000_000_000 {
        format!("{:.1} GB", bytes as f64 / 1e9)
    } else {
        format!("{} MB", (bytes as f64 / 1e6).round() as u64)
    }
}

/// Everything the pane shows, read at most every two seconds while it is open.
#[derive(Clone, Debug, Default)]
pub struct Snapshot {
    pub installed: bool,
    pub conf: Conf,
    pub packs: Vec<PackState>,
    pub mem_total: u64,
    pub mem_free: u64,
    pub memories: Vec<(i64, String)>,
    pub canvases: Vec<(String, String, i64, bool)>,
    pub audit: Vec<String>,
    /// The Clear button was pressed once: the row asks to confirm.
    pub confirm_clear: bool,
}

struct Cache {
    at: Option<Instant>,
    snap: Snapshot,
}

static CACHE: Mutex<Cache> = Mutex::new(Cache { at: None, snap: Snapshot {
    installed: false,
    conf: Conf { enabled: false, harness: String::new(), model: String::new(), effort: String::new(), context: 0, voice: false },
    packs: Vec::new(),
    mem_total: 0,
    mem_free: 0,
    memories: Vec::new(),
    canvases: Vec::new(),
    audit: Vec::new(),
    confirm_clear: false,
} });

fn program() -> Option<PathBuf> {
    on_path(PROGRAM)
}

fn cli_json(args: &[&str]) -> Value {
    let Some(p) = program() else { return Value::Null };
    Command::new(p)
        .args(args)
        .stdin(Stdio::null())
        .stderr(Stdio::null())
        .output()
        .ok()
        .and_then(|o| serde_json::from_slice(&o.stdout).ok())
        .unwrap_or(Value::Null)
}

fn read() -> Snapshot {
    let data = data_dir();
    let (mem_total, mem_free) = std::fs::read_to_string("/proc/meminfo").map(|t| meminfo(&t)).unwrap_or((0, 0));
    let installed = program().is_some();
    let arr = |v: Value| v.as_array().cloned().unwrap_or_default();
    let (memories, canvases, audit) = if installed && data.join("memory.db").is_file() {
        (
            arr(cli_json(&["memories"]))
                .iter()
                .filter_map(|m| Some((m["id"].as_i64()?, m["text"].as_str()?.to_string())))
                .collect(),
            arr(cli_json(&["canvases"]))
                .iter()
                .filter_map(|c| {
                    Some((
                        c["id"].as_str()?.to_string(),
                        c["name"].as_str().unwrap_or("Canvas").to_string(),
                        c["version"].as_i64().unwrap_or(1),
                        c["pinned"].as_bool().unwrap_or(false),
                    ))
                })
                .collect(),
            arr(cli_json(&["audit", "8"]))
                .iter()
                .map(|a| {
                    format!(
                        "{} · {} · {}",
                        a["capability"].as_str().unwrap_or("?"),
                        a["outcome"].as_str().unwrap_or("?"),
                        a["origin"].as_str().unwrap_or("?")
                    )
                })
                .collect(),
        )
    } else {
        (Vec::new(), Vec::new(), Vec::new())
    };
    Snapshot {
        installed,
        conf: std::fs::read_to_string(conf_path()).map(|t| parse_conf(&t)).unwrap_or_else(|_| parse_conf("")),
        packs: PACKS.iter().map(|p| pack_state(p, &data)).collect(),
        mem_total,
        mem_free,
        memories,
        canvases,
        audit,
        confirm_clear: false,
    }
}

pub fn snapshot() -> Snapshot {
    let mut c = CACHE.lock().unwrap_or_else(|e| e.into_inner());
    if c.at.is_none_or(|t| t.elapsed() > Duration::from_secs(2)) {
        let confirm = c.snap.confirm_clear;
        c.snap = read();
        c.snap.confirm_clear = confirm;
        c.at = Some(Instant::now());
    }
    c.snap.clone()
}

fn invalidate() {
    if let Ok(mut c) = CACHE.lock() {
        c.at = None;
    }
}

/// The pack a machine with `total` bytes of memory should start with.
pub fn suggested_pack(total: u64) -> &'static str {
    if total >= 7_000_000_000 { "Balanced (3B)" } else { "Lite (1.5B)" }
}

/// What a context of `tokens` costs in memory beside the model, roughly (KV cache of a 1.5–3B model at f16).
pub fn context_cost(tokens: u64) -> u64 {
    tokens * 36 * 1024
}

fn section(header: &str, rows: Vec<Row>, footer: Option<String>) -> Section {
    Section { header: Some(header.into()), rows, footer }
}

fn text(label: &str, value: impl Into<String>) -> Row {
    row(ControlId::Reading, label, Control::Text { value: value.into() }, CONF)
}

fn with_detail(mut r: Row, detail: impl Into<String>) -> Row {
    r.detail = Some(detail.into());
    r
}

pub fn sections() -> Vec<Section> {
    sections_of(&snapshot())
}

pub fn sections_of(s: &Snapshot) -> Vec<Section> {
    let id = |m| ControlId::More(m);
    if !s.installed {
        return vec![section(
            "nL Intelligence",
            vec![text("Status", "Not installed")],
            Some("Install the nexiloop-intelligence package to use nL Intelligence. Nothing of it runs until you turn it on.".into()),
        )];
    }
    let c = &s.conf;
    let mut out = vec![section(
        "nL Intelligence",
        vec![with_detail(
            row(id(More::NlEnabled), "nL Intelligence", Control::Switch { on: c.enabled }, CONF),
            "Ask in the notch, get answers and live canvases, act on your computer with your approval",
        )],
        Some(
            "Off by default. While it is off nothing runs and uses no memory, and the notch is unchanged. \
             Answers come from a model on this computer first; command-line agents you have installed are used \
             only if you choose them."
                .into(),
        ),
    )];
    if !c.enabled {
        return out;
    }
    let harness = HARNESSES.iter().position(|(h, _)| *h == c.harness);
    let mut choices: Vec<String> = HARNESSES.iter().map(|(_, n)| n.to_string()).collect();
    let selected = harness.unwrap_or_else(|| {
        choices.push(c.harness.clone());
        choices.len() - 1
    });
    let effort = EFFORTS.iter().position(|e| e.eq_ignore_ascii_case(&c.effort)).unwrap_or(0);
    let mut contexts: Vec<String> = CONTEXTS.iter().map(|t| format!("{}K tokens", t / 1024)).collect();
    let ctx = CONTEXTS.iter().position(|t| *t == c.context).unwrap_or_else(|| {
        contexts.push(format!("{} tokens", c.context));
        contexts.len() - 1
    });
    out.push(section(
        "Model",
        vec![
            row(id(More::NlHarness), "Answers come from", Control::Popup { choices, selected }, CONF),
            text("Model", if c.model.is_empty() { "Chosen in the notch".to_string() } else { c.model.clone() }),
            row(id(More::NlEffort), "Effort", Control::Segmented { segments: EFFORTS.to_vec(), selected: effort }, CONF),
            row(id(More::NlContext), "Context", Control::Popup { choices: contexts, selected: ctx }, CONF),
            text(
                "Memory",
                format!("{} free of {} · context uses about {}", gb(s.mem_free), gb(s.mem_total), gb(context_cost(c.context))),
            ),
        ],
        Some(format!(
            "For this computer we suggest {}. A model is loaded only while you use it and unloaded after five idle minutes.",
            suggested_pack(s.mem_total)
        )),
    ));
    let packs: Vec<Row> = PACKS
        .iter()
        .zip(&s.packs)
        .enumerate()
        .map(|(i, (p, st))| {
            let size = if p.bytes > 0 { format!(" · {}", gb(p.bytes)) } else { String::new() };
            let (title, detail) = match st {
                PackState::Installed => ("Remove", format!("Installed{size}")),
                PackState::Missing => ("Download", format!("{}{size}", p.detail)),
                PackState::Working(f, d) => ("…", format!("{:.0}% · {d}", f * 100.0)),
                PackState::Failed(e) => ("Try Again", format!("Failed: {e}")),
            };
            let mut r = row(id(More::NlPack(i)), p.name, Control::Button { title: title.into() }, CONF);
            if matches!(st, PackState::Working(..)) {
                r.disabled = Some(detail.clone());
            }
            if p.file.is_none() && matches!(st, PackState::Installed) {
                // Runtimes come from packages; Software removes them.
                r.control = Control::Text { value: "Installed".into() };
                r.id = ControlId::Reading;
            }
            with_detail(r, detail)
        })
        .collect();
    out.push(section(
        "Downloads",
        packs,
        Some("Downloads are checked before use and stored in ~/.local/share/nexiloop/intelligence.".into()),
    ));
    out.push(section(
        "Voice",
        vec![with_detail(
            row(id(More::NlVoice), "Push-to-talk", Control::Switch { on: c.voice }, CONF),
            "The microphone records only while you hold the notch’s mic button; speech is recognised on this computer",
        )],
        None,
    ));
    let mut memories: Vec<Row> = s
        .memories
        .iter()
        .enumerate()
        .take(20)
        .map(|(i, (_, t))| row(id(More::NlMemory(i)), t.clone(), Control::Button { title: "Forget".into() }, CONF))
        .collect();
    if memories.is_empty() {
        memories.push(text("Memories", "None yet"));
    }
    out.push(section(
        "Memory",
        memories,
        Some("Say “remember that …” in the notch to add one. Memories stay on this computer.".into()),
    ));
    let mut canvases: Vec<Row> = s
        .canvases
        .iter()
        .enumerate()
        .take(20)
        .map(|(i, (_, name, v, pinned))| {
            with_detail(
                row(id(More::NlCanvas(i)), name.clone(), Control::Buttons { titles: vec!["Open".into(), "Delete".into()] }, CONF),
                format!("Version {v}{}", if *pinned { " · pinned as an app" } else { "" }),
            )
        })
        .collect();
    if canvases.is_empty() {
        canvases.push(text("Saved canvases", "None yet"));
    }
    out.push(section("Saved Canvases", canvases, None));
    let mut audit: Vec<Row> = s.audit.iter().map(|a| text("", a.clone())).collect();
    if audit.is_empty() {
        audit.push(text("Actions", "None yet"));
    }
    out.push(section(
        "Recent Actions",
        audit,
        Some("Every action nL Intelligence takes is recorded here. Changes to your computer need your click; Undo Task in the notch reverses them.".into()),
    ));
    let clear = if s.confirm_clear {
        with_detail(
            row(id(More::NlClear), "Clear all data?", Control::Buttons { titles: vec!["Cancel".into(), "Clear".into()] }, CONF),
            "Memories, conversations, saved canvases, the action record and undo history are deleted",
        )
    } else {
        row(id(More::NlClear), "Data", Control::Button { title: "Clear All Data…".into() }, CONF)
    };
    out.push(section("Privacy", vec![clear], Some("Downloaded models are kept; remove them above.".into())));
    out
}

fn run(args: &[&str]) -> Result<(), String> {
    let p = program().ok_or("nL Intelligence isn’t installed")?;
    let out = Command::new(p).args(args).stdin(Stdio::null()).output().map_err(|e| e.to_string())?;
    if out.status.success() {
        Ok(())
    } else {
        let e = String::from_utf8_lossy(&out.stderr);
        Err(e.trim().trim_start_matches("nl-intelligenced: ").to_string())
    }
}

/// Starts a long job (a download) without waiting for it.
fn spawn(args: &[&str]) -> Result<(), String> {
    let p = program().ok_or("nL Intelligence isn’t installed")?;
    Command::new(p)
        .args(args)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map(|_| ())
        .map_err(|e| e.to_string())
}

fn done(r: Result<(), String>) -> Vec<Effect> {
    invalidate();
    match r {
        Ok(()) => Vec::new(),
        Err(e) => vec![Effect::Refuse(e)],
    }
}

/// A change of one of the pane's rows.
pub fn change(more: More, value: Input) -> Vec<Effect> {
    let index = match value {
        Input::Index(i) => i,
        _ => 0,
    };
    let s = snapshot();
    match more {
        More::NlEnabled => done(run(&[if matches!(value, Input::Bool(true)) { "enable" } else { "disable" }])),
        More::NlHarness => match HARNESSES.get(index) {
            // An empty harness means automatic; "-" keeps the model.
            Some((h, _)) => done(run(&["select", if h.is_empty() { "auto" } else { h }])),
            None => Vec::new(),
        },
        More::NlEffort => done(run(&["select", "-", "-", &EFFORTS[index.min(4)].to_ascii_lowercase()])),
        More::NlContext => match CONTEXTS.get(index) {
            Some(t) => done(run(&["select", "-", "-", "-", &t.to_string()])),
            None => Vec::new(),
        },
        More::NlVoice => done(run(&["voice", if matches!(value, Input::Bool(true)) { "on" } else { "off" }])),
        More::NlPack(i) => match (PACKS.get(i), s.packs.get(i)) {
            (Some(p), Some(PackState::Installed)) => done(run(&["remove", p.id])),
            (Some(p), Some(PackState::Missing | PackState::Failed(_))) => done(spawn(&["provision", p.id])),
            _ => Vec::new(),
        },
        More::NlMemory(i) => match s.memories.get(i) {
            Some((mid, _)) => done(run(&["forget", &mid.to_string()])),
            None => Vec::new(),
        },
        More::NlCanvas(i) => match (s.canvases.get(i), index) {
            (Some((cid, ..)), 0) => done(spawn(&["open", cid])),
            (Some((cid, ..)), _) => done(run(&["delete-canvas", cid])),
            _ => Vec::new(),
        },
        More::NlClear => {
            let confirming = s.confirm_clear;
            if let Ok(mut c) = CACHE.lock() {
                c.snap.confirm_clear = !confirming;
            }
            if confirming && index == 1 {
                return done(run(&["clear"]));
            }
            Vec::new()
        }
        _ => Vec::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_the_conf_and_status() {
        let c = parse_conf("enabled=true\nharness=ollama\nmodel=m\neffort=high\ncontext=8192\nvoice=1\n");
        assert!(c.enabled && c.voice);
        assert_eq!((c.harness.as_str(), c.effort.as_str(), c.context), ("ollama", "high", 8192));
        assert!(!parse_conf("").enabled);
        assert_eq!(parse_status("0.420\tDownloading\n"), Some((0.42, "Downloading".into())));
        assert_eq!(parse_status("junk"), None);
        assert_eq!(meminfo("MemTotal:  8000000 kB\nMemAvailable: 4000000 kB\n"), (8_192_000_000, 4_096_000_000));
        assert_eq!(suggested_pack(4_000_000_000), "Lite (1.5B)");
        assert_eq!(gb(1_120_000_000), "1.1 GB");
        assert_eq!(gb(43_550_000), "44 MB");
    }

    #[test]
    fn off_shows_only_the_switch_and_on_shows_everything() {
        let mut s = Snapshot { installed: true, conf: parse_conf(""), ..Snapshot::default() };
        s.packs = vec![PackState::Missing; PACKS.len()];
        let off = sections_of(&s);
        assert_eq!(off.len(), 1);
        assert_eq!(off[0].rows[0].control, Control::Switch { on: false });
        s.conf.enabled = true;
        s.memories = vec![(7, "I like tea".into())];
        s.packs[0] = PackState::Working(0.5, "Downloading".into());
        let on = sections_of(&s);
        let titles: Vec<_> = on.iter().filter_map(|x| x.header.clone()).collect();
        assert_eq!(titles, ["nL Intelligence", "Model", "Downloads", "Voice", "Memory", "Saved Canvases", "Recent Actions", "Privacy"]);
        assert!(on[2].rows[0].disabled.is_some(), "a download in progress can't be pressed again");
        assert_eq!(on[4].rows[0].label, "I like tea");
        let missing = sections_of(&Snapshot::default());
        assert_eq!(missing[0].rows[0].control, Control::Text { value: "Not installed".into() });
    }

    #[test]
    fn the_status_of_a_pack_follows_its_files() {
        let d = std::env::temp_dir().join(format!("nl-settings-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(d.join("provision")).unwrap();
        let lite = &PACKS[0];
        assert_eq!(pack_state(lite, &d), PackState::Missing);
        std::fs::write(d.join("provision/lite.status"), "0.250\tDownloading\n").unwrap();
        assert_eq!(pack_state(lite, &d), PackState::Working(0.25, "Downloading".into()));
        std::fs::write(d.join("provision/lite.status"), "-1.000\tno network\n").unwrap();
        assert_eq!(pack_state(lite, &d), PackState::Failed("no network".into()));
        std::fs::create_dir_all(d.join("models")).unwrap();
        std::fs::write(d.join(lite.file.unwrap()), b"GGUF").unwrap();
        assert_eq!(pack_state(lite, &d), PackState::Installed);
        let _ = std::fs::remove_dir_all(&d);
    }
}
