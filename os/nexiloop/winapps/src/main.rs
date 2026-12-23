//! nexiloop-winapps (spec §6.17, X5): the Windows layer.
//!
//! * `install FILE.exe|FILE.msi [--name NAME]`: one sandboxed Wine prefix per app
//!   (`~/.local/share/nexiloop/winapps/prefixes/<id>`), the app's recipe (runtimes through winetricks,
//!   DXVK / VKD3D-Proton, DLL overrides, environment), its icon through icoutils, and a launcher in
//!   `~/.local/share/applications` so it shows in Launchpad and the Dock. Installers (MSI, Inno, NSIS) run
//!   silently inside the prefix; a portable program is copied in.
//! * `run ID|FILE.exe`: runs it in its prefix (Wine, or Proton through umu-run when the recipe asks).
//! * Every file gets one of three outcomes: runs; an official Linux build from the catalogue; or installed
//!   with a reason and a report link.
//! * `list`, `catalogue`, `recipes`, `remove ID`, `steam` serve Settings → Windows Apps and the CI track.
//!
//! The sandbox: each prefix has its own registry and C: drive, and the `Z:` drive mapping and the desktop
//! integration links (Documents, Desktop…) are removed so the program only sees its own prefix plus a
//! `Shared` folder under ~/Windows Apps.

mod pe;

use nexiloop_compat_core as core;
use core::{CatalogueEntry, DesktopEntry, Installed, Outcome};
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode, Stdio};

const LAYER: &str = "winapps";

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(default)]
struct Recipe {
    /// winetricks verbs, e.g. vcrun2022, dotnet48, corefonts.
    runtimes: Vec<String>,
    /// Direct3D 9/10/11 through DXVK.
    dxvk: bool,
    /// Direct3D 12 through VKD3D-Proton.
    vkd3d: bool,
    /// Run with Proton through umu-run instead of system Wine.
    proton: bool,
    dll_overrides: Vec<String>,
    env: BTreeMap<String, String>,
    /// Arguments for a silent install, overriding the detected installer's.
    silent_args: Option<Vec<String>>,
    /// The program to launch after install, relative to drive_c.
    program: Option<String>,
}

fn data_dir() -> PathBuf {
    core::data_home().join("nexiloop/winapps")
}

fn share_dirs() -> Vec<PathBuf> {
    let mut v = Vec::new();
    if let Ok(dir) = std::env::var("NEXILOOP_WINAPPS_DATA") {
        v.push(PathBuf::from(dir));
    }
    v.push(PathBuf::from("/usr/share/nexiloop/winapps"));
    v
}

fn catalogue() -> Vec<CatalogueEntry> {
    let mut paths: Vec<PathBuf> = share_dirs().into_iter().map(|d| d.join("catalogue.json")).collect();
    paths.push(core::home().join(".config/nexiloop/winapps-catalogue.json"));
    core::load_catalogue(&paths)
}

fn recipe_for(id: &str) -> Recipe {
    for dir in share_dirs() {
        let path = dir.join("recipes").join(format!("{id}.json"));
        if let Ok(text) = fs::read_to_string(&path) {
            match serde_json::from_str(&text) {
                Ok(r) => return r,
                Err(e) => eprintln!("{}: {e}", path.display()),
            }
        }
    }
    Recipe::default()
}

fn prefix(id: &str) -> PathBuf {
    data_dir().join("prefixes").join(id)
}

fn wine() -> Option<PathBuf> {
    core::which("wine").or_else(|| core::which("wine64")).or_else(|| core::which("/usr/lib/wine/wine64"))
}

/// nexiloopOS ships without Wine (about 700 MB installed): the first Windows app fetches it.
/// `NEXILOOP_WINE_ON_DEMAND=0` turns that off.
fn wine_on_demand() -> bool {
    std::env::var("NEXILOOP_WINE_ON_DEMAND").map(|v| v != "0").unwrap_or(true)
        && core::which("pkexec").is_some()
        && core::which("apt-get").is_some()
}

/// Wine, installed through pkexec + apt-get on first use when it is missing.
fn ensure_wine() -> Result<PathBuf, String> {
    if let Some(w) = wine() {
        return Ok(w);
    }
    if !wine_on_demand() {
        return Err("Windows app support is not installed".into());
    }
    if core::which("notify-send").is_some() {
        let _ = Command::new("notify-send")
            .args(["-a", "Windows Apps", "Getting Windows app support", "The first Windows app needs the Windows app runtime and graphics drivers (about 800 MB). You will be asked for your password."])
            .status();
    }
    // The live image ships without APT package lists (fetched first when missing) and without
    // Vulkan drivers, which DXVK and vkd3d need, and without icoutils (it pulls in Perl, ~55 MB), which
    // extracts program icons. The downloaded packages are cleared afterwards: a live session keeps them in RAM.
    let status = Command::new("pkexec")
        .args([
            "sh",
            "-c",
            "{ ls /var/lib/apt/lists/*_Packages* >/dev/null 2>&1 || apt-get update -q; } && \
             apt-get install -y --no-install-recommends wine wine64 winetricks mesa-vulkan-drivers icoutils && apt-get clean",
        ])
        .env("DEBIAN_FRONTEND", "noninteractive")
        .status()
        .map_err(|e| format!("could not start pkexec: {e}"))?;
    if !status.success() {
        return Err(format!("installing Windows app support failed ({status})"));
    }
    wine().ok_or_else(|| "Windows app support is still not installed".into())
}

fn needs_wine32(info: Option<&pe::PeInfo>) -> bool {
    cfg!(target_arch = "x86_64") && info.is_some_and(|pe| pe.machine == "i386")
}

fn has_wine32() -> bool {
    Path::new("/usr/lib/i386-linux-gnu/wine/i386-unix/ntdll.so").is_file()
}

fn ensure_wine32() -> Result<(), String> {
    if has_wine32() {
        return Ok(());
    }
    if !wine_on_demand() {
        return Err("support for 32-bit Windows apps is not installed".into());
    }
    core::notify("Getting support for older Windows apps",
        "This app needs the 32-bit runtime. You will be asked for your password.", "system-software-install");
    let status = Command::new("pkexec")
        .args(["sh", "-c", "dpkg --add-architecture i386 && apt-get update -q && apt-get install -y --no-install-recommends wine32:i386 && apt-get clean"])
        .status()
        .map_err(|e| format!("could not start pkexec: {e}"))?;
    if !status.success() || !has_wine32() {
        return Err("support for 32-bit Windows apps could not be installed".into());
    }
    Ok(())
}

fn wine_env(c: &mut Command, id: &str, recipe: &Recipe) {
    c.env("WINEPREFIX", prefix(id)).env("WINEDEBUG", "-all").env("WINEARCH", "win64");
    let mut overrides = recipe.dll_overrides.clone();
    if recipe.dxvk {
        overrides.push("d3d9,d3d10core,d3d11,dxgi=n,b".into());
    }
    if recipe.vkd3d {
        overrides.push("d3d12,d3d12core=n,b".into());
    }
    // No menu entries from Wine itself: the launcher is ours.
    overrides.push("winemenubuilder.exe=d".into());
    c.env("WINEDLLOVERRIDES", overrides.join(";"));
    for (k, v) in &recipe.env {
        c.env(k, v);
    }
}

fn wine_command(id: &str, recipe: &Recipe) -> Result<Command, String> {
    if recipe.proton {
        if let Some(umu) = core::which("umu-run") {
            let mut c = Command::new(umu);
            c.env("GAMEID", format!("umu-{id}")).env("PROTONPATH", "GE-Proton");
            wine_env(&mut c, id, recipe);
            return Ok(c);
        }
    }
    let w = ensure_wine()?;
    let mut c = Command::new(w);
    wine_env(&mut c, id, recipe);
    Ok(c)
}

/// Creates the prefix and cuts it off from the home folder.
fn make_prefix(id: &str, recipe: &Recipe) -> Result<(), String> {
    let p = prefix(id);
    if !p.join("system.reg").exists() {
        ensure_wine()?;
        fs::create_dir_all(&p).map_err(|e| e.to_string())?;
        let mut c = Command::new(core::which("wineboot").map(|_| "wineboot".into()).unwrap_or_else(|| wine().unwrap_or_default().display().to_string()));
        if c.get_program() != "wineboot" {
            c.arg("wineboot");
        }
        c.arg("-i");
        wine_env(&mut c, id, recipe);
        // No Wine Mono / Gecko download prompts: a recipe that needs .NET asks for it (dotnet48).
        let base = c.get_envs().find(|(k, _)| *k == "WINEDLLOVERRIDES").and_then(|(_, v)| v).map(|v| v.to_string_lossy().to_string()).unwrap_or_default();
        c.env("WINEDLLOVERRIDES", format!("{base};mscoree=;mshtml="));
        let status = c.stdout(Stdio::null()).stderr(Stdio::null()).status().map_err(|e| format!("wineboot: {e}"))?;
        if !status.success() {
            return Err(format!("wineboot failed ({status})"));
        }
        let _ = Command::new("wineserver").env("WINEPREFIX", &p).arg("-w").status();
    }
    sandbox(&p);
    Ok(())
}

fn sandbox(p: &Path) {
    // Z: is the whole filesystem; drop it.
    let _ = fs::remove_file(p.join("dosdevices/z:"));
    let shared = core::home().join("Windows Apps/Shared");
    let _ = fs::create_dir_all(&shared);
    // The user folders Wine links to $HOME become plain folders, except Documents which goes to Shared.
    if let Ok(users) = fs::read_dir(p.join("drive_c/users")) {
        for user in users.flatten() {
            for name in ["Desktop", "Downloads", "Music", "Pictures", "Videos", "Templates", "Documents"] {
                let link = user.path().join(name);
                if link.is_symlink() {
                    let _ = fs::remove_file(&link);
                    if name == "Documents" {
                        let _ = std::os::unix::fs::symlink(&shared, &link);
                    } else {
                        let _ = fs::create_dir_all(&link);
                    }
                }
            }
        }
    }
}

/// Copies DXVK / VKD3D-Proton DLLs from the system packages into the prefix.
fn install_translation_layers(id: &str, recipe: &Recipe) -> Vec<String> {
    let mut notes = Vec::new();
    let sys32 = prefix(id).join("drive_c/windows/system32");
    let sets: [(bool, &str, &[&str], &[&str]); 2] = [
        (recipe.dxvk, "dxvk", &["d3d9.dll", "d3d10core.dll", "d3d11.dll", "dxgi.dll"], &["/usr/lib/dxvk/x64", "/usr/lib/x86_64-linux-gnu/dxvk", "/usr/share/dxvk/x64", "/usr/lib/dxvk/wine64-development", "/usr/lib/dxvk/wine64"]),
        (recipe.vkd3d, "vkd3d-proton", &["d3d12.dll", "d3d12core.dll"], &["/usr/lib/vkd3d-proton/x64", "/usr/share/vkd3d-proton/x64", "/usr/lib/x86_64-linux-gnu/vkd3d-proton"]),
    ];
    for (wanted, name, dlls, dirs) in sets {
        if !wanted {
            continue;
        }
        match dirs.iter().map(Path::new).find(|d| d.join(dlls[0]).is_file()) {
            Some(dir) => {
                for dll in dlls {
                    if dir.join(dll).is_file() {
                        let _ = fs::copy(dir.join(dll), sys32.join(dll));
                    }
                }
                notes.push(format!("{name} from {}", dir.display()));
            }
            None => notes.push(format!("{name} requested but not installed (Wine's own Direct3D is used)")),
        }
    }
    notes
}

fn winetricks(id: &str, recipe: &Recipe) -> Vec<String> {
    if recipe.runtimes.is_empty() {
        return vec![];
    }
    let Some(tool) = core::which("winetricks") else {
        return vec![format!("runtimes {:?} need winetricks", recipe.runtimes)];
    };
    let mut c = Command::new(tool);
    c.arg("-q").args(&recipe.runtimes);
    wine_env(&mut c, id, recipe);
    match c.status() {
        Ok(s) if s.success() => vec![format!("runtimes {}", recipe.runtimes.join(", "))],
        _ => vec![format!("runtimes {} failed to install", recipe.runtimes.join(", "))],
    }
}

/// Extracts the largest icon of `exe` with icoutils (wrestool + icotool) to a PNG.
fn extract_icon(exe: &Path, id: &str) -> Option<PathBuf> {
    if core::which("wrestool").is_none() || core::which("icotool").is_none() {
        return None;
    }
    let dir = data_dir().join("icons");
    fs::create_dir_all(&dir).ok()?;
    let ico = dir.join(format!("{id}.ico"));
    let out = Command::new("wrestool").args(["-x", "-t", "14"]).arg(exe).output().ok()?;
    if out.stdout.len() < 6 {
        return None;
    }
    fs::write(&ico, &out.stdout).ok()?;
    // Pick the biggest image in the .ico.
    let list = Command::new("icotool").arg("-l").arg(&ico).output().ok()?;
    let mut best: Option<(u32, u32, String)> = None; // (width, bit depth, index)
    for line in String::from_utf8_lossy(&list.stdout).lines() {
        let field = |k: &str| line.split_whitespace().find_map(|w| w.strip_prefix(k)).map(str::to_string);
        let (Some(index), Some(width)) = (field("--index="), field("--width=")) else { continue };
        let width: u32 = width.parse().unwrap_or(0);
        let depth: u32 = field("--bit-depth=").and_then(|d| d.parse().ok()).unwrap_or(0);
        if best.as_ref().map(|b| (width, depth) > (b.0, b.1)).unwrap_or(true) {
            best = Some((width, depth, index));
        }
    }
    let png = dir.join(format!("{id}.png"));
    let mut c = Command::new("icotool");
    c.arg("-x");
    if let Some((_, _, index)) = &best {
        c.arg(format!("--index={index}"));
    }
    let ok = c.arg("-o").arg(&png).arg(&ico).status().map(|s| s.success()).unwrap_or(false);
    let _ = fs::remove_file(&ico);
    (ok && png.is_file()).then_some(png)
}

fn assess(info: Option<&pe::PeInfo>, product: &str) -> Outcome {
    let rows = catalogue();
    let row = core::lookup(&rows, product);
    let linux = row.and_then(|r| r.linux.clone().map(|how| Outcome::LinuxBuild { name: r.name.clone(), how }));
    let reason = match info {
        None => Some("it is not a Windows program".to_string()),
        Some(i) if i.machine == "arm64" || i.machine == "arm" => Some(format!("it is built only for Windows on {}", i.machine)),
        Some(_) if wine().is_none() && !wine_on_demand() => Some("Windows app support is not installed".to_string()),
        Some(_) => row.filter(|r| r.status.as_deref() == Some("broken")).map(|r| format!("known not to work on our Windows layer yet{}", r.notes.as_ref().map(|n| format!(": {n}")).unwrap_or_default())),
    };
    match (reason, linux) {
        (None, Some(l)) if row.map(|r| r.status.as_deref() != Some("runs")).unwrap_or(true) => l,
        (None, _) => Outcome::Runs { backend: "wine".into() },
        (Some(_), Some(l)) => l,
        (Some(r), None) => Outcome::unsupported(r),
    }
}

/// The newest `.exe` under Program Files, skipping uninstallers, after an installer ran.
fn find_installed_program(id: &str, before: &[PathBuf]) -> Option<PathBuf> {
    let drive = prefix(id).join("drive_c");
    let mut found = Vec::new();
    for root in ["Program Files", "Program Files (x86)", "users"] {
        collect_exes(&drive.join(root), 5, &mut found);
    }
    found.retain(|p| !before.contains(p));
    found.retain(|p| {
        let n = p.file_name().unwrap().to_string_lossy().to_ascii_lowercase();
        !(n.starts_with("unins") || n.contains("uninst") || n.contains("update") || n.contains("crash") || n.contains("helper"))
    });
    found.sort_by_key(|p| std::cmp::Reverse(fs::metadata(p).map(|m| m.len()).unwrap_or(0)));
    found.into_iter().next()
}

fn collect_exes(dir: &Path, depth: usize, out: &mut Vec<PathBuf>) {
    let Ok(entries) = fs::read_dir(dir) else { return };
    for e in entries.flatten() {
        let p = e.path();
        if e.file_type().map(|t| t.is_symlink()).unwrap_or(true) {
            continue;
        }
        if p.is_dir() {
            if depth > 0 {
                collect_exes(&p, depth - 1, out);
            }
        } else if p.extension().map(|x| x.eq_ignore_ascii_case("exe")).unwrap_or(false) {
            out.push(p);
        }
    }
}

fn install(file: &Path, name: Option<&str>) -> Result<Installed, String> {
    let stem = file.file_stem().and_then(|s| s.to_str()).unwrap_or("app");
    let display = name.map(str::to_string).unwrap_or_else(|| {
        // "putty-64bit-0.81-installer" → "putty"
        let first = stem.split(|c: char| c == '_' || c == '-' || c == ' ' || c == '.').next().unwrap_or(stem);
        let mut s = first.to_string();
        if let Some(c) = s.get_mut(0..1) {
            c.make_ascii_uppercase();
        }
        s
    });
    let id = core::slug(&display);
    let msi = file.extension().map(|e| e.eq_ignore_ascii_case("msi")).unwrap_or(false);
    let bytes = fs::read(file).map_err(|e| format!("{}: {e}", file.display()))?;
    let info = if msi { None } else { pe::parse(&bytes) };
    let mut outcome = if msi { assess(Some(&pe::PeInfo { machine: "x86_64", gui: true, dotnet: false, installer: Some("msi") }), &id) } else { assess(info.as_ref(), &id) };
    let recipe = recipe_for(&id);
    let mut notes: Vec<String> = Vec::new();
    let mut program: Option<PathBuf> = None;

    if matches!(outcome, Outcome::Runs { .. }) {
        if needs_wine32(info.as_ref()) {
            ensure_wine()?;
            ensure_wine32()?;
        }
        make_prefix(&id, &recipe)?;
        notes.extend(winetricks(&id, &recipe));
        notes.extend(install_translation_layers(&id, &recipe));
        let drive = prefix(&id).join("drive_c");
        let mut before = Vec::new();
        for root in ["Program Files", "Program Files (x86)", "users"] {
            collect_exes(&drive.join(root), 5, &mut before);
        }
        let installer = if msi { Some("msi") } else { info.as_ref().and_then(|i| i.installer) };
        if let Some(kind) = installer {
            let silent: Vec<String> = recipe.silent_args.clone().unwrap_or_else(|| match kind {
                "inno" => vec!["/VERYSILENT".into(), "/SUPPRESSMSGBOXES".into(), "/NORESTART".into(), "/SP-".into()],
                "nsis" => vec!["/S".into()],
                "installshield" => vec!["/s".into(), "/v/qn".into()],
                _ => vec![],
            });
            let mut c = wine_command(&id, &recipe)?;
            let staging = drive.join("nexiloop-setup");
            fs::create_dir(&staging).map_err(|e| format!("could not stage the installer: {e}"))?;
            let status = (|| {
                let leaf = file.file_name().ok_or("the installer has no file name")?;
                fs::copy(file, staging.join(leaf)).map_err(|e| format!("could not copy the installer: {e}"))?;
                let inside = format!("C:\\nexiloop-setup\\{}", leaf.to_string_lossy());
                if msi {
                    c.arg("msiexec").arg("/i").arg(&inside).arg("/qn");
                } else {
                    c.arg(&inside).args(&silent);
                }
                c.status().map_err(|e| e.to_string())
            })();
            let _ = fs::remove_dir_all(&staging);
            let status = status?;
            notes.push(format!("{kind} installer exited {status}"));
            program = recipe.program.as_ref().map(|p| drive.join(p)).filter(|p| p.is_file()).or_else(|| find_installed_program(&id, &before));
            if program.is_none() {
                outcome = Outcome::unsupported("the installer finished but left no program to start");
            }
        } else {
            let dir = drive.join("Program Files").join(&display);
            fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
            let target = dir.join(file.file_name().unwrap());
            fs::copy(file, &target).map_err(|e| e.to_string())?;
            program = Some(target);
        }
        let _ = Command::new("wineserver").env("WINEPREFIX", prefix(&id)).arg("-w").status();
    }

    let icon_source = program.clone().unwrap_or_else(|| file.to_path_buf());
    let icon = extract_icon(&icon_source, &id).or_else(|| extract_icon(file, &id));
    let icon_name = icon.as_ref().map(|p| p.display().to_string()).unwrap_or_else(|| "wine".into());
    let wm_class = program.as_ref().and_then(|p| p.file_name()).map(|n| n.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
    let exec = format!("nexiloop-winapps run {}", core::exec_quote(&id));
    let desktop = core::write_desktop_entry(&DesktopEntry {
        id: &format!("nexiloop-win-{id}"),
        name: &display,
        comment: "Windows app",
        exec,
        icon: Some(&icon_name),
        categories: "Wine;",
        extra: vec![("StartupWMClass".into(), wm_class), ("X-Nexiloop-Layer".into(), "winapps".into())],
    })
    .map_err(|e| e.to_string())?;

    let entry = Installed {
        id: id.clone(),
        name: display,
        path: program.as_ref().map(|p| p.display().to_string()).unwrap_or_else(|| file.display().to_string()),
        icon: icon.map(|p| p.display().to_string()),
        version: None,
        outcome,
        detail: serde_json::json!({
            "prefix": prefix(&id),
            "pe": info,
            "recipe": recipe,
            "notes": notes,
            "desktop": desktop,
            "source": file,
        }),
    };
    core::record(LAYER, entry.clone()).map_err(|e| e.to_string())?;
    Ok(entry)
}

fn run(target: &str, args: &[String]) -> ExitCode {
    let all = core::load_registry(LAYER);
    let entry = all.iter().find(|e| e.id == target).cloned();
    let entry = match entry {
        Some(e) => e,
        None if Path::new(target).is_file() => match install(Path::new(target), None) {
            Ok(e) => e,
            Err(e) => {
                core::notify("Couldn't open this Windows app", &e, "dialog-error");
                return ExitCode::FAILURE;
            }
        },
        None => {
            eprintln!("nexiloop-winapps: no app {target}");
            return ExitCode::FAILURE;
        }
    };
    match &entry.outcome {
        Outcome::Runs { .. } => {
            let recipe = recipe_for(&entry.id);
            let mut c = match wine_command(&entry.id, &recipe) {
                Ok(c) => c,
                Err(e) => {
                    core::notify(&format!("Can't open {}", entry.name), &e, "dialog-error");
                    return ExitCode::FAILURE;
                }
            };
            let program = PathBuf::from(&entry.path);
            if let Some(dir) = program.parent() {
                c.current_dir(dir);
            }
            c.arg(&program).args(args);
            let started = std::time::Instant::now();
            match c.status() {
                Ok(s) if !s.success() && started.elapsed().as_secs() < 5 => {
                    core::notify(&format!("{} quit unexpectedly", entry.name), &format!("It ended with {s}. Report it: {}", core::REPORT_URL), "dialog-warning");
                    ExitCode::FAILURE
                }
                _ => ExitCode::SUCCESS,
            }
        }
        Outcome::LinuxBuild { name, how } => {
            core::notify(&format!("{} has a Linux version", entry.name), &format!("{name} is available for nexiloop: {how}"), "dialog-information");
            ExitCode::from(3)
        }
        Outcome::Unsupported { reason, report } => {
            core::notify(&format!("{} can't run here", entry.name), &format!("{reason}. Report: {report}"), "dialog-warning");
            ExitCode::from(4)
        }
    }
}

fn print_json<T: Serialize>(value: &T) {
    println!("{}", serde_json::to_string_pretty(value).unwrap());
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let usage = || {
        eprintln!("usage: nexiloop-winapps install FILE.exe|FILE.msi [--name NAME]\n       nexiloop-winapps run ID|FILE.exe [ARGS…]\n       nexiloop-winapps inspect FILE.exe | list | catalogue | recipes | remove ID | steam");
        ExitCode::from(2)
    };
    let Some(command) = args.first() else { return usage() };
    match (command.as_str(), args.get(1)) {
        ("install", Some(file)) => {
            let name = args.iter().position(|a| a == "--name").and_then(|i| args.get(i + 1)).map(String::as_str);
            match install(Path::new(file), name) {
                Ok(e) => {
                    println!("{}\t{}\t{}", e.name, e.path, e.outcome.summary());
                    core::notify(&format!("{} installed", e.name), &e.outcome.summary(), "system-software-install");
                    ExitCode::SUCCESS
                }
                Err(e) => {
                    eprintln!("nexiloop-winapps: {e}");
                    core::notify("Couldn't install", &e, "dialog-error");
                    ExitCode::FAILURE
                }
            }
        }
        ("run", Some(target)) => run(target, &args[2..]),
        ("inspect", Some(file)) => {
            let info = fs::read(file).ok().and_then(|b| pe::parse(&b));
            let stem = Path::new(file).file_stem().and_then(|s| s.to_str()).unwrap_or("");
            print_json(&serde_json::json!({ "pe": info, "outcome": assess(info.as_ref(), &core::slug(stem)) }));
            ExitCode::SUCCESS
        }
        ("scan", _) => {
            // Forget programs whose prefix or executable is gone (deleted by hand), with their
            // Launchpad entries; run at login by nexiloop-compat-scan.service.
            for e in core::load_registry(LAYER) {
                if !Path::new(&e.path).exists() && core::forget(LAYER, &e.id).unwrap_or(false) {
                    let _ = fs::remove_file(core::data_home().join("applications").join(format!("nexiloop-win-{}.desktop", e.id)));
                    println!("{}\t{}\tforgotten (gone)", e.name, e.path);
                }
            }
            ExitCode::SUCCESS
        }
        ("list", _) => {
            print_json(&core::load_registry(LAYER));
            ExitCode::SUCCESS
        }
        ("catalogue", _) => {
            print_json(&catalogue());
            ExitCode::SUCCESS
        }
        ("recipes", _) => {
            let mut names = Vec::new();
            for dir in share_dirs() {
                if let Ok(entries) = fs::read_dir(dir.join("recipes")) {
                    names.extend(entries.flatten().filter_map(|e| e.path().file_stem().map(|s| s.to_string_lossy().to_string())));
                }
            }
            names.sort();
            names.dedup();
            print_json(&names);
            ExitCode::SUCCESS
        }
        ("remove", Some(id)) => {
            let _ = fs::remove_dir_all(prefix(id));
            let _ = fs::remove_file(core::data_home().join(format!("applications/nexiloop-win-{id}.desktop")));
            let _ = fs::remove_file(data_dir().join(format!("icons/{id}.png")));
            if core::forget(LAYER, id).unwrap_or(false) { ExitCode::SUCCESS } else { ExitCode::FAILURE }
        }
        ("steam", _) => {
            // Steam + Proton on request: Debian's steam-installer from contrib.
            if core::which("steam").is_some() {
                let _ = Command::new("steam").spawn();
                ExitCode::SUCCESS
            } else {
                core::notify("Steam isn't installed", "Install it with: sudo apt install steam-installer (contrib, i386 enabled). Proton comes with Steam.", "dialog-information");
                ExitCode::from(3)
            }
        }
        _ => usage(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_x86_installers_need_debian_i386_support() {
        let pe = |machine| pe::PeInfo { machine, gui: true, dotnet: false, installer: Some("inno") };
        assert_eq!(needs_wine32(Some(&pe("i386"))), cfg!(target_arch = "x86_64"));
        assert!(!needs_wine32(Some(&pe("x86_64"))));
        assert!(!needs_wine32(None));
    }

    #[test]
    fn non_pe_files_are_unsupported_with_a_reason() {
        match assess(None, "nothing") {
            Outcome::Unsupported { reason, report } => {
                assert!(reason.contains("not a Windows program"));
                assert!(report.starts_with("https://"));
            }
            other => panic!("{other:?}"),
        }
    }

    #[test]
    fn arm64_only_programs_get_a_reason() {
        let info = pe::PeInfo { machine: "arm64", gui: true, dotnet: false, installer: None };
        assert!(matches!(assess(Some(&info), "x"), Outcome::Unsupported { .. }));
    }

    #[test]
    fn recipes_parse_with_defaults() {
        let r: Recipe = serde_json::from_str(r#"{"dxvk": true}"#).unwrap();
        assert!(r.dxvk && !r.vkd3d && r.runtimes.is_empty());
    }
}
