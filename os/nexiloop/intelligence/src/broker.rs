//! The capability broker: the only way anything the assistant shows can touch the system.
//!
//! Every capability has a tier:
//! - **ReadOnly**: reads state. Canvases built without a model use these, and a model may ask for
//!   them (`nl-call` blocks), so it can answer from live data.
//! - **ReversibleWrite**: changes a setting that can be put back. Runs only from a control the
//!   user clicked on a canvas, and records how to undo it ("Undo Task").
//! - **PrivilegedConfirm**: ending a process, moving a file to the Trash, handing a task to the
//!   Agent Desktop. Also needs a click, then an approval in the notch that only a click can answer
//!   (there is no answer method on the bus); no answer means no.
//!
//! There is no shell and no arbitrary command: each capability runs one fixed program with an
//! argument vector, after checking its arguments (paths inside home, numbers in range, the user's
//! own processes). A model's text never becomes a capability call by itself.

use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::time::{Duration, Instant};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Tier {
    ReadOnly,
    ReversibleWrite,
    PrivilegedConfirm,
}

impl Tier {
    pub fn name(self) -> &'static str {
        match self {
            Tier::ReadOnly => "read-only",
            Tier::ReversibleWrite => "reversible",
            Tier::PrivilegedConfirm => "confirm",
        }
    }
}

pub struct Capability {
    pub name: &'static str,
    pub tier: Tier,
    pub description: &'static str,
}

pub const CAPABILITIES: &[Capability] = &[
    Capability { name: "system.diagnostics", tier: Tier::ReadOnly, description: "CPU load, memory, swap, uptime, kernel, temperatures" },
    Capability { name: "storage.analyze", tier: Tier::ReadOnly, description: "disk use and the largest folders in home; args {path?}" },
    Capability { name: "git.status", tier: Tier::ReadOnly, description: "branch and changed files of a repository; args {path}" },
    Capability { name: "git.diff", tier: Tier::ReadOnly, description: "the uncommitted diff of a repository; args {path, staged?}" },
    Capability { name: "files.search", tier: Tier::ReadOnly, description: "files in home whose name matches; args {query}" },
    Capability { name: "file.inspect", tier: Tier::ReadOnly, description: "type, size and the start of a file; args {path}" },
    Capability { name: "process.list", tier: Tier::ReadOnly, description: "the processes using the most memory and CPU" },
    Capability { name: "audio.state", tier: Tier::ReadOnly, description: "output volume and mute" },
    Capability { name: "appearance.state", tier: Tier::ReadOnly, description: "dark mode, accent colour and glass level" },
    Capability { name: "audio.set_volume", tier: Tier::ReversibleWrite, description: "set the output volume; args {value 0..1.5}" },
    Capability { name: "audio.set_mute", tier: Tier::ReversibleWrite, description: "mute or unmute the output; args {value bool}" },
    Capability { name: "appearance.set_dark", tier: Tier::ReversibleWrite, description: "dark or light appearance; args {value bool}" },
    Capability { name: "appearance.set_accent", tier: Tier::ReversibleWrite, description: "accent colour; args {value: blue|red|green|purple|pink|orange|grey}" },
    Capability { name: "appearance.set_glass", tier: Tier::ReversibleWrite, description: "glass level of the shell; args {value 0..1}" },
    Capability { name: "memory.remember", tier: Tier::ReversibleWrite, description: "remember a fact the user stated; args {text}" },
    Capability { name: "canvas.save", tier: Tier::ReversibleWrite, description: "save the canvas shown; args {name?}" },
    Capability { name: "process.terminate", tier: Tier::PrivilegedConfirm, description: "ask a process of the user's to quit; args {pid}" },
    Capability { name: "files.trash", tier: Tier::PrivilegedConfirm, description: "move a file in home to the Trash; args {path}" },
    Capability { name: "agent.delegate", tier: Tier::PrivilegedConfirm, description: "hand a task to an agent in the isolated Agent Desktop; args {task}" },
];

pub const ACCENTS: [&str; 7] = ["blue", "red", "green", "purple", "pink", "orange", "grey"];

pub fn find(name: &str) -> Option<&'static Capability> {
    CAPABILITIES.iter().find(|c| c.name == name)
}

pub fn registered(name: &str) -> bool {
    find(name).is_some()
}

pub fn prompt_list() -> Vec<(&'static str, &'static str)> {
    CAPABILITIES.iter().map(|c| (c.name, c.description)).collect()
}

/// What a capability did: its data, and for reversible writes how to put it back.
#[derive(Debug, Default)]
pub struct Outcome {
    pub data: Value,
    pub summary: String,
    /// (label, the capability call that reverts it)
    pub undo: Option<(String, Value)>,
}

fn home() -> PathBuf {
    crate::harness::home()
}

// ---- argument checks --------------------------------------------------------------------------

/// A path the assistant may read or trash: absolute (or ~), inside home, no "..", not a dotfile
/// directory of credentials.
pub fn path_in_home(raw: &str) -> Result<PathBuf, String> {
    path_within(raw, &home())
}

pub fn path_within(raw: &str, h: &Path) -> Result<PathBuf, String> {
    let p = if let Some(rest) = raw.strip_prefix("~/") {
        h.join(rest)
    } else if raw == "~" {
        h.to_path_buf()
    } else {
        PathBuf::from(raw)
    };
    if !p.is_absolute() || raw.split('/').any(|c| c == "..") {
        return Err(format!("{raw} is not a full path"));
    }
    if !p.starts_with(h) {
        return Err(format!("{raw} is outside your home folder"));
    }
    let rel = p.strip_prefix(h).unwrap_or(Path::new(""));
    let first = rel.components().next().map(|c| c.as_os_str().to_string_lossy().to_string()).unwrap_or_default();
    if [".ssh", ".gnupg", ".password-store", ".pki", ".mozilla", ".local/share/keyrings"].contains(&first.as_str())
        || rel.starts_with(".local/share/keyrings")
        || rel.starts_with(".config/nexiloop/intelligence.conf")
    {
        return Err(format!("{raw} holds credentials and is off limits"));
    }
    Ok(p)
}

fn arg_str<'a>(args: &'a Value, key: &str) -> Result<&'a str, String> {
    args.get(key).and_then(Value::as_str).ok_or_else(|| format!("`{key}` is required"))
}

/// Runs one program (never a shell) with a time limit and returns stdout.
pub fn run(program: &str, args: &[&str], limit: Duration) -> Result<String, String> {
    let mut child = Command::new(program)
        .args(args)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("{program}: {e}"))?;
    let start = Instant::now();
    loop {
        match child.try_wait() {
            Ok(Some(_)) => break,
            Ok(None) if start.elapsed() > limit => {
                let _ = child.kill();
                let _ = child.wait();
                return Err(format!("{program} took longer than {} s", limit.as_secs()));
            }
            Ok(None) => std::thread::sleep(Duration::from_millis(20)),
            Err(e) => return Err(e.to_string()),
        }
    }
    let out = child.wait_with_output().map_err(|e| e.to_string())?;
    if !out.status.success() {
        let err = String::from_utf8_lossy(&out.stderr);
        return Err(format!("{program}: {}", err.lines().next().unwrap_or("failed")));
    }
    Ok(String::from_utf8_lossy(&out.stdout).into_owned())
}

// ---- read-only ---------------------------------------------------------------------------------

fn meminfo() -> (u64, u64, u64, u64) {
    let text = std::fs::read_to_string("/proc/meminfo").unwrap_or_default();
    let get = |k: &str| {
        text.lines()
            .find(|l| l.starts_with(k))
            .and_then(|l| l.split_whitespace().nth(1))
            .and_then(|v| v.parse::<u64>().ok())
            .unwrap_or(0)
            * 1024
    };
    (get("MemTotal:"), get("MemAvailable:"), get("SwapTotal:"), get("SwapFree:"))
}

fn cpu_times() -> (u64, u64) {
    let text = std::fs::read_to_string("/proc/stat").unwrap_or_default();
    let v: Vec<u64> = text.lines().next().unwrap_or("").split_whitespace().skip(1).filter_map(|x| x.parse().ok()).collect();
    let idle = v.get(3).copied().unwrap_or(0) + v.get(4).copied().unwrap_or(0);
    (v.iter().sum(), idle)
}

fn temperatures() -> Vec<(String, f64)> {
    let mut out = vec![];
    if let Ok(dir) = std::fs::read_dir("/sys/class/thermal") {
        for e in dir.flatten() {
            let p = e.path();
            if !p.file_name().map(|n| n.to_string_lossy().starts_with("thermal_zone")).unwrap_or(false) {
                continue;
            }
            let t = std::fs::read_to_string(p.join("temp")).ok().and_then(|s| s.trim().parse::<f64>().ok());
            let ty = std::fs::read_to_string(p.join("type")).unwrap_or_default().trim().to_string();
            if let Some(t) = t {
                out.push((ty, t / 1000.0));
            }
        }
    }
    out
}

pub fn diagnostics() -> Value {
    let (a_total, a_idle) = cpu_times();
    std::thread::sleep(Duration::from_millis(200));
    let (b_total, b_idle) = cpu_times();
    let busy = if b_total > a_total { 1.0 - (b_idle - a_idle) as f64 / (b_total - a_total) as f64 } else { 0.0 };
    let (mt, ma, st, sf) = meminfo();
    let load: Vec<f64> = std::fs::read_to_string("/proc/loadavg")
        .unwrap_or_default()
        .split_whitespace()
        .take(3)
        .filter_map(|x| x.parse().ok())
        .collect();
    let uptime = std::fs::read_to_string("/proc/uptime")
        .ok()
        .and_then(|s| s.split_whitespace().next().and_then(|x| x.parse::<f64>().ok()))
        .unwrap_or(0.0);
    let kernel = std::fs::read_to_string("/proc/sys/kernel/osrelease").unwrap_or_default().trim().to_string();
    let cpus = std::thread::available_parallelism().map(|n| n.get()).unwrap_or(1);
    json!({
        "cpu": busy.clamp(0.0, 1.0), "cpus": cpus, "load": load,
        "mem_total": mt, "mem_used": mt.saturating_sub(ma), "swap_total": st, "swap_used": st.saturating_sub(sf),
        "uptime": uptime as u64, "kernel": kernel,
        "temperatures": temperatures().into_iter().map(|(n, t)| json!({"zone": n, "celsius": t})).collect::<Vec<_>>(),
    })
}

fn statvfs(path: &Path) -> Option<(u64, u64)> {
    let out = run("df", &["-B1", "--output=size,avail", &path.to_string_lossy()], Duration::from_secs(5)).ok()?;
    let line = out.lines().nth(1)?;
    let mut it = line.split_whitespace().filter_map(|x| x.parse::<u64>().ok());
    Some((it.next()?, it.next()?))
}

/// Bytes under `dir`, visiting at most `budget` entries (stays on one file system, skips links).
fn dir_size(dir: &Path, budget: &mut usize) -> u64 {
    let mut total = 0;
    let mut stack = vec![dir.to_path_buf()];
    while let Some(d) = stack.pop() {
        let Ok(rd) = std::fs::read_dir(&d) else { continue };
        for e in rd.flatten() {
            if *budget == 0 {
                return total;
            }
            *budget -= 1;
            let Ok(md) = e.path().symlink_metadata() else { continue };
            if md.is_dir() {
                stack.push(e.path());
            } else if md.is_file() {
                total += md.len();
            }
        }
    }
    total
}

pub fn storage(args: &Value) -> Result<Value, String> {
    let root = match args.get("path").and_then(Value::as_str) {
        Some(p) => path_in_home(p)?,
        None => home(),
    };
    let (size, avail) = statvfs(&root).unwrap_or((0, 0));
    let mut budget = 200_000usize;
    let mut dirs = vec![];
    let mut files_total = 0;
    if let Ok(rd) = std::fs::read_dir(&root) {
        for e in rd.flatten() {
            let Ok(md) = e.path().symlink_metadata() else { continue };
            let name = e.file_name().to_string_lossy().to_string();
            if md.is_dir() {
                let s = dir_size(&e.path(), &mut budget);
                dirs.push((name, s));
            } else if md.is_file() {
                files_total += md.len();
            }
        }
    }
    dirs.sort_by_key(|d| std::cmp::Reverse(d.1));
    dirs.truncate(10);
    Ok(json!({
        "path": root.to_string_lossy(), "disk_size": size, "disk_free": avail, "disk_used": size.saturating_sub(avail),
        "folders": dirs.into_iter().map(|(n, s)| json!({"name": n, "bytes": s})).collect::<Vec<_>>(),
        "loose_files": files_total, "complete": budget > 0,
    }))
}

fn repo(args: &Value) -> Result<PathBuf, String> {
    let p = path_in_home(args.get("path").and_then(Value::as_str).unwrap_or("~"))?;
    run("git", &["-C", &p.to_string_lossy(), "rev-parse", "--show-toplevel"], Duration::from_secs(5))
        .map(|s| PathBuf::from(s.trim()))
        .map_err(|_| format!("{} is not inside a git repository", p.display()))
}

pub fn git_status(args: &Value) -> Result<Value, String> {
    let r = repo(args)?;
    let out = run("git", &["-C", &r.to_string_lossy(), "status", "--porcelain=v1", "-b"], Duration::from_secs(10))?;
    let mut branch = String::new();
    let mut files = vec![];
    for l in out.lines() {
        if let Some(b) = l.strip_prefix("## ") {
            branch = b.to_string();
        } else if l.len() > 3 {
            files.push(json!({"status": l[..2].trim(), "path": &l[3..]}));
        }
    }
    Ok(json!({"repo": r.to_string_lossy(), "branch": branch, "files": files}))
}

pub fn git_diff(args: &Value) -> Result<Value, String> {
    let r = repo(args)?;
    let rs = r.to_string_lossy();
    let mut a = vec!["-C", &rs, "diff", "--no-color", "--no-ext-diff"];
    if args.get("staged").and_then(Value::as_bool).unwrap_or(false) {
        a.push("--cached");
    }
    let out = run("git", &a, Duration::from_secs(10))?;
    let stat = run("git", &["-C", &rs, "diff", "--shortstat"], Duration::from_secs(10)).unwrap_or_default();
    Ok(json!({"repo": rs, "diff": out.chars().take(200_000).collect::<String>(), "stat": stat.trim()}))
}

pub fn files_search(args: &Value) -> Result<Value, String> {
    let q = arg_str(args, "query")?.to_lowercase();
    if q.trim().is_empty() {
        return Err("an empty search".into());
    }
    let mut found = vec![];
    let mut stack = vec![home()];
    let mut budget = 60_000usize;
    while let Some(d) = stack.pop() {
        let Ok(rd) = std::fs::read_dir(&d) else { continue };
        for e in rd.flatten() {
            if budget == 0 || found.len() >= 50 {
                break;
            }
            budget -= 1;
            let name = e.file_name().to_string_lossy().to_string();
            if name.starts_with('.') || name == "node_modules" || name == "target" {
                continue;
            }
            let Ok(md) = e.path().symlink_metadata() else { continue };
            if name.to_lowercase().contains(&q) {
                found.push(json!({"path": e.path().to_string_lossy(), "dir": md.is_dir(), "bytes": md.len()}));
            }
            if md.is_dir() {
                stack.push(e.path());
            }
        }
    }
    Ok(json!({"query": q, "results": found}))
}

pub fn file_inspect(args: &Value) -> Result<Value, String> {
    let p = path_in_home(arg_str(args, "path")?)?;
    let md = std::fs::metadata(&p).map_err(|e| format!("{}: {e}", p.display()))?;
    if !md.is_file() {
        return Err(format!("{} is not a file", p.display()));
    }
    use std::io::Read;
    let mut buf = vec![0; 64 * 1024];
    let n = std::fs::File::open(&p).and_then(|mut f| f.read(&mut buf)).unwrap_or(0);
    buf.truncate(n);
    let mime = sniff(&p, &buf);
    let head = if mime.starts_with("text/") || mime.contains("json") || mime.contains("xml") { String::from_utf8_lossy(&buf).into_owned() } else { String::new() };
    Ok(json!({"path": p.to_string_lossy(), "bytes": md.len(), "mime": mime, "head": head}))
}

/// The type of a file from its first bytes and its name (no libmagic needed).
pub fn sniff(p: &Path, head: &[u8]) -> String {
    let starts = |m: &[u8]| head.starts_with(m);
    let magic = if starts(b"%PDF") {
        "application/pdf"
    } else if starts(b"\x89PNG") {
        "image/png"
    } else if starts(b"\xff\xd8\xff") {
        "image/jpeg"
    } else if starts(b"GIF8") {
        "image/gif"
    } else if starts(b"RIFF") && head.get(8..12) == Some(b"WEBP") {
        "image/webp"
    } else if starts(b"PK\x03\x04") {
        "application/zip"
    } else if starts(b"\x7fELF") {
        "application/x-executable"
    } else if starts(b"GGUF") {
        "application/x-gguf"
    } else {
        ""
    };
    if !magic.is_empty() {
        return magic.into();
    }
    let ext = p.extension().map(|e| e.to_string_lossy().to_lowercase()).unwrap_or_default();
    let by_ext = match ext.as_str() {
        "csv" => "text/csv",
        "tsv" => "text/tab-separated-values",
        "json" => "application/json",
        "md" | "markdown" => "text/markdown",
        "xml" => "application/xml",
        "html" | "htm" => "text/html",
        "svg" => "image/svg+xml",
        "log" => "text/x-log",
        "diff" | "patch" => "text/x-diff",
        _ => "",
    };
    if !by_ext.is_empty() {
        return by_ext.into();
    }
    // Text when it decodes as UTF-8 (allowing a cut character at the end) and has no NULs.
    let cut = head.len().saturating_sub(3);
    if !head.contains(&0) && (std::str::from_utf8(head).is_ok() || std::str::from_utf8(&head[..cut]).is_ok()) {
        "text/plain".into()
    } else {
        "application/octet-stream".into()
    }
}

pub fn processes() -> Value {
    let uid = unsafe_uid();
    let page = 4096u64;
    let mut v = vec![];
    if let Ok(rd) = std::fs::read_dir("/proc") {
        for e in rd.flatten() {
            let Ok(pid) = e.file_name().to_string_lossy().parse::<u32>() else { continue };
            let dir = e.path();
            let statm = std::fs::read_to_string(dir.join("statm")).unwrap_or_default();
            let rss = statm.split_whitespace().nth(1).and_then(|x| x.parse::<u64>().ok()).unwrap_or(0) * page;
            let stat = std::fs::read_to_string(dir.join("stat")).unwrap_or_default();
            let name = stat.split('(').nth(1).and_then(|s| s.rsplit_once(')')).map(|(n, _)| n.to_string()).unwrap_or_default();
            let fields: Vec<&str> = stat.rsplit_once(')').map(|(_, r)| r.split_whitespace().collect()).unwrap_or_default();
            let cpu = fields.get(11).and_then(|x| x.parse::<u64>().ok()).unwrap_or(0) + fields.get(12).and_then(|x| x.parse::<u64>().ok()).unwrap_or(0);
            let owner = std::fs::read_to_string(dir.join("status"))
                .unwrap_or_default()
                .lines()
                .find(|l| l.starts_with("Uid:"))
                .and_then(|l| l.split_whitespace().nth(1).and_then(|x| x.parse::<u32>().ok()));
            if rss > 0 {
                v.push((pid, name, rss, cpu, owner == Some(uid)));
            }
        }
    }
    v.sort_by_key(|p| std::cmp::Reverse(p.2));
    v.truncate(15);
    json!({"processes": v.into_iter().map(|(pid, name, rss, cpu, mine)| json!({"pid": pid, "name": name, "rss": rss, "cpu_ticks": cpu, "mine": mine})).collect::<Vec<_>>()})
}

fn unsafe_uid() -> u32 {
    // The owner of our own /proc entry: no libc call needed.
    std::fs::read_to_string("/proc/self/status")
        .unwrap_or_default()
        .lines()
        .find(|l| l.starts_with("Uid:"))
        .and_then(|l| l.split_whitespace().nth(1).and_then(|x| x.parse().ok()))
        .unwrap_or(u32::MAX)
}

pub fn audio_state() -> Result<Value, String> {
    let out = run("wpctl", &["get-volume", "@DEFAULT_AUDIO_SINK@"], Duration::from_secs(3))?;
    parse_wpctl(&out).ok_or_else(|| format!("unexpected wpctl output: {}", out.trim()))
}

pub fn parse_wpctl(out: &str) -> Option<Value> {
    let v: f64 = out.split_whitespace().nth(1)?.parse().ok()?;
    Some(json!({"volume": v, "muted": out.contains("[MUTED]")}))
}

fn shell_conf() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| home().join(".config"))
        .join("nexiloop/shell.conf")
}

pub fn ini_get(text: &str, section: &str, key: &str) -> Option<String> {
    let mut cur = String::new();
    for l in text.lines() {
        let t = l.trim();
        if t.starts_with('[') && t.ends_with(']') {
            cur = t[1..t.len() - 1].to_string();
        } else if cur == section {
            if let Some((k, v)) = t.split_once('=') {
                if k.trim() == key {
                    return Some(v.trim().to_string());
                }
            }
        }
    }
    None
}

pub fn ini_set(text: &str, section: &str, key: &str, value: &str) -> String {
    let mut out = vec![];
    let mut cur = String::new();
    let mut done = false;
    let mut saw = false;
    for l in text.lines() {
        let t = l.trim();
        if t.starts_with('[') && t.ends_with(']') {
            if cur == section && !done {
                out.push(format!("{key}={value}"));
                done = true;
            }
            cur = t[1..t.len() - 1].to_string();
            saw |= cur == section;
        } else if cur == section && t.split_once('=').map(|(k, _)| k.trim() == key).unwrap_or(false) {
            if !done {
                out.push(format!("{key}={value}"));
                done = true;
            }
            continue;
        }
        out.push(l.to_string());
    }
    if !done {
        if !saw {
            if out.last().map(|l: &String| !l.is_empty()).unwrap_or(false) {
                out.push(String::new());
            }
            out.push(format!("[{section}]"));
        }
        out.push(format!("{key}={value}"));
    }
    out.join("\n") + "\n"
}

const SERVICES: &str = "org.cutefish.Services";
const APPEARANCE_PATH: &str = "/org/cutefish/Services/Appearance";
const APPEARANCE: &str = "org.cutefish.Services.Appearance";

fn appearance_prop<T: TryFrom<zbus::zvariant::OwnedValue>>(bus: &zbus::blocking::Connection, name: &str) -> Option<T> {
    let r = bus
        .call_method(Some(SERVICES), APPEARANCE_PATH, Some("org.freedesktop.DBus.Properties"), "Get", &(APPEARANCE, name))
        .ok()?;
    let v: zbus::zvariant::OwnedValue = r.body().deserialize().ok()?;
    T::try_from(v).ok()
}

pub fn appearance_state(bus: Option<&zbus::blocking::Connection>) -> Value {
    let glass = std::fs::read_to_string(shell_conf())
        .ok()
        .and_then(|t| ini_get(&t, "Appearance", "GlassLevel"))
        .and_then(|v| v.parse::<f64>().ok())
        .unwrap_or(0.5);
    let dark = bus.and_then(|b| appearance_prop::<bool>(b, "isDarkMode"));
    let accent = bus.and_then(|b| appearance_prop::<i32>(b, "accentColor"));
    json!({
        "dark": dark, "accent": accent.and_then(|i| ACCENTS.get(i as usize)).copied(),
        "glass": glass, "accents": ACCENTS,
    })
}

// ---- execution ---------------------------------------------------------------------------------

pub struct Context<'a> {
    pub bus: Option<&'a zbus::blocking::Connection>,
}

/// Asks in the notch and waits for the click (or two minutes). Without the notch, the answer is no.
pub fn confirm(bus: Option<&zbus::blocking::Connection>, action: &str, detail: &str) -> bool {
    let Some(bus) = bus else { return false };
    let Ok(r) = bus.call_method(
        Some("org.nexiloop.Island"),
        "/Island",
        Some("org.nexiloop.Island"),
        "requestApproval",
        &("nL Intelligence", action, detail),
    ) else {
        return false;
    };
    let Ok(id) = r.body().deserialize::<u32>() else { return false };
    let start = Instant::now();
    while start.elapsed() < Duration::from_secs(120) {
        std::thread::sleep(Duration::from_millis(250));
        let answer = bus
            .call_method(Some("org.nexiloop.Island"), "/Island", Some("org.nexiloop.Island"), "approvalAnswer", &(id,))
            .ok()
            .and_then(|r| r.body().deserialize::<i32>().ok())
            .unwrap_or(-2);
        match answer {
            1 => return true,
            0 | -2 => return false,
            _ => {}
        }
    }
    false
}

fn bool_arg(args: &Value) -> Result<bool, String> {
    args.get("value").and_then(Value::as_bool).ok_or_else(|| "`value` must be true or false".into())
}

fn num_arg(args: &Value, lo: f64, hi: f64) -> Result<f64, String> {
    let v = args.get("value").and_then(Value::as_f64).ok_or("`value` must be a number")?;
    if !v.is_finite() {
        return Err("`value` must be a number".into());
    }
    Ok(v.clamp(lo, hi))
}

fn call_appearance(ctx: &Context, method: &str, arg: Value) -> Result<(), String> {
    let bus = ctx.bus.ok_or("no session bus")?;
    let r = match arg {
        Value::Bool(b) => bus.call_method(Some(SERVICES), APPEARANCE_PATH, Some(APPEARANCE), method, &(b,)),
        Value::Number(n) => bus.call_method(Some(SERVICES), APPEARANCE_PATH, Some(APPEARANCE), method, &(n.as_i64().unwrap_or(0) as i32,)),
        _ => return Err("bad argument".into()),
    };
    r.map(|_| ()).map_err(|e| format!("appearance service: {e}"))
}

/// Runs a capability that needs no daemon state. `canvas.save`, `memory.remember` and
/// `agent.delegate` are handled by the daemon, which knows the canvas, the memory and the harness.
pub fn execute(ctx: &Context, name: &str, args: &Value) -> Result<Outcome, String> {
    let cap = find(name).ok_or_else(|| format!("{name} is not a capability"))?;
    let data = |d: Value, s: &str| Ok(Outcome { data: d, summary: s.into(), undo: None });
    match cap.name {
        "system.diagnostics" => data(diagnostics(), "System diagnostics"),
        "storage.analyze" => data(storage(args)?, "Storage"),
        "git.status" => data(git_status(args)?, "Repository status"),
        "git.diff" => data(git_diff(args)?, "Repository diff"),
        "files.search" => data(files_search(args)?, "File search"),
        "file.inspect" => data(file_inspect(args)?, "File"),
        "process.list" => data(processes(), "Processes"),
        "audio.state" => data(audio_state()?, "Sound"),
        "appearance.state" => data(appearance_state(ctx.bus), "Appearance"),
        "audio.set_volume" => {
            let v = num_arg(args, 0.0, 1.5)?;
            let before = audio_state()?;
            run("wpctl", &["set-volume", "@DEFAULT_AUDIO_SINK@", &format!("{v:.2}")], Duration::from_secs(3))?;
            let was = before["volume"].as_f64().unwrap_or(0.0);
            Ok(Outcome {
                data: json!({"volume": v}),
                summary: format!("Volume {:.0}% → {:.0}%", was * 100.0, v * 100.0),
                undo: Some((format!("Volume back to {:.0}%", was * 100.0), json!({"capability": "audio.set_volume", "args": {"value": was}}))),
            })
        }
        "audio.set_mute" => {
            let m = bool_arg(args)?;
            let before = audio_state()?;
            run("wpctl", &["set-mute", "@DEFAULT_AUDIO_SINK@", if m { "1" } else { "0" }], Duration::from_secs(3))?;
            let was = before["muted"].as_bool().unwrap_or(false);
            Ok(Outcome {
                data: json!({"muted": m}),
                summary: if m { "Sound muted".into() } else { "Sound on".into() },
                undo: Some(("Mute as before".into(), json!({"capability": "audio.set_mute", "args": {"value": was}}))),
            })
        }
        "appearance.set_dark" => {
            let d = bool_arg(args)?;
            let was = ctx.bus.and_then(|b| appearance_prop::<bool>(b, "isDarkMode"));
            call_appearance(ctx, "setDarkMode", json!(d))?;
            Ok(Outcome {
                data: json!({"dark": d}),
                summary: if d { "Dark appearance".into() } else { "Light appearance".into() },
                undo: was.map(|w| ("Appearance as before".into(), json!({"capability": "appearance.set_dark", "args": {"value": w}}))),
            })
        }
        "appearance.set_accent" => {
            let s = arg_str(args, "value")?;
            let i = ACCENTS.iter().position(|a| *a == s).ok_or_else(|| format!("accent is one of {}", ACCENTS.join(", ")))?;
            let was = ctx.bus.and_then(|b| appearance_prop::<i32>(b, "accentColor"));
            call_appearance(ctx, "setAccentColor", json!(i))?;
            Ok(Outcome {
                data: json!({"accent": s}),
                summary: format!("Accent colour {s}"),
                undo: was.and_then(|w| ACCENTS.get(w as usize)).map(|w| {
                    (format!("Accent back to {w}"), json!({"capability": "appearance.set_accent", "args": {"value": w}}))
                }),
            })
        }
        "appearance.set_glass" => {
            let v = num_arg(args, 0.0, 1.0)?;
            let p = shell_conf();
            let text = std::fs::read_to_string(&p).unwrap_or_default();
            let was = ini_get(&text, "Appearance", "GlassLevel").and_then(|x| x.parse::<f64>().ok()).unwrap_or(0.5);
            if let Some(d) = p.parent() {
                std::fs::create_dir_all(d).map_err(|e| e.to_string())?;
            }
            let tmp = p.with_extension("conf.nl-tmp");
            std::fs::write(&tmp, ini_set(&text, "Appearance", "GlassLevel", &format!("{v:.2}"))).map_err(|e| e.to_string())?;
            std::fs::rename(&tmp, &p).map_err(|e| e.to_string())?;
            Ok(Outcome {
                data: json!({"glass": v}),
                summary: format!("Glass {:.0}%", v * 100.0),
                undo: Some((format!("Glass back to {:.0}%", was * 100.0), json!({"capability": "appearance.set_glass", "args": {"value": was}}))),
            })
        }
        "process.terminate" => {
            let pid = args.get("pid").and_then(Value::as_u64).ok_or("`pid` must be a number")?;
            if pid <= 1 || pid == std::process::id() as u64 {
                return Err("that process can't be ended".into());
            }
            let status = std::fs::read_to_string(format!("/proc/{pid}/status")).map_err(|_| format!("no process {pid}"))?;
            let owner = status.lines().find(|l| l.starts_with("Uid:")).and_then(|l| l.split_whitespace().nth(1)).and_then(|x| x.parse::<u32>().ok());
            if owner != Some(unsafe_uid()) {
                return Err(format!("process {pid} is not yours"));
            }
            let name = status.lines().find_map(|l| l.strip_prefix("Name:")).unwrap_or("").trim().to_string();
            if !confirm(ctx.bus, &format!("Quit {name}?"), &format!("nL Intelligence asks to end process {pid} ({name}). It can't be undone.")) {
                return Err("Not approved".into());
            }
            run("kill", &["-TERM", &pid.to_string()], Duration::from_secs(3))?;
            Ok(Outcome { data: json!({"pid": pid, "name": name}), summary: format!("Asked {name} to quit"), undo: None })
        }
        "files.trash" => {
            let p = path_in_home(arg_str(args, "path")?)?;
            if !p.exists() || p == home() {
                return Err(format!("{} can't be moved to the Trash", p.display()));
            }
            let name = p.file_name().map(|n| n.to_string_lossy().to_string()).unwrap_or_default();
            if !confirm(ctx.bus, &format!("Move {name} to the Trash?"), &p.to_string_lossy()) {
                return Err("Not approved".into());
            }
            let dest = trash(&p)?;
            Ok(Outcome {
                data: json!({"path": p.to_string_lossy(), "trashed": dest.to_string_lossy()}),
                summary: format!("{name} moved to the Trash"),
                undo: Some((format!("Put {name} back"), json!({"capability": "files.restore", "args": {"from": dest.to_string_lossy(), "to": p.to_string_lossy()}}))),
            })
        }
        other => Err(format!("{other} is handled by the daemon")),
    }
}

/// Moves a path into the freedesktop Trash (files/ + info/*.trashinfo) and returns where it went.
pub fn trash(p: &Path) -> Result<PathBuf, String> {
    let base = std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".local/share")).join("Trash");
    trash_into(p, &base)
}

fn trash_into(p: &Path, base: &Path) -> Result<PathBuf, String> {
    std::fs::create_dir_all(base.join("files")).map_err(|e| e.to_string())?;
    std::fs::create_dir_all(base.join("info")).map_err(|e| e.to_string())?;
    let name = p.file_name().ok_or("no file name")?.to_string_lossy().to_string();
    let mut dest_name = name.clone();
    let mut n = 1;
    while base.join("files").join(&dest_name).exists() || base.join("info").join(format!("{dest_name}.trashinfo")).exists() {
        n += 1;
        dest_name = format!("{name}.{n}");
    }
    let info = format!(
        "[Trash Info]\nPath={}\nDeletionDate={}\n",
        p.to_string_lossy().replace('%', "%25").replace(' ', "%20"),
        iso_now()
    );
    std::fs::write(base.join("info").join(format!("{dest_name}.trashinfo")), info).map_err(|e| e.to_string())?;
    let dest = base.join("files").join(&dest_name);
    std::fs::rename(p, &dest).map_err(|e| e.to_string())?;
    Ok(dest)
}

/// Undoes a trash: moves it back, if nothing took its place.
pub fn restore(from: &str, to: &str) -> Result<(), String> {
    restore_to(PathBuf::from(from), path_in_home(to)?)
}

fn restore_to(from: PathBuf, to: PathBuf) -> Result<(), String> {
    if to.exists() {
        return Err(format!("{} exists again", to.display()));
    }
    std::fs::rename(&from, &to).map_err(|e| e.to_string())?;
    if let (Some(dir), Some(name)) = (from.parent().and_then(Path::parent), from.file_name()) {
        let _ = std::fs::remove_file(dir.join("info").join(format!("{}.trashinfo", name.to_string_lossy())));
    }
    Ok(())
}

fn iso_now() -> String {
    run("date", &["+%Y-%m-%dT%H:%M:%S"], Duration::from_secs(2)).map(|s| s.trim().to_string()).unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tiers_and_paths() {
        assert_eq!(find("audio.set_volume").unwrap().tier, Tier::ReversibleWrite);
        assert_eq!(find("process.terminate").unwrap().tier, Tier::PrivilegedConfirm);
        assert!(find("shell.run").is_none(), "there is no shell capability");
        assert!(CAPABILITIES.iter().all(|c| !c.name.contains("shell") && !c.name.contains("exec")));
        let h = Path::new("/home/tester");
        assert!(path_within("/etc/passwd", h).is_err());
        assert!(path_within("~/../../etc/passwd", h).is_err());
        assert!(path_within("/home/tester/.ssh/id_ed25519", h).is_err());
        assert!(path_within("/home/testerx/a", h).is_err());
        assert!(path_within("relative/path", h).is_err());
        assert_eq!(path_within("~/Documents/a.csv", h).unwrap(), PathBuf::from("/home/tester/Documents/a.csv"));
    }

    #[test]
    fn sniffs_types() {
        assert_eq!(sniff(Path::new("a.bin"), b"%PDF-1.7"), "application/pdf");
        assert_eq!(sniff(Path::new("a"), b"\x89PNG\r\n"), "image/png");
        assert_eq!(sniff(Path::new("s.csv"), b"a,b\n1,2"), "text/csv");
        assert_eq!(sniff(Path::new("notes"), "héllo".as_bytes()), "text/plain");
        assert_eq!(sniff(Path::new("blob"), b"\x00\x01\x02"), "application/octet-stream");
    }

    #[test]
    fn ini_and_wpctl() {
        let t = "[Appearance]\nMaterial=glass\nGlassLevel=0.40\n\n[Dock]\nSize=48\n";
        assert_eq!(ini_get(t, "Appearance", "GlassLevel").as_deref(), Some("0.40"));
        let u = ini_set(t, "Appearance", "GlassLevel", "0.70");
        assert_eq!(ini_get(&u, "Appearance", "GlassLevel").as_deref(), Some("0.70"));
        assert_eq!(ini_get(&u, "Dock", "Size").as_deref(), Some("48"));
        assert_eq!(u.matches("GlassLevel").count(), 1);
        let n = ini_set("", "Appearance", "GlassLevel", "0.5");
        assert_eq!(ini_get(&n, "Appearance", "GlassLevel").as_deref(), Some("0.5"));
        assert_eq!(parse_wpctl("Volume: 0.40 [MUTED]\n").unwrap(), json!({"volume": 0.4, "muted": true}));
        assert!(parse_wpctl("garbage").is_none());
    }

    #[test]
    fn writes_refuse_bad_arguments_and_confirm_fails_closed() {
        let ctx = Context { bus: None };
        assert!(execute(&ctx, "audio.set_volume", &json!({"value": "loud"})).is_err());
        assert!(execute(&ctx, "appearance.set_accent", &json!({"value": "chartreuse"})).is_err());
        assert!(execute(&ctx, "process.terminate", &json!({"pid": 1})).is_err());
        // Without the notch nobody can approve, so a privileged action never runs.
        assert!(!confirm(None, "x", "y"));
        let child = std::process::Command::new("sleep").arg("30").spawn().unwrap();
        let r = execute(&ctx, "process.terminate", &json!({"pid": child.id()}));
        assert_eq!(r.unwrap_err(), "Not approved");
        let mut child = child;
        let _ = child.kill();
        let _ = child.wait();
    }

    #[test]
    fn trash_and_restore() {
        let dir = std::env::temp_dir().join(format!("nl-trash-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(dir.join("home")).unwrap();
        let f = dir.join("home/note.txt");
        std::fs::write(&f, "x").unwrap();
        let dest = trash_into(&f, &dir.join("home/.local/share/Trash")).unwrap();
        assert!(!f.exists() && dest.exists());
        assert!(dir.join("home/.local/share/Trash/info/note.txt.trashinfo").exists());
        restore_to(dest.clone(), f.clone()).unwrap();
        assert!(f.exists() && !dest.exists());
        assert!(!dir.join("home/.local/share/Trash/info/note.txt.trashinfo").exists());
        let _ = std::fs::remove_dir_all(&dir);
    }
}
