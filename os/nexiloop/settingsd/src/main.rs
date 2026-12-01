use std::{collections::BTreeMap, env, fs, path::PathBuf, process::Command, thread, time::Duration};

fn home() -> PathBuf { PathBuf::from(env::var("HOME").unwrap_or_else(|_| "/tmp".into())) }
fn nexiloop_settings() -> PathBuf { home().join(".config/nexiloop/settings.json") }
fn cutefish_shell() -> PathBuf { home().join(".config/cutefish/shell.conf") }
fn cutefish_services() -> PathBuf { home().join(".config/cutefish/services.conf") }

fn parse_flat_json(input: &str) -> BTreeMap<String, String> {
    let mut out = BTreeMap::new();
    let body = input.trim().trim_start_matches('{').trim_end_matches('}');
    for part in body.split(',') {
        let Some((k,v)) = part.split_once(':') else { continue };
        let key = k.trim().trim_matches('"');
        let value = v.trim().trim_matches('"');
        if !key.is_empty() { out.insert(key.into(), value.into()); }
    }
    out
}

fn ini_value(value: &str) -> String {
    match value { "true" => "true".into(), "false" => "false".into(), _ => value.into() }
}

fn update_ini(path: &PathBuf, section: &str, key: &str, value: &str) -> std::io::Result<()> {
    if let Some(parent) = path.parent() { fs::create_dir_all(parent)?; }
    let original = fs::read_to_string(path).unwrap_or_default();
    let mut out = String::new();
    let mut current = String::new();
    let mut in_section = false;
    let mut section_seen = false;
    let mut written = false;

    for line in original.lines() {
        let trimmed = line.trim();
        if trimmed.starts_with('[') && trimmed.ends_with(']') {
            if in_section && !written {
                out.push_str(&format!("{key}={value}\n"));
                written = true;
            }
            current = trimmed.trim_matches(['[', ']']).to_string();
            in_section = current == section;
            section_seen |= in_section;
            out.push_str(line);
            out.push('\n');
            continue;
        }
        if in_section && !trimmed.is_empty() && !trimmed.starts_with('#') && !trimmed.starts_with(';') {
            if let Some((existing, _)) = trimmed.split_once('=') {
                if existing.trim() == key {
                    if !written {
                        out.push_str(&format!("{key}={value}\n"));
                        written = true;
                    }
                    continue;
                }
            }
        }
        out.push_str(line);
        out.push('\n');
    }
    if in_section && !written {
        out.push_str(&format!("{key}={value}\n"));
        written = true;
    }
    if !section_seen {
        if !out.is_empty() && !out.ends_with("\n\n") { out.push('\n'); }
        out.push_str(&format!("[{section}]\n{key}={value}\n"));
    }
    fs::write(path, out)
}

fn write_shell_ini(map: &BTreeMap<String,String>) -> std::io::Result<()> {
    let shell = cutefish_shell();
    let services = cutefish_services();
    for (name, section, key) in [
        ("dock.visibility", "Dock", "Visibility"),
        ("dock.minimizedArea", "Dock", "MinimizedArea"),
        ("dock.iconSize", "Dock", "IconSize"),
        ("dock.direction", "Dock", "Direction"),
        ("dock.style", "Dock", "Style"),
        ("dock.edgeMargins", "Dock", "EdgeMargins"),
        ("dock.magnifiedIconSize", "Dock", "MagnifiedIconSize"),
        ("wm.stageManager", "WindowManager", "StageManager"),
        ("notifications.doNotDisturb", "Notifications", "DoNotDisturb"),
    ] {
        if let Some(v) = map.get(name) { update_ini(&shell, section, key, &ini_value(v))?; }
    }
    for (name, section, key) in [
        ("appearance.darkMode", "Appearance", "DarkMode"),
        ("appearance.reduceTransparency", "Appearance", "ReduceTransparency"),
        ("appearance.continuousCorners", "Appearance", "ContinuousCorners"),
        ("appearance.coloredWindowControls", "Appearance", "ColoredWindowControls"),
        ("appearance.accentColor", "Appearance", "AccentColor"),
    ] {
        if let Some(v) = map.get(name) { update_ini(&services, section, key, &ini_value(v))?; }
    }
    Ok(())
}

fn apply_once() -> std::io::Result<bool> {
    let source = nexiloop_settings();
    if !source.exists() { return Ok(false) }
    let parsed = parse_flat_json(&fs::read_to_string(source)?);
    write_shell_ini(&parsed)?;
    Ok(true)
}

fn main() {
    if env::args().any(|a| a=="--once") {
        match apply_once() { Ok(true)=>{}, Ok(false)=>eprintln!("no nexiloop settings present"), Err(e)=>{eprintln!("settings bridge failed: {e}"); std::process::exit(1)} }
        return;
    }
    let mut last = String::new();
    loop {
        if let Ok(text)=fs::read_to_string(nexiloop_settings()) {
            if text != last {
                last=text;
                let _=apply_once();
                let _=Command::new("dbus-send").args(["--session","--type=signal","/org/nexiloop/Settings","org.nexiloop.Settings.Changed"]).status();
            }
        }
        thread::sleep(Duration::from_millis(500));
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn parses_and_maps() {
        let m=parse_flat_json(r#"{"appearance.darkMode":true,"wm.stageManager":false,"name":"x"}"#);
        assert_eq!(m.get("appearance.darkMode").unwrap(),"true");
        assert_eq!(m.get("wm.stageManager").unwrap(),"false");
    }

    #[test] fn ini_update_preserves_other_keys() {
        let path = std::env::temp_dir().join(format!("settingsd-test-{}.conf", std::process::id()));
        fs::write(&path, "[Dock]\nIconSize=54\nPinned=files\n\n[Other]\nValue=1\n").unwrap();
        update_ini(&path, "Dock", "Visibility", "always").unwrap();
        let text = fs::read_to_string(&path).unwrap();
        assert!(text.contains("IconSize=54"));
        assert!(text.contains("Pinned=files"));
        assert!(text.contains("Visibility=always"));
        assert!(text.contains("[Other]\nValue=1"));
        let _ = fs::remove_file(path);
    }
}
