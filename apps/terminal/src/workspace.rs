//! The side panel's workspace view: a directory's files, its Git changes and
//! the diff of one file. Read-only: nothing here writes to the workspace.

use std::path::Path;
use std::process::Command;

/// A changed file as `git status --porcelain` reports it: the two-letter code
/// ("M ", " M", "??", "A ", "D ", "R ") and the path.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Change {
    pub code: String,
    pub path: String,
}

/// An entry of the file tree's top level.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Entry {
    pub name: String,
    pub dir: bool,
}

const MAX_ENTRIES: usize = 500;
const MAX_DIFF: usize = 256 * 1024;

fn git(dir: &Path, args: &[&str]) -> Option<String> {
    let out = Command::new("git").arg("-C").arg(dir).args(args).output().ok()?;
    out.status.success().then(|| String::from_utf8_lossy(&out.stdout).into_owned())
}

/// The repository's root, or None when `dir` is not in a Git work tree.
pub fn root(dir: &Path) -> Option<String> {
    git(dir, &["rev-parse", "--show-toplevel"]).map(|s| s.trim().to_string())
}

/// The work tree's changes, staged and not, untracked files included.
pub fn changes(dir: &Path) -> Vec<Change> {
    let Some(out) = git(dir, &["status", "--porcelain=v1", "-z", "--untracked-files=all"]) else {
        return vec![];
    };
    let mut result = vec![];
    let mut fields = out.split('\0');
    while let Some(field) = fields.next() {
        if field.len() < 4 {
            continue;
        }
        let code = field[..2].to_string();
        let path = field[3..].to_string();
        // A rename's original path follows as a field of its own.
        if code.starts_with('R') || code.starts_with('C') {
            fields.next();
        }
        result.push(Change { code, path });
        if result.len() >= MAX_ENTRIES {
            break;
        }
    }
    result
}

/// What changed in one file: the staged and unstaged diff against HEAD, or an
/// untracked file's contents as additions.
pub fn diff(dir: &Path, path: &str) -> String {
    if path.is_empty() || path.starts_with('/') || path.split('/').any(|p| p == "..") {
        return String::new();
    }
    let mut text = git(dir, &["diff", "--no-color", "HEAD", "--", path])
        .or_else(|| git(dir, &["diff", "--no-color", "--cached", "--", path]))
        .unwrap_or_default();
    if text.trim().is_empty() {
        let root = root(dir).unwrap_or_else(|| dir.to_string_lossy().into_owned());
        if let Ok(contents) = std::fs::read(Path::new(&root).join(path)) {
            let contents = String::from_utf8_lossy(&contents);
            text = format!("+++ {path} (new file)\n");
            for line in contents.lines() {
                text.push('+');
                text.push_str(line);
                text.push('\n');
            }
        }
    }
    if text.len() > MAX_DIFF {
        let mut cut = MAX_DIFF;
        while !text.is_char_boundary(cut) {
            cut -= 1;
        }
        text.truncate(cut);
        text.push_str("\n… (diff truncated)\n");
    }
    text
}

/// The directory's entries, folders first, hidden ones left out.
pub fn files(dir: &Path) -> Vec<Entry> {
    let Ok(read) = std::fs::read_dir(dir) else {
        return vec![];
    };
    let mut entries: Vec<Entry> = read
        .filter_map(Result::ok)
        .filter_map(|e| {
            let name = e.file_name().to_string_lossy().into_owned();
            (!name.starts_with('.')).then(|| Entry { dir: e.path().is_dir(), name })
        })
        .take(MAX_ENTRIES)
        .collect();
    entries.sort_by(|a, b| b.dir.cmp(&a.dir).then_with(|| a.name.to_lowercase().cmp(&b.name.to_lowercase())));
    entries
}

/// The whole view as JSON for the interface (`workspace` shared value).
pub fn published(dir: &Path) -> serde_json::Value {
    serde_json::json!({
        "dir": dir.to_string_lossy(),
        "root": root(dir),
        "changes": changes(dir).iter().map(|c| serde_json::json!({ "code": c.code, "path": c.path })).collect::<Vec<_>>(),
        "files": files(dir).iter().map(|e| serde_json::json!({ "name": e.name, "dir": e.dir })).collect::<Vec<_>>(),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn repo() -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!("nexiloop-term-ws-{}-{}", std::process::id(), rand_suffix()));
        std::fs::create_dir_all(&dir).unwrap();
        let run = |args: &[&str]| {
            assert!(Command::new("git").arg("-C").arg(&dir).args(args).output().unwrap().status.success(), "{args:?}");
        };
        run(&["init", "-q"]);
        run(&["config", "user.email", "t@example.com"]);
        run(&["config", "user.name", "t"]);
        std::fs::write(dir.join("a.txt"), "one\n").unwrap();
        run(&["add", "a.txt"]);
        run(&["commit", "-q", "-m", "a"]);
        dir
    }

    fn rand_suffix() -> u128 {
        std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()
    }

    #[test]
    fn lists_modified_and_untracked_files_and_their_diffs() {
        let dir = repo();
        std::fs::write(dir.join("a.txt"), "one\ntwo\n").unwrap();
        std::fs::create_dir(dir.join("src")).unwrap();
        std::fs::write(dir.join("src/new.rs"), "fn main() {}\n").unwrap();
        let changes = changes(&dir);
        assert!(changes.contains(&Change { code: " M".into(), path: "a.txt".into() }));
        assert!(changes.contains(&Change { code: "??".into(), path: "src/new.rs".into() }));
        assert!(diff(&dir, "a.txt").contains("+two"));
        assert!(diff(&dir, "src/new.rs").contains("+fn main() {}"));
        assert_eq!(diff(&dir, "../etc/passwd"), "");
        let files = files(&dir);
        assert_eq!(files[0], Entry { name: "src".into(), dir: true });
        assert!(files.iter().all(|e| !e.name.starts_with('.')));
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn a_plain_directory_has_no_changes() {
        let dir = std::env::temp_dir().join(format!("nexiloop-term-plain-{}", rand_suffix()));
        std::fs::create_dir_all(&dir).unwrap();
        assert!(changes(&dir).is_empty());
        assert_eq!(root(&dir), None);
        std::fs::remove_dir_all(dir).unwrap();
    }
}
