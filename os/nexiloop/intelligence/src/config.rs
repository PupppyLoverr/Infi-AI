//! `~/.config/nexiloop/intelligence.conf` (key=value lines, written by Settings and the daemon) and
//! the data folder `~/.local/share/nexiloop/intelligence` (models, memory, undo records, canvases).
//!
//! ```text
//! enabled=true
//! harness=ollama
//! model=qwen2.5:1.5b
//! effort=off
//! context=4096
//! unload_after_minutes=5
//! retention_days=90
//! voice=false
//! custom.mine.name=My agent
//! custom.mine.command=["myagent","--ask","{prompt}"]
//! ```

use std::collections::BTreeMap;
use std::path::PathBuf;

#[derive(Debug, Clone, PartialEq)]
pub struct CustomHarness {
    pub id: String,
    pub name: String,
    pub command: Vec<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Config {
    pub enabled: bool,
    pub harness: String,
    pub model: String,
    pub effort: String,
    pub context: u64,
    pub unload_after_minutes: u64,
    pub retention_days: u64,
    pub voice: bool,
    pub custom: Vec<CustomHarness>,
}

impl Default for Config {
    fn default() -> Self {
        Config {
            enabled: false,
            harness: String::new(),
            model: String::new(),
            effort: "off".into(),
            context: 4096,
            unload_after_minutes: 5,
            retention_days: 90,
            voice: false,
            custom: vec![],
        }
    }
}

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"))
}

pub fn config_path() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).unwrap_or_else(|| home().join(".config")).join("nexiloop/intelligence.conf")
}

pub fn data_dir() -> PathBuf {
    std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| home().join(".local/share"))
        .join("nexiloop/intelligence")
}

pub fn parse(text: &str) -> Config {
    let mut c = Config::default();
    let mut custom: BTreeMap<String, CustomHarness> = BTreeMap::new();
    for line in text.lines() {
        let line = line.trim();
        if line.starts_with('#') || line.starts_with(';') {
            continue;
        }
        let Some((k, v)) = line.split_once('=') else { continue };
        let (k, v) = (k.trim(), v.trim());
        match k {
            "enabled" => c.enabled = v == "true" || v == "1",
            "harness" => c.harness = v.into(),
            "model" => c.model = v.into(),
            "effort" if crate::harness::EFFORTS.contains(&v) => c.effort = v.into(),
            "context" => c.context = v.parse().unwrap_or(c.context).clamp(512, 1 << 20),
            "unload_after_minutes" => c.unload_after_minutes = v.parse().unwrap_or(5).clamp(1, 240),
            "retention_days" => c.retention_days = v.parse().unwrap_or(90).clamp(1, 3650),
            "voice" => c.voice = v == "true" || v == "1",
            _ => {
                if let Some(rest) = k.strip_prefix("custom.") {
                    if let Some((id, field)) = rest.split_once('.') {
                        if id.is_empty() || !id.chars().all(|ch| ch.is_ascii_alphanumeric() || ch == '-' || ch == '_') {
                            continue;
                        }
                        let e = custom.entry(id.to_string()).or_insert(CustomHarness { id: id.into(), name: id.into(), command: vec![] });
                        match field {
                            "name" => e.name = v.into(),
                            // A JSON array: arguments are never split by a shell.
                            "command" => e.command = serde_json::from_str(v).unwrap_or_default(),
                            _ => {}
                        }
                    }
                }
            }
        }
    }
    c.custom = custom.into_values().filter(|h| !h.command.is_empty()).collect();
    c
}

pub fn serialise(c: &Config) -> String {
    let mut s = format!(
        "# nL Intelligence (Settings › nL Intelligence writes this file)\nenabled={}\nharness={}\nmodel={}\neffort={}\ncontext={}\nunload_after_minutes={}\nretention_days={}\nvoice={}\n",
        c.enabled, c.harness, c.model, c.effort, c.context, c.unload_after_minutes, c.retention_days, c.voice
    );
    for h in &c.custom {
        s.push_str(&format!("custom.{}.name={}\ncustom.{}.command={}\n", h.id, h.name, h.id, serde_json::to_string(&h.command).unwrap_or_default()));
    }
    s
}

pub fn load() -> Config {
    std::fs::read_to_string(config_path()).map(|t| parse(&t)).unwrap_or_default()
}

pub fn save(c: &Config) -> std::io::Result<()> {
    let p = config_path();
    if let Some(d) = p.parent() {
        std::fs::create_dir_all(d)?;
    }
    let tmp = p.with_extension("conf.tmp");
    std::fs::write(&tmp, serialise(c))?;
    std::fs::rename(tmp, p)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn round_trips_and_ignores_junk() {
        let c = parse("enabled=true\nharness=ollama\nmodel=qwen2.5:1.5b\neffort=high\ncontext=8192\nbogus=1\neffort=ultra\ncustom.me.name=Me\ncustom.me.command=[\"me\",\"{prompt}\"]\ncustom.bad id.command=[\"x\"]\ncustom.empty.name=E");
        assert!(c.enabled);
        assert_eq!(c.effort, "high");
        assert_eq!(c.context, 8192);
        assert_eq!(c.custom.len(), 1);
        assert_eq!(c.custom[0].command, vec!["me", "{prompt}"]);
        assert_eq!(parse(&serialise(&c)), c);
        assert_eq!(parse(""), Config::default());
        assert!(!Config::default().enabled, "off until the user turns it on");
    }
}
