//! The same look file the compositor's shell reads
//! (`shell/nexiloop/look.cpp`), so apps and shell always agree.

use std::path::PathBuf;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Material {
    Normal,
    Acrylic,
    Glass,
}

impl Material {
    pub fn parse(text: &str) -> Option<Material> {
        match text.trim().to_ascii_lowercase().as_str() {
            "glass" => Some(Material::Glass),
            "acrylic" => Some(Material::Acrylic),
            "normal" | "solid" => Some(Material::Normal),
            _ => None,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Look {
    /// What apps' windows use: `[Surfaces] App=`, else `[Look] Material=`.
    pub material: Material,
    pub rim: f64,
    pub vibrancy: f64,
    pub specular: f64,
}

impl Default for Look {
    fn default() -> Self {
        Look { material: Material::Glass, rim: 1.0, vibrancy: 0.55, specular: 0.5 }
    }
}

pub fn look_path() -> PathBuf {
    let config = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .unwrap_or_else(|| PathBuf::from("/tmp"));
    config.join("nexiloop/look.conf")
}

impl Look {
    pub fn load() -> Look {
        std::fs::read_to_string(look_path()).map(|s| Look::parse(&s)).unwrap_or_default()
    }

    /// A small INI reader: `[Group]` headers and `key=value` lines.
    pub fn parse(text: &str) -> Look {
        let mut look = Look::default();
        let mut app = None;
        let mut group = String::new();
        for line in text.lines() {
            let line = line.trim();
            if line.is_empty() || line.starts_with(';') || line.starts_with('#') {
                continue;
            }
            if let Some(g) = line.strip_prefix('[').and_then(|l| l.strip_suffix(']')) {
                group = g.to_string();
                continue;
            }
            let Some((key, value)) = line.split_once('=') else { continue };
            let num = |fallback: f64| value.trim().parse::<f64>().map(|v| v.clamp(0.0, 1.0)).unwrap_or(fallback);
            match (group.as_str(), key.trim()) {
                ("Look", "Material") => look.material = Material::parse(value).unwrap_or(look.material),
                ("Look", "Rim") => look.rim = num(look.rim),
                ("Look", "Vibrancy") => look.vibrancy = num(look.vibrancy),
                ("Look", "Specular") => look.specular = num(look.specular),
                ("Surfaces", "App") => app = Material::parse(value),
                _ => {}
            }
        }
        if let Some(m) = app {
            look.material = m;
        }
        look
    }
}
