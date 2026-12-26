//! The Terminal's own settings, `$XDG_CONFIG_HOME/nexiloop/terminal.json`:
//! theme, type size, scrollback, the agent it asks and whether the side panel
//! opens. Unknown or out-of-range values fall back to the defaults, so an old
//! or hand-edited file never stops the app.

use serde_json::{Value, json};
use std::path::PathBuf;

pub const THEMES: &[&str] = &["glass", "system", "zgx-dark", "zgx-light"];
pub const PROVIDERS: &[&str] = &["auto", "vouy", "claude", "codex"];

#[derive(Debug, Clone, PartialEq)]
pub struct Settings {
    pub theme: String,
    pub font_size: f64,
    pub scrollback: u32,
    pub provider: String,
    pub side_panel: bool,
    pub copy_on_select: bool,
}

impl Default for Settings {
    fn default() -> Self {
        Self {
            theme: "glass".into(),
            font_size: 13.0,
            scrollback: 10_000,
            provider: "auto".into(),
            side_panel: false,
            copy_on_select: false,
        }
    }
}

pub fn path() -> PathBuf {
    let base = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .unwrap_or_else(|| PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".config"));
    base.join("nexiloop").join("terminal.json")
}

fn one_of(value: Option<&Value>, choices: &[&str], fallback: &str) -> String {
    value
        .and_then(Value::as_str)
        .filter(|v| choices.contains(v))
        .unwrap_or(fallback)
        .to_string()
}

impl Settings {
    pub fn from_json(value: &Value) -> Self {
        let d = Self::default();
        Self {
            theme: one_of(value.get("theme"), THEMES, &d.theme),
            font_size: value
                .get("font_size")
                .and_then(Value::as_f64)
                .filter(|s| (8.0..=32.0).contains(s))
                .unwrap_or(d.font_size),
            scrollback: value
                .get("scrollback")
                .and_then(Value::as_u64)
                .filter(|s| (100..=1_000_000).contains(s))
                .map(|s| s as u32)
                .unwrap_or(d.scrollback),
            provider: one_of(value.get("provider"), PROVIDERS, &d.provider),
            side_panel: value.get("side_panel").and_then(Value::as_bool).unwrap_or(d.side_panel),
            copy_on_select: value.get("copy_on_select").and_then(Value::as_bool).unwrap_or(d.copy_on_select),
        }
    }

    pub fn to_json(&self) -> Value {
        json!({
            "theme": self.theme,
            "font_size": self.font_size,
            "scrollback": self.scrollback,
            "provider": self.provider,
            "side_panel": self.side_panel,
            "copy_on_select": self.copy_on_select,
        })
    }

    pub fn load() -> Self {
        std::fs::read_to_string(path())
            .ok()
            .and_then(|text| serde_json::from_str::<Value>(&text).ok())
            .map(|v| Self::from_json(&v))
            .unwrap_or_default()
    }

    /// Written to a temporary file and renamed over the old one.
    pub fn save(&self) -> std::io::Result<()> {
        let path = path();
        if let Some(parent) = path.parent() {
            std::fs::create_dir_all(parent)?;
        }
        let temp = path.with_extension("json.part");
        std::fs::write(&temp, serde_json::to_string_pretty(&self.to_json())?)?;
        std::fs::rename(temp, path)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn bad_values_fall_back_to_the_defaults() {
        let s = Settings::from_json(&json!({
            "theme": "neon", "font_size": 200, "scrollback": 5, "provider": "vouy", "side_panel": true
        }));
        assert_eq!(s.theme, "glass");
        assert_eq!(s.font_size, 13.0);
        assert_eq!(s.scrollback, 10_000);
        assert_eq!(s.provider, "vouy");
        assert!(s.side_panel);
        assert_eq!(Settings::from_json(&json!("not an object")), Settings::default());
    }

    #[test]
    fn settings_round_trip() {
        let s = Settings { theme: "zgx-light".into(), font_size: 15.0, scrollback: 2000, provider: "codex".into(), side_panel: true, copy_on_select: true };
        assert_eq!(Settings::from_json(&s.to_json()), s);
    }
}
