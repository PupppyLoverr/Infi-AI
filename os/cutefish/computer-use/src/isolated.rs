// SPDX-FileCopyrightText: 2026 nexiloop
// SPDX-License-Identifier: BSD-3-Clause

//! Tools that exist only on `nexiloop-cua-isolated`.
//!
//! The process is already inside a desktop that cannot see the person's
//! files. These calls still resolve every path under `NEXILOOP_CUA_ROOT`
//! and refuse a path that climbs out, so a relative `../` cannot leave
//! the isolated machine.

use std::fs;
use std::io::{Read, Write};
use std::path::{Component, Path, PathBuf};
use std::process::{Command, Stdio};
use std::thread;
use std::time::{Duration, Instant};

use serde_json::{json, Value};

const MAX_FILE_BYTES: usize = 1024 * 1024;
const MAX_OUTPUT_BYTES: usize = 64 * 1024;
const DEFAULT_TIMEOUT: Duration = Duration::from_secs(30);
const MAX_TIMEOUT: Duration = Duration::from_secs(120);

pub fn enabled() -> bool {
    std::env::var("NEXILOOP_CUA_ISOLATED").ok().as_deref() == Some("1")
}

pub fn root_from_env() -> Result<PathBuf, String> {
    let raw = std::env::var("NEXILOOP_CUA_ROOT").map_err(|_| {
        "nexiloop-cua-isolated has no root. Start it with nexiloop-cua-isolated.".to_string()
    })?;
    let path = PathBuf::from(raw);
    if !path.is_absolute() || !path.is_dir() {
        return Err("NEXILOOP_CUA_ROOT is not the isolated desktop.".into());
    }
    path.canonicalize().map_err(|e| e.to_string())
}

pub fn schemas() -> Vec<Value> {
    vec![
        tool(
            "run_command",
            "Runs a program inside the isolated desktop. The person's files are not mounted. stdout and stderr are truncated.",
            r#"{"type":"object","properties":{"argv":{"type":"array","items":{"type":"string"},"minItems":1},"cwd":{"type":"string"},"timeout_seconds":{"type":"number","minimum":0,"maximum":120}},"required":["argv"]}"#,
        ),
        tool(
            "read_file",
            "Reads a file on the isolated desktop, up to 1 MiB.",
            r#"{"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}"#,
        ),
        tool(
            "write_file",
            "Writes a file on the isolated desktop, replacing what is there. Creates parent directories inside the isolated root.",
            r#"{"type":"object","properties":{"path":{"type":"string"},"contents":{"type":"string"}},"required":["path","contents"]}"#,
        ),
        tool(
            "remove_path",
            "Deletes a file or directory on the isolated desktop. Refuses the root itself.",
            r#"{"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}"#,
        ),
        tool(
            "reset_isolated",
            "Deletes every file in the isolated home. The person's desktop is untouched. The compositor keeps running.",
            r#"{"type":"object","properties":{}}"#,
        ),
    ]
}

pub fn call(name: &str, arguments: &Value) -> Option<Result<Value, String>> {
    let known = matches!(
        name,
        "run_command" | "read_file" | "write_file" | "remove_path" | "reset_isolated"
    );
    if !known {
        return None;
    }
    let root = match root_from_env() {
        Ok(root) => root,
        Err(error) => return Some(Err(error)),
    };
    Some(dispatch(&root, name, arguments))
}

pub fn dispatch(root: &Path, name: &str, arguments: &Value) -> Result<Value, String> {
    match name {
        "run_command" => run_command(root, arguments),
        "read_file" => read_file(root, arguments),
        "write_file" => write_file(root, arguments),
        "remove_path" => remove_path(root, arguments),
        "reset_isolated" => reset_isolated(root),
        _ => Err(format!("Unknown tool \"{name}\".")),
    }
}

pub fn confine(root: &Path, requested: &str) -> Result<PathBuf, String> {
    if requested.is_empty() {
        return Err("path is required".into());
    }
    let root = root.canonicalize().map_err(|e| format!("isolated root: {e}"))?;
    let requested = Path::new(requested);
    let joined = if requested.is_absolute() {
        requested.to_path_buf()
    } else {
        root.join(requested)
    };
    let logical = normalize(&joined)?;
    if logical != root && !logical.starts_with(&root) {
        return Err("path is outside the isolated desktop".into());
    }
    if logical.exists() {
        let canon = logical.canonicalize().map_err(|e| e.to_string())?;
        if canon != root && !canon.starts_with(&root) {
            return Err("path is outside the isolated desktop".into());
        }
        return Ok(canon);
    }
    if let Some(parent) = logical.parent() {
        if parent.exists() {
            let canon = parent.canonicalize().map_err(|e| e.to_string())?;
            if canon != root && !canon.starts_with(&root) {
                return Err("path is outside the isolated desktop".into());
            }
            let name = logical.file_name().ok_or("path is outside the isolated desktop")?;
            return Ok(canon.join(name));
        }
    }
    Ok(logical)
}

fn normalize(path: &Path) -> Result<PathBuf, String> {
    let mut out = PathBuf::new();
    for component in path.components() {
        match component {
            Component::Prefix(_) => return Err("path is outside the isolated desktop".into()),
            Component::RootDir => out.push("/"),
            Component::CurDir => {}
            Component::ParentDir => {
                if !out.pop() || out.as_os_str().is_empty() {
                    return Err("path is outside the isolated desktop".into());
                }
            }
            Component::Normal(part) => out.push(part),
        }
    }
    if out.as_os_str().is_empty() {
        out.push("/");
    }
    Ok(out)
}

fn run_command(root: &Path, arguments: &Value) -> Result<Value, String> {
    let argv = arguments
        .get("argv")
        .and_then(Value::as_array)
        .filter(|argv| !argv.is_empty())
        .ok_or("\"argv\" must be a non-empty list.")?;
    let argv: Vec<String> = argv
        .iter()
        .map(|item| item.as_str().map(str::to_string))
        .collect::<Option<_>>()
        .ok_or("\"argv\" must be strings.")?;
    let cwd = match arguments.get("cwd").and_then(Value::as_str) {
        Some(path) => confine(root, path)?,
        None => root.to_path_buf(),
    };
    if !cwd.is_dir() {
        return Err("cwd is not a directory on the isolated desktop".into());
    }
    let timeout = arguments
        .get("timeout_seconds")
        .and_then(Value::as_f64)
        .map(|seconds| Duration::from_secs_f64(seconds.clamp(0.0, MAX_TIMEOUT.as_secs_f64())))
        .unwrap_or(DEFAULT_TIMEOUT);

    let mut child = Command::new(&argv[0])
        .args(&argv[1..])
        .current_dir(&cwd)
        .env_clear()
        .env("HOME", root)
        .env("PATH", "/usr/local/bin:/usr/bin:/bin")
        .env("TMPDIR", "/tmp")
        .env("LANG", "C.UTF-8")
        .env("NEXILOOP_CUA_ISOLATED", "1")
        .env("NEXILOOP_CUA_ROOT", root)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .map_err(|e| format!("cannot run {}: {e}", argv[0]))?;

    let started = Instant::now();
    let status = loop {
        if let Some(status) = child.try_wait().map_err(|e| e.to_string())? {
            break status;
        }
        if started.elapsed() >= timeout {
            let _ = child.kill();
            let _ = child.wait();
            return Err(format!("command exceeded {} seconds", timeout.as_secs()));
        }
        thread::sleep(Duration::from_millis(20));
    };
    let mut stdout = String::new();
    let mut stderr = String::new();
    if let Some(mut pipe) = child.stdout.take() {
        pipe.read_to_string(&mut stdout).map_err(|e| e.to_string())?;
    }
    if let Some(mut pipe) = child.stderr.take() {
        pipe.read_to_string(&mut stderr).map_err(|e| e.to_string())?;
    }
    stdout.truncate(MAX_OUTPUT_BYTES);
    stderr.truncate(MAX_OUTPUT_BYTES);
    Ok(text(&format!(
        "exit {}\nstdout:\n{stdout}\nstderr:\n{stderr}",
        status.code().unwrap_or(-1)
    )))
}

fn read_file(root: &Path, arguments: &Value) -> Result<Value, String> {
    let path = confine(root, arg_path(arguments)?)?;
    let metadata = fs::metadata(&path).map_err(|e| e.to_string())?;
    if !metadata.is_file() {
        return Err("path is not a file".into());
    }
    if metadata.len() as usize > MAX_FILE_BYTES {
        return Err("file is larger than 1 MiB".into());
    }
    let bytes = fs::read(&path).map_err(|e| e.to_string())?;
    let body = String::from_utf8_lossy(&bytes);
    Ok(text(&body))
}

fn write_file(root: &Path, arguments: &Value) -> Result<Value, String> {
    let requested = arg_path(arguments)?;
    let path = confine(root, requested)?;
    let contents = arguments
        .get("contents")
        .and_then(Value::as_str)
        .ok_or("\"contents\" is required")?;
    if contents.len() > MAX_FILE_BYTES {
        return Err("contents are larger than 1 MiB".into());
    }
    if let Some(parent) = path.parent() {
        let parent = confine(root, &parent.to_string_lossy())?;
        fs::create_dir_all(&parent).map_err(|e| e.to_string())?;
    }
    let mut file = fs::File::create(&path).map_err(|e| e.to_string())?;
    file.write_all(contents.as_bytes()).map_err(|e| e.to_string())?;
    Ok(text(&format!("wrote {}", path.display())))
}

fn remove_path(root: &Path, arguments: &Value) -> Result<Value, String> {
    let path = confine(root, arg_path(arguments)?)?;
    let root = root.canonicalize().map_err(|e| e.to_string())?;
    if path == root {
        return Err("refusing to delete the isolated desktop itself".into());
    }
    delete_one(&path)?;
    Ok(text(&format!("removed {}", path.display())))
}

fn reset_isolated(root: &Path) -> Result<Value, String> {
    let root = root.canonicalize().map_err(|e| e.to_string())?;
    let mut removed = 0;
    for entry in fs::read_dir(&root).map_err(|e| e.to_string())? {
        let entry = entry.map_err(|e| e.to_string())?;
        delete_one(&entry.path())?;
        removed += 1;
    }
    Ok(text(&format!("removed {removed} entries from the isolated desktop")))
}

fn delete_one(path: &Path) -> Result<(), String> {
    let metadata = fs::symlink_metadata(path).map_err(|e| e.to_string())?;
    if metadata.file_type().is_symlink() || metadata.is_file() {
        fs::remove_file(path).map_err(|e| e.to_string())
    } else {
        fs::remove_dir_all(path).map_err(|e| e.to_string())
    }
}

fn arg_path(arguments: &Value) -> Result<&str, String> {
    arguments
        .get("path")
        .and_then(Value::as_str)
        .filter(|path| !path.is_empty())
        .ok_or_else(|| "\"path\" is required".into())
}

fn tool(name: &str, description: &str, schema: &str) -> Value {
    json!({
        "name": name,
        "description": description,
        "inputSchema": serde_json::from_str::<Value>(schema).unwrap_or(json!({"type":"object"}))
    })
}

fn text(body: &str) -> Value {
    json!({ "content": [{ "type": "text", "text": body }] })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn scratch() -> PathBuf {
        use std::sync::atomic::{AtomicU64, Ordering};
        static NEXT: AtomicU64 = AtomicU64::new(0);
        let n = NEXT.fetch_add(1, Ordering::Relaxed);
        let path = std::env::temp_dir().join(format!("nexiloop-cua-isolated-{}-{n}", std::process::id()));
        let _ = fs::remove_dir_all(&path);
        fs::create_dir_all(&path).unwrap();
        path
    }

    #[test]
    fn paths_cannot_leave_the_isolated_root() {
        let root = scratch();
        fs::write(root.join("note.txt"), "inside").unwrap();
        let inside = confine(&root, "note.txt").unwrap();
        assert_eq!(fs::read_to_string(inside).unwrap(), "inside");
        assert!(confine(&root, "../etc/passwd").is_err());
        assert!(confine(&root, "/etc/passwd").is_err());
        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn write_read_and_reset_stay_inside() {
        let root = scratch();
        dispatch(&root, "write_file", &json!({"path": "desk/hello.txt", "contents": "hey"})).unwrap();
        let read = dispatch(&root, "read_file", &json!({"path": "desk/hello.txt"})).unwrap();
        assert!(read["content"][0]["text"].as_str().unwrap().contains("hey"));
        assert!(dispatch(&root, "write_file", &json!({"path": "../escape.txt", "contents": "no"})).is_err());
        let reset = dispatch(&root, "reset_isolated", &json!({})).unwrap();
        assert!(reset["content"][0]["text"].as_str().unwrap().contains("removed"));
        assert!(!root.join("desk").exists());
        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn run_command_uses_the_isolated_home() {
        let root = scratch();
        let result = dispatch(
            &root,
            "run_command",
            &json!({"argv": ["sh", "-c", "pwd; echo isolated > marker"], "timeout_seconds": 5}),
        )
        .unwrap();
        let text = result["content"][0]["text"].as_str().unwrap();
        assert!(text.contains("exit 0"));
        assert!(text.contains(&root.display().to_string()));
        assert_eq!(fs::read_to_string(root.join("marker")).unwrap(), "isolated\n");
        let _ = fs::remove_dir_all(&root);
    }
}
