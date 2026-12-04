// SPDX-FileCopyrightText: 2026 nexiloop
// SPDX-License-Identifier: BSD-3-Clause

//! The isolated Agent Desktop (`nexiloop-agent-desktop`) as tools: start, status, stop, run a
//! program in it, and read, write or delete files in its own home folder.
//!
//! The Agent Desktop is a nested compositor whose apps run in a bubblewrap sandbox that hides
//! the person's home. The file tools resolve every path inside that sandbox home and refuse a
//! path that climbs out of it (`../`, an absolute path elsewhere, or a symbolic link pointing
//! out), so an agent cannot use them to reach the person's files.

use std::fs;
use std::io::Write;
use std::path::{Component, Path, PathBuf};
use std::process::{Command, Stdio};

use serde_json::{json, Value};

const SCRIPT: &str = "nexiloop-agent-desktop";
const MAX_FILE_BYTES: usize = 1024 * 1024;

pub const NAMES: &[&str] = &[
    "agent_desktop_start",
    "agent_desktop_status",
    "agent_desktop_stop",
    "agent_desktop_run",
    "agent_desktop_read_file",
    "agent_desktop_write_file",
    "agent_desktop_remove_path",
];
pub const READ_ONLY: &[&str] = &["agent_desktop_status", "agent_desktop_read_file"];

/// The Agent Desktop's home folder, as `nexiloop-agent-desktop` lays it out.
pub fn home() -> PathBuf {
    let data = std::env::var_os("XDG_DATA_HOME")
        .map(PathBuf::from)
        .filter(|p| p.is_absolute())
        .unwrap_or_else(|| PathBuf::from(std::env::var_os("HOME").unwrap_or_default()).join(".local/share"));
    data.join("nexiloop/agent-desktop/home")
}

pub fn schemas() -> Vec<Value> {
    let path = json!({ "type": "string", "description": "Relative to the Agent Desktop's home folder (or an absolute path inside it)." });
    vec![
        json!({
            "name": "agent_desktop_start",
            "description": "nexiloop: opens the isolated Agent Desktop, a second desktop in a window with its own home folder, display and session bus. Apps there cannot see the user's files. Work there instead of on the user's desktop when the task does not need their files.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "agent_desktop_status",
            "description": "nexiloop: whether the Agent Desktop is running, and its home folder.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "agent_desktop_stop",
            "description": "nexiloop: closes the Agent Desktop and every app in it. Its home folder is kept.",
            "inputSchema": { "type": "object", "properties": {} }
        }),
        json!({
            "name": "agent_desktop_run",
            "description": "nexiloop: starts a program inside the Agent Desktop (starting the desktop first if needed). It returns at once; take a look at the Agent Desktop's window to see the program.",
            "inputSchema": {
                "type": "object",
                "properties": { "argv": { "type": "array", "items": { "type": "string" }, "minItems": 1, "description": "The program and its arguments, not a shell line." } },
                "required": ["argv"]
            }
        }),
        json!({
            "name": "agent_desktop_read_file",
            "description": "nexiloop: reads a text file, up to 1 MiB, from the Agent Desktop's home folder.",
            "inputSchema": { "type": "object", "properties": { "path": path }, "required": ["path"] }
        }),
        json!({
            "name": "agent_desktop_write_file",
            "description": "nexiloop: writes a file in the Agent Desktop's home folder, replacing what is there and creating folders as needed.",
            "inputSchema": { "type": "object", "properties": { "path": path, "contents": { "type": "string" } }, "required": ["path", "contents"] }
        }),
        json!({
            "name": "agent_desktop_remove_path",
            "description": "nexiloop: deletes a file or folder in the Agent Desktop's home folder. The home folder itself cannot be deleted.",
            "inputSchema": { "type": "object", "properties": { "path": path }, "required": ["path"] }
        }),
    ]
}

/// None when the tool is not one of these.
pub fn call(name: &str, arguments: &Value) -> Option<Result<Value, String>> {
    if !NAMES.contains(&name) {
        return None;
    }
    let root = home();
    Some(match name {
        "agent_desktop_start" => script(&["start"]),
        "agent_desktop_status" => script(&["status"]),
        "agent_desktop_stop" => script(&["stop"]),
        "agent_desktop_run" => argv(arguments).and_then(|argv| {
            let mut args = vec!["run".to_string()];
            args.extend(argv);
            script(&args.iter().map(String::as_str).collect::<Vec<_>>())
        }),
        _ => fs::create_dir_all(&root)
            .map_err(|e| format!("Agent Desktop home: {e}"))
            .and_then(|_| files(&root, name, arguments)),
    })
}

fn script(args: &[&str]) -> Result<Value, String> {
    let output = Command::new(SCRIPT)
        .args(args)
        .stdin(Stdio::null())
        .output()
        .map_err(|e| format!("{SCRIPT}: {e}"))?;
    let out = String::from_utf8_lossy(&output.stdout).trim().to_string();
    let err = String::from_utf8_lossy(&output.stderr).trim().to_string();
    if output.status.success() {
        Ok(text(if out.is_empty() { "Done." } else { &out }))
    } else {
        Err(if err.is_empty() { format!("{SCRIPT} {} failed.", args[0]) } else { err })
    }
}

fn argv(arguments: &Value) -> Result<Vec<String>, String> {
    arguments
        .get("argv")
        .and_then(Value::as_array)
        .filter(|argv| !argv.is_empty())
        .ok_or("\"argv\" is a non-empty list of strings.")?
        .iter()
        .map(|item| item.as_str().map(str::to_string))
        .collect::<Option<Vec<_>>>()
        .ok_or_else(|| "\"argv\" is a non-empty list of strings.".to_string())
}

pub fn files(root: &Path, name: &str, arguments: &Value) -> Result<Value, String> {
    let requested = arguments
        .get("path")
        .and_then(Value::as_str)
        .filter(|p| !p.is_empty())
        .ok_or("\"path\" is required.")?;
    let path = confine(root, requested)?;
    match name {
        "agent_desktop_read_file" => {
            let meta = fs::metadata(&path).map_err(|e| format!("{requested}: {e}"))?;
            if !meta.is_file() {
                return Err(format!("{requested} is not a file."));
            }
            if meta.len() as usize > MAX_FILE_BYTES {
                return Err(format!("{requested} is larger than 1 MiB."));
            }
            Ok(text(&String::from_utf8_lossy(&fs::read(&path).map_err(|e| e.to_string())?)))
        }
        "agent_desktop_write_file" => {
            let contents = arguments.get("contents").and_then(Value::as_str).ok_or("\"contents\" is required.")?;
            if contents.len() > MAX_FILE_BYTES {
                return Err("The contents are larger than 1 MiB.".into());
            }
            if let Some(parent) = path.parent() {
                // Each folder created is checked again, so a link made meanwhile cannot redirect it.
                fs::create_dir_all(confine(root, &parent.to_string_lossy())?).map_err(|e| e.to_string())?;
            }
            let path = confine(root, requested)?;
            if fs::symlink_metadata(&path).map(|m| m.file_type().is_symlink()).unwrap_or(false) {
                return Err(format!("{requested} is a symbolic link."));
            }
            let mut file = fs::File::create(&path).map_err(|e| e.to_string())?;
            file.write_all(contents.as_bytes()).map_err(|e| e.to_string())?;
            Ok(text(&format!("Wrote {}.", path.display())))
        }
        "agent_desktop_remove_path" => {
            if path == root.canonicalize().map_err(|e| e.to_string())? {
                return Err("The Agent Desktop's home folder itself cannot be deleted.".into());
            }
            let meta = fs::symlink_metadata(&path).map_err(|e| format!("{requested}: {e}"))?;
            if meta.is_dir() {
                fs::remove_dir_all(&path)
            } else {
                fs::remove_file(&path)
            }
            .map_err(|e| e.to_string())?;
            Ok(text(&format!("Removed {}.", path.display())))
        }
        _ => Err(format!("Unknown tool \"{name}\".")),
    }
}

/// `requested` resolved inside `root`, or an error when it would lead out of it.
pub fn confine(root: &Path, requested: &str) -> Result<PathBuf, String> {
    let outside = || format!("{requested} is outside the Agent Desktop's home folder.");
    let root = root.canonicalize().map_err(|e| format!("Agent Desktop home: {e}"))?;
    let requested_path = Path::new(requested);
    let joined = if requested_path.is_absolute() { requested_path.to_path_buf() } else { root.join(requested_path) };
    let mut logical = PathBuf::new();
    for component in joined.components() {
        match component {
            Component::Prefix(_) => return Err(outside()),
            Component::RootDir => logical.push("/"),
            Component::CurDir => {}
            Component::ParentDir => {
                if !logical.pop() {
                    return Err(outside());
                }
            }
            Component::Normal(part) => logical.push(part),
        }
    }
    if !logical.starts_with(&root) {
        return Err(outside());
    }
    // The deepest part that exists, with its links followed, must still be inside.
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
    let mut resolved = existing.canonicalize().map_err(|e| e.to_string())?;
    if !resolved.starts_with(&root) {
        return Err(outside());
    }
    for name in rest.into_iter().rev() {
        resolved.push(name);
    }
    Ok(resolved)
}

fn text(body: &str) -> Value {
    json!({ "content": [{ "type": "text", "text": body }] })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn scratch(tag: &str) -> PathBuf {
        let path = std::env::temp_dir().join(format!("agent-desktop-{tag}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&path);
        fs::create_dir_all(&path).unwrap();
        path
    }

    #[test]
    fn paths_cannot_leave_the_home_folder() {
        let root = scratch("confine");
        fs::write(root.join("note.txt"), "inside").unwrap();
        assert_eq!(fs::read_to_string(confine(&root, "note.txt").unwrap()).unwrap(), "inside");
        assert!(confine(&root, "new/deeper/file").is_ok());
        assert!(confine(&root, "../etc/passwd").is_err());
        assert!(confine(&root, "a/../../x").is_err());
        assert!(confine(&root, "/etc/passwd").is_err());
        assert!(confine(&root, &root.join("ok").to_string_lossy()).is_ok());
        // A link that points out is not a way out.
        std::os::unix::fs::symlink("/etc", root.join("door")).unwrap();
        assert!(confine(&root, "door/passwd").is_err());
        assert!(confine(&root, "door/newfile").is_err());
        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn write_read_and_remove_stay_inside() {
        let root = scratch("files");
        files(&root, "agent_desktop_write_file", &json!({ "path": "desk/hello.txt", "contents": "hey" })).unwrap();
        let read = files(&root, "agent_desktop_read_file", &json!({ "path": "desk/hello.txt" })).unwrap();
        assert_eq!(read["content"][0]["text"], "hey");
        assert!(files(&root, "agent_desktop_write_file", &json!({ "path": "../escape.txt", "contents": "no" })).is_err());
        assert!(!root.parent().unwrap().join("escape.txt").exists());
        assert!(files(&root, "agent_desktop_remove_path", &json!({ "path": "." })).is_err());
        files(&root, "agent_desktop_remove_path", &json!({ "path": "desk" })).unwrap();
        assert!(!root.join("desk").exists());
        let _ = fs::remove_dir_all(&root);
    }

    #[test]
    fn every_tool_has_a_schema_and_argv_is_checked() {
        let names: Vec<_> = schemas().iter().map(|s| s["name"].as_str().unwrap().to_string()).collect();
        assert_eq!(names, NAMES.iter().map(|s| s.to_string()).collect::<Vec<_>>());
        assert!(argv(&json!({ "argv": [] })).is_err());
        assert!(argv(&json!({ "argv": [1] })).is_err());
        assert_eq!(argv(&json!({ "argv": ["weston-terminal"] })).unwrap(), vec!["weston-terminal"]);
        assert!(call("screenshot", &json!({})).is_none());
    }
}
