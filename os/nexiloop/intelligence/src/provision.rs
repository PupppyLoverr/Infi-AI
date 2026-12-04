//! Downloads what the assistant can run locally, on request, with progress:
//! - **Lite** (a 1.5B instruct model, Q4_K_M, about 1.0 GB) and **Balanced** (3B, about 2.0 GB),
//!   checked after download (a GGUF header and an architecture, or the file is removed);
//! - **Offline Voice**: a small English speech-recognition model (about 44 MB) for whisper.cpp;
//!   speech output uses espeak-ng (or piper, when installed);
//! - **the runtime**: llama.cpp's `llama-server` from the distribution (through pkexec and apt)
//!   or, when apt has none, llama.cpp's own release build for this CPU in the data folder.
//!
//! Nothing downloads on its own: only the Setup Assistant and Settings start a pack. What is not
//! available is reported as such, never faked.

use crate::config::data_dir;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

pub struct Pack {
    pub id: &'static str,
    pub name: &'static str,
    pub detail: &'static str,
    pub bytes: u64,
    pub url: &'static str,
    pub file: &'static str,
}

pub const PACKS: &[Pack] = &[
    Pack {
        id: "lite",
        name: "Lite",
        detail: "1.5B, quick on any machine with 4 GB of RAM",
        bytes: 1_120_000_000,
        url: "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/main/qwen2.5-1.5b-instruct-q4_k_m.gguf",
        file: "models/qwen2.5-1.5b-instruct-q4_k_m.gguf",
    },
    Pack {
        id: "balanced",
        name: "Balanced",
        detail: "3B, better answers, wants 8 GB of RAM",
        bytes: 2_100_000_000,
        url: "https://huggingface.co/Qwen/Qwen2.5-3B-Instruct-GGUF/resolve/main/qwen2.5-3b-instruct-q4_k_m.gguf",
        file: "models/qwen2.5-3b-instruct-q4_k_m.gguf",
    },
    Pack {
        id: "voice",
        name: "Offline Voice",
        detail: "Speech recognition (English) for push-to-talk",
        bytes: 43_550_000,
        url: "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en-q8_0.bin",
        file: "voice/ggml-tiny.en-q8_0.bin",
    },
];

pub fn find(id: &str) -> Option<&'static Pack> {
    PACKS.iter().find(|p| p.id == id)
}

pub fn installed(p: &Pack) -> bool {
    data_dir().join(p.file).is_file()
}

pub fn list() -> Value {
    let mut packs: Vec<Value> = PACKS
        .iter()
        .map(|p| {
            let size = std::fs::metadata(data_dir().join(p.file)).map(|m| m.len()).unwrap_or(0);
            json!({"id": p.id, "name": p.name, "detail": p.detail, "bytes": p.bytes, "installed": installed(p), "installed_bytes": size})
        })
        .collect();
    let rt = crate::harness::llama_server_binary();
    packs.push(json!({"id": "runtime", "name": "Local runtime", "detail": "llama.cpp server that runs downloaded models",
        "bytes": 0, "installed": rt.is_some(), "path": rt.map(|p| p.to_string_lossy().to_string())}));
    let stt = crate::voice::stt_binary();
    packs.push(json!({"id": "voice-runtime", "name": "Voice runtime", "detail": "whisper.cpp and espeak-ng",
        "bytes": 0, "installed": stt.is_some() && crate::voice::tts_binary().is_some()}));
    json!(packs)
}

/// The size of a URL (following redirects), from its headers.
fn remote_size(url: &str) -> Option<u64> {
    let out = Command::new("curl").args(["-sIL", "--max-time", "20", url]).output().ok()?;
    let text = String::from_utf8_lossy(&out.stdout);
    text.lines()
        .filter_map(|l| l.to_ascii_lowercase().strip_prefix("content-length:").map(|v| v.trim().to_string()))
        .filter_map(|v| v.parse::<u64>().ok())
        .next_back()
}

/// Downloads `url` to `dest` with curl (resuming a partial file), calling `progress` with the
/// fraction done. The file appears under its final name only when complete.
pub fn download(url: &str, dest: &Path, expected: u64, cancel: &AtomicBool, progress: &mut dyn FnMut(f64, &str)) -> Result<(), String> {
    if let Some(d) = dest.parent() {
        std::fs::create_dir_all(d).map_err(|e| e.to_string())?;
    }
    let part = dest.with_extension("part");
    let total = remote_size(url).unwrap_or(expected).max(1);
    let mut child = Command::new("curl")
        .args(["-L", "--fail", "-s", "-C", "-", "--retry", "3", "-o"])
        .arg(&part)
        .arg(url)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("curl: {e}"))?;
    loop {
        if cancel.load(Ordering::Relaxed) {
            let _ = child.kill();
            let _ = child.wait();
            return Err("cancelled".into());
        }
        if let Some(status) = child.try_wait().map_err(|e| e.to_string())? {
            if !status.success() {
                let mut err = String::new();
                if let Some(mut e) = child.stderr.take() {
                    use std::io::Read;
                    let _ = e.read_to_string(&mut err);
                }
                return Err(format!("download failed ({status}){}", if err.is_empty() { String::new() } else { format!(": {}", err.trim()) }));
            }
            break;
        }
        let have = std::fs::metadata(&part).map(|m| m.len()).unwrap_or(0);
        progress((have as f64 / total as f64).min(0.999), &format!("{} of {}", crate::utility::human_bytes(have), crate::utility::human_bytes(total)));
        std::thread::sleep(Duration::from_millis(500));
    }
    std::fs::rename(&part, dest).map_err(|e| e.to_string())?;
    Ok(())
}

/// Checks a downloaded model is what it claims to be.
pub fn verify(p: &Pack, path: &Path) -> Result<(), String> {
    if p.file.ends_with(".gguf") {
        let info = crate::gguf::read(path).map_err(|e| format!("not a usable model: {e}"))?;
        if info.architecture.is_empty() || info.block_count == 0 {
            return Err("the model file has no architecture".into());
        }
    } else {
        let mut magic = [0u8; 4];
        use std::io::Read;
        std::fs::File::open(path).and_then(|mut f| f.read_exact(&mut magic)).map_err(|e| e.to_string())?;
        // whisper.cpp's ggml models start with "lmgg" (0x67676d6c little-endian).
        if &magic != b"lmgg" {
            return Err("not a whisper.cpp model".into());
        }
    }
    Ok(())
}

pub fn install_pack(id: &str, cancel: &AtomicBool, progress: &mut dyn FnMut(f64, &str)) -> Result<String, String> {
    match id {
        "runtime" => return install_runtime(progress),
        "voice-runtime" => return install_apt(&["whisper.cpp", "espeak-ng"], progress),
        _ => {}
    }
    let p = find(id).ok_or_else(|| format!("no pack called {id}"))?;
    let dest = data_dir().join(p.file);
    if dest.is_file() {
        return Ok(format!("{} is already installed", p.name));
    }
    download(p.url, &dest, p.bytes, cancel, progress)?;
    if let Err(e) = verify(p, &dest) {
        let _ = std::fs::remove_file(&dest);
        return Err(e);
    }
    progress(1.0, "Installed");
    Ok(format!("{} installed", p.name))
}

/// Where the progress of an install is recorded, so Settings can show it whoever started it.
pub fn status_path(id: &str) -> std::path::PathBuf {
    let safe: String = id.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '-').collect();
    data_dir().join("provision").join(format!("{safe}.status"))
}

/// Records `fraction<TAB>detail` (-1 is a failure, 1 is done).
pub fn record(id: &str, fraction: f64, detail: &str) {
    let p = status_path(id);
    if let Some(d) = p.parent() {
        let _ = std::fs::create_dir_all(d);
    }
    let detail: String = detail.chars().filter(|c| !c.is_control()).take(200).collect();
    let _ = std::fs::write(p, format!("{fraction:.3}\t{detail}\n"));
}

/// [`install_pack`], recording its progress.
pub fn install_recorded(id: &str, cancel: &AtomicBool, progress: &mut dyn FnMut(f64, &str)) -> Result<String, String> {
    record(id, 0.0, "Starting");
    let r = install_pack(id, cancel, &mut |f, d| {
        record(id, f, d);
        progress(f, d)
    });
    match &r {
        Ok(m) => record(id, 1.0, m),
        Err(e) => record(id, -1.0, e),
    }
    r
}

pub fn remove_pack(id: &str) -> Result<(), String> {
    let p = find(id).ok_or_else(|| format!("no pack called {id}"))?;
    let path = data_dir().join(p.file);
    crate::harness::stop_managed();
    let _ = std::fs::remove_file(status_path(id));
    std::fs::remove_file(&path).or_else(|e| if e.kind() == std::io::ErrorKind::NotFound { Ok(()) } else { Err(e) }).map_err(|e| e.to_string())
}

fn apt_candidate(pkg: &str) -> bool {
    Command::new("apt-cache")
        .args(["policy", pkg])
        .output()
        .map(|o| {
            let t = String::from_utf8_lossy(&o.stdout).to_string();
            t.lines().any(|l| l.trim_start().starts_with("Candidate:") && !l.contains("(none)"))
        })
        .unwrap_or(false)
}

/// Installs distribution packages through pkexec (the system asks for the password).
fn install_apt(candidates: &[&str], progress: &mut dyn FnMut(f64, &str)) -> Result<String, String> {
    let available: Vec<&str> = candidates.iter().copied().filter(|p| apt_candidate(p)).collect();
    if available.is_empty() {
        return Err(format!("{} not available from this system's package sources", candidates.join(" and ")));
    }
    progress(0.1, &format!("Installing {}", available.join(", ")));
    let status = Command::new("pkexec")
        .args(["apt-get", "install", "-y", "--no-install-recommends"])
        .args(&available)
        .status()
        .map_err(|e| format!("pkexec: {e}"))?;
    if !status.success() {
        return Err("installation was cancelled or failed".into());
    }
    progress(1.0, "Installed");
    let missing: Vec<&str> = candidates.iter().copied().filter(|p| !available.contains(p)).collect();
    Ok(if missing.is_empty() { format!("{} installed", available.join(", ")) } else { format!("{} installed; {} isn't available", available.join(", "), missing.join(", ")) })
}

fn release_asset_suffix() -> Option<&'static str> {
    match std::env::consts::ARCH {
        "x86_64" => Some("bin-ubuntu-x64.zip"),
        "aarch64" => Some("bin-ubuntu-arm64.zip"),
        _ => None,
    }
}

fn install_runtime(progress: &mut dyn FnMut(f64, &str)) -> Result<String, String> {
    if let Some(p) = crate::harness::llama_server_binary() {
        return Ok(format!("llama-server is at {}", p.display()));
    }
    for pkg in ["llama.cpp-tools", "llama.cpp"] {
        if apt_candidate(pkg) {
            let r = install_apt(&[pkg], progress);
            if crate::harness::llama_server_binary().is_some() {
                return r;
            }
        }
    }
    // llama.cpp's own build, unpacked in the data folder (libraries beside the binary).
    let suffix = release_asset_suffix().ok_or("no llama.cpp build for this processor")?;
    progress(0.05, "Finding the latest llama.cpp build");
    let out = Command::new("curl")
        .args(["-sL", "--max-time", "30", "-H", "Accept: application/vnd.github+json", "https://api.github.com/repos/ggml-org/llama.cpp/releases/latest"])
        .output()
        .map_err(|e| format!("curl: {e}"))?;
    let rel: Value = serde_json::from_slice(&out.stdout).map_err(|_| "no answer from the llama.cpp releases")?;
    let asset = rel["assets"]
        .as_array()
        .into_iter()
        .flatten()
        .find(|a| a["name"].as_str().is_some_and(|n| n.ends_with(suffix)))
        .ok_or_else(|| format!("the latest llama.cpp release has no {suffix}"))?;
    let url = asset["browser_download_url"].as_str().ok_or("no download link")?;
    let size = asset["size"].as_u64().unwrap_or(30_000_000);
    let dir = data_dir().join("runtime");
    let zip = dir.join("llama.zip");
    let cancel = AtomicBool::new(false);
    download(url, &zip, size, &cancel, &mut |f, d| progress(0.1 + f * 0.8, d))?;
    progress(0.92, "Unpacking");
    let unpack = dir.join("llama.cpp");
    let _ = std::fs::remove_dir_all(&unpack);
    let ok = Command::new("python3")
        .args(["-I", "-m", "zipfile", "-e"])
        .arg(&zip)
        .arg(&unpack)
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    let _ = std::fs::remove_file(&zip);
    if !ok {
        return Err("could not unpack the llama.cpp build".into());
    }
    let server = find_file(&unpack, "llama-server").ok_or("the build has no llama-server")?;
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        if let Some(bin) = server.parent() {
            for e in std::fs::read_dir(bin).map_err(|e| e.to_string())?.flatten() {
                if let Ok(md) = e.metadata() {
                    let mut p = md.permissions();
                    p.set_mode(p.mode() | 0o755);
                    let _ = std::fs::set_permissions(e.path(), p);
                }
            }
        }
        let link = dir.join("llama-server");
        let _ = std::fs::remove_file(&link);
        std::os::unix::fs::symlink(&server, &link).map_err(|e| e.to_string())?;
    }
    progress(1.0, "Installed");
    Ok(format!("llama.cpp {} installed", rel["tag_name"].as_str().unwrap_or("")))
}

fn find_file(dir: &Path, name: &str) -> Option<PathBuf> {
    let mut stack = vec![dir.to_path_buf()];
    while let Some(d) = stack.pop() {
        for e in std::fs::read_dir(&d).ok()?.flatten() {
            let p = e.path();
            if p.is_dir() {
                stack.push(p);
            } else if p.file_name().is_some_and(|n| n == name) {
                return Some(p);
            }
        }
    }
    None
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn packs_are_sane() {
        assert_eq!(PACKS.len(), 3);
        for p in PACKS {
            assert!(p.url.starts_with("https://huggingface.co/"), "{}", p.url);
            assert!(!p.file.contains(".."));
        }
        assert!(find("lite").unwrap().bytes < find("balanced").unwrap().bytes);
        assert!(find("voice").unwrap().bytes < 60_000_000);
    }

    #[test]
    fn verify_rejects_junk() {
        let dir = std::env::temp_dir().join(format!("nl-prov-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let f = dir.join("x.gguf");
        std::fs::write(&f, b"<html>not found</html>").unwrap();
        assert!(verify(find("lite").unwrap(), &f).is_err());
        let w = dir.join("w.bin");
        std::fs::write(&w, b"lmggxxxx").unwrap();
        assert!(verify(find("voice").unwrap(), &w).is_ok());
        let _ = std::fs::remove_dir_all(&dir);
    }
}
