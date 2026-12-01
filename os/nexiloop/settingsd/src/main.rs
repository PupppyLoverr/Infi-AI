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

fn write_shell_ini(map: &BTreeMap<String,String>) -> std::io::Result<()> {
    let shell = cutefish_shell();
    let services = cutefish_services();
    for path in [&shell,&services] { if let Some(parent)=path.parent() { fs::create_dir_all(parent)?; } }
    let mut shell_text = String::new();
    let mut services_text = String::new();
    if let Some(v)=map.get("dock.visibility") { shell_text.push_str(&format!("[Dock]\nVisibility={}\n\n", ini_value(v))); }
    if let Some(v)=map.get("dock.minimizedArea") { shell_text.push_str(&format!("[Dock]\nMinimizedArea={}\n\n", ini_value(v))); }
    if let Some(v)=map.get("wm.stageManager") { shell_text.push_str(&format!("[WindowManager]\nStageManager={}\n\n", ini_value(v))); }
    if let Some(v)=map.get("notifications.doNotDisturb") { shell_text.push_str(&format!("[Notifications]\nDoNotDisturb={}\n\n", ini_value(v))); }
    if let Some(v)=map.get("appearance.darkMode") { services_text.push_str(&format!("[Appearance]\nDarkMode={}\n\n", ini_value(v))); }
    if let Some(v)=map.get("appearance.reduceTransparency") { services_text.push_str(&format!("[Appearance]\nReduceTransparency={}\n\n", ini_value(v))); }
    fs::write(shell,shell_text)?;
    fs::write(services,services_text)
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
}
