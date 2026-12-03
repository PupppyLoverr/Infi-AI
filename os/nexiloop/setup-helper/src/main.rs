//! Root helper for the setup assistant. Without root it records the choices.
//! With root it can create the account and write the setup-complete marker.

use std::fs;
use std::io::{self, Write};
use std::path::PathBuf;
use std::process::{Command, ExitCode};

fn state_path() -> PathBuf {
    if let Some(dir) = std::env::var_os("NEXILOOP_STATE_DIR") {
        return PathBuf::from(dir).join("setup.json");
    }
    if nix_euid_is_root() {
        PathBuf::from("/var/lib/nexiloop/setup.json")
    } else {
        let home = std::env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("."));
        home.join(".config/nexiloop/setup.json")
    }
}

fn nix_euid_is_root() -> bool {
    unsafe { libc_geteuid() == 0 }
}

fn libc_geteuid() -> u32 {
    extern "C" {
        fn geteuid() -> u32;
    }
    unsafe { geteuid() }
}

fn apply(language: &str, name: &str, user: &str, zone: &str) -> io::Result<()> {
    let path = state_path();
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let mut file = fs::File::create(&path)?;
    writeln!(file, "{{\"language\":\"{language}\",\"name\":\"{name}\",\"user\":\"{user}\",\"zone\":\"{zone}\"}}")?;
    if nix_euid_is_root() {
        let _ = Command::new("useradd").args(["-m", "-s", "/bin/bash", user]).status();
        let marker = PathBuf::from("/var/lib/nexiloop/setup-complete");
        if let Some(parent) = marker.parent() {
            fs::create_dir_all(parent)?;
        }
        fs::write(marker, b"ok\n")?;
        if !zone.is_empty() {
            let _ = Command::new("ln").args(["-sfn", &format!("/usr/share/zoneinfo/{zone}"), "/etc/localtime"]).status();
        }
    }
    println!("wrote {}", path.display());
    Ok(())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if args.first().map(String::as_str) == Some("self-test") {
        let dir = std::env::temp_dir().join(format!("nexiloop-setup-{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        unsafe { std::env::set_var("NEXILOOP_STATE_DIR", &dir); }
        if let Err(error) = apply("en_US.UTF-8", "Aarav", "nexi", "Australia/Melbourne") {
            eprintln!("{error}");
            return ExitCode::from(1);
        }
        let text = fs::read_to_string(dir.join("setup.json")).unwrap_or_default();
        if !text.contains("nexi") || !text.contains("Australia/Melbourne") {
            eprintln!("state missing fields: {text}");
            return ExitCode::from(1);
        }
        println!("setup-helper: recorded language, account and zone");
        let _ = fs::remove_dir_all(&dir);
        return ExitCode::SUCCESS;
    }
    if args.len() < 4 {
        eprintln!("usage: nexiloop-setup-helper <locale> <full-name> <user> <timezone>");
        eprintln!("       nexiloop-setup-helper self-test");
        return ExitCode::from(2);
    }
    match apply(&args[0], &args[1], &args[2], &args[3]) {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("{error}");
            ExitCode::from(1)
        }
    }
}
