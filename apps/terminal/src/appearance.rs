//! Solyra appearance & legacy preference migration for Solyra Terminal (`solyra-term`).
//!
//! - Follows `~/.config/solyra/look.json` (`appearanceMode`, `reduceTransparency`, `dark`)
//!   so Normal mode renders crisp opaque surfaces (disabling compositor window glass) while
//!   Acrylic and Glass modes enable frosted translucency.
//! - Non-destructively migrates legacy `solyra-term-classic` preferences from
//!   `~/.config/solyra/term.json` into the Solyra Terminal state directory so users who
//!   upgraded from the classic terminal keep their theme, opacity, and font size intact.

use std::path::{Path, PathBuf};

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct TerminalAppearance {
    /// Resolved mode: `"normal"`, `"acrylic"`, or `"glass"`.
    pub mode: String,
    pub dark: bool,
    pub glass_enabled: bool,
}

impl Default for TerminalAppearance {
    fn default() -> Self {
        Self {
            mode: "glass".to_string(),
            dark: true,
            glass_enabled: true,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct MigratedClassicPrefs {
    pub theme_index: u64,
    pub glass: u8,
    pub font_size: f32,
}

pub fn solyra_config_dir() -> Option<PathBuf> {
    if let Some(xdg) = std::env::var_os("XDG_CONFIG_HOME") {
        if !xdg.is_empty() {
            return Some(PathBuf::from(xdg).join("solyra"));
        }
    }
    std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config").join("solyra"))
}

pub fn load_appearance() -> TerminalAppearance {
    if let Some(base) = std::env::var_os("XDG_CONFIG_HOME")
        .filter(|v| !v.is_empty())
        .map(PathBuf::from)
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
    {
        let nxp = base.join("nexiloop").join("look.json");
        if nxp.exists() {
            return load_appearance_from(&nxp);
        }
    }
    let Some(dir) = solyra_config_dir() else {
        return TerminalAppearance::default();
    };
    load_appearance_from(&dir.join("look.json"))
}

pub fn load_appearance_from(path: &Path) -> TerminalAppearance {
    let Ok(raw) = std::fs::read_to_string(path) else {
        return TerminalAppearance::default();
    };
    parse_appearance_json(&raw)
}

pub fn parse_appearance_json(raw: &str) -> TerminalAppearance {
    let Ok(v) = serde_json::from_str::<serde_json::Value>(raw) else {
        return TerminalAppearance::default();
    };
    let dark = v.get("dark").and_then(|x| x.as_bool()).unwrap_or(true);
    let reduce_transparency = v
        .get("reduceTransparency")
        .and_then(|x| x.as_bool())
        .unwrap_or(false);
    let mode = if reduce_transparency {
        "normal".to_string()
    } else {
        match v
            .get("appearanceMode")
            .and_then(|x| x.as_str())
            .map(str::to_ascii_lowercase)
            .as_deref()
        {
            Some("normal") => "normal".to_string(),
            Some("acrylic") => "acrylic".to_string(),
            _ => "glass".to_string(),
        }
    };
    let glass_enabled = mode != "normal";
    TerminalAppearance {
        mode,
        dark,
        glass_enabled,
    }
}

/// Non-destructively migrate `~/.config/solyra/term.json` (from legacy `solyra-term-classic`)
/// into `<state_dir>/migrated-classic-prefs.json` if not yet migrated.
pub fn migrate_classic_prefs(state_dir: &Path) -> Option<MigratedClassicPrefs> {
    let config_dir = solyra_config_dir()?;
    migrate_classic_prefs_between(&config_dir.join("term.json"), state_dir)
}

pub fn migrate_classic_prefs_between(
    legacy_path: &Path,
    state_dir: &Path,
) -> Option<MigratedClassicPrefs> {
    let target = state_dir.join("migrated-classic-prefs.json");
    let source = if target.exists() {
        &target
    } else if legacy_path.exists() {
        legacy_path
    } else {
        return None;
    };
    let raw = std::fs::read_to_string(source).ok()?;
    let v: serde_json::Value = serde_json::from_str(&raw).ok()?;
    let prefs = MigratedClassicPrefs {
        theme_index: v.get("theme").and_then(|x| x.as_u64()).unwrap_or(0).min(2),
        glass: v.get("glass").and_then(|x| x.as_u64()).unwrap_or(45).min(100) as u8,
        font_size: v
            .get("font")
            .and_then(|x| x.as_f64())
            .unwrap_or(13.0)
            .clamp(9.0, 24.0) as f32,
    };
    if !target.exists() {
        let _ = std::fs::create_dir_all(state_dir);
        let payload = serde_json::json!({
            "migratedFrom": "solyra-term-classic",
            "theme": prefs.theme_index,
            "glass": prefs.glass,
            "font": prefs.font_size,
        });
        let tmp = target.with_extension("json.tmp");
        if std::fs::write(&tmp, payload.to_string()).is_ok() {
            let _ = std::fs::rename(&tmp, &target);
        }
    }
    Some(prefs)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_normal_acrylic_glass_modes() {
        let normal = parse_appearance_json(r#"{"appearanceMode":"normal","dark":true}"#);
        assert_eq!(normal.mode, "normal");
        assert!(!normal.glass_enabled);

        let acrylic = parse_appearance_json(r#"{"appearanceMode":"acrylic","dark":true}"#);
        assert_eq!(acrylic.mode, "acrylic");
        assert!(acrylic.glass_enabled);

        let reduced = parse_appearance_json(
            r#"{"appearanceMode":"glass","reduceTransparency":true,"dark":false}"#,
        );
        assert_eq!(reduced.mode, "normal");
        assert!(!reduced.glass_enabled);
        assert!(!reduced.dark);

        let malformed = parse_appearance_json("{{bad");
        assert_eq!(malformed, TerminalAppearance::default());
    }

    #[test]
    fn migrates_classic_term_json_without_deleting_source() {
        let root = std::env::temp_dir().join(format!("solyra-term-mig-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&root);
        let legacy = root.join("term.json");
        let state = root.join("state");
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(&legacy, r#"{"theme": 2, "glass": 72, "font": 15.0}"#).unwrap();

        let migrated = migrate_classic_prefs_between(&legacy, &state).unwrap();
        assert_eq!(migrated.theme_index, 2);
        assert_eq!(migrated.glass, 72);
        assert_eq!(migrated.font_size, 15.0);
        assert!(legacy.exists(), "legacy term.json must be preserved");
        assert!(state.join("migrated-classic-prefs.json").exists());

        let _ = std::fs::remove_dir_all(&root);
    }
}
