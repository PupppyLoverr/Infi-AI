//! nexiloopOS additions to the Appearance pane (kept in Cupertino's style):
//! the shell material (Normal, Acrylic, Glass), the notch's own material, and
//! what AI agents may do. Stored in `~/.config/cupertino/nexiloop.conf`
//! (`key = value`); `nexiloop-settingsd` mirrors it into the shell's
//! `look.json` and the agent policy, which apply live.

use std::path::PathBuf;

/// Shell material: label, stored value.
pub const MATERIALS: [(&str, &str); 3] = [("Normal", "normal"), ("Acrylic", "acrylic"), ("Glass", "glass")];
/// Notch material: label, stored value.
pub const NOTCH_MATERIALS: [(&str, &str); 4] =
    [("Same as System", "inherit"), ("Normal", "normal"), ("Acrylic", "acrylic"), ("Glass", "glass")];

fn path() -> Option<PathBuf> {
    std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .map(|c| c.join("cupertino").join("nexiloop.conf"))
}

/// The value of `key`, if set.
pub fn get(key: &str) -> Option<String> {
    let text = std::fs::read_to_string(path()?).ok()?;
    text.lines().rev().find_map(|l| {
        let l = l.split('#').next()?.trim();
        let (k, v) = l.split_once('=')?;
        (k.trim() == key).then(|| v.trim().to_owned())
    })
}

/// Set `key` to `value`, keeping the other lines.
pub fn set(key: &str, value: &str) {
    let Some(p) = path() else { return };
    let text = std::fs::read_to_string(&p).unwrap_or_default();
    let mut found = false;
    let mut lines: Vec<String> = text
        .lines()
        .map(|l| match l.split('#').next().and_then(|b| b.split_once('=')) {
            Some((k, _)) if k.trim() == key => {
                found = true;
                format!("{key} = {value}")
            }
            _ => l.to_owned(),
        })
        .collect();
    if !found {
        lines.push(format!("{key} = {value}"));
    }
    if let Some(dir) = p.parent() {
        let _ = std::fs::create_dir_all(dir);
    }
    let tmp = p.with_extension("conf.tmp");
    if std::fs::write(&tmp, lines.join("\n") + "\n").is_ok() {
        let _ = std::fs::rename(tmp, p);
    }
}

/// Index of the stored value in a table, or `default`.
pub fn selected(table: &[(&str, &str)], key: &str, default: usize) -> usize {
    get(key)
        .and_then(|v| table.iter().position(|(_, s)| *s == v))
        .unwrap_or(default)
}

/// A switch's stored state.
pub fn on(key: &str, default: bool) -> bool {
    match get(key).as_deref() {
        Some("on") => true,
        Some("off") => false,
        _ => default,
    }
}
