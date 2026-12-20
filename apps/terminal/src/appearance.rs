//! The terminal's material, from nexiloop's shell settings.
//!
//! `~/.config/nexiloop/shell.conf` `[Appearance] Material` is `normal`, `acrylic` or `glass`
//! (Settings > Appearance; nexiloop-settingsd writes `normal` when Reduce Transparency is on, and
//! `[Appearance] TerminalMaterial` overrides it for the terminal alone). Normal draws a crisp
//! opaque window; Acrylic and Glass ask the compositor for frosted glass to the window's edges.

use std::path::{Path, PathBuf};

/// The persisted Cutefish Appearance choice; absent means classic.
#[cfg(any(target_os = "linux", test))]
fn parse_window_controls(raw: &str) -> bool {
    let mut appearance = false;
    let mut colored = true;
    for line in raw.lines().map(str::trim) {
        if let Some(section) = line.strip_prefix('[').and_then(|s| s.strip_suffix(']')) {
            appearance = section.trim() == "Appearance";
        } else if appearance {
            if let Some(("ColoredWindowControls", value)) = line.split_once('=').map(|(k, v)| (k.trim(), v.trim())) {
                // Match Cutefish Settings::boolValue for the plain text its
                // Appearance service writes; the final setting wins.
                // Preserve whitespace inside a quoted scalar, as Cutefish does.
                let value = value.strip_prefix('"').and_then(|v| v.strip_suffix('"')).unwrap_or(value);
                colored = !(value.is_empty() || value == "0" || value.eq_ignore_ascii_case("false"));
            }
        }
    }
    colored
}

#[cfg(target_os = "linux")]
pub fn classic_window_controls_from(home: &Path) -> bool {
    use std::io::Read;
    use std::os::unix::fs::OpenOptionsExt;
    const LIMIT: u64 = 64 * 1024;
    let path = home.join(".config/cutefish/services.conf");
    // The app should still open with an absent, unreadable or special file.
    let Ok(file) = std::fs::OpenOptions::new().read(true).custom_flags(libc::O_NONBLOCK).open(path) else { return true };
    if !file.metadata().is_ok_and(|m| m.is_file()) { return true; }
    let mut raw = String::new();
    if file.take(LIMIT + 1).read_to_string(&mut raw).is_err() || raw.len() as u64 > LIMIT { return true; }
    parse_window_controls(&raw)
}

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
    fn quoted_window_control_choices_match_cutefish_scalar_preferences() {
        let controls = |value: &str| format!("[Appearance]\r\nColoredWindowControls={value}\r\n");
        for value in [r#""false""#, r#""FaLsE""#, r#""0""#, r#""""#] {
            assert_eq!(parse_window_controls(&controls(value)), false);
        }
        for value in [r#"" false ""#, r#""true""#, "'false'"] {
            assert_eq!(parse_window_controls(&controls(value)), true);
        }
    }

    #[test]
    fn desktop_window_controls_are_classic_unless_explicitly_plain() {
        assert!(parse_window_controls(""));
        assert!(parse_window_controls("[Other]\nColoredWindowControls=false"));
        assert!(!parse_window_controls("[Appearance]\nColoredWindowControls = FALSE\n"));
        assert!(!parse_window_controls("[Appearance]\nColoredWindowControls=1\nColoredWindowControls=0"));
        assert!(parse_window_controls("[Appearance]\n#ColoredWindowControls=0\nColoredWindowControls=true"));
    }

    #[cfg(target_os = "linux")]
    #[test]
    fn missing_or_non_regular_style_config_opens_in_classic_mode() {
        use std::fs;
        let home = std::env::temp_dir().join(format!("nexiloop-window-controls-{}", std::process::id()));
        fs::create_dir(&home).unwrap();
        assert!(classic_window_controls_from(&home));
        let file = home.join(".config/cutefish/services.conf");
        fs::create_dir_all(&file).unwrap();
        assert!(classic_window_controls_from(&home));
        fs::remove_dir(&file).unwrap();
        fs::write(&file, "[Appearance]\nColoredWindowControls=false\n").unwrap();
        assert!(!classic_window_controls_from(&home));
        fs::write(&file, vec![b' '; 64 * 1024 + 1]).unwrap();
        assert!(classic_window_controls_from(&home));
        fs::remove_dir_all(home).unwrap();
    }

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
