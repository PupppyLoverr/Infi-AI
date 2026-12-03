//! nexiloop-settingsd: lets Cupertino's Settings app (vendored as is) drive the
//! nexiloopOS shell.
//!
//! * Serves `org.cupertino.Session1` at `/org/cupertino/Session1` on the
//!   session bus: the `Appearance` (`"dark"`/`"light"`), `Accessibility`
//!   (the keys of `accessibility.conf`) and `Mice` properties, and the
//!   `SetAppearance` and `SetAccessibility` methods Settings calls.
//! * Mirrors the settings files Settings writes in `~/.config/cupertino`
//!   (`dock.conf`, `menubar.conf`, `appearance.conf`, `accessibility.conf`)
//!   into the shell's `~/.config/solyra/look.json`, which the shell reloads
//!   live. Only the keys Settings owns are touched; everything else in
//!   look.json (materials, skins, agent changes) is kept.
//!
//! It checks the files once a second (a `stat`, no reads unless one changed).

mod cutefish;
use serde_json::{json, Map, Value};
use std::collections::HashMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{Duration, SystemTime};
use zbus::blocking::connection;
use zbus::interface;

fn config_home() -> PathBuf {
    std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
        .unwrap_or_else(|| PathBuf::from("/tmp"))
}

fn cupertino(name: &str) -> PathBuf {
    config_home().join("cupertino").join(name)
}

fn look_path() -> PathBuf {
    config_home().join("solyra").join("look.json")
}

fn nexiloop_look_path() -> PathBuf {
    config_home().join("nexiloop").join("look.json")
}

/// `key = value` lines of a Cupertino settings file (`#` starts a comment).
fn read_conf(path: &Path) -> HashMap<String, String> {
    let mut out = HashMap::new();
    if let Ok(text) = fs::read_to_string(path) {
        for line in text.lines() {
            let line = line.split('#').next().unwrap_or("").trim();
            if let Some((k, v)) = line.split_once('=') {
                out.insert(k.trim().to_string(), v.trim().to_string());
            }
        }
    }
    out
}

/// Set one key in a settings file, keeping every other line as it was.
fn write_conf_key(path: &Path, key: &str, value: &str) -> std::io::Result<()> {
    let text = fs::read_to_string(path).unwrap_or_default();
    let mut found = false;
    let mut lines: Vec<String> = text
        .lines()
        .map(|l| {
            let bare = l.split('#').next().unwrap_or("");
            match bare.split_once('=') {
                Some((k, _)) if k.trim() == key => {
                    found = true;
                    format!("{key} = {value}")
                }
                _ => l.to_string(),
            }
        })
        .collect();
    if !found {
        lines.push(format!("{key} = {value}"));
    }
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir)?;
    }
    atomic_write(path, (lines.join("\n") + "\n").as_bytes())
}

fn atomic_write(path: &Path, bytes: &[u8]) -> std::io::Result<()> {
    if let Some(dir) = path.parent() {
        fs::create_dir_all(dir)?;
    }
    let tmp = path.with_extension("tmp-settingsd");
    fs::write(&tmp, bytes)?;
    fs::rename(&tmp, path)
}

fn read_look() -> Map<String, Value> {
    fs::read_to_string(look_path())
        .ok()
        .and_then(|t| serde_json::from_str::<Value>(&t).ok())
        .and_then(|v| v.as_object().cloned())
        .unwrap_or_default()
}

/// Merge `patch` into look.json; writes only when something changed.
fn patch_look(patch: Map<String, Value>) {
    let mut look = read_look();
    let mut changed = false;
    for (k, v) in patch {
        if look.get(&k) != Some(&v) {
            look.insert(k, v);
            changed = true;
        }
    }
    if changed {
        let text = serde_json::to_string_pretty(&Value::Object(look)).unwrap_or_default() + "\n";
        if let Err(e) = atomic_write(&look_path(), text.as_bytes()) {
            eprintln!("nexiloop-settingsd: cannot write look.json: {e}");
        }
        let _ = atomic_write(&nexiloop_look_path(), text.as_bytes());
    }
}

fn on(v: Option<&String>) -> Option<bool> {
    match v.map(String::as_str) {
        Some("on") | Some("true") | Some("yes") | Some("1") => Some(true),
        Some("off") | Some("false") | Some("no") | Some("0") => Some(false),
        _ => None,
    }
}

/// Hidden-element list for one surface, with `element` added or removed.
fn hidden_with(look: &Map<String, Value>, surface: &str, element: &str, hide: bool) -> Value {
    let mut hidden = look
        .get("hidden")
        .and_then(Value::as_object)
        .cloned()
        .unwrap_or_else(|| {
            let mut m = Map::new();
            m.insert("topBar".into(), json!(["search"]));
            m
        });
    let mut list: Vec<Value> = hidden
        .get(surface)
        .and_then(Value::as_array)
        .cloned()
        .unwrap_or_default()
        .into_iter()
        .filter(|v| v.as_str() != Some(element))
        .collect();
    if hide {
        list.push(json!(element));
    }
    hidden.insert(surface.into(), Value::Array(list));
    Value::Object(hidden)
}

fn sync_dock() {
    let c = read_conf(&cupertino("dock.conf"));
    if cutefish::active() {
        let _ = cutefish::edit(&cutefish::shell_conf(), &cutefish::dock_edits(&c));
    }
    let mut p = Map::new();
    if let Some(b) = on(c.get("magnification")) {
        p.insert("dockMagnify".into(), json!(b));
    }
    if let Some(b) = on(c.get("autohide")) {
        p.insert("dockAutohide".into(), json!(b));
    }
    if let Some(size) = c.get("tile_size").and_then(|s| s.parse::<f64>().ok()) {
        // Cupertino's default tile is 52 pt on small displays: our macOS size is 1.0.
        p.insert("dockScale".into(), json!(((size / 52.0) * 100.0).round() / 100.0_f64.max(0.01)));
    }
    if let Some(pos) = c.get("position") {
        p.insert("dockPosition".into(), json!(pos));
        p.insert("layoutStyle".into(), json!(if pos == "left" { "unity" } else { "macos" }));
    }
    if let Some(b) = on(c.get("recents")) {
        let look = read_look();
        p.insert("hidden".into(), hidden_with(&look, "dock", "recent", !b));
    }
    patch_look(p);
}

fn sync_menubar() {
    let c = read_conf(&cupertino("menubar.conf"));
    if cutefish::active() {
        let _ = cutefish::edit(&cutefish::shell_conf(), &cutefish::menubar_edits(&c));
    }
    let mut p = Map::new();
    if let Some(b) = on(c.get("clock.show_seconds")) {
        p.insert("showSeconds".into(), json!(b));
    }
    if let Some(b) = on(c.get("clock.show_date")) {
        p.insert("showDate".into(), json!(b));
    } else if let Some(v) = c.get("clock.show_date") {
        p.insert("showDate".into(), json!(v != "never"));
    }
    if let Some(v) = c.get("clock.hour_cycle") {
        p.insert("clock24h".into(), json!(v == "24"));
    }
    let mut look = read_look();
    for (key, element) in [("show.wifi", "wifi"), ("show.battery", "battery"), ("show.focus", "focus")] {
        if let Some(b) = on(c.get(key)) {
            let h = hidden_with(&look, "topBar", element, !b);
            look.insert("hidden".into(), h.clone());
            p.insert("hidden".into(), h);
        }
    }
    patch_look(p);
}

fn sync_appearance() {
    let c = read_conf(&cupertino("appearance.conf"));
    if cutefish::active() {
        if let Some(i) = c.get("accent").and_then(|a| cutefish::accent_index(a)) {
            cutefish::set_accent(i);
        }
    }
    let mut p = Map::new();
    if let Some(a) = c.get("accent") {
        let name = match a.as_str() {
            "multicolor" | "blue" => "blue",
            "purple" => "mauve",
            "pink" | "red" => "rose",
            "orange" | "yellow" => "amber",
            "green" => "green",
            "graphite" => "graphite",
            other => other,
        };
        p.insert("accent".into(), json!(name));
    }
    patch_look(p);
}

fn sync_accessibility() {
    let c = read_conf(&cupertino("accessibility.conf"));
    if cutefish::active() {
        if let Some(rt) = on(c.get("reduce_transparency")) {
            cutefish::set_reduce_transparency(rt);
            // Reduce Transparency also takes every nexiloop surface to Normal.
            let n = read_conf(&cupertino("nexiloop.conf"));
            let _ = cutefish::edit(&cutefish::look_conf(), &cutefish::look_edits(&n, rt));
        }
    }
    let mut p = Map::new();
    for (key, look_key) in [
        ("reduce_motion", "reduceMotion"),
        ("reduce_transparency", "reduceTransparency"),
        ("increase_contrast", "increasedContrast"),
    ] {
        if let Some(b) = on(c.get(key)) {
            p.insert(look_key.into(), json!(b));
        }
    }
    patch_look(p);
}

/// Settings → Appearance → Materials → Transparency (compositor.json
/// `material_density`, 0 clear … 1 dense) is the shell's glass density.
fn read_json(path: &Path) -> Map<String, Value> {
    fs::read_to_string(path)
        .ok()
        .and_then(|t| serde_json::from_str::<Value>(&t).ok())
        .and_then(|v| v.as_object().cloned())
        .unwrap_or_default()
}

fn sync_compositor() {
    let c = read_json(&cupertino("compositor.json"));
    if let Some(d) = c.get("material_density").and_then(Value::as_f64) {
        let mut p = Map::new();
        p.insert("glass".into(), json!((d.clamp(0.0, 1.0) * 100.0).round()));
        patch_look(p);
    }
}

/// Settings → Appearance → Material / Notch material / AI Agents
/// (nexiloop.conf) → look.json and the agent policy.
fn sync_nexiloop() {
    let c = read_conf(&cupertino("nexiloop.conf"));
    if cutefish::active() {
        let rt = on(read_conf(&cupertino("accessibility.conf")).get("reduce_transparency")).unwrap_or(false);
        let _ = cutefish::edit(&cutefish::look_conf(), &cutefish::look_edits(&c, rt));
    }
    let mut p = Map::new();
    if let Some(m) = c.get("material").filter(|m| ["normal", "acrylic", "glass"].contains(&m.as_str())) {
        p.insert("appearanceMode".into(), json!(m));
    }
    if let Some(n) = c.get("notch_material").filter(|m| ["inherit", "normal", "acrylic", "glass"].contains(&m.as_str())) {
        let mut comp = read_look()
            .get("componentAppearance")
            .and_then(Value::as_object)
            .cloned()
            .unwrap_or_default();
        comp.insert("notch".into(), json!(n));
        p.insert("componentAppearance".into(), Value::Object(comp));
    }
    patch_look(p);
    let policy_path = config_home().join("solyra").join("agent-policy.json");
    let mut policy = read_json(&policy_path);
    let before = policy.clone();
    if let Some(b) = on(c.get("agents_control_desktop")) {
        policy.insert("allowDesktopControl".into(), json!(b));
    }
    if let Some(b) = on(c.get("agents_isolated")) {
        policy.insert("defaultDesktop".into(), json!(if b { "isolated" } else { "shared" }));
    }
    if policy != before {
        let text = serde_json::to_string_pretty(&Value::Object(policy)).unwrap_or_default() + "\n";
        let _ = atomic_write(&policy_path, text.as_bytes());
    }
    let defaults_path = config_home().join("nexiloop").join("default-apps.json");
    let mut defaults = read_json(&defaults_path);
    let before_defaults = defaults.clone();
    for (conf_key, json_key) in [
        ("default_terminal", "terminal"),
        ("default_browser", "browser"),
        ("default_files", "files"),
    ] {
        if let Some(val) = c.get(conf_key) {
            defaults.insert(json_key.into(), json!(val));
        }
    }
    if defaults != before_defaults {
        let text = serde_json::to_string_pretty(&Value::Object(defaults)).unwrap_or_default() + "\n";
        let _ = atomic_write(&defaults_path, text.as_bytes());
    }
}

/// First start: show the shell's current values in Settings.
fn seed() {
    let look = read_look();
    let comp_path = cupertino("compositor.json");
    let mut comp = read_json(&comp_path);
    if !comp.contains_key("material_density") {
        if let Some(g) = look.get("glass").and_then(Value::as_f64) {
            comp.insert("material_density".into(), json!(((g / 100.0).clamp(0.0, 1.0) * 20.0).round() / 20.0));
            let text = serde_json::to_string_pretty(&Value::Object(comp)).unwrap_or_default() + "\n";
            let _ = atomic_write(&comp_path, text.as_bytes());
        }
    }
    let nx = cupertino("nexiloop.conf");
    let conf = read_conf(&nx);
    if !conf.contains_key("material") {
        if let Some(m) = look.get("appearanceMode").and_then(Value::as_str) {
            let _ = write_conf_key(&nx, "material", m);
        }
    }
    if !conf.contains_key("notch_material") {
        if let Some(n) = look
            .get("componentAppearance")
            .and_then(|c| c.get("notch"))
            .and_then(Value::as_str)
        {
            let _ = write_conf_key(&nx, "notch_material", n);
        }
    }
}

struct Session;

#[interface(name = "org.cupertino.Session1")]
impl Session {
    #[zbus(property)]
    fn appearance(&self) -> String {
        if cutefish::active() {
            if let Some(dark) = cutefish::is_dark() {
                return if dark { "dark" } else { "light" }.to_string();
            }
        }
        let dark = read_look().get("dark").and_then(Value::as_bool).unwrap_or(true);
        if dark { "dark" } else { "light" }.to_string()
    }

    #[zbus(property)]
    fn accessibility(&self) -> HashMap<String, String> {
        read_conf(&cupertino("accessibility.conf"))
    }

    /// Pointers the compositor lists: (key, name, resolution, stored). The
    /// shell does not track per-mouse resolution, so none are listed.
    #[zbus(property)]
    fn mice(&self) -> Vec<(String, String, u32, bool)> {
        Vec::new()
    }

    fn set_appearance(&self, name: &str) -> zbus::fdo::Result<()> {
        let dark = match name {
            "dark" => true,
            "light" => false,
            other => return Err(zbus::fdo::Error::InvalidArgs(format!("appearance must be dark or light, not {other:?}"))),
        };
        if cutefish::active() && cutefish::set_dark(dark) {
            return Ok(());
        }
        let mut p = Map::new();
        p.insert("dark".into(), json!(dark));
        patch_look(p);
        Ok(())
    }

    fn set_accessibility(&self, key: &str, value: &str) -> zbus::fdo::Result<()> {
        if !key.chars().all(|c| c.is_ascii_lowercase() || c == '_') || key.is_empty() {
            return Err(zbus::fdo::Error::InvalidArgs(format!("bad key {key:?}")));
        }
        write_conf_key(&cupertino("accessibility.conf"), key, value)
            .map_err(|e| zbus::fdo::Error::Failed(e.to_string()))?;
        sync_accessibility();
        Ok(())
    }
}

fn mtime(p: &Path) -> Option<SystemTime> {
    fs::metadata(p).and_then(|m| m.modified()).ok()
}

fn main() {
    seed();
    let files: [(&str, fn()); 6] = [
        ("compositor.json", sync_compositor),
        ("nexiloop.conf", sync_nexiloop),
        ("dock.conf", sync_dock),
        ("menubar.conf", sync_menubar),
        ("appearance.conf", sync_appearance),
        ("accessibility.conf", sync_accessibility),
    ];
    let _conn = match connection::Builder::session()
        .and_then(|b| b.name("org.cupertino.Session1"))
        .and_then(|b| b.serve_at("/org/cupertino/Session1", Session))
        .and_then(|b| b.build())
    {
        Ok(c) => Some(c),
        Err(e) => {
            eprintln!("nexiloop-settingsd: session bus unavailable ({e}); mirroring files only");
            None
        }
    };
    let mut seen: Vec<Option<SystemTime>> = files.iter().map(|(n, _)| mtime(&cupertino(n))).collect();
    for (_, sync) in &files {
        sync();
    }
    loop {
        std::thread::sleep(Duration::from_secs(1));
        for (i, (name, sync)) in files.iter().enumerate() {
            let m = mtime(&cupertino(name));
            if m != seen[i] {
                seen[i] = m;
                sync();
            }
        }
    }
}
