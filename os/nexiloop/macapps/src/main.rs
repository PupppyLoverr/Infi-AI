//! nexiloop-macapps (spec §6.17, X4): the Mac layer.
//!
//! * `install <file.dmg|App.app|file.pkg>` puts the bundle in `~/Applications`, where Cutefish's application
//!   registry lists it in Launchpad and the Dock with its own icon, and records one of the three outcomes.
//! * `run <App.app> [args…]` is the bundle handler (`nexiloop-macapps.desktop`, `application/x-apple-app`):
//!   it runs the bundle on the chosen backend, offers the official Linux build, or explains why it cannot run.
//! * `inspect`, `list`, `backends`, `catalogue`, `remove` serve Settings → Mac Apps and the compatibility CI.
//!
//! Backends sit behind [`Backend`]: Reef (Cutefish's own Mac compatibility layer, BSD-3-Clause, published in
//! the `reef` APT suite) and Darling (GPL-3). `~/.config/nexiloop/macapps.conf` `backend=auto|reef|darling`.

mod macho;

use nexiloop_compat_core as core;
use core::{CatalogueEntry, Installed, Outcome};
use serde::Serialize;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

const LAYER: &str = "macapps";

#[derive(Debug, Clone, Serialize)]
struct Bundle {
    path: PathBuf,
    id: String,
    name: String,
    version: Option<String>,
    executable: Option<PathBuf>,
    icon: Option<PathBuf>,
    minimum_macos: Option<String>,
    architectures: Vec<String>,
    #[serde(skip)]
    cpus: Vec<u32>,
}

fn read_bundle(path: &Path) -> Result<Bundle, String> {
    let info = path.join("Contents/Info.plist");
    let value = plist::Value::from_file(&info).map_err(|e| format!("{}: {e}", info.display()))?;
    let dict = value.as_dictionary().ok_or("Info.plist is not a dictionary")?;
    let get = |key: &str| dict.get(key).and_then(|v| v.as_string()).map(str::to_string);
    let stem = path.file_stem().and_then(|s| s.to_str()).unwrap_or("App").to_string();
    let name = get("CFBundleDisplayName").or_else(|| get("CFBundleName")).unwrap_or_else(|| stem.clone());
    let id = get("CFBundleIdentifier").unwrap_or_else(|| format!("local.{}", core::slug(&stem)));
    let executable = get("CFBundleExecutable")
        .map(|exe| path.join("Contents/MacOS").join(exe))
        .filter(|p| p.is_file());
    let cpus = executable.as_ref().and_then(|exe| fs::read(exe).ok()).map(|b| macho::architectures(&b)).unwrap_or_default();
    let icon = get("CFBundleIconFile").map(|file| {
        let mut p = path.join("Contents/Resources").join(&file);
        if p.extension().is_none() {
            p.set_extension("icns");
        }
        p
    }).filter(|p| p.is_file());
    Ok(Bundle {
        path: path.to_path_buf(),
        id,
        name,
        version: get("CFBundleShortVersionString").or_else(|| get("CFBundleVersion")),
        executable,
        icon,
        minimum_macos: get("LSMinimumSystemVersion"),
        architectures: cpus.iter().map(|c| macho::cpu_name(*c).to_string()).collect(),
        cpus,
    })
}

// ---------------------------------------------------------------- backends

trait Backend {
    fn name(&self) -> &'static str;
    fn available(&self) -> bool;
    /// The CPUs whose code it runs.
    fn cpus(&self) -> Vec<u32>;
    fn command(&self, bundle: &Bundle, args: &[String]) -> Command;
    /// Runs a `.pkg` installer, when the backend can.
    fn install_pkg(&self, _pkg: &Path) -> Option<Command> {
        None
    }
}

struct Reef;
impl Backend for Reef {
    fn name(&self) -> &'static str {
        "reef"
    }
    fn available(&self) -> bool {
        core::which("reef").is_some()
    }
    fn cpus(&self) -> Vec<u32> {
        vec![macho::host_cpu()]
    }
    fn command(&self, bundle: &Bundle, args: &[String]) -> Command {
        let mut c = Command::new("reef");
        c.arg(&bundle.path).args(args);
        c
    }
}

struct Darling;
impl Darling {
    /// Darling sees the host's root at /Volumes/SystemRoot.
    fn inside(path: &Path) -> String {
        format!("/Volumes/SystemRoot{}", path.display())
    }
}
impl Backend for Darling {
    fn name(&self) -> &'static str {
        "darling"
    }
    fn available(&self) -> bool {
        core::which("darling").is_some()
    }
    fn cpus(&self) -> Vec<u32> {
        vec![macho::CPU_X86_64, macho::CPU_I386]
    }
    fn command(&self, bundle: &Bundle, args: &[String]) -> Command {
        let mut c = Command::new("darling");
        c.arg("shell");
        match &bundle.executable {
            Some(exe) => c.arg(Darling::inside(exe)),
            None => c.arg("open").arg(Darling::inside(&bundle.path)),
        };
        c.args(args);
        c
    }
    fn install_pkg(&self, pkg: &Path) -> Option<Command> {
        let mut c = Command::new("darling");
        c.args(["shell", "installer", "-pkg"]).arg(Darling::inside(pkg)).args(["-target", "/"]);
        Some(c)
    }
}

fn config_backend() -> String {
    let path = core::home().join(".config/nexiloop/macapps.conf");
    fs::read_to_string(path)
        .ok()
        .and_then(|text| {
            text.lines().find_map(|line| line.trim().strip_prefix("backend=").map(|v| v.trim().to_string()))
        })
        .unwrap_or_else(|| "auto".into())
}

fn backends() -> Vec<Box<dyn Backend>> {
    let all: Vec<Box<dyn Backend>> = vec![Box::new(Reef), Box::new(Darling)];
    let wanted = config_backend();
    let mut chosen: Vec<Box<dyn Backend>> = Vec::new();
    for b in all {
        if wanted == "auto" || b.name() == wanted {
            chosen.push(b);
        }
    }
    chosen
}

// ---------------------------------------------------------------- outcomes

fn catalogue() -> Vec<CatalogueEntry> {
    let mut paths = vec![PathBuf::from("/usr/share/nexiloop/macapps/catalogue.json")];
    if let Ok(dir) = std::env::var("NEXILOOP_MACAPPS_DATA") {
        paths.insert(0, PathBuf::from(dir).join("catalogue.json"));
    }
    paths.push(core::home().join(".config/nexiloop/macapps-catalogue.json"));
    core::load_catalogue(&paths)
}

/// Decides the outcome for a bundle, first match wins: runs on a backend, else an official Linux build, else a reason.
fn assess(bundle: &Bundle) -> (Outcome, Option<Box<dyn Backend>>) {
    let catalogue = catalogue();
    let row = core::lookup(&catalogue, &bundle.id).cloned();
    let linux = row.as_ref().and_then(|r| r.linux.clone().map(|how| Outcome::LinuxBuild { name: r.name.clone(), how }));
    let broken = row.as_ref().and_then(|r| (r.status.as_deref() == Some("broken")).then(|| r.notes.clone().unwrap_or_default()));

    let reason = if bundle.executable.is_none() {
        "the bundle has no executable (Contents/MacOS is empty or CFBundleExecutable is wrong)".to_string()
    } else if bundle.cpus.is_empty() {
        "its executable is not a Mac program (no Mach-O header)".to_string()
    } else if let Some(notes) = broken {
        format!("known not to work on our Mac layer yet{}", if notes.is_empty() { String::new() } else { format!(": {notes}") })
    } else {
        let available: Vec<Box<dyn Backend>> = backends().into_iter().filter(|b| b.available()).collect();
        if available.is_empty() {
            "no Mac app runtime is installed (install cutefish-reef or darling)".to_string()
        } else {
            for b in available {
                if bundle.cpus.iter().any(|c| b.cpus().contains(c)) {
                    let outcome = Outcome::Runs { backend: b.name().to_string() };
                    return (outcome, Some(b));
                }
            }
            format!(
                "it is built only for {} and this computer runs {}",
                bundle.architectures.join(" + "),
                macho::cpu_name(macho::host_cpu())
            )
        }
    };
    (linux.unwrap_or_else(|| Outcome::unsupported(reason)), None)
}

// ---------------------------------------------------------------- install

fn applications_dir() -> PathBuf {
    std::env::var_os("NEXILOOP_MAC_APPLICATIONS").map(PathBuf::from).unwrap_or_else(|| core::home().join("Applications"))
}

fn find_apps(root: &Path, depth: usize, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(root) else { return };
    for entry in entries.flatten() {
        let p = entry.path();
        let is_link = entry.file_type().map(|t| t.is_symlink()).unwrap_or(true);
        if is_link || !p.is_dir() {
            continue;
        }
        if p.extension().and_then(|e| e.to_str()) == Some("app") && p.join("Contents/Info.plist").is_file() {
            out.push(p);
        } else if depth > 0 && !p.file_name().map(|n| n.to_string_lossy().starts_with('.')).unwrap_or(false) {
            find_apps(&p, depth - 1, out);
        }
    }
}

/// Registers every bundle in ~/Applications (one level of folders deep) that the registry does not
/// list yet, e.g. one copied there by hand or by Files; returns the new entries. Run at login by
/// nexiloop-compat-scan.service.
fn scan() -> Vec<Installed> {
    let known: std::collections::HashSet<String> = core::load_registry(LAYER).into_iter().map(|e| e.path).collect();
    let mut found = Vec::new();
    find_apps(&applications_dir(), 1, &mut found);
    found.sort();
    found
        .into_iter()
        .filter(|p| !known.contains(&p.display().to_string()))
        .filter_map(|p| install_bundle(&p).ok())
        .collect()
}

fn scratch(name: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!("nexiloop-macapps-{}-{}", std::process::id(), core::slug(name)));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(&dir).ok();
    dir
}

/// Opens a disk image read-only and returns the directory holding its files.
/// 7-Zip reads UDIF (zlib/bzip2/lzfse/ADC) images with HFS+ or APFS inside without root or a loop device.
fn open_dmg(dmg: &Path) -> Result<PathBuf, String> {
    let out = scratch(&dmg.file_name().unwrap_or_default().to_string_lossy());
    for tool in ["7zz", "7z"] {
        if core::which(tool).is_none() {
            continue;
        }
        let status = Command::new(tool)
            .arg("x").arg("-y").arg("-bso0").arg("-bsp0").arg(format!("-o{}", out.display())).arg(dmg)
            .status()
            .map_err(|e| e.to_string())?;
        // 7-Zip exits 2 for the warning "there are data after the end of archive"; the files are out.
        if status.success() || status.code() == Some(2) {
            return Ok(out);
        }
    }
    Err("could not open the disk image (install 7zip)".into())
}

/// Extracts the payload of a flat `.pkg` (xar + cpio) without Darling.
fn open_pkg(pkg: &Path) -> Result<PathBuf, String> {
    let out = scratch(&pkg.file_name().unwrap_or_default().to_string_lossy());
    let tool = ["7zz", "7z"].into_iter().find(|t| core::which(t).is_some()).ok_or("install 7zip to open .pkg files")?;
    let ok = Command::new(tool).arg("x").arg("-y").arg("-bso0").arg(format!("-o{}", out.display())).arg(pkg).status().map(|s| s.success()).unwrap_or(false);
    if !ok {
        return Err("not a flat installer package".into());
    }
    // Every Payload is a gzip'd cpio archive (pbzx payloads need Darling's installer).
    let mut payloads = Vec::new();
    collect_named(&out, "Payload", &mut payloads);
    let root = out.join("root");
    fs::create_dir_all(&root).ok();
    for payload in payloads {
        let script = format!("cd {} && (gzip -dc {} 2>/dev/null || cat {}) | cpio -idm --quiet", sh(&root), sh(&payload), sh(&payload));
        let _ = Command::new("sh").arg("-c").arg(script).status();
    }
    Ok(root)
}

fn sh(p: &Path) -> String {
    format!("'{}'", p.display().to_string().replace('\'', "'\\''"))
}

fn collect_named(dir: &Path, name: &str, out: &mut Vec<PathBuf>) {
    if let Ok(entries) = fs::read_dir(dir) {
        for e in entries.flatten() {
            let p = e.path();
            if p.is_dir() {
                collect_named(&p, name, out);
            } else if p.file_name().map(|n| n == name).unwrap_or(false) {
                out.push(p);
            }
        }
    }
}

fn install_bundle(source: &Path) -> Result<Installed, String> {
    let bundle = read_bundle(source)?;
    let dir = applications_dir();
    fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let target = dir.join(source.file_name().unwrap());
    if target != source {
        if target.exists() {
            fs::remove_dir_all(&target).map_err(|e| format!("could not replace {}: {e}", target.display()))?;
        }
        core::copy_dir(source, &target).map_err(|e| e.to_string())?;
    }
    let bundle = Bundle { path: target.clone(), ..bundle };
    let (outcome, _) = assess(&bundle);
    let entry = Installed {
        id: bundle.id.clone(),
        name: bundle.name.clone(),
        path: target.display().to_string(),
        icon: bundle.icon.as_ref().map(|p| p.display().to_string().replace(&source.display().to_string(), &target.display().to_string())),
        version: bundle.version.clone(),
        outcome,
        detail: serde_json::json!({
            "architectures": bundle.architectures,
            "minimum_macos": bundle.minimum_macos,
        }),
    };
    core::record(LAYER, entry.clone()).map_err(|e| e.to_string())?;
    Ok(entry)
}

fn install(path: &Path) -> Result<Vec<Installed>, String> {
    let ext = path.extension().and_then(|e| e.to_str()).unwrap_or("").to_ascii_lowercase();
    let root = match ext.as_str() {
        "app" => return install_bundle(path).map(|e| vec![e]),
        "dmg" => open_dmg(path)?,
        "pkg" | "mpkg" => {
            if let Some(mut c) = backends().into_iter().find(|b| b.available()).and_then(|b| b.install_pkg(path)) {
                let ok = c.status().map(|s| s.success()).unwrap_or(false);
                if ok {
                    return Ok(vec![]);
                }
            }
            open_pkg(path)?
        }
        _ => return Err(format!("{}: not a .dmg, .app or .pkg", path.display())),
    };
    let mut apps = Vec::new();
    find_apps(&root, 4, &mut apps);
    if apps.is_empty() {
        let _ = fs::remove_dir_all(&root);
        return Err("there is no application in it".into());
    }
    let mut done = Vec::new();
    for app in apps {
        done.push(install_bundle(&app)?);
    }
    if root.starts_with(std::env::temp_dir()) {
        let _ = fs::remove_dir_all(root.ancestors().find(|p| p.parent() == Some(&std::env::temp_dir())).unwrap_or(&root));
    }
    Ok(done)
}

// ---------------------------------------------------------------- run

/// Reef is not on the image (it and libclang-cpp19 are about 136 MB); the first Mac app installs it
/// through pkexec + apt-get, the way Windows Apps gets Wine. `NEXILOOP_REEF_ON_DEMAND=0` turns that off.
fn ensure_runtime(bundle: &Bundle) {
    if bundle.executable.is_none() || bundle.cpus.is_empty() || backends().iter().any(|b| b.available()) {
        return;
    }
    let on_demand = std::env::var("NEXILOOP_REEF_ON_DEMAND").map(|v| v != "0").unwrap_or(true)
        && core::which("pkexec").is_some()
        && core::which("apt-get").is_some();
    if !on_demand {
        return;
    }
    core::notify(
        "Getting Mac app support",
        "The first Mac app needs Reef, the Mac app runtime (about 140 MB). You will be asked for your password.",
        "system-software-install",
    );
    // The live image ships without APT package lists; they are fetched first when missing.
    let installed = Command::new("pkexec")
        .args([
            "sh",
            "-c",
            "{ ls /var/lib/apt/lists/*_Packages* >/dev/null 2>&1 || apt-get update -q; } && \
             apt-get install -y --no-install-recommends cutefish-reef",
        ])
        .env("DEBIAN_FRONTEND", "noninteractive")
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    if !installed {
        core::notify("Mac app support was not installed", "Reef could not be installed. Try again when online.", "dialog-warning");
    }
}

fn run(path: &Path, args: &[String]) -> ExitCode {
    let bundle = match read_bundle(path) {
        Ok(b) => b,
        Err(e) => {
            core::notify("Can't open this app", &e, "dialog-error");
            return ExitCode::FAILURE;
        }
    };
    ensure_runtime(&bundle);
    match assess(&bundle) {
        (Outcome::Runs { .. }, Some(backend)) => {
            let mut command = backend.command(&bundle, args);
            let started = std::time::Instant::now();
            match command.status() {
                Ok(status) if !status.success() && started.elapsed().as_secs() < 5 => {
                    core::notify(
                        &format!("{} quit unexpectedly", bundle.name),
                        &format!("It stopped on {} ({status}). Report it: {}", backend.name(), core::REPORT_URL),
                        "dialog-warning",
                    );
                    ExitCode::FAILURE
                }
                Ok(_) => ExitCode::SUCCESS,
                Err(e) => {
                    core::notify(&format!("Can't open {}", bundle.name), &e.to_string(), "dialog-error");
                    ExitCode::FAILURE
                }
            }
        }
        (Outcome::LinuxBuild { name, how }, _) => {
            core::notify(
                &format!("{} has a Linux version", bundle.name),
                &format!("{name} is available for nexiloop: {how}. Install it from there for the best experience."),
                "dialog-information",
            );
            if let Some(url) = how.strip_prefix("url:") {
                let _ = Command::new("xdg-open").arg(url).spawn();
            }
            ExitCode::from(3)
        }
        (outcome, _) => {
            if let Outcome::Unsupported { reason, report } = &outcome {
                core::notify(&format!("{} can't run on this Mac layer", bundle.name), &format!("{reason}. Report: {report}"), "dialog-warning");
            }
            ExitCode::from(4)
        }
    }
}

fn print_json<T: Serialize>(value: &T) {
    println!("{}", serde_json::to_string_pretty(value).unwrap());
}

fn usage() -> ExitCode {
    eprintln!("usage: nexiloop-macapps install FILE.dmg|App.app|FILE.pkg\n       nexiloop-macapps run App.app [ARGS…]\n       nexiloop-macapps inspect App.app\n       nexiloop-macapps list | scan | backends | catalogue | remove ID");
    ExitCode::from(2)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let Some(command) = args.first() else { return usage() };
    let rest = &args[1..];
    match (command.as_str(), rest.first()) {
        ("scan", _) => {
            for e in scan() {
                println!("{}\t{}\t{}", e.name, e.path, e.outcome.summary());
            }
            ExitCode::SUCCESS
        }
        ("install", Some(path)) => match install(Path::new(path)) {
            Ok(done) => {
                for e in &done {
                    println!("{}\t{}\t{}", e.name, e.path, e.outcome.summary());
                }
                if let Some(first) = done.first() {
                    core::notify(&format!("{} installed", first.name), &first.outcome.summary(), "system-software-install");
                }
                ExitCode::SUCCESS
            }
            Err(e) => {
                eprintln!("nexiloop-macapps: {e}");
                core::notify("Couldn't install", &e, "dialog-error");
                ExitCode::FAILURE
            }
        },
        ("run", Some(path)) => {
            // Launchers pass a .dmg too (MimeType application/x-apple-diskimage): install, then open.
            if path.to_ascii_lowercase().ends_with(".dmg") {
                return match install(Path::new(path)) {
                    Ok(done) if !done.is_empty() => run(Path::new(&done[0].path), &rest[1..]),
                    Ok(_) => ExitCode::SUCCESS,
                    Err(e) => {
                        core::notify("Couldn't open the disk image", &e, "dialog-error");
                        ExitCode::FAILURE
                    }
                };
            }
            run(Path::new(path), &rest[1..])
        }
        ("inspect", Some(path)) => match read_bundle(Path::new(path)) {
            Ok(b) => {
                let (outcome, _) = assess(&b);
                print_json(&serde_json::json!({ "bundle": b, "outcome": outcome }));
                ExitCode::SUCCESS
            }
            Err(e) => {
                eprintln!("{e}");
                ExitCode::FAILURE
            }
        },
        ("list", _) => {
            print_json(&core::load_registry(LAYER));
            ExitCode::SUCCESS
        }
        ("backends", _) => {
            let rows: Vec<_> = [Box::new(Reef) as Box<dyn Backend>, Box::new(Darling)]
                .iter()
                .map(|b| serde_json::json!({"name": b.name(), "available": b.available(),
                    "cpus": b.cpus().iter().map(|c| macho::cpu_name(*c)).collect::<Vec<_>>()}))
                .collect();
            print_json(&serde_json::json!({"preferred": config_backend(), "backends": rows}));
            ExitCode::SUCCESS
        }
        ("catalogue", _) => {
            print_json(&catalogue());
            ExitCode::SUCCESS
        }
        ("remove", Some(id)) => {
            let all = core::load_registry(LAYER);
            if let Some(entry) = all.iter().find(|e| &e.id == id) {
                let _ = fs::remove_dir_all(&entry.path);
            }
            match core::forget(LAYER, id) {
                Ok(true) => ExitCode::SUCCESS,
                _ => ExitCode::FAILURE,
            }
        }
        _ => usage(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn fake_app(dir: &Path, id: &str, cpu: u32) -> PathBuf {
        let app = dir.join("Fake.app");
        fs::create_dir_all(app.join("Contents/MacOS")).unwrap();
        fs::write(
            app.join("Contents/Info.plist"),
            format!(r#"<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>{id}</string>
<key>CFBundleName</key><string>Fake</string>
<key>CFBundleExecutable</key><string>Fake</string>
<key>CFBundleShortVersionString</key><string>1.2</string>
</dict></plist>"#),
        )
        .unwrap();
        let mut exe = vec![0xcf, 0xfa, 0xed, 0xfe];
        exe.extend_from_slice(&cpu.to_le_bytes());
        fs::write(app.join("Contents/MacOS/Fake"), exe).unwrap();
        app
    }

    #[test]
    fn reads_info_plist_and_architectures() {
        let dir = scratch("test-read");
        let app = fake_app(&dir, "com.example.fake", macho::CPU_ARM64);
        let b = read_bundle(&app).unwrap();
        assert_eq!(b.id, "com.example.fake");
        assert_eq!(b.version.as_deref(), Some("1.2"));
        assert_eq!(b.architectures, vec!["arm64"]);
    }

    #[test]
    fn scan_registers_bundles_copied_into_applications_once() {
        let root = scratch("test-scan");
        let apps = root.join("Applications");
        fs::create_dir_all(&apps).unwrap();
        fake_app(&apps, "com.example.scanned", macho::CPU_X86_64);
        std::env::set_var("NEXILOOP_MAC_APPLICATIONS", &apps);
        std::env::set_var("XDG_DATA_HOME", root.join("data"));
        let first = scan();
        assert_eq!(first.len(), 1);
        assert_eq!(first[0].id, "com.example.scanned");
        assert!(scan().is_empty(), "a second scan finds nothing new");
        std::env::remove_var("NEXILOOP_MAC_APPLICATIONS");
        std::env::remove_var("XDG_DATA_HOME");
    }

    #[test]
    fn apple_silicon_only_apps_get_a_reason() {
        let dir = scratch("test-arm");
        let app = fake_app(&dir, "com.example.armonly", macho::CPU_ARM64);
        let b = read_bundle(&app).unwrap();
        let (outcome, backend) = assess(&b);
        assert!(backend.is_none());
        match outcome {
            Outcome::Unsupported { reason, .. } => assert!(reason.contains("arm64") || reason.contains("runtime")),
            other => panic!("{other:?}"),
        }
    }
}
