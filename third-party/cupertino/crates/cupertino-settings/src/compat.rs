//! nexiloop panes: Mac Apps, Windows Apps (the compatibility lists that `nexiloop-macapps` and
//! `nexiloop-winapps` record in `~/.local/share/nexiloop/<layer>/installed.json`) and Default Apps.

use std::path::{Path, PathBuf};

use crate::controls::Control;
use crate::live::Live;
use crate::panes::{row, Backend, ControlId, Row, Section};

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

fn config_home() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".config"))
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

fn defaults_path() -> PathBuf {
    config_home().join("nexiloop").join("default-apps.conf")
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

pub fn default_terminal() -> usize {
    let text = std::fs::read_to_string(defaults_path()).unwrap_or_default();
    conf_value(&text, "terminal")
        .and_then(|id| TERMINALS.iter().position(|(t, _)| *t == id))
        .unwrap_or(0)
}

/// Store the terminal choice; `Err` with words when the file cannot be written.
pub fn set_default_terminal(index: usize) -> Result<(), String> {
    let (id, _) = TERMINALS.get(index).ok_or("No such terminal")?;
    let path = defaults_path();
    let text = std::fs::read_to_string(&path).unwrap_or_default();
    if let Some(dir) = path.parent() {
        std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
    }
    std::fs::write(&path, with_conf_value(&text, "terminal", id)).map_err(|e| e.to_string())
}

fn installed_desktop(id: &str) -> bool {
    let mut dirs = vec![data_home()];
    let sys = std::env::var("XDG_DATA_DIRS").unwrap_or_else(|_| "/usr/local/share:/usr/share".into());
    dirs.extend(sys.split(':').map(PathBuf::from));
    dirs.iter().any(|d| Path::new(d).join("applications").join(id).is_file())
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
    let choices: Vec<String> = TERMINALS
        .iter()
        .map(|(id, name)| {
            if installed_desktop(id) { (*name).to_string() } else { format!("{name} (not installed)") }
        })
        .collect();
    out.push(section(
        "Terminal",
        vec![row(
            ControlId::More(crate::pane_more::More::DefaultTerminal),
            "Default terminal",
            Control::Popup { choices, selected: default_terminal() },
            Backend::Service("default-apps.conf"),
        )],
        Some("Opened by Super+T and Ctrl+Alt+T (Control+Option+T), the Dock’s terminal and agents (nexiloop-open-terminal)."),
    ));
    out
}
