//! Bridge between Cupertino Settings and Cutefish's INI config.
//!
//! Cutefish reads `~/.config/cutefish/services.conf` and `shell.conf`.
//! Keys are `Group/Name`, written as:
//!
//! ```ini
//! [Appearance]
//! Material=glass
//! ```

use std::collections::BTreeMap;
use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Store {
    pub path: PathBuf,
    values: BTreeMap<(String, String), String>,
}

impl Store {
    pub fn open(path: impl Into<PathBuf>) -> io::Result<Self> {
        let path = path.into();
        let text = match fs::read_to_string(&path) {
            Ok(text) => text,
            Err(error) if error.kind() == io::ErrorKind::NotFound => String::new(),
            Err(error) => return Err(error),
        };
        Ok(Self { path, values: parse(&text) })
    }

    pub fn get(&self, group: &str, key: &str) -> Option<&str> {
        self.values.get(&(group.to_string(), key.to_string())).map(String::as_str)
    }

    pub fn set(&mut self, group: &str, key: &str, value: impl Into<String>) {
        self.values.insert((group.to_string(), key.to_string()), value.into());
    }

    pub fn keys(&self) -> impl Iterator<Item = (&str, &str, &str)> {
        self.values.iter().map(|((group, key), value)| (group.as_str(), key.as_str(), value.as_str()))
    }

    pub fn save(&self) -> io::Result<()> {
        if let Some(parent) = self.path.parent() {
            fs::create_dir_all(parent)?;
        }
        let mut file = fs::File::create(&self.path)?;
        file.write_all(self.to_ini().as_bytes())?;
        Ok(())
    }

    pub fn to_ini(&self) -> String {
        let mut groups: BTreeMap<&str, Vec<(&str, &str)>> = BTreeMap::new();
        for ((group, key), value) in &self.values {
            groups.entry(group.as_str()).or_default().push((key.as_str(), value.as_str()));
        }
        let mut out = String::new();
        for (group, pairs) in groups {
            out.push('[');
            out.push_str(group);
            out.push_str("]\n");
            for (key, value) in pairs {
                out.push_str(key);
                out.push('=');
                out.push_str(&escape(value));
                out.push('\n');
            }
            out.push('\n');
        }
        out
    }
}

fn escape(value: &str) -> String {
    value.replace('\\', "\\\\").replace('\n', "\\n")
}

fn unescape(value: &str) -> String {
    let mut out = String::new();
    let mut chars = value.chars().peekable();
    while let Some(ch) = chars.next() {
        if ch == '\\' {
            match chars.next() {
                Some('n') => out.push('\n'),
                Some('\\') => out.push('\\'),
                Some(other) => {
                    out.push('\\');
                    out.push(other);
                }
                None => out.push('\\'),
            }
        } else {
            out.push(ch);
        }
    }
    out
}

pub fn parse(text: &str) -> BTreeMap<(String, String), String> {
    let mut values = BTreeMap::new();
    let mut group = "General".to_string();
    for raw in text.lines() {
        let line = raw.trim();
        if line.is_empty() || line.starts_with('#') || line.starts_with(';') {
            continue;
        }
        if line.starts_with('[') && line.ends_with(']') {
            group = line[1..line.len() - 1].trim().to_string();
            continue;
        }
        let Some((key, value)) = line.split_once('=') else { continue };
        values.insert((group.clone(), key.trim().to_string()), unescape(value.trim()));
    }
    values
}

/// One key per settings pane. The bridge test writes and reads each of them.
pub fn pane_keys() -> &'static [(&'static str, &'static str, &'static str, &'static str)] {
    &[
        ("Appearance", "Material", "services.conf", "glass"),
        ("Appearance", "Rim", "services.conf", "1.4"),
        ("Appearance", "Vibrancy", "services.conf", "0.5"),
        ("Appearance", "Font", "services.conf", "Inter"),
        ("Appearance", "Wallpaper", "services.conf", "/usr/share/backgrounds/nexiloop/sea-sunset.png"),
        ("Dock", "IconSize", "shell.conf", "54"),
        ("Dock", "Direction", "shell.conf", "0"),
        ("Dock", "MagnifiedIconSize", "shell.conf", "0"),
        ("ControlCenter", "Material", "services.conf", "glass"),
        ("MenuBar", "Compact", "shell.conf", "false"),
        ("Displays", "Scale", "services.conf", "1"),
        ("WiFi", "Enabled", "services.conf", "true"),
        ("Bluetooth", "Enabled", "services.conf", "true"),
        ("Sound", "Volume", "services.conf", "0.5"),
        ("Battery", "LowPower", "services.conf", "false"),
        ("Accessibility", "ReduceMotion", "services.conf", "false"),
        ("LockScreen", "Layout", "services.conf", "classic"),
        ("Notifications", "Banners", "services.conf", "true"),
        ("Focus", "Enabled", "services.conf", "false"),
        ("Keyboard", "Repeat", "services.conf", "true"),
        ("General", "Hostname", "services.conf", "nexiloop"),
        ("MacApps", "Backend", "services.conf", "darling"),
        ("WindowsApps", "Backend", "services.conf", "wine"),
        ("DefaultApps", "Terminal", "services.conf", "nexiloop-terminal"),
    ]
}

pub fn config_dir() -> PathBuf {
    if let Some(dir) = std::env::var_os("NEXILOOP_CONFIG_HOME") {
        return PathBuf::from(dir).join("cutefish");
    }
    let base = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .or_else(|| std::env::var_os("HOME").map(|home| PathBuf::from(home).join(".config")))
        .unwrap_or_else(|| PathBuf::from(".config"));
    base.join("cutefish")
}

pub fn file_for(which: &str) -> PathBuf {
    config_dir().join(which)
}

pub fn apply_pane(file: &Path, group: &str, key: &str, value: &str) -> io::Result<()> {
    let mut store = Store::open(file)?;
    store.set(group, key, value);
    store.save()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn round_trip_keeps_groups() {
        let mut store = Store { path: PathBuf::from("memory"), values: BTreeMap::new() };
        store.set("Appearance", "Material", "acrylic");
        store.set("Appearance", "Rim", "1.4");
        store.set("Dock", "IconSize", "48");
        let parsed = parse(&store.to_ini());
        assert_eq!(parsed.get(&("Appearance".into(), "Material".into())).map(String::as_str), Some("acrylic"));
        assert_eq!(parsed.get(&("Dock".into(), "IconSize".into())).map(String::as_str), Some("48"));
    }

    #[test]
    fn every_pane_writes_its_key() {
        let dir = std::env::temp_dir().join(format!("nexiloop-settingsd-{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        for (group, key, file, value) in pane_keys() {
            let path = dir.join(file);
            apply_pane(&path, group, key, value).unwrap();
            let store = Store::open(&path).unwrap();
            assert_eq!(store.get(group, key), Some(*value), "{group}/{key}");
        }
        let _ = fs::remove_dir_all(&dir);
    }
}
