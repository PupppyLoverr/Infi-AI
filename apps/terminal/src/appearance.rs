//! The terminal's material, from nexiloop's shell settings.
//!
//! `~/.config/nexiloop/shell.conf` `[Appearance] Material` is `normal`, `acrylic` or `glass`
//! (Settings > Appearance; nexiloop-settingsd writes `normal` when Reduce Transparency is on, and
//! `[Appearance] TerminalMaterial` overrides it for the terminal alone). Normal draws a crisp
//! opaque window; Acrylic and Glass ask the compositor for frosted glass to the window's edges.

use std::path::{Path, PathBuf};

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct TerminalAppearance {
    /// `"normal"`, `"acrylic"` or `"glass"`.
    pub mode: String,
    pub glass_enabled: bool,
}

impl Default for TerminalAppearance {
    fn default() -> Self {
        Self { mode: "glass".to_string(), glass_enabled: true }
    }
}

fn shell_conf() -> Option<PathBuf> {
    let base = std::env::var_os("XDG_CONFIG_HOME")
        .filter(|v| !v.is_empty())
        .map(PathBuf::from)
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))?;
    Some(base.join("nexiloop").join("shell.conf"))
}

pub fn load_appearance() -> TerminalAppearance {
    shell_conf().map(|p| load_appearance_from(&p)).unwrap_or_default()
}

pub fn load_appearance_from(path: &Path) -> TerminalAppearance {
    std::fs::read_to_string(path).map(|raw| parse_shell_conf(&raw)).unwrap_or_default()
}

/// The `[Appearance]` values of an INI text, `Material` with `TerminalMaterial` over it.
pub fn parse_shell_conf(raw: &str) -> TerminalAppearance {
    let mut section = String::new();
    let (mut global, mut own) = (None, None);
    for line in raw.lines() {
        let line = line.trim();
        if line.starts_with('#') || line.starts_with(';') || line.is_empty() {
            continue;
        }
        if let Some(name) = line.strip_prefix('[').and_then(|l| l.strip_suffix(']')) {
            section = name.trim().to_string();
            continue;
        }
        if section != "Appearance" {
            continue;
        }
        if let Some((k, v)) = line.split_once('=') {
            let v = v.trim().to_ascii_lowercase();
            match k.trim() {
                "Material" => global = Some(v),
                "TerminalMaterial" => own = Some(v),
                _ => {}
            }
        }
    }
    let valid = |m: &Option<String>| m.clone().filter(|m| ["normal", "acrylic", "glass"].contains(&m.as_str()));
    let mode = valid(&own).or_else(|| valid(&global)).unwrap_or_else(|| "glass".to_string());
    TerminalAppearance { glass_enabled: mode != "normal", mode }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn follows_the_shell_material() {
        let normal = parse_shell_conf("[Island]\nMaterial=glass\n[Appearance]\nMaterial=normal\n");
        assert_eq!(normal.mode, "normal");
        assert!(!normal.glass_enabled);

        let acrylic = parse_shell_conf("[Appearance]\nMaterial=Acrylic\n");
        assert_eq!(acrylic.mode, "acrylic");
        assert!(acrylic.glass_enabled);

        assert_eq!(parse_shell_conf(""), TerminalAppearance::default());
        assert_eq!(parse_shell_conf("[Appearance]\nMaterial=plaid\n"), TerminalAppearance::default());
    }

    #[test]
    fn the_terminal_can_have_its_own_material() {
        let t = parse_shell_conf("[Appearance]\nMaterial=glass\nTerminalMaterial=normal\n");
        assert_eq!(t.mode, "normal");
        assert!(!t.glass_enabled);
    }
}
