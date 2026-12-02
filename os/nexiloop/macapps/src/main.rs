//! Mac application layer. Darling runs what it can. A catalogue offers an
//! official Linux build when one is known. Everything else is installed with
//! a written reason. Reef is named as the later backend and is not shipped.

use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

#[derive(Clone, Debug, PartialEq, Eq)]
enum Outcome {
    Ran { command: String },
    LinuxBuild { name: String, url: String },
    Installed { path: PathBuf, reason: String },
}

fn catalogue(bundle_id: &str) -> Option<(&'static str, &'static str)> {
    match bundle_id {
        "com.mitchellh.ghostty" => Some(("Ghostty", "https://ghostty.org/download")),
        "com.microsoft.VSCode" => Some(("Visual Studio Code", "https://code.visualstudio.com/")),
        "com.google.Chrome" => Some(("Google Chrome", "https://www.google.com/chrome/")),
        _ => None,
    }
}

fn home() -> PathBuf {
    std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("."))
}

fn mac_dir() -> PathBuf {
    home().join("Applications (Mac)")
}

fn copy_app(source: &Path, dest_root: &Path) -> io::Result<PathBuf> {
    let name = source.file_name().ok_or_else(|| io::Error::other("missing name"))?;
    let dest = dest_root.join(name);
    if dest.exists() {
        fs::remove_dir_all(&dest)?;
    }
    copy_tree(source, &dest)?;
    Ok(dest)
}

fn copy_tree(from: &Path, to: &Path) -> io::Result<()> {
    fs::create_dir_all(to)?;
    for entry in fs::read_dir(from)? {
        let entry = entry?;
        let target = to.join(entry.file_name());
        if entry.file_type()?.is_dir() {
            copy_tree(&entry.path(), &target)?;
        } else {
            fs::copy(entry.path(), &target)?;
        }
    }
    Ok(())
}

fn find_app(root: &Path) -> Option<PathBuf> {
    if root.extension().and_then(|e| e.to_str()) == Some("app") {
        return Some(root.to_path_buf());
    }
    let entries = fs::read_dir(root).ok()?;
    for entry in entries.flatten() {
        let path = entry.path();
        if path.extension().and_then(|e| e.to_str()) == Some("app") {
            return Some(path);
        }
        if path.is_dir() {
            if let Some(found) = find_app(&path) {
                return Some(found);
            }
        }
    }
    None
}

fn bundle_id(app: &Path) -> Option<String> {
    let plist = app.join("Contents/Info.plist");
    let text = fs::read_to_string(plist).ok()?;
    let key = "<key>CFBundleIdentifier</key>";
    let at = text.find(key)?;
    let rest = &text[at + key.len()..];
    let start = rest.find("<string>")? + "<string>".len();
    let end = rest[start..].find("</string>")?;
    Some(rest[start..start + end].trim().to_string())
}

fn extract_archive(archive: &Path, dest: &Path) -> io::Result<()> {
    fs::create_dir_all(dest)?;
    let name = archive.to_string_lossy().to_lowercase();
    let status = if name.ends_with(".dmg") {
        Command::new("7z").arg("x").arg("-y").arg(archive).arg(format!("-o{}", dest.display())).status()
    } else {
        Command::new("unzip").arg("-o").arg(archive).arg("-d").arg(dest).status()
    };
    match status {
        Ok(status) if status.success() => Ok(()),
        Ok(status) => Err(io::Error::other(format!("extract exited {status}"))),
        Err(error) => Err(error),
    }
}

fn write_desktop(app: &Path, id: Option<&str>) -> io::Result<PathBuf> {
    let title = app.file_stem().and_then(|s| s.to_str()).unwrap_or("Mac App");
    let apps = home().join(".local/share/applications");
    fs::create_dir_all(&apps)?;
    let file = apps.join(format!("nexiloop-mac-{}.desktop", title.replace(' ', "-")));
    let mut out = fs::File::create(&file)?;
    writeln!(out, "[Desktop Entry]")?;
    writeln!(out, "Type=Application")?;
    writeln!(out, "Name={title}")?;
    writeln!(out, "Exec=nexiloop-macapps launch {}", app.display())?;
    writeln!(out, "Comment=Mac app via Darling{}", id.map(|id| format!(" ({id})")).unwrap_or_default())?;
    writeln!(out, "Categories=Utility;")?;
    Ok(file)
}

fn classify(app: &Path) -> Outcome {
    let id = bundle_id(app);
    if let Some(id) = id.as_deref() {
        if let Some((name, url)) = catalogue(id) {
            return Outcome::LinuxBuild { name: name.into(), url: url.into() };
        }
    }
    if Command::new("darling").arg("shell").arg("true").status().map(|s| s.success()).unwrap_or(false) {
        let binary = app.join("Contents/MacOS").read_dir().ok().and_then(|mut dir| dir.next()).and_then(|e| e.ok()).map(|e| e.path());
        if let Some(binary) = binary {
            return Outcome::Ran { command: format!("darling shell {}", binary.display()) };
        }
    }
    Outcome::Installed {
        path: app.to_path_buf(),
        reason: "Darling is not installed or this bundle has no MacOS binary. The .app is in Applications (Mac). Reef is not available.".into(),
    }
}

fn install(source: &Path) -> io::Result<Outcome> {
    fs::create_dir_all(mac_dir())?;
    let app = if source.is_dir() {
        if source.extension().and_then(|e| e.to_str()) == Some("app") {
            copy_app(source, &mac_dir())?
        } else {
            let found = find_app(source).ok_or_else(|| io::Error::other("no .app in directory"))?;
            copy_app(&found, &mac_dir())?
        }
    } else {
        let scratch = std::env::temp_dir().join(format!("nexiloop-mac-{}", std::process::id()));
        let _ = fs::remove_dir_all(&scratch);
        extract_archive(source, &scratch)?;
        let found = find_app(&scratch).ok_or_else(|| io::Error::other("archive has no .app"))?;
        let copied = copy_app(&found, &mac_dir())?;
        let _ = fs::remove_dir_all(&scratch);
        copied
    };
    let _ = write_desktop(&app, bundle_id(&app).as_deref());
    Ok(classify(&app))
}

fn report(outcome: &Outcome) {
    match outcome {
        Outcome::Ran { command } => println!("outcome: runs\n{command}"),
        Outcome::LinuxBuild { name, url } => println!("outcome: linux-build\n{name}\n{url}"),
        Outcome::Installed { path, reason } => println!("outcome: installed\n{}\n{reason}", path.display()),
    }
}

fn main() -> ExitCode {
    let mut args = std::env::args().skip(1);
    match args.next().as_deref() {
        Some("self-test") => match self_test() {
            Ok(()) => ExitCode::SUCCESS,
            Err(error) => {
                eprintln!("{error}");
                ExitCode::from(1)
            }
        },
        Some("install") => {
            let Some(path) = args.next() else {
                eprintln!("install needs a .app, .zip or .dmg");
                return ExitCode::from(2);
            };
            match install(Path::new(&path)) {
                Ok(outcome) => {
                    report(&outcome);
                    ExitCode::SUCCESS
                }
                Err(error) => {
                    eprintln!("{error}");
                    ExitCode::from(1)
                }
            }
        }
        Some("launch") => {
            let Some(path) = args.next() else {
                eprintln!("launch needs an .app");
                return ExitCode::from(2);
            };
            let outcome = classify(Path::new(&path));
            if let Outcome::Ran { command } = &outcome {
                let mut parts = command.split_whitespace();
                let mut cmd = Command::new(parts.next().unwrap_or("darling"));
                cmd.args(parts);
                let _ = cmd.status();
            }
            report(&outcome);
            ExitCode::SUCCESS
        }
        _ => {
            eprintln!("usage: nexiloop-macapps install <app|dmg|zip> | launch <app> | self-test");
            ExitCode::from(2)
        }
    }
}

fn self_test() -> Result<(), String> {
    let root = std::env::temp_dir().join(format!("nexiloop-macapps-{}", std::process::id()));
    let _ = fs::remove_dir_all(&root);
    let app = root.join("Sample.app/Contents/MacOS");
    fs::create_dir_all(&app).map_err(|e| e.to_string())?;
    fs::write(app.join("Sample"), b"#!/bin/sh\necho mac\n").map_err(|e| e.to_string())?;
    let plist = root.join("Sample.app/Contents/Info.plist");
    fs::write(&plist, "<?xml version=\"1.0\"?>\n<plist><dict><key>CFBundleIdentifier</key><string>com.mitchellh.ghostty</string></dict></plist>\n")
        .map_err(|e| e.to_string())?;
    let outcome = install(&root.join("Sample.app")).map_err(|e| e.to_string())?;
    match outcome {
        Outcome::LinuxBuild { name, .. } => {
            if name != "Ghostty" {
                return Err(format!("catalogue named {name}"));
            }
        }
        other => return Err(format!("expected a linux build offer, got {other:?}")),
    }
    fs::write(&plist, "<?xml version=\"1.0\"?>\n<plist><dict><key>CFBundleIdentifier</key><string>org.example.unknown</string></dict></plist>\n")
        .map_err(|e| e.to_string())?;
    let outcome = install(&root.join("Sample.app")).map_err(|e| e.to_string())?;
    if !matches!(outcome, Outcome::Installed { .. } | Outcome::Ran { .. }) {
        return Err(format!("unexpected {outcome:?}"));
    }
    let _ = fs::remove_dir_all(&root);
    println!("macapps: catalogue and install outcomes ok");
    Ok(())
}
