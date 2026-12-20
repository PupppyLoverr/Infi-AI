//! Keep native GTK titlebar controls in step with the Cutefish Appearance choice.
use std::ffi::{CStr, OsStr};
use std::fs::{self, OpenOptions};
use std::io::{self, Read, Write};
use std::os::unix::ffi::OsStrExt;
use std::os::unix::fs::{OpenOptionsExt, PermissionsExt};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

const CSS_ROOT: &str = "/usr/share/nexiloop/window-controls";
const CONFIG_LIMIT: u64 = 64 * 1024;
const CSS_LIMIT: u64 = 1024 * 1024;

pub struct Config {
    service_file: PathBuf,
    gtk_config: PathBuf,
}

impl Config {
    pub fn login() -> Option<Self> {
        let mut entry: libc::passwd = unsafe { std::mem::zeroed() };
        let mut result = std::ptr::null_mut();
        let mut buffer = [0_u8; 4096];
        // Same registered home as Cutefish base::paths::configHome; pw_dir
        // points into the still-live buffer on success.
        let status = unsafe {
            libc::getpwuid_r(libc::getuid(), &mut entry, buffer.as_mut_ptr().cast(), buffer.len(), &mut result)
        };
        if status != 0 || result.is_null() || entry.pw_dir.is_null() {
            return None;
        }
        let home = unsafe { CStr::from_ptr(entry.pw_dir) };
        let home = Path::new(OsStr::from_bytes(home.to_bytes()));
        if !home.is_absolute() || home == Path::new("/") {
            return None;
        }
        Some(Self::new(home, std::env::var_os("XDG_CONFIG_HOME").as_deref(), std::env::var_os("HOME").as_deref()))
    }

    fn new(home: &Path, gtk_xdg_home: Option<&OsStr>, gtk_home: Option<&OsStr>) -> Self {
        let gtk_config = gtk_xdg_home.map(Path::new).filter(|p| p.is_absolute()).map(Path::to_path_buf)
            .unwrap_or_else(|| gtk_home.map(Path::new).filter(|p| p.is_absolute()).unwrap_or(home).join(".config"));
        Self { service_file: home.join(".config/cutefish/services.conf"), gtk_config }
    }

    pub fn modified(&self) -> Option<SystemTime> {
        fs::metadata(&self.service_file).and_then(|m| m.modified()).ok()
    }

    pub fn setting(&self) -> io::Result<Option<bool>> {
        Ok(read_regular(&self.service_file, CONFIG_LIMIT, true)?
            .and_then(|(input, _)| appearance_choice(&input)))
    }

    /// Migrate the old setting only when the native setting has never been saved.
    /// The native service still writes and notifies first. Its unchanged setter
    /// can return successfully without storing false, so fill only a missing key.
    pub fn initialize(
        &self,
        legacy: impl FnOnce() -> Option<bool>,
        set_native: impl FnOnce(bool) -> io::Result<()>,
    ) -> io::Result<bool> {
        if let Some(saved) = self.setting()? {
            return Ok(saved);
        }
        let choice = legacy().unwrap_or(true);
        // Do not initialize through a symlink or overwrite a newly saved value.
        let before = read_regular(&self.service_file, CONFIG_LIMIT, false)?;
        if let Some(saved) = before.as_ref().and_then(|(text, _)| appearance_choice(text)) {
            return Ok(saved);
        }
        set_native(choice)?;
        let after = read_regular(&self.service_file, CONFIG_LIMIT, false)?;
        let text = after.as_ref().map_or("", |(text, _)| text.as_str());
        if let Some(saved) = appearance_choice(text) {
            return Ok(saved);
        }
        write_if_unchanged(&self.service_file, CONFIG_LIMIT, after.as_ref(), &with_appearance_choice(text, choice))?;
        Ok(choice)
    }

    pub fn refresh_gtk(&self, classic: bool) {
        if !Path::new(CSS_ROOT).is_dir() {
            return;
        }
        for dir in ["gtk-3.0", "gtk-4.0"] {
            if let Err(e) = update_gtk_css(&self.gtk_config, dir, classic) {
                eprintln!("settingsd: {dir}/gtk.css: {e}");
            }
        }
    }
}

fn appearance_choice(input: &str) -> Option<bool> {
    let mut appearance = false;
    let mut chosen = None;
    for line in input.lines().map(str::trim) {
        if let Some(group) = line.strip_prefix('[').and_then(|s| s.strip_suffix(']')) {
            appearance = group.trim() == "Appearance";
        } else if appearance {
            if let Some(("ColoredWindowControls", val)) = line.split_once('=').map(|(k, v)| (k.trim(), v.trim())) {
                // Cutefish Settings::boolValue; last serialized key wins.
                // Preserve whitespace inside a quoted scalar, as Cutefish does.
                let val = val.strip_prefix('"').and_then(|v| v.strip_suffix('"')).unwrap_or(val);
                chosen = Some(!(val.is_empty() || val == "0" || val.eq_ignore_ascii_case("false")));
            }
        }
    }
    chosen
}

fn newline(input: &str) -> &'static str {
    if input.find('\n').is_some_and(|at| input[..at].ends_with('\r')) { "\r\n" } else { "\n" }
}

/// Insert into the last Appearance group if there is one; keep unrelated
/// settings, original bytes, leading comments and all existing groups.
fn with_appearance_choice(input: &str, choice: bool) -> String {
    let nl = newline(input);
    let mut offset = 0;
    let mut group_end = None;
    for line in input.split_inclusive('\n') {
        offset += line.len();
        if line.trim().strip_prefix('[').and_then(|s| s.strip_suffix(']')).is_some_and(|s| s.trim() == "Appearance") {
            group_end = Some(offset);
        }
    }
    let at = group_end.unwrap_or(input.len());
    let separation = if at == 0 || input[..at].ends_with('\n') { "" } else { nl };
    let group = if group_end.is_none() { format!("[Appearance]{nl}") } else { String::new() };
    format!("{}{separation}{group}ColoredWindowControls={choice}{nl}{}", &input[..at], &input[at..])
}

fn read_regular(path: &Path, limit: u64, follow_symlink: bool) -> io::Result<Option<(String, fs::Permissions)>> {
    let flags = libc::O_NONBLOCK | if follow_symlink { 0 } else { libc::O_NOFOLLOW };
    let file = match OpenOptions::new().read(true).custom_flags(flags).open(path) {
        Ok(file) => file,
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(None),
        Err(e) => return Err(e),
    };
    let info = file.metadata()?;
    if !info.is_file() || info.len() > limit {
        return Err(io::Error::new(io::ErrorKind::InvalidData, "not a bounded regular file"));
    }
    let mut text = String::new();
    file.take(limit + 1).read_to_string(&mut text)?;
    if text.len() as u64 > limit {
        return Err(io::Error::new(io::ErrorKind::InvalidData, "file grew while reading"));
    }
    Ok(Some((text, info.permissions())))
}

/// End of a prelude statement, skipping semicolons in quoted strings/comments.
fn statement_end(input: &str) -> Option<usize> {
    let bytes = input.as_bytes();
    let mut i = 0;
    let mut quote = None;
    while i < bytes.len() {
        let c = bytes[i];
        if c == b'\\' {
            i += 2;
            continue;
        }
        if let Some(q) = quote {
            if c == q {
                quote = None;
            }
        } else if c == b'\'' || c == b'"' {
            quote = Some(c);
        } else if input.as_bytes()[i..].starts_with(b"/*") {
            i += 4 + input[i + 2..].find("*/")?;
            continue;
        } else if c == b';' {
            return Some(i + 1);
        } else if c == b'{' || c == b'}' {
            return None;
        }
        i += 1;
    }
    None
}

fn style_import(dir: &str, classic: bool) -> String {
    let suffix = if classic { "" } else { "-plain" };
    format!("@import url(\"file://{CSS_ROOT}/{dir}{suffix}.css\");")
}

/// Switch only the exact owned import, ignoring comments and rule bodies.
fn reconcile_css(css: &str, dir: &str, classic: bool) -> Option<String> {
    let import = style_import(dir, classic);
    let previous = style_import(dir, !classic);
    let first = if css.starts_with('\u{feff}') { 3 } else { 0 };
    let (mut at, mut insert) = (first, first);
    let mut managed = Vec::new();
    while at < css.len() {
        let rest = &css[at..];
        let trimmed = rest.trim_start_matches(|c: char| c.is_ascii_whitespace());
        if trimmed.len() != rest.len() {
            at += rest.len() - trimmed.len();
            continue;
        }
        if let Some(comment) = rest.strip_prefix("/*") {
            at += comment.find("*/")? + 4;
            continue;
        }
        if !["@charset", "@import"].iter().any(|kw| {
            rest.strip_prefix(kw).is_some_and(|tail| tail.starts_with(|c: char| c.is_ascii_whitespace()))
        }) {
            break;
        }
        let end = at + statement_end(rest)?;
        let line_start = css[..at].rfind('\n').map_or(first, |p| p + 1);
        let line_end = css[end..].find('\n').map_or(css.len(), |p| end + p + 1);
        // Own a whole standalone line only; never remove trailing user tokens.
        if css[end..line_end].trim().is_empty() {
            insert = line_end;
            let line = css[line_start..line_end].trim();
            if line == import || line == previous {
                managed.push(line_start..line_end);
            }
        } else {
            insert = end;
        }
        at = end;
    }
    if managed.is_empty() {
        let nl = newline(css);
        let prefix = if insert == first || css[..insert].ends_with('\n') { "" } else { nl };
        return Some(format!("{}{prefix}{import}{nl}{}", &css[..insert], &css[insert..]));
    }
    let mut out = css.to_owned();
    for (i, span) in managed.into_iter().enumerate().rev() {
        if i == 0 {
            if let Some(old) = css[span.clone()].find(&previous) {
                let start = span.start + old;
                out.replace_range(start..start + previous.len(), &import);
            }
        } else {
            out.replace_range(span, "");
        }
    }
    (out != css).then_some(out)
}

fn update_gtk_css(config: &Path, dir: &str, classic: bool) -> io::Result<()> {
    let css = config.join(dir).join("gtk.css");
    // Never replace a dotfile manager's symlink or modify a special/malformed file.
    let old = read_regular(&css, CSS_LIMIT, false)?;
    let before = old.as_ref().map_or("", |(text, _)| text.as_str());
    let Some(updated) = reconcile_css(before, dir, classic) else { return Ok(()) };
    write_if_unchanged(&css, CSS_LIMIT, old.as_ref(), &updated)
}

fn write_if_unchanged(path: &Path, limit: u64, old: Option<&(String, fs::Permissions)>, updated: &str) -> io::Result<()> {
    let parent = path.parent().expect("configuration path has a parent");
    fs::create_dir_all(parent)?;
    let tick = SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_nanos();
    let tmp = parent.join(format!(".nexiloop-style.{}.{}", std::process::id(), tick));
    let mut file = OpenOptions::new().write(true).create_new(true).mode(0o600).open(&tmp)?;
    let result = (|| {
        file.write_all(updated.as_bytes())?;
        if let Some((_, mode)) = old {
            file.set_permissions(fs::Permissions::from_mode(mode.mode() & 0o777))?;
        }
        // Do not knowingly overwrite an intervening service or user edit.
        if read_regular(path, limit, false)?.as_ref().map(|(s, _)| s) != old.map(|(s, _)| s) {
            return Err(io::Error::new(io::ErrorKind::WouldBlock, "configuration changed during update"));
        }
        fs::rename(&tmp, path)
    })();
    if result.is_err() {
        let _ = fs::remove_file(tmp);
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;

    fn owned(dir: &str) -> String {
        style_import(dir, true)
    }

    #[test]
    fn quoted_window_control_choices_match_cutefish_scalar_preferences() {
        let controls = |value: &str| format!("[Appearance]\r\nColoredWindowControls={value}\r\n");
        for value in [r#""false""#, r#""FaLsE""#, r#""0""#, r#""""#] {
            assert_eq!(appearance_choice(&controls(value)), Some(false));
        }
        for value in [r#"" false ""#, r#""true""#, "'false'"] {
            assert_eq!(appearance_choice(&controls(value)), Some(true));
        }
    }

    #[test]
    fn service_choice_and_gtk_path_are_independent() {
        let home = Path::new("/registered");
        let c = Config::new(home, Some(OsStr::new("/gtk")), Some(OsStr::new("/gtk-home")));
        assert_eq!(c.service_file, home.join(".config/cutefish/services.conf"));
        assert_eq!(c.gtk_config, Path::new("/gtk"));
        let c = Config::new(home, Some(OsStr::new("relative")), Some(OsStr::new("/gtk-home")));
        assert_eq!(c.gtk_config, Path::new("/gtk-home/.config"));
        assert_eq!(Config::new(home, None, None).gtk_config, home.join(".config"));
        assert_eq!(appearance_choice("[Other]\nColoredWindowControls=false"), None);
        assert_eq!(appearance_choice("[Appearance]\nColoredWindowControls = FALSE"), Some(false));
        assert_eq!(appearance_choice("[Appearance]\nColoredWindowControls=false\nColoredWindowControls=true"), Some(true));
    }

    #[test]
    fn quoted_native_choice_skips_migration_without_rewriting_the_file() {
        let root = std::env::temp_dir().join(format!("nexiloop-quoted-migration-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let config = Config::new(&root, None, None);
        fs::create_dir_all(config.service_file.parent().unwrap()).unwrap();
        let original = b"[Other]\r\nKeep=yes\r\n[Appearance]\r\nColoredWindowControls=\"false\"\r\n";
        fs::write(&config.service_file, original).unwrap();
        assert!(!config.initialize(|| panic!("ignored legacy"), |_| panic!("no setter needed")).unwrap());
        assert_eq!(Config::new(&root, None, None).setting().unwrap(), Some(false));
        assert_eq!(fs::read(&config.service_file).unwrap(), original);
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn insert_after_other_imports_without_touching_body_or_crlf() {
        for dir in ["gtk-3.0", "gtk-4.0"] {
            let ours = owned(dir);
            let head = "\u{feff}@charset \"UTF-8\";\r\n/* */\r\n@import url(\"file:///signed-cutefish;css\");\r\n";
            let body = "\r\n/* user */\r\nlabel { color: red; }";
            let old = format!("{head}{body}");
            let expected = format!("{head}{ours}\r\n{body}");
            assert_eq!(reconcile_css(&old, dir, true), Some(expected.clone()));
            assert_eq!(reconcile_css(&expected, dir, true), None);
            let plain = format!("{head}{}\r\n{body}", style_import(dir, false));
            assert_eq!(reconcile_css(&expected, dir, false), Some(plain.clone()));
            assert_eq!(reconcile_css(&plain, dir, false), None);
            assert_eq!(reconcile_css(&plain, dir, true), Some(expected));
        }
    }

    #[test]
    fn remove_only_exact_active_owned_imports() {
        let ours = owned("gtk-4.0");
        let other = owned("gtk-3.0");
        let inert = format!("/*\n{ours}\n*/\n{other}\nlabel {{color:red;}}\n/*\n{ours}\n*/");
        let duplicated = format!("{ours}\n  {ours}\n{inert}");
        let plain = style_import("gtk-4.0", false);
        assert_eq!(reconcile_css(&duplicated, "gtk-4.0", false), Some(format!("{plain}\n{inert}")));
        assert_eq!(reconcile_css(&duplicated, "gtk-4.0", true), Some(format!("{ours}\n{inert}")));
        let both = format!("{plain}\n{ours}\n{inert}");
        assert_eq!(reconcile_css(&both, "gtk-4.0", true), Some(format!("{ours}\n{inert}")));
    }

    #[test]
    fn files_created_only_as_needed_and_special_paths_not_touched() {
        let root = std::env::temp_dir().join(format!("nexiloop-gtk-lights-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let gtk3 = root.join("gtk-3.0/gtk.css");
        let gtk4 = root.join("gtk-4.0/gtk.css");
        update_gtk_css(&root, "gtk-3.0", false).unwrap();
        let plain3 = format!("{}\n", style_import("gtk-3.0", false));
        assert_eq!(fs::read_to_string(&gtk3).unwrap(), plain3);
        update_gtk_css(&root, "gtk-3.0", true).unwrap();
        assert_eq!(fs::read_to_string(&gtk3).unwrap(), format!("{}\n", owned("gtk-3.0")));
        fs::set_permissions(&gtk3, fs::Permissions::from_mode(0o640)).unwrap();
        update_gtk_css(&root, "gtk-3.0", false).unwrap();
        assert_eq!(fs::read_to_string(&gtk3).unwrap(), plain3);
        assert_eq!(gtk3.metadata().unwrap().permissions().mode() & 0o777, 0o640);
        update_gtk_css(&root, "gtk-4.0", true).unwrap();
        assert_eq!(fs::read_to_string(&gtk4).unwrap(), format!("{}\n", owned("gtk-4.0")));
        assert_eq!(fs::read_to_string(&gtk3).unwrap(), plain3);
        update_gtk_css(&root, "gtk-4.0", false).unwrap();
        assert_eq!(fs::read_to_string(&gtk4).unwrap(), format!("{}\n", style_import("gtk-4.0", false)));
        fs::remove_file(&gtk4).unwrap();
        std::os::unix::fs::symlink(&gtk3, &gtk4).unwrap();
        assert!(update_gtk_css(&root, "gtk-4.0", true).is_err());
        assert!(gtk4.symlink_metadata().unwrap().is_symlink());
        assert_eq!(fs::read_to_string(&gtk3).unwrap(), plain3);
        fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn native_choice_wins_after_migration_and_restart() {
        let root = std::env::temp_dir().join(format!("nexiloop-gtk-migration-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let config = Config::new(&root, None, None);
        fs::create_dir_all(config.service_file.parent().unwrap()).unwrap();
        let settings = "[Other]\r\nKeep=yes\r\n[Appearance]\r\nDarkMode=true\r\n";
        fs::write(&config.service_file, settings).unwrap();
        // Appearance was already false and does not save an unchanged value.
        assert!(!config.initialize(|| Some(false), |v| { assert!(!v); Ok(()) }).unwrap());
        let migrated = fs::read_to_string(&config.service_file).unwrap();
        assert_eq!(migrated, "[Other]\r\nKeep=yes\r\n[Appearance]\r\nColoredWindowControls=false\r\nDarkMode=true\r\n");
        let restarted = Config::new(&root, None, None);
        assert!(!restarted.initialize(|| panic!("explicit native choice should bypass stale legacy"), |_| panic!("no setter")).unwrap());
        fs::write(&config.service_file, migrated.replace("Controls=false", "Controls=true")).unwrap();
        assert!(restarted.initialize(|| Some(false), |_| panic!("do not replay stale legacy")).unwrap());
        fs::remove_file(&config.service_file).unwrap();
        assert!(restarted.initialize(|| None, |choice| { assert!(choice); Ok(()) }).unwrap());
        assert_eq!(restarted.setting().unwrap(), Some(true));
        fs::remove_dir_all(root).unwrap();
    }

}
