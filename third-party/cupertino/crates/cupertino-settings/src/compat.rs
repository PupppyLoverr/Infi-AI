//! nexiloop panes: Mac Apps, Windows Apps (the compatibility lists that `nexiloop-macapps` and
//! `nexiloop-winapps` record in `~/.local/share/nexiloop/<layer>/installed.json`) and Default Apps.

use std::ffi::OsStr;
use std::fs::{self, File, OpenOptions};
use std::io::{self, Read, Write};
use std::os::unix::fs::{MetadataExt, OpenOptionsExt};
use std::path::{Path, PathBuf};
use std::time::Duration;

use cupertino_apps::entry::{listed_application, parse_handler, Locale, Visibility};

use crate::controls::Control;
use crate::live::Live;
use crate::panes::{row, Backend, ControlId, Row, Section};

const TERMINAL_FILE_LIMIT: u64 = 64 * 1024;

/// The terminals Default Apps offers: desktop id and the name shown (spec D5).
pub const TERMINALS: [(&str, &str); 2] = [
    ("nexiloop-terminal.desktop", "nexiloop Terminal"),
    ("cutefish-terminal.desktop", "Terminal (Basic)"),
];

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"))
}

fn data_home() -> PathBuf {
    std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".local/share"))
}

/// The shared terminal preference is rooted only in an absolute XDG config
/// directory (or the user's home); a relative override must not use the cwd.
pub fn terminal_config_dir(xdg: Option<&OsStr>, home: Option<&OsStr>) -> Option<PathBuf> {
    xdg.map(PathBuf::from)
        .filter(|path| path.is_absolute())
        .or_else(|| home.map(PathBuf::from).filter(|path| path.is_absolute()).map(|p| p.join(".config")))
}

/// One installed app of a layer: its name and the outcome in words.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct InstalledApp {
    pub name: String,
    pub status: String,
}

/// Words for one `outcome` object as compat-core writes it (`{"outcome":"runs","backend":"reef"}` …).
pub fn outcome_text(outcome: &serde_json::Value) -> String {
    let field = |k: &str| outcome.get(k).and_then(|v| v.as_str()).unwrap_or("").to_string();
    match outcome.get("outcome").and_then(|v| v.as_str()) {
        // nexiloop: the layer underneath is not named to the user.
        Some("runs") => "Ready to open".into(),
        Some("linux-build") => format!("Linux build: {}", field("name")),
        Some("unsupported") => format!("Can’t run: {}", field("reason")),
        _ => "Unknown".into(),
    }
}

/// The apps recorded in `installed.json` text.
pub fn parse_registry(text: &str) -> Vec<InstalledApp> {
    let Ok(serde_json::Value::Array(rows)) = serde_json::from_str::<serde_json::Value>(text) else {
        return Vec::new();
    };
    rows.iter()
        .map(|r| InstalledApp {
            name: r.get("name").and_then(|v| v.as_str()).unwrap_or("?").to_string(),
            status: r.get("outcome").map(outcome_text).unwrap_or_else(|| "Unknown".into()),
        })
        .collect()
}

pub fn installed(layer: &str) -> Vec<InstalledApp> {
    let path = data_home().join("nexiloop").join(layer).join("installed.json");
    std::fs::read_to_string(path).map(|t| parse_registry(&t)).unwrap_or_default()
}

fn on_path(program: &str) -> bool {
    std::env::var_os("PATH")
        .map(|p| std::env::split_paths(&p).any(|d| d.join(program).is_file()))
        .unwrap_or(false)
}

fn text_row(label: &str, value: impl Into<String>, backend: &'static str) -> Row {
    row(ControlId::Reading, label, Control::Text { value: value.into() }, Backend::Service(backend))
}

fn section(header: &str, rows: Vec<Row>, footer: Option<&str>) -> Section {
    Section { header: Some(header.into()), rows, footer: footer.map(str::to_owned) }
}

fn yes(b: bool) -> &'static str {
    if b { "Installed" } else { "Not installed" }
}

fn app_rows(layer: &str, backend: &'static str, empty: &str) -> Vec<Row> {
    let apps = installed(layer);
    if apps.is_empty() {
        return vec![text_row(empty, "", backend)];
    }
    apps.iter().map(|a| text_row(&a.name, a.status.clone(), backend)).collect()
}

pub fn mac_sections() -> Vec<Section> {
    vec![
        section(
            "Mac App Support",
            vec![text_row(
                "Mac app runtime",
                yes(on_path("reef") || on_path("darling")),
                "nexiloop-macapps backends",
            )],
            Some("Open a .dmg, .app or .pkg to install it. Each app runs here, gets its official Linux build, or is kept with the reason it can’t run."),
        ),
        section("Installed Mac Apps", app_rows("macapps", "macapps/installed.json", "No Mac apps installed"), None),
    ]
}

pub fn windows_sections() -> Vec<Section> {
    vec![
        section(
            "Windows App Support",
            vec![
                text_row("Windows app runtime", yes(on_path("wine")), "nexiloop-winapps"),
                text_row("Game runtime", yes(on_path("umu-run")), "nexiloop-winapps"),
                text_row("Extra components", yes(on_path("winetricks")), "nexiloop-winapps"),
            ],
            Some("Open a .exe or .msi to install it. Every Windows app is kept in its own sandbox."),
        ),
        section(
            "Installed Windows Apps",
            app_rows("winapps", "winapps/installed.json", "No Windows apps installed"),
            None,
        ),
    ]
}

fn config_home() -> Option<PathBuf> {
    terminal_config_dir(
        std::env::var_os("XDG_CONFIG_HOME").as_deref(),
        std::env::var_os("HOME").as_deref(),
    )
}

/// The `key=` value of `default-apps.conf` text.
pub fn conf_value(text: &str, key: &str) -> Option<String> {
    text.lines()
        .filter_map(|l| l.split_once('='))
        .find(|(k, _)| k.trim() == key)
        .map(|(_, v)| v.trim().to_string())
}

/// `text` with `key=value` set (added at the end when it is not there).
pub fn with_conf_value(text: &str, key: &str, value: &str) -> String {
    let mut found = false;
    let mut out: Vec<String> = text
        .lines()
        .map(|l| match l.split_once('=') {
            Some((k, _)) if k.trim() == key => {
                found = true;
                format!("{key}={value}")
            }
            _ => l.to_string(),
        })
        .collect();
    if !found {
        out.push(format!("{key}={value}"));
    }
    out.join("\n") + "\n"
}

fn terminal_list_id(line: &str) -> &str {
    let line = line.trim_ascii();
    let line = line.strip_prefix(['+', '-']).unwrap_or(line);
    line.split_once(':').map_or(line, |(id, _)| id)
}

fn terminal_index(id: &str) -> Option<usize> {
    let id = id.trim_ascii();
    let stem = id.strip_suffix(".desktop").unwrap_or(id);
    TERMINALS.iter().position(|(known, _)| known.strip_suffix(".desktop") == Some(stem))
}

/// Resolve the first usable terminal that this pane supports. The boolean
/// passed to the check distinguishes canonical entries from legacy fallbacks.
pub fn choose_terminal(
    list: &str,
    legacy: &str,
    mut installed: impl FnMut(&str, bool) -> bool,
) -> Option<usize> {
    let listed = list.lines()
        .map(str::trim_ascii)
        .filter(|line| !line.is_empty() && !line.starts_with(['#', '-']))
        .filter_map(|line| terminal_index(terminal_list_id(line)));
    let legacy = legacy.lines().filter_map(|line| line.split_once('='))
        .find(|(key, _)| key.trim_ascii() == "terminal")
        .and_then(|(_, id)| terminal_index(id));
    listed.map(|i| (i, true))
        .chain(legacy.into_iter().map(|i| (i, false)))
        .chain((0..TERMINALS.len()).map(|i| (i, false)))
        .find_map(|(i, listed)| installed(TERMINALS[i].0, listed).then_some(i))
}

fn terminal_application_dirs() -> Vec<PathBuf> {
    let user = std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .filter(|dir| dir.is_absolute())
        .or_else(|| {
            std::env::var_os("HOME").map(PathBuf::from).filter(|dir| dir.is_absolute())
                .map(|dir| dir.join(".local/share"))
        });
    let mut system: Vec<PathBuf> = std::env::var_os("XDG_DATA_DIRS").as_ref()
        .map(|dirs| std::env::split_paths(dirs).filter(|dir| dir.is_absolute()).collect())
        .unwrap_or_default();
    if system.is_empty() {
        system = ["/usr/local/share", "/usr/share"].into_iter().map(PathBuf::from).collect();
    }
    user.into_iter().chain(system).map(|p| p.join("applications")).collect()
}

fn read_terminal_file(path: &Path) -> io::Result<Vec<u8>> {
    let file = OpenOptions::new().read(true).custom_flags(libc::O_NONBLOCK).open(path)?;
    let meta = file.metadata()?;
    if !meta.is_file() || meta.len() > TERMINAL_FILE_LIMIT {
        return Err(io::Error::new(io::ErrorKind::InvalidData, "Not a small regular terminal settings file"));
    }
    let mut bytes = Vec::new();
    file.take(TERMINAL_FILE_LIMIT + 1).read_to_end(&mut bytes)?;
    if bytes.len() as u64 > TERMINAL_FILE_LIMIT {
        return Err(io::Error::new(io::ErrorKind::InvalidData, "Terminal settings file is too large"));
    }
    Ok(bytes)
}

fn installed_terminal(dirs: &[PathBuf], id: &str, canonical: bool) -> bool {
    let Some(path) = dirs.iter().map(|dir| dir.join(id)).find(|path| path.is_file()) else {
        return false;
    };
    // A higher-priority hidden entry masks lower-priority copies of this ID.
    let locale = Locale::from_env();
    let vis = Visibility::from_env();
    read_terminal_file(&path)
        .ok()
        .and_then(|bytes| parse_handler(id, &String::from_utf8_lossy(&bytes), &locale, &vis).ok())
        .is_some_and(|handler| {
            let entry = handler.entry;
            listed_application(&entry, &vis).is_ok()
                && ((!canonical && entry.categories.is_empty())
                    || entry.categories.iter().any(|item| item == "TerminalEmulator"))
        })
}

pub fn default_terminal() -> usize {
    let (list, legacy) = config_home().map(|dir| {
        let list = read_terminal_file(&dir.join("xdg-terminals.list")).unwrap_or_default();
        let legacy = read_terminal_file(&dir.join("nexiloop/default-apps.conf")).unwrap_or_default();
        (list, legacy)
    }).unwrap_or_default();
    let dirs = terminal_application_dirs();
    choose_terminal(&String::from_utf8_lossy(&list), &String::from_utf8_lossy(&legacy), |id, canonical| {
        installed_terminal(&dirs, id, canonical)
    }).unwrap_or(0)
}

/// Same exclusive sentinel as Cutefish: <list>.lock, with PID, program name,
/// and hostname. Hold it for the entire read/modify/replace operation.
struct TerminalListLock {
    path: PathBuf,
    file: File,
}

impl TerminalListLock {
    fn acquire(list: &Path) -> io::Result<Self> {
        let mut path = list.as_os_str().to_owned();
        path.push(".lock");
        let path = PathBuf::from(path);
        for attempt in 0..2 {
            match OpenOptions::new().write(true).create_new(true).open(&path) {
                Ok(file) => {
                    let mut lock = Self { path, file };
                    let host = fs::read_to_string("/proc/sys/kernel/hostname").unwrap_or_default();
                    writeln!(lock.file, "{}\ncupertino-settings\n{}", std::process::id(), host.trim())?;
                    return Ok(lock);
                }
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists && attempt == 0 => {
                    if !stale_terminal_lock(&path)? {
                        return Err(e);
                    }
                }
                Err(e) => return Err(e),
            }
        }
        unreachable!("a second exclusive create either acquires the lock or returns its error")
    }
}

fn same_file(a: &fs::Metadata, b: &fs::Metadata) -> bool {
    a.dev() == b.dev() && a.ino() == b.ino()
}

fn stale_terminal_lock(path: &Path) -> io::Result<bool> {
    let meta = match fs::symlink_metadata(path) {
        Ok(meta) if meta.is_file() => meta,
        Ok(_) => return Ok(false),
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(true),
        Err(e) => return Err(e),
    };
    let expired = meta.modified().ok().and_then(|time| time.elapsed().ok())
        .is_some_and(|age| age > Duration::from_secs(30));
    let dead = read_terminal_file(path).ok().and_then(|data| {
        std::str::from_utf8(&data).ok()?.lines().next()?.parse::<libc::pid_t>().ok()
    }).filter(|pid| *pid > 0).is_some_and(|pid| {
        // Signal zero checks whether the process still exists without signaling it.
        unsafe { libc::kill(pid, 0) != 0 && io::Error::last_os_error().raw_os_error() == Some(libc::ESRCH) }
    });
    if !(expired || dead) {
        return Ok(false);
    }
    match fs::symlink_metadata(path) {
        Ok(latest) if same_file(&meta, &latest) => fs::remove_file(path).map(|()| true),
        Ok(_) => Ok(false),
        Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(true),
        Err(e) => Err(e),
    }
}

impl Drop for TerminalListLock {
    fn drop(&mut self) {
        if let (Ok(ours), Ok(current)) = (self.file.metadata(), fs::symlink_metadata(&self.path)) {
            if same_file(&ours, &current) {
                let _ = fs::remove_file(&self.path);
            }
        }
    }
}

/// Store a supported choice at the front and deduplicate just that desktop ID.
/// Byte-preserve comments, blanks and all unrelated entries, even if malformed.
pub fn write_terminal_preference(path: &Path, index: usize) -> io::Result<()> {
    let (id, _) = TERMINALS.get(index).ok_or_else(|| {
        io::Error::new(io::ErrorKind::InvalidInput, "No such terminal")
    })?;
    if let Some(dir) = path.parent().filter(|dir| !dir.as_os_str().is_empty()) {
        fs::create_dir_all(dir)?;
    }
    let _lock = TerminalListLock::acquire(path)?;
    let previous = match read_terminal_file(path) {
        Ok(data) => data,
        Err(e) if e.kind() == io::ErrorKind::NotFound
            && fs::symlink_metadata(path).is_err_and(|err| err.kind() == io::ErrorKind::NotFound) => Vec::new(),
        Err(e) => return Err(e),
    };
    let mut output = Vec::with_capacity(previous.len() + id.len() + 1);
    output.extend_from_slice(id.as_bytes());
    output.push(b'\n');
    for line in previous.split_inclusive(|b| *b == b'\n') {
        let same = std::str::from_utf8(line).ok().is_some_and(|line| {
            !line.trim_ascii().starts_with('#') && terminal_index(terminal_list_id(line)) == Some(index)
        });
        if !same {
            output.extend_from_slice(line);
        }
    }
    if output.len() as u64 > TERMINAL_FILE_LIMIT {
        return Err(io::Error::new(io::ErrorKind::InvalidData, "Terminal settings file would be too large"));
    }
    if output != previous {
        cupertino_defaults::atomic::write_atomic(path, &output)?;
    }
    Ok(())
}

/// Store the selection in the shared preference without changing legacy settings.
pub fn set_default_terminal(index: usize) -> Result<(), String> {
    let (id, name) = TERMINALS.get(index).ok_or("No such terminal")?;
    if !installed_terminal(&terminal_application_dirs(), id, true) {
        return Err(format!("{name} is not installed or cannot be opened"));
    }
    let dir = config_home().ok_or("Can’t locate your configuration directory")?;
    write_terminal_preference(&dir.join("xdg-terminals.list"), index).map_err(|e| {
        if e.kind() == io::ErrorKind::AlreadyExists {
            "Another settings app is updating the terminal preference. Try again.".into()
        } else {
            format!("Could not save the terminal preference: {e}")
        }
    })
}

pub fn default_apps_sections(live: &Live) -> Vec<Section> {
    let mut out: Vec<Section> = crate::pane_extras::browser_section(live)
        .into_iter()
        .collect();
    if out.is_empty() {
        out.push(section(
            "Default Browser",
            vec![text_row("Default web browser", "No browser installed", "mimeapps.list")],
            None,
        ));
    }
    let dirs = terminal_application_dirs();
    let choices: Vec<String> = TERMINALS
        .iter()
        .map(|(id, name)| {
            if installed_terminal(&dirs, id, true) { (*name).to_string() } else { format!("{name} (not installed)") }
        })
        .collect();
    out.push(section(
        "Terminal",
        vec![row(
            ControlId::More(crate::pane_more::More::DefaultTerminal),
            "Default terminal",
            Control::Popup { choices, selected: default_terminal() },
            Backend::Service("xdg-terminals.list"),
        )],
        Some("Opened by Super+T and Ctrl+Alt+T (Control+Option+T), the Dock’s terminal and agents (nexiloop-open-terminal)."),
    ));
    out
}
