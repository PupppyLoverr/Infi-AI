use crate::canvas::CanvasSpec;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum MemoryCategory {
    Preferences,
    ProjectContext,
    TaskHistory,
    ReferenceDocs,
    SavedCanvases,
}

impl MemoryCategory {
    pub fn from_str(s: &str) -> Option<Self> {
        match s {
            "preferences" => Some(Self::Preferences),
            "project_context" => Some(Self::ProjectContext),
            "task_history" => Some(Self::TaskHistory),
            "reference_docs" => Some(Self::ReferenceDocs),
            "saved_canvases" => Some(Self::SavedCanvases),
            _ => None,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MemoryEntry {
    pub id: String,
    pub category: MemoryCategory,
    pub title: String,
    pub content: String,
    pub source: String,
    pub created_at: u64,
    pub updated_at: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedCanvasVersion {
    pub version: u32,
    pub saved_at: u64,
    pub spec: CanvasSpec,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedCanvasApp {
    pub id: String,
    pub name: String,
    pub current_version: u32,
    pub pinned_desktop: bool,
    pub versions: Vec<SavedCanvasVersion>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MemoryConfig {
    pub enabled_categories: HashMap<String, bool>,
    pub retention_days: u32,
}

impl Default for MemoryConfig {
    fn default() -> Self {
        let mut m = HashMap::new();
        m.insert("preferences".into(), true);
        m.insert("project_context".into(), true);
        m.insert("task_history".into(), true);
        m.insert("reference_docs".into(), false);
        m.insert("saved_canvases".into(), true);
        Self {
            enabled_categories: m,
            retention_days: 30,
        }
    }
}

pub struct MemoryStore {
    root: PathBuf,
}

impl MemoryStore {
    pub fn open(root: PathBuf) -> std::io::Result<Self> {
        fs::create_dir_all(root.join("canvases"))?;
        Ok(Self { root })
    }

    pub fn default_root() -> PathBuf {
        let base = std::env::var("XDG_DATA_HOME")
            .map(PathBuf::from)
            .unwrap_or_else(|_| {
                PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()))
                    .join(".local/share")
            });
        base.join("nexiloop/intelligence")
    }

    pub fn root(&self) -> &Path {
        &self.root
    }

    pub fn load_config(&self) -> MemoryConfig {
        fs::read_to_string(self.root.join("memory-config.json"))
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
            .unwrap_or_default()
    }

    pub fn save_config(&self, cfg: &MemoryConfig) -> std::io::Result<()> {
        write_atomic(
            &self.root.join("memory-config.json"),
            &serde_json::to_string_pretty(cfg).unwrap_or_default(),
        )
    }

    pub fn is_category_enabled(&self, cat: MemoryCategory) -> bool {
        let key = serde_json::to_value(cat)
            .ok()
            .and_then(|v| v.as_str().map(str::to_string))
            .unwrap_or_default();
        *self
            .load_config()
            .enabled_categories
            .get(&key)
            .unwrap_or(&false)
    }

    fn entries_path(&self) -> PathBuf {
        self.root.join("memory.json")
    }

    pub fn list(&self, category: Option<MemoryCategory>) -> Vec<MemoryEntry> {
        let all: Vec<MemoryEntry> = fs::read_to_string(self.entries_path())
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
            .unwrap_or_default();
        match category {
            Some(c) => all.into_iter().filter(|e| e.category == c).collect(),
            None => all,
        }
    }

    pub fn add(
        &self,
        category: MemoryCategory,
        title: String,
        content: String,
        source: String,
    ) -> std::io::Result<MemoryEntry> {
        let now = unix_now();
        let entry = MemoryEntry {
            id: format!("mem-{now}-{}", fastrand_id()),
            category,
            title,
            content,
            source,
            created_at: now,
            updated_at: now,
        };
        let mut all = self.list(None);
        all.push(entry.clone());
        write_atomic(
            &self.entries_path(),
            &serde_json::to_string_pretty(&all).unwrap_or_default(),
        )?;
        Ok(entry)
    }

    pub fn edit(&self, id: &str, title: String, content: String) -> std::io::Result<bool> {
        let mut all = self.list(None);
        let mut found = false;
        for e in &mut all {
            if e.id == id {
                e.title = title;
                e.content = content;
                e.updated_at = unix_now();
                found = true;
                break;
            }
        }
        if found {
            write_atomic(
                &self.entries_path(),
                &serde_json::to_string_pretty(&all).unwrap_or_default(),
            )?;
        }
        Ok(found)
    }

    pub fn delete(&self, id: &str) -> std::io::Result<bool> {
        let mut all = self.list(None);
        let before = all.len();
        all.retain(|e| e.id != id);
        if all.len() != before {
            write_atomic(
                &self.entries_path(),
                &serde_json::to_string_pretty(&all).unwrap_or_default(),
            )?;
            return Ok(true);
        }
        Ok(false)
    }

    pub fn search(&self, query: &str, category: Option<MemoryCategory>) -> Vec<MemoryEntry> {
        let q = query.to_lowercase();
        self.list(category)
            .into_iter()
            .filter(|e| {
                e.title.to_lowercase().contains(&q)
                    || e.content.to_lowercase().contains(&q)
                    || e.source.to_lowercase().contains(&q)
            })
            .collect()
    }

    pub fn clear(&self, category: Option<MemoryCategory>) -> std::io::Result<usize> {
        let mut all = self.list(None);
        let before = all.len();
        match category {
            Some(c) => all.retain(|e| e.category != c),
            None => all.clear(),
        }
        write_atomic(
            &self.entries_path(),
            &serde_json::to_string_pretty(&all).unwrap_or_default(),
        )?;
        Ok(before - all.len())
    }

    pub fn export_json(&self) -> String {
        let payload = serde_json::json!({
            "config": self.load_config(),
            "entries": self.list(None),
            "saved_canvases": self.list_canvases(),
        });
        serde_json::to_string_pretty(&payload).unwrap_or_else(|_| "{}".into())
    }

    // --- Saved Canvases with Versioning, Rename, Rollback, Export, Pin as App ---

    fn canvas_path(&self, id: &str) -> PathBuf {
        let safe: String = id
            .chars()
            .filter(|c| c.is_ascii_alphanumeric() || *c == '-' || *c == '_')
            .collect();
        self.root.join("canvases").join(format!("{safe}.json"))
    }

    pub fn list_canvases(&self) -> Vec<SavedCanvasApp> {
        let mut out = Vec::new();
        if let Ok(rd) = fs::read_dir(self.root.join("canvases")) {
            for entry in rd.flatten() {
                if entry.path().extension().and_then(|s| s.to_str()) == Some("json") {
                    if let Ok(txt) = fs::read_to_string(entry.path()) {
                        if let Ok(app) = serde_json::from_str::<SavedCanvasApp>(&txt) {
                            out.push(app);
                        }
                    }
                }
            }
        }
        out.sort_by(|a, b| a.name.cmp(&b.name));
        out
    }

    pub fn save_canvas(&self, id: &str, name: &str, spec: CanvasSpec) -> std::io::Result<SavedCanvasApp> {
        let path = self.canvas_path(id);
        let now = unix_now();
        let mut app = fs::read_to_string(&path)
            .ok()
            .and_then(|s| serde_json::from_str::<SavedCanvasApp>(&s).ok())
            .unwrap_or_else(|| SavedCanvasApp {
                id: id.into(),
                name: name.into(),
                current_version: 0,
                pinned_desktop: false,
                versions: Vec::new(),
            });
        app.name = name.into();
        let next_ver = app.versions.iter().map(|v| v.version).max().unwrap_or(0) + 1;
        app.current_version = next_ver;
        app.versions.push(SavedCanvasVersion {
            version: next_ver,
            saved_at: now,
            spec,
        });
        write_atomic(&path, &serde_json::to_string_pretty(&app).unwrap_or_default())?;
        Ok(app)
    }

    pub fn get_canvas(&self, id: &str) -> Option<SavedCanvasApp> {
        fs::read_to_string(self.canvas_path(id))
            .ok()
            .and_then(|s| serde_json::from_str(&s).ok())
    }

    pub fn rename_canvas(&self, id: &str, new_name: &str) -> std::io::Result<bool> {
        let Some(mut app) = self.get_canvas(id) else {
            return Ok(false);
        };
        app.name = new_name.into();
        write_atomic(
            &self.canvas_path(id),
            &serde_json::to_string_pretty(&app).unwrap_or_default(),
        )?;
        Ok(true)
    }

    pub fn restore_canvas_version(&self, id: &str, version: u32) -> std::io::Result<Option<CanvasSpec>> {
        let Some(mut app) = self.get_canvas(id) else {
            return Ok(None);
        };
        let Some(found) = app.versions.iter().find(|v| v.version == version).cloned() else {
            return Ok(None);
        };
        app.current_version = version;
        write_atomic(
            &self.canvas_path(id),
            &serde_json::to_string_pretty(&app).unwrap_or_default(),
        )?;
        Ok(Some(found.spec))
    }

    pub fn delete_canvas(&self, id: &str) -> std::io::Result<bool> {
        let p = self.canvas_path(id);
        if p.exists() {
            fs::remove_file(p)?;
            return Ok(true);
        }
        Ok(false)
    }

    pub fn pin_canvas_desktop(&self, id: &str) -> std::io::Result<Option<PathBuf>> {
        let Some(mut app) = self.get_canvas(id) else {
            return Ok(None);
        };
        let apps_dir = PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into()))
            .join(".local/share/applications");
        fs::create_dir_all(&apps_dir)?;
        let safe: String = id
            .chars()
            .filter(|c| c.is_ascii_alphanumeric() || *c == '-' || *c == '_')
            .collect();
        let desktop_path = apps_dir.join(format!("nl-canvas-{safe}.desktop"));
        let content = format!(
            "[Desktop Entry]\nType=Application\nName={}\nComment=Saved nL Canvas offline app\nExec=nl-canvas --saved {}\nIcon=nexiloop\nCategories=Utility;\n",
            app.name, safe
        );
        write_atomic(&desktop_path, &content)?;
        app.pinned_desktop = true;
        write_atomic(
            &self.canvas_path(id),
            &serde_json::to_string_pretty(&app).unwrap_or_default(),
        )?;
        Ok(Some(desktop_path))
    }
}

pub fn unix_now() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0)
}

fn fastrand_id() -> u32 {
    let nanos = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.subsec_nanos())
        .unwrap_or(42);
    nanos ^ (std::process::id().wrapping_mul(2654435761))
}

pub fn write_atomic(path: &Path, content: &str) -> std::io::Result<()> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let tmp = path.with_extension("tmp");
    fs::write(&tmp, content)?;
    fs::rename(&tmp, path)
}
