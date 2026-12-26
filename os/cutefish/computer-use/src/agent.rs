// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! nexiloop: tools for an agent's own presence and its isolated Agent Desktop.
//!
//! - `island_post` / `island_clear` show what the agent is doing as a live
//!   activity in the notch, through the notch's existing D-Bus API
//!   (`org.nexiloop.Island.setActivity` / `clearActivity`); the notch itself
//!   is not changed.
//! - `agent_desktop_*` start, inspect and stop the isolated Agent Desktop
//!   (`nexiloop-agent-desktop`), run programs in it, picture it, and read or
//!   write files in its home. Every path is resolved under that home and a
//!   path that leaves it (`..`, an absolute path elsewhere, a symlink out) is
//!   refused, so these tools never touch the user's own files.

use std::fs;
use std::path::{Component, Path, PathBuf};
use std::process::Command;

use serde_json::{json, Value};

use crate::look::busctl_call;

const ISLAND: (&str, &str, &str) = ("org.nexiloop.Island", "/Island", "org.nexiloop.Island");
const MAX_FILE_BYTES: usize = 1024 * 1024;

pub const READ_ONLY: &[&str] = &["agent_desktop_status", "agent_desktop_read_file"];

pub fn tools() -> Vec<Value> {
    let path = || json!({ "type": "string", "description": "A path in the Agent Desktop's home, relative to it or absolute inside it." });
    let none = || json!({ "type": "object", "properties": {} });
    vec![
        json!({
            "name": "island_post",
            "description": "nexiloop: shows what you are doing in the notch as a live activity, a short title and a detail line. Post again with the same id to update it.",
            "inputSchema": { "type": "object", "properties": {
                "id": { "type": "string" }, "title": { "type": "string" }, "detail": { "type": "string" } },
                "required": ["id", "title"] }
        }),
        json!({
            "name": "island_clear",
            "description": "nexiloop: removes a live activity posted with island_post.",
            "inputSchema": { "type": "object", "properties": { "id": { "type": "string" } }, "required": ["id"] }
        }),
        json!({ "name": "agent_desktop_start", "description": "nexiloop: starts the isolated Agent Desktop, a separate sandboxed desktop (its own user, home folder, display, session bus and network namespace, with CPU and memory limits) that the user watches in a view-only window.", "inputSchema": none() }),
        json!({ "name": "agent_desktop_status", "description": "nexiloop: whether the Agent Desktop is running, and its home folder.", "inputSchema": none() }),
        json!({ "name": "agent_desktop_stop", "description": "nexiloop: stops the Agent Desktop.", "inputSchema": none() }),
        json!({
            "name": "agent_desktop_run",
            "description": "nexiloop: starts a program inside the Agent Desktop. It runs sandboxed: it cannot see the user's files, desktop, clipboard, session bus or network credentials; the internet is reachable unless the user switched it off.",
            "inputSchema": { "type": "object", "properties": { "argv": { "type": "array", "items": { "type": "string" }, "minItems": 1 } }, "required": ["argv"] }
        }),
        json!({
            "name": "agent_desktop_screenshot",
            "description": "nexiloop: saves a PNG picture of the Agent Desktop in its home and returns the path.",
            "inputSchema": { "type": "object", "properties": { "path": path() } }
        }),
        json!({
            "name": "agent_desktop_read_file",
            "description": "nexiloop: reads a text file in the Agent Desktop's home, up to 1 MiB.",
            "inputSchema": { "type": "object", "properties": { "path": path() }, "required": ["path"] }
        }),
        json!({
            "name": "agent_desktop_write_file",
            "description": "nexiloop: writes a text file in the Agent Desktop's home, creating folders inside it as needed.",
            "inputSchema": { "type": "object", "properties": { "path": path(), "contents": { "type": "string" } }, "required": ["path", "contents"] }
        }),
        json!({
            "name": "agent_vm",
            "description": "nexiloop: whole isolated machines (nexiloop-agent-vm) for builds and testing: Linux (Debian 13, ready in seconds), Omarchy (from the user's ISO), Windows 11 (the user's own ISO and licence) and macOS (Apple hardware only). Each has its own screen, input, shell, disk, build cache and network; never the user's desktop or shell. The user can take a VM over at any time, and input commands are refused until they hand it back. Commands: create NAME KIND [--iso FILE] [--mem MB] [--cpus N] [--disk GB]; start NAME --no-viewer; stop NAME; delete NAME; list; status NAME; shell NAME CMD..; shot NAME FILE.png; click NAME X Y [button]; type NAME TEXT; key NAME QCODE[+QCODE]; snapshot NAME TAG; restore NAME TAG; snapshots NAME; give NAME FILE; take NAME FILE DEST; network NAME on|off.",
            "inputSchema": { "type": "object", "properties": { "argv": { "type": "array", "items": { "type": "string" }, "minItems": 1 } }, "required": ["argv"] }
        }),
    ]
}

/// The Agent Desktop's home, as `nexiloop-agent-desktop` makes it.
pub fn agent_home() -> PathBuf {
    if let Some(dir) = std::env::var_os("NEXILOOP_AGENT_HOME") {
        return PathBuf::from(dir);
    }
    let data = std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".local/share"));
    data.join("nexiloop/agent-desktop/home")
}

fn outside() -> String {
    "That path is outside the Agent Desktop's home.".into()
}

/// `requested` resolved under `root`; an error when it would leave it,
/// lexically (`..`) or through a symlink in any existing part of it.
pub fn confine(root: &Path, requested: &str) -> Result<PathBuf, String> {
    if requested.is_empty() {
        return Err("A path is needed.".into());
    }
    let root = root.canonicalize().map_err(|e| format!("The Agent Desktop's home: {e}"))?;
    let requested = Path::new(requested);
    let joined = if requested.is_absolute() { requested.to_path_buf() } else { root.join(requested) };
    let mut logical = PathBuf::new();
    for component in joined.components() {
        match component {
            Component::RootDir => logical.push("/"),
            Component::CurDir => {}
            Component::ParentDir => {
                if !logical.pop() {
                    return Err(outside());
                }
            }
            Component::Normal(part) => logical.push(part),
            Component::Prefix(_) => return Err(outside()),
        }
    }
    if !logical.starts_with(&root) {
        return Err(outside());
    }
    // The longest part that exists decides where the path really goes.
    let mut existing = logical.clone();
    let mut rest = Vec::new();
    while !existing.exists() {
        match (existing.file_name().map(|n| n.to_os_string()), existing.parent()) {
            (Some(name), Some(parent)) => {
                rest.push(name);
                existing = parent.to_path_buf();
            }
            _ => return Err(outside()),
        }
    }
    let mut real = existing.canonicalize().map_err(|e| e.to_string())?;
    if !real.starts_with(&root) {
        return Err(outside());
    }
    for name in rest.into_iter().rev() {
        real.push(name);
    }
    Ok(real)
}

fn text(message: impl Into<String>) -> Value {
    json!({ "content": [{ "type": "text", "text": message.into() }] })
}

fn arg<'a>(arguments: &'a Value, key: &str) -> &'a str {
    arguments.get(key).and_then(Value::as_str).unwrap_or_default()
}

fn agent_desktop(args: &[&str]) -> Result<String, String> {
    let bin = std::env::var("NEXILOOP_AGENT_DESKTOP_BIN").unwrap_or_else(|_| "nexiloop-agent-desktop".into());
    let out = Command::new(&bin).args(args).output().map_err(|e| format!("Cannot run {bin}: {e}"))?;
    let stdout = String::from_utf8_lossy(&out.stdout).trim().to_string();
    let stderr = String::from_utf8_lossy(&out.stderr).trim().to_string();
    if out.status.success() {
        Ok(if stdout.is_empty() { "ok".into() } else { stdout })
    } else {
        Err(if stderr.is_empty() { stdout } else { stderr })
    }
}

fn agent_vm(args: &[&str]) -> Result<String, String> {
    let bin = std::env::var("NEXILOOP_AGENT_VM_BIN").unwrap_or_else(|_| "nexiloop-agent-vm".into());
    let mut args = args.to_vec();
    if args.first() == Some(&"start") && !args.contains(&"--no-viewer") {
        args.push("--no-viewer");
    }
    let out = Command::new(&bin).args(&args).output().map_err(|e| format!("Cannot run {bin}: {e}"))?;
    let stdout = String::from_utf8_lossy(&out.stdout).trim().to_string();
    let stderr = String::from_utf8_lossy(&out.stderr).trim().to_string();
    if out.status.success() {
        Ok(if stdout.is_empty() { "ok".into() } else { stdout })
    } else {
        Err(if stderr.is_empty() { stdout } else { stderr })
    }
}

fn home_ready() -> Result<PathBuf, String> {
    let home = agent_home();
    fs::create_dir_all(&home).map_err(|e| format!("The Agent Desktop's home: {e}"))?;
    Ok(home)
}

pub fn read_file(root: &Path, requested: &str) -> Result<String, String> {
    let path = confine(root, requested)?;
    let meta = fs::metadata(&path).map_err(|e| format!("{requested}: {e}"))?;
    if meta.len() as usize > MAX_FILE_BYTES {
        return Err(format!("{requested} is larger than 1 MiB."));
    }
    let bytes = fs::read(&path).map_err(|e| format!("{requested}: {e}"))?;
    String::from_utf8(bytes).map_err(|_| format!("{requested} is not text."))
}

pub fn write_file(root: &Path, requested: &str, contents: &str) -> Result<PathBuf, String> {
    if contents.len() > MAX_FILE_BYTES {
        return Err("Contents are larger than 1 MiB.".into());
    }
    let path = confine(root, requested)?;
    if path == root.canonicalize().map_err(|e| e.to_string())? {
        return Err("That is the home folder itself.".into());
    }
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
        // Made folders could not have moved it out, but check what exists now.
        confine(root, &path.to_string_lossy())?;
    }
    fs::write(&path, contents).map_err(|e| format!("{requested}: {e}"))?;
    Ok(path)
}

/// Handles one of this module's tools; None for any other name.
pub fn call(name: &str, arguments: &Value) -> Option<Result<Value, String>> {
    Some(match name {
        "island_post" => {
            let (id, title, detail) = (arg(arguments, "id"), arg(arguments, "title"), arg(arguments, "detail"));
            if id.is_empty() || title.is_empty() {
                Err("id and title are needed.".into())
            } else {
                busctl_call(ISLAND, "setActivity", "sssu", &[format!("agent-{id}"), title.into(), detail.into(), "0".into()])
                    .map(|_| text("Shown in the notch."))
            }
        }
        "island_clear" => {
            let id = arg(arguments, "id");
            if id.is_empty() {
                Err("id is needed.".into())
            } else {
                busctl_call(ISLAND, "clearActivity", "s", &[format!("agent-{id}")]).map(|_| text("Cleared."))
            }
        }
        "agent_desktop_start" => agent_desktop(&["start"]).map(|_| text(format!("Agent Desktop running; its home is {}.", agent_home().display()))),
        "agent_desktop_status" => agent_desktop(&["status"]).map(text),
        "agent_desktop_stop" => agent_desktop(&["stop"]).map(text),
        "agent_desktop_run" => {
            let argv: Vec<&str> = arguments.get("argv").and_then(Value::as_array).into_iter().flatten().filter_map(Value::as_str).collect();
            if argv.is_empty() {
                Err("argv is needed.".into())
            } else {
                let mut args = vec!["run"];
                args.extend(argv);
                agent_desktop(&args).map(text)
            }
        }
        "agent_desktop_screenshot" => home_ready().and_then(|home| {
            let requested = match arg(arguments, "path") {
                "" => "agent-desktop.png",
                p => p,
            };
            let path = confine(&home, requested)?;
            agent_desktop(&["shot", &path.to_string_lossy()]).map(|_| text(path.to_string_lossy()))
        }),
        "agent_desktop_read_file" => home_ready().and_then(|home| read_file(&home, arg(arguments, "path")).map(text)),
        "agent_desktop_write_file" => home_ready().and_then(|home| {
            write_file(&home, arg(arguments, "path"), arg(arguments, "contents"))
                .map(|p| text(format!("Wrote {}.", p.display())))
        }),
        "agent_vm" => {
            let argv: Vec<&str> = arguments.get("argv").and_then(Value::as_array).into_iter().flatten().filter_map(Value::as_str).collect();
            match argv.first() {
                None => Err("argv is needed.".into()),
                // The viewer and takeover are the person's, not the agent's.
                Some(&("view" | "takeover" | "handback")) => Err("Only the person at the computer can view, take over or hand back a VM.".into()),
                Some(_) => agent_vm(&argv).map(text),
            }
        }
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_root(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("nexiloop-agent-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(dir.join("home/docs")).unwrap();
        dir
    }

    #[test]
    fn paths_inside_the_home_resolve() {
        let dir = temp_root("inside");
        let home = dir.join("home");
        let real = home.canonicalize().unwrap();
        assert_eq!(confine(&home, "docs/a.txt").unwrap(), real.join("docs/a.txt"));
        assert_eq!(confine(&home, "./docs/../b.txt").unwrap(), real.join("b.txt"));
        assert_eq!(confine(&home, &real.join("new/deep/c.txt").to_string_lossy()).unwrap(), real.join("new/deep/c.txt"));
        let _ = fs::remove_dir_all(dir);
    }

    #[test]
    fn paths_that_leave_the_home_are_refused() {
        let dir = temp_root("outside");
        let home = dir.join("home");
        fs::write(dir.join("secret"), "x").unwrap();
        for bad in ["../secret", "docs/../../secret", "/etc/passwd", "../home2/x", "", "/"] {
            assert!(confine(&home, bad).is_err(), "{bad} should be refused");
        }
        // A symlink inside the home that points out is refused too, also for new files below it.
        std::os::unix::fs::symlink(&dir, home.join("escape")).unwrap();
        assert!(confine(&home, "escape/secret").is_err());
        assert!(confine(&home, "escape/new/file").is_err());
        assert!(read_file(&home, "escape/secret").is_err());
        assert!(write_file(&home, "escape/x", "y").is_err());
        assert!(!dir.join("x").exists());
        let _ = fs::remove_dir_all(dir);
    }

    #[test]
    fn files_round_trip_in_the_home() {
        let dir = temp_root("files");
        let home = dir.join("home");
        let path = write_file(&home, "notes/today.txt", "hello").unwrap();
        assert!(path.starts_with(home.canonicalize().unwrap()));
        assert_eq!(read_file(&home, "notes/today.txt").unwrap(), "hello");
        assert!(write_file(&home, ".", "x").is_err());
        assert!(write_file(&home, "big", &"a".repeat(MAX_FILE_BYTES + 1)).is_err());
        let _ = fs::remove_dir_all(dir);
    }

    #[test]
    fn tools_are_listed_and_dispatched() {
        let names: Vec<String> = tools().iter().map(|t| t["name"].as_str().unwrap().to_string()).collect();
        for name in ["island_post", "island_clear", "agent_desktop_start", "agent_desktop_status", "agent_desktop_stop"] {
            assert!(names.iter().any(|n| n == name), "{name}");
        }
        assert!(call("island_post", &json!({ "id": "" })).unwrap().is_err());
        assert!(call("agent_desktop_run", &json!({ "argv": [] })).unwrap().is_err());
        assert!(call("agent_vm", &json!({ "argv": [] })).unwrap().is_err());
        assert!(call("agent_vm", &json!({ "argv": ["takeover", "a"] })).unwrap().is_err());
        assert!(call("screenshot", &json!({})).is_none());
    }
}
