//! `key = value` files (Cupertino's `~/.config/cupertino/*.conf`) and INI files (`shell.conf`).

use std::collections::BTreeMap;
use std::fs;
use std::path::Path;

/// Cupertino's flat `key = value` lines (`#` comments).
pub fn read_flat(path: &Path) -> BTreeMap<String, String> {
    let mut out = BTreeMap::new();
    for line in fs::read_to_string(path).unwrap_or_default().lines() {
        let line = line.split('#').next().unwrap_or("").trim();
        if let Some((k, v)) = line.split_once('=') {
            out.insert(k.trim().to_string(), v.trim().trim_matches('"').to_string());
        }
    }
    out
}

pub fn write_flat(path: &Path, values: &BTreeMap<String, String>) -> std::io::Result<()> {
    let mut text = String::from("# written by nexiloop-settingsd\n");
    for (k, v) in values {
        text += &format!("{k} = {v}\n");
    }
    atomic_write(path, &text)
}

/// Sets `[section] key=value` in an INI file, keeping every other line.
pub fn ini_set(path: &Path, section: &str, key: &str, value: &str) -> std::io::Result<bool> {
    let text = fs::read_to_string(path).unwrap_or_default();
    let mut lines: Vec<String> = text.lines().map(str::to_string).collect();
    let mut current = String::new();
    let mut section_end = None;
    let mut found = None;
    for (i, line) in lines.iter().enumerate() {
        let t = line.trim();
        if let Some(name) = t.strip_prefix('[').and_then(|s| s.strip_suffix(']')) {
            current = name.trim().to_string();
            continue;
        }
        if current == section {
            section_end = Some(i + 1);
            if let Some((k, _)) = t.split_once('=') {
                if k.trim() == key {
                    found = Some(i);
                }
            }
        }
    }
    let new_line = format!("{key}={value}");
    match found {
        Some(i) if lines[i].trim() == new_line => return Ok(false),
        Some(i) => lines[i] = new_line,
        None => match section_end.or_else(|| lines.iter().position(|l| l.trim() == format!("[{section}]")).map(|i| i + 1)) {
            Some(i) => lines.insert(i, new_line),
            None => {
                if !lines.is_empty() {
                    lines.push(String::new());
                }
                lines.push(format!("[{section}]"));
                lines.push(new_line);
            }
        },
    }
    atomic_write(path, &(lines.join("\n") + "\n"))?;
    Ok(true)
}

pub fn ini_get(path: &Path, section: &str, key: &str) -> Option<String> {
    let mut current = String::new();
    for line in fs::read_to_string(path).ok()?.lines() {
        let t = line.trim();
        if let Some(name) = t.strip_prefix('[').and_then(|s| s.strip_suffix(']')) {
            current = name.trim().to_string();
        } else if current == section {
            if let Some((k, v)) = t.split_once('=') {
                if k.trim() == key {
                    return Some(v.trim().to_string());
                }
            }
        }
    }
    None
}

pub fn atomic_write(path: &Path, text: &str) -> std::io::Result<()> {
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir)?;
    }
    let tmp = path.with_extension("tmp-settingsd");
    fs::write(&tmp, text)?;
    fs::rename(tmp, path)
}

pub fn switch(value: &str) -> Option<bool> {
    match value.to_ascii_lowercase().as_str() {
        "on" | "true" | "yes" | "1" => Some(true),
        "off" | "false" | "no" | "0" => Some(false),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ini_set_keeps_other_lines_and_sections() {
        let p = std::env::temp_dir().join(format!("settingsd-ini-{}", std::process::id()));
        fs::write(&p, "# c\n[Island]\nEnabled=true\n\n[Appearance]\nMaterial=glass\n").unwrap();
        assert!(ini_set(&p, "Appearance", "GlassLevel", "0.5").unwrap());
        assert!(ini_set(&p, "Appearance", "Material", "acrylic").unwrap());
        assert!(!ini_set(&p, "Appearance", "Material", "acrylic").unwrap());
        assert!(ini_set(&p, "Lock", "Layout", "depth").unwrap());
        assert_eq!(ini_get(&p, "Appearance", "Material").as_deref(), Some("acrylic"));
        assert_eq!(ini_get(&p, "Appearance", "GlassLevel").as_deref(), Some("0.5"));
        assert_eq!(ini_get(&p, "Island", "Enabled").as_deref(), Some("true"));
        assert_eq!(ini_get(&p, "Lock", "Layout").as_deref(), Some("depth"));
        assert!(fs::read_to_string(&p).unwrap().starts_with("# c\n"));
    }

    #[test]
    fn flat_files_round_trip() {
        let p = std::env::temp_dir().join(format!("settingsd-flat-{}", std::process::id()));
        fs::write(&p, "tile_size = 48 # px\nautohide = on\n").unwrap();
        let v = read_flat(&p);
        assert_eq!(v["tile_size"], "48");
        assert_eq!(switch(&v["autohide"]), Some(true));
    }
}
