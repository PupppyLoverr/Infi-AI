//! Shared by `nexiloop-macapps` and `nexiloop-winapps` (spec §6.17).
//!
//! Every `.dmg`/`.app`/`.exe`/`.msi` ends in exactly one of three outcomes:
//! it runs on a compatibility backend, an official Linux build is offered from
//! the catalogue, or it is installed with a clear reason it cannot run and a
//! report link. The outcome is recorded so Settings (Mac Apps / Windows Apps)
//! can list it.

use serde::{Deserialize, Serialize};
use std::fs;
use std::io;
use std::path::{Path, PathBuf};
use std::process::Command;

pub const REPORT_URL: &str = "https://github.com/PupppyLoverr/Infi-AI/issues/new?labels=compat";

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(tag = "outcome", rename_all = "kebab-case")]
pub enum Outcome {
    /// Runs on the named backend.
    Runs { backend: String },
    /// An official Linux build exists; `how` is what to install (APT package, Flatpak id or URL).
    LinuxBuild { name: String, how: String },
    /// Installed, but cannot run here; `reason` says why in plain words.
    Unsupported { reason: String, report: String },
}

impl Outcome {
    pub fn unsupported(reason: impl Into<String>) -> Self {
        Outcome::Unsupported { reason: reason.into(), report: REPORT_URL.to_string() }
    }
    pub fn summary(&self) -> String {
        match self {
            // nexiloop: the layer underneath (Wine, Reef) is not named to the user.
            Outcome::Runs { .. } => "ready to open".to_string(),
            Outcome::LinuxBuild { name, how } => format!("official Linux build: {name} ({how})"),
            Outcome::Unsupported { reason, .. } => format!("installed, cannot run: {reason}"),
        }
    }
}

/// One catalogue row: keyed by bundle ID (Mac) or product name (Windows).
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CatalogueEntry {
    pub key: String,
    pub name: String,
    /// Official Linux build, when there is one.
    #[serde(default)]
    pub linux: Option<String>,
    /// Known status on our backends: "runs", "issues", "broken".
    #[serde(default)]
    pub status: Option<String>,
    #[serde(default)]
    pub notes: Option<String>,
}

pub fn load_catalogue(paths: &[PathBuf]) -> Vec<CatalogueEntry> {
    let mut all = Vec::new();
    for path in paths {
        if let Ok(text) = fs::read_to_string(path) {
            match serde_json::from_str::<Vec<CatalogueEntry>>(&text) {
                Ok(mut rows) => all.append(&mut rows),
                Err(error) => eprintln!("{}: {error}", path.display()),
            }
        }
    }
    all
}

/// The catalogue row for `key`. A download is usually named "<product>-<arch>-<version>", so when the whole
/// key has no row, trailing "-" parts are dropped one at a time ("vscodeusersetup-x64-1-95-3" finds
/// "vscodeusersetup").
pub fn lookup<'a>(catalogue: &'a [CatalogueEntry], key: &str) -> Option<&'a CatalogueEntry> {
    let mut key = key.to_ascii_lowercase();
    loop {
        if let Some(row) = catalogue.iter().find(|row| row.key.to_ascii_lowercase() == key) {
            return Some(row);
        }
        match key.rfind('-') {
            Some(i) if i > 0 => key.truncate(i),
            _ => return None,
        }
    }
}

pub fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"))
}

pub fn data_home() -> PathBuf {
    std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".local/share"))
}

/// The record Settings reads: `~/.local/share/nexiloop/<layer>/installed.json`.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Installed {
    pub id: String,
    pub name: String,
    pub path: String,
    #[serde(default)]
    pub icon: Option<String>,
    #[serde(default)]
    pub version: Option<String>,
    pub outcome: Outcome,
    #[serde(default)]
    pub detail: serde_json::Value,
}

pub fn registry_path(layer: &str) -> PathBuf {
    data_home().join("nexiloop").join(layer).join("installed.json")
}

pub fn load_registry(layer: &str) -> Vec<Installed> {
    fs::read_to_string(registry_path(layer))
        .ok()
        .and_then(|text| serde_json::from_str(&text).ok())
        .unwrap_or_default()
}

pub fn record(layer: &str, entry: Installed) -> io::Result<()> {
    let mut all = load_registry(layer);
    all.retain(|other| other.id != entry.id);
    all.push(entry);
    all.sort_by(|a, b| a.name.to_lowercase().cmp(&b.name.to_lowercase()));
    let path = registry_path(layer);
    fs::create_dir_all(path.parent().unwrap())?;
    let tmp = path.with_extension("json.tmp");
    fs::write(&tmp, serde_json::to_vec_pretty(&all)?)?;
    fs::rename(tmp, path)
}

pub fn forget(layer: &str, id: &str) -> io::Result<bool> {
    let mut all = load_registry(layer);
    let before = all.len();
    all.retain(|other| other.id != id);
    if all.len() == before {
        return Ok(false);
    }
    let path = registry_path(layer);
    fs::write(&path, serde_json::to_vec_pretty(&all)?)?;
    Ok(true)
}

/// A file-name-safe id: lowercase letters, digits and dashes.
pub fn slug(text: &str) -> String {
    let mut out = String::new();
    for c in text.chars() {
        if c.is_ascii_alphanumeric() {
            out.push(c.to_ascii_lowercase());
        } else if !out.ends_with('-') && !out.is_empty() {
            out.push('-');
        }
    }
    while out.ends_with('-') {
        out.pop();
    }
    if out.is_empty() { "app".into() } else { out }
}

/// Escapes a value for a desktop entry `Exec` argument.
pub fn exec_quote(arg: &str) -> String {
    if arg.chars().all(|c| c.is_ascii_alphanumeric() || "-_./:+=@".contains(c)) {
        return arg.to_string();
    }
    let mut out = String::from("\"");
    for c in arg.chars() {
        if matches!(c, '"' | '`' | '$' | '\\') {
            out.push('\\');
        }
        out.push(c);
    }
    out.push('"');
    out
}

pub struct DesktopEntry<'a> {
    pub id: &'a str,
    pub name: &'a str,
    pub comment: &'a str,
    pub exec: String,
    pub icon: Option<&'a str>,
    pub categories: &'a str,
    pub extra: Vec<(String, String)>,
}

/// Writes `~/.local/share/applications/<id>.desktop`, which Launchpad and the Dock pick up.
pub fn write_desktop_entry(entry: &DesktopEntry) -> io::Result<PathBuf> {
    let dir = data_home().join("applications");
    fs::create_dir_all(&dir)?;
    let path = dir.join(format!("{}.desktop", entry.id));
    let mut text = String::from("[Desktop Entry]\nType=Application\n");
    text += &format!("Name={}\nComment={}\nExec={}\n", entry.name, entry.comment, entry.exec);
    if let Some(icon) = entry.icon {
        text += &format!("Icon={icon}\n");
    }
    text += &format!("Categories={}\nTerminal=false\n", entry.categories);
    for (key, value) in &entry.extra {
        text += &format!("{key}={value}\n");
    }
    fs::write(&path, text)?;
    Ok(path)
}

/// A desktop notification through org.freedesktop.Notifications (Cutefish's notification module).
pub fn notify(summary: &str, body: &str, icon: &str) {
    let ok = Command::new("notify-send")
        .args(["-a", "nexiloop", "-i", icon, summary, body])
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    if !ok {
        let _ = Command::new("gdbus")
            .args([
                "call", "--session", "--dest", "org.freedesktop.Notifications",
                "--object-path", "/org/freedesktop/Notifications",
                "--method", "org.freedesktop.Notifications.Notify",
                "nexiloop", "0", icon, summary, body, "[]", "{}", "8000",
            ])
            .output();
    }
}

pub fn which(program: &str) -> Option<PathBuf> {
    if program.contains('/') {
        let p = Path::new(program);
        return p.exists().then(|| p.to_path_buf());
    }
    std::env::var_os("PATH").and_then(|paths| {
        std::env::split_paths(&paths).map(|dir| dir.join(program)).find(|p| p.is_file())
    })
}

pub fn copy_dir(from: &Path, to: &Path) -> io::Result<()> {
    let status = Command::new("cp").arg("-a").arg(from).arg(to).status()?;
    if status.success() { Ok(()) } else { Err(io::Error::other(format!("cp -a {} failed", from.display()))) }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn slugs_are_file_name_safe() {
        assert_eq!(slug("Notepad++ 8.6 (x64)"), "notepad-8-6-x64");
        assert_eq!(slug("  "), "app");
    }

    #[test]
    fn exec_arguments_are_quoted() {
        assert_eq!(exec_quote("/a/b.exe"), "/a/b.exe");
        assert_eq!(exec_quote("/a b/$x.exe"), "\"/a b/\\$x.exe\"");
    }

    #[test]
    fn outcomes_serialise_with_a_tag() {
        let o = Outcome::Runs { backend: "wine".into() };
        assert_eq!(serde_json::to_string(&o).unwrap(), r#"{"outcome":"runs","backend":"wine"}"#);
        let u = Outcome::unsupported("arm64 only");
        assert!(u.summary().contains("arm64 only"));
    }

    #[test]
    fn catalogue_lookup_ignores_case() {
        let rows = vec![CatalogueEntry { key: "org.videolan.vlc".into(), name: "VLC".into(), linux: Some("apt:vlc".into()), status: None, notes: None }];
        assert!(lookup(&rows, "org.VideoLAN.vlc").is_some());
    }

    #[test]
    fn lookup_drops_version_and_architecture_parts() {
        let rows: Vec<CatalogueEntry> =
            serde_json::from_str(r#"[{"key":"vscodeusersetup","name":"Visual Studio Code"},{"key":"com.microsoft.VSCode","name":"VS Code"}]"#).unwrap();
        assert_eq!(lookup(&rows, &slug("VSCodeUserSetup-x64-1.95.3")).unwrap().name, "Visual Studio Code");
        assert_eq!(lookup(&rows, "COM.MICROSOFT.VSCODE").unwrap().name, "VS Code");
        assert!(lookup(&rows, "vscode").is_none());
        assert!(lookup(&rows, "putty-64bit").is_none());
    }
}
