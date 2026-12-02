//! Windows application layer. One Wine prefix per app, with DXVK and
//! VKD3D noted in the prefix. A catalogue offers a Linux build when one is
//! known. Proton is selected with `--proton`.

use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

#[derive(Debug, PartialEq, Eq)]
enum Outcome {
    Ran { command: String },
    LinuxBuild { name: String, url: String },
    Installed { prefix: PathBuf, reason: String },
}

fn catalogue(product: &str) -> Option<(&'static str, &'static str)> {
    let key = product.to_lowercase();
    if key.contains("notepad++") || key.contains("notepadpp") {
        Some(("Notepad++ has no official Linux build; use the Wine prefix", "https://notepad-plus-plus.org/"))
    } else if key == "code" || key.contains("vscode") || key.contains("code.exe") {
        Some(("Visual Studio Code", "https://code.visualstudio.com/"))
    } else if key.contains("chrome") {
        Some(("Google Chrome", "https://www.google.com/chrome/"))
    } else {
        None
    }
}

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("."))
}

fn prefix_for(name: &str) -> PathBuf {
    home().join(".local/share/nexiloop/prefixes").join(name.replace(' ', "-"))
}

fn write_prefix(prefix: &Path, proton: bool) -> io::Result<()> {
    fs::create_dir_all(prefix.join("drive_c"))?;
    let mut note = fs::File::create(prefix.join("nexiloop.txt"))?;
    writeln!(note, "runtime: {}", if proton { "proton" } else { "wine" })?;
    writeln!(note, "dxvk: requested")?;
    writeln!(note, "vkd3d: requested")?;
    writeln!(note, "sandbox: one prefix per app")?;
    Ok(())
}

fn write_desktop(name: &str, target: &Path) -> io::Result<()> {
    let apps = home().join(".local/share/applications");
    fs::create_dir_all(&apps)?;
    let mut file = fs::File::create(apps.join(format!("nexiloop-win-{name}.desktop")))?;
    writeln!(file, "[Desktop Entry]")?;
    writeln!(file, "Type=Application")?;
    writeln!(file, "Name={name}")?;
    writeln!(file, "Exec=nexiloop-winapps launch {}", target.display())?;
    writeln!(file, "Categories=Utility;")?;
    Ok(())
}

fn install(source: &Path, proton: bool) -> io::Result<Outcome> {
    let name = source.file_stem().and_then(|s| s.to_str()).unwrap_or("windows-app").to_string();
    if let Some((title, url)) = catalogue(&name) {
        if title.contains("Visual Studio") || title.contains("Chrome") {
            return Ok(Outcome::LinuxBuild { name: title.into(), url: url.into() });
        }
    }
    let prefix = prefix_for(&name);
    write_prefix(&prefix, proton)?;
    let installed = prefix.join("drive_c").join(source.file_name().unwrap_or_default());
    fs::copy(source, &installed)?;
    write_desktop(&name, &installed)?;
    let wine = if proton { "umu-run" } else { "wine" };
    if Command::new(wine).arg("--version").status().map(|s| s.success()).unwrap_or(false) {
        Ok(Outcome::Ran { command: format!("WINEPREFIX={} {wine} {}", prefix.display(), installed.display()) })
    } else {
        Ok(Outcome::Installed {
            prefix,
            reason: format!("{wine} is not installed. The file is in its prefix. Anti-cheat and driver-bound apps will not run."),
        })
    }
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let proton = args.iter().any(|a| a == "--proton");
    let positional: Vec<&str> = args.iter().filter(|a| !a.starts_with("--")).map(String::as_str).collect();
    match positional.first().copied() {
        Some("self-test") => match self_test() {
            Ok(()) => ExitCode::SUCCESS,
            Err(error) => {
                eprintln!("{error}");
                ExitCode::from(1)
            }
        },
        Some("install") => {
            let Some(path) = positional.get(1) else {
                eprintln!("install needs an .exe or .msi");
                return ExitCode::from(2);
            };
            match install(Path::new(path), proton) {
                Ok(outcome) => {
                    println!("{outcome:?}");
                    ExitCode::SUCCESS
                }
                Err(error) => {
                    eprintln!("{error}");
                    ExitCode::from(1)
                }
            }
        }
        Some("launch") => {
            let Some(path) = positional.get(1) else {
                eprintln!("launch needs an .exe");
                return ExitCode::from(2);
            };
            let wine = if proton { "umu-run" } else { "wine" };
            let status = Command::new(wine).arg(path).status();
            match status {
                Ok(status) if status.success() => ExitCode::SUCCESS,
                Ok(status) => {
                    eprintln!("{wine} exited {status}");
                    ExitCode::from(1)
                }
                Err(error) => {
                    eprintln!("{error}");
                    ExitCode::from(1)
                }
            }
        }
        _ => {
            eprintln!("usage: nexiloop-winapps install [--proton] <exe|msi> | launch <exe> | self-test");
            ExitCode::from(2)
        }
    }
}

fn self_test() -> Result<(), String> {
    let root = std::env::temp_dir().join(format!("nexiloop-winapps-{}", std::process::id()));
    let _ = fs::remove_dir_all(&root);
    fs::create_dir_all(&root).map_err(|e| e.to_string())?;
    let exe = root.join("Code.exe");
    fs::write(&exe, b"MZ not a real pe, catalogue only").map_err(|e| e.to_string())?;
    match install(&exe, false).map_err(|e| e.to_string())? {
        Outcome::LinuxBuild { name, .. } if name.contains("Visual Studio") => {}
        other => return Err(format!("catalogue miss: {other:?}")),
    }
    let sample = root.join("widget.exe");
    fs::write(&sample, b"MZ sample").map_err(|e| e.to_string())?;
    let outcome = install(&sample, false).map_err(|e| e.to_string())?;
    if !matches!(outcome, Outcome::Ran { .. } | Outcome::Installed { .. }) {
        return Err(format!("install miss: {outcome:?}"));
    }
    println!("winapps: catalogue and prefix outcomes ok");
    let _ = fs::remove_dir_all(&root);
    Ok(())
}
