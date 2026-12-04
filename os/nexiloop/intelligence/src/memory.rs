//! What the assistant keeps, in one SQLite file (WAL) under the data folder:
//! - `memories`: facts the user asked it to remember (shown and editable in Settings),
//! - `turns`: the conversation (carried across a harness switch),
//! - `canvases` and `canvas_versions`: canvases pinned or saved as apps, every edit a version,
//! - `audit`: every capability the broker ran, with its tier and outcome,
//! - `undo`: how to reverse each reversible change.
//!
//! Everything older than the retention period is dropped at start-up; "Clear data" drops it all.

use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{json, Value};
use std::path::Path;
use std::time::{SystemTime, UNIX_EPOCH};

pub fn now() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0)
}

pub struct Memory {
    db: Connection,
}

const SCHEMA: &str = "
CREATE TABLE IF NOT EXISTS memories (id INTEGER PRIMARY KEY, text TEXT NOT NULL, created INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS turns (id INTEGER PRIMARY KEY, role TEXT NOT NULL, text TEXT NOT NULL, harness TEXT NOT NULL, created INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS canvases (id TEXT PRIMARY KEY, name TEXT NOT NULL, pinned INTEGER NOT NULL DEFAULT 0, version INTEGER NOT NULL, updated INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS canvas_versions (canvas TEXT NOT NULL, version INTEGER NOT NULL, body TEXT NOT NULL, created INTEGER NOT NULL, PRIMARY KEY (canvas, version));
CREATE TABLE IF NOT EXISTS audit (id INTEGER PRIMARY KEY, capability TEXT NOT NULL, tier TEXT NOT NULL, args TEXT NOT NULL, outcome TEXT NOT NULL, origin TEXT NOT NULL, created INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS undo (id INTEGER PRIMARY KEY, capability TEXT NOT NULL, label TEXT NOT NULL, revert TEXT NOT NULL, origin TEXT NOT NULL DEFAULT '', done INTEGER NOT NULL DEFAULT 0, created INTEGER NOT NULL);
";

impl Memory {
    pub fn open(path: &Path) -> rusqlite::Result<Memory> {
        if let Some(d) = path.parent() {
            let _ = std::fs::create_dir_all(d);
        }
        let db = Connection::open(path)?;
        Self::init(db)
    }

    pub fn in_memory() -> rusqlite::Result<Memory> {
        Self::init(Connection::open_in_memory()?)
    }

    fn init(db: Connection) -> rusqlite::Result<Memory> {
        db.pragma_update(None, "journal_mode", "WAL")?;
        db.pragma_update(None, "synchronous", "NORMAL")?;
        db.pragma_update(None, "cache_size", -512)?; // 512 KB: the daemon stays small
        db.execute_batch(SCHEMA)?;
        Ok(Memory { db })
    }

    pub fn prune(&self, retention_days: u64) -> rusqlite::Result<()> {
        let cut = now() - retention_days as i64 * 86_400;
        self.db.execute("DELETE FROM turns WHERE created < ?1", [cut])?;
        self.db.execute("DELETE FROM audit WHERE created < ?1", [cut])?;
        self.db.execute("DELETE FROM undo WHERE created < ?1", [cut])?;
        Ok(())
    }

    pub fn clear(&self) -> rusqlite::Result<()> {
        self.db.execute_batch(
            "DELETE FROM memories; DELETE FROM turns; DELETE FROM canvases; DELETE FROM canvas_versions; DELETE FROM audit; DELETE FROM undo;",
        )?;
        let _ = self.db.execute_batch("VACUUM;");
        Ok(())
    }

    // ---- memories

    pub fn remember(&self, text: &str) -> rusqlite::Result<i64> {
        let text: String = text.trim().chars().take(1000).collect();
        self.db.execute("INSERT INTO memories (text, created) VALUES (?1, ?2)", params![text, now()])?;
        Ok(self.db.last_insert_rowid())
    }

    pub fn edit_memory(&self, id: i64, text: &str) -> rusqlite::Result<bool> {
        let text: String = text.trim().chars().take(1000).collect();
        Ok(self.db.execute("UPDATE memories SET text = ?1 WHERE id = ?2", params![text, id])? > 0)
    }

    pub fn forget(&self, id: i64) -> rusqlite::Result<bool> {
        Ok(self.db.execute("DELETE FROM memories WHERE id = ?1", [id])? > 0)
    }

    pub fn memories(&self) -> Vec<Value> {
        let mut st = match self.db.prepare("SELECT id, text, created FROM memories ORDER BY id") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([], |r| Ok(json!({"id": r.get::<_, i64>(0)?, "text": r.get::<_, String>(1)?, "created": r.get::<_, i64>(2)?})))
            .map(|rows| rows.flatten().collect())
            .unwrap_or_default()
    }

    // ---- conversation

    pub fn add_turn(&self, role: &str, text: &str, harness: &str) -> rusqlite::Result<()> {
        self.db.execute(
            "INSERT INTO turns (role, text, harness, created) VALUES (?1, ?2, ?3, ?4)",
            params![role, text, harness, now()],
        )?;
        Ok(())
    }

    /// The last `n` turns, oldest first, with the harness that answered each.
    pub fn recent_turns(&self, n: usize) -> Vec<(String, String, String)> {
        let mut st = match self.db.prepare("SELECT role, text, harness FROM turns ORDER BY id DESC LIMIT ?1") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        let mut v: Vec<(String, String, String)> = st
            .query_map([n as i64], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))
            .map(|rows| rows.flatten().collect())
            .unwrap_or_default();
        v.reverse();
        v
    }

    pub fn new_conversation(&self) -> rusqlite::Result<()> {
        self.db.execute("DELETE FROM turns", [])?;
        Ok(())
    }

    // ---- canvases

    /// Saves a new version of a canvas (creating it when new) and returns the version number.
    pub fn save_canvas(&self, id: &str, name: &str, body: &Value) -> rusqlite::Result<i64> {
        let cur: Option<i64> =
            self.db.query_row("SELECT version FROM canvases WHERE id = ?1", [id], |r| r.get(0)).optional()?;
        let version = cur.unwrap_or(0) + 1;
        let t = now();
        self.db.execute(
            "INSERT INTO canvas_versions (canvas, version, body, created) VALUES (?1, ?2, ?3, ?4)",
            params![id, version, body.to_string(), t],
        )?;
        if cur.is_some() {
            self.db.execute("UPDATE canvases SET version = ?1, updated = ?2 WHERE id = ?3", params![version, t, id])?;
        } else {
            self.db.execute(
                "INSERT INTO canvases (id, name, pinned, version, updated) VALUES (?1, ?2, 0, ?3, ?4)",
                params![id, name, version, t],
            )?;
        }
        Ok(version)
    }

    pub fn rename_canvas(&self, id: &str, name: &str) -> rusqlite::Result<bool> {
        Ok(self.db.execute("UPDATE canvases SET name = ?1 WHERE id = ?2", params![name, id])? > 0)
    }

    pub fn pin_canvas(&self, id: &str, pinned: bool) -> rusqlite::Result<bool> {
        Ok(self.db.execute("UPDATE canvases SET pinned = ?1 WHERE id = ?2", params![pinned as i64, id])? > 0)
    }

    pub fn delete_canvas(&self, id: &str) -> rusqlite::Result<bool> {
        self.db.execute("DELETE FROM canvas_versions WHERE canvas = ?1", [id])?;
        Ok(self.db.execute("DELETE FROM canvases WHERE id = ?1", [id])? > 0)
    }

    pub fn canvas(&self, id: &str, version: Option<i64>) -> Option<Value> {
        let body: Option<String> = match version {
            Some(v) => self
                .db
                .query_row("SELECT body FROM canvas_versions WHERE canvas = ?1 AND version = ?2", params![id, v], |r| r.get(0))
                .optional()
                .ok()
                .flatten(),
            None => self
                .db
                .query_row(
                    "SELECT b.body FROM canvases c JOIN canvas_versions b ON b.canvas = c.id AND b.version = c.version WHERE c.id = ?1",
                    [id],
                    |r| r.get(0),
                )
                .optional()
                .ok()
                .flatten(),
        };
        body.and_then(|b| serde_json::from_str(&b).ok())
    }

    pub fn canvases(&self) -> Vec<Value> {
        let mut st = match self.db.prepare("SELECT id, name, pinned, version, updated FROM canvases ORDER BY updated DESC") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([], |r| {
            Ok(json!({"id": r.get::<_, String>(0)?, "name": r.get::<_, String>(1)?, "pinned": r.get::<_, i64>(2)? != 0,
                      "version": r.get::<_, i64>(3)?, "updated": r.get::<_, i64>(4)?}))
        })
        .map(|rows| rows.flatten().collect())
        .unwrap_or_default()
    }

    pub fn canvas_versions(&self, id: &str) -> Vec<Value> {
        let mut st = match self.db.prepare("SELECT version, created FROM canvas_versions WHERE canvas = ?1 ORDER BY version DESC") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([id], |r| Ok(json!({"version": r.get::<_, i64>(0)?, "created": r.get::<_, i64>(1)?})))
            .map(|rows| rows.flatten().collect())
            .unwrap_or_default()
    }

    /// Makes an earlier version current again, as a new version (history is never rewritten).
    pub fn rollback(&self, id: &str, version: i64) -> rusqlite::Result<Option<i64>> {
        let Some(body) = self.canvas(id, Some(version)) else { return Ok(None) };
        let name: String = self.db.query_row("SELECT name FROM canvases WHERE id = ?1", [id], |r| r.get(0))?;
        self.save_canvas(id, &name, &body).map(Some)
    }

    // ---- audit and undo

    pub fn audit(&self, capability: &str, tier: &str, args: &Value, outcome: &str, origin: &str) {
        let _ = self.db.execute(
            "INSERT INTO audit (capability, tier, args, outcome, origin, created) VALUES (?1, ?2, ?3, ?4, ?5, ?6)",
            params![capability, tier, args.to_string(), outcome, origin, now()],
        );
    }

    pub fn audit_log(&self, limit: usize) -> Vec<Value> {
        let mut st = match self
            .db
            .prepare("SELECT id, capability, tier, args, outcome, origin, created FROM audit ORDER BY id DESC LIMIT ?1")
        {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([limit as i64], |r| {
            Ok(json!({"id": r.get::<_, i64>(0)?, "capability": r.get::<_, String>(1)?, "tier": r.get::<_, String>(2)?,
                      "args": serde_json::from_str::<Value>(&r.get::<_, String>(3)?).unwrap_or(Value::Null),
                      "outcome": r.get::<_, String>(4)?, "origin": r.get::<_, String>(5)?, "created": r.get::<_, i64>(6)?}))
        })
        .map(|rows| rows.flatten().collect())
        .unwrap_or_default()
    }

    /// Records how to reverse a change. `origin` groups the changes of one task or canvas, so
    /// "Undo Task" can put all of them back.
    pub fn push_undo(&self, capability: &str, label: &str, revert: &Value, origin: &str) -> i64 {
        let _ = self.db.execute(
            "INSERT INTO undo (capability, label, revert, origin, created) VALUES (?1, ?2, ?3, ?4, ?5)",
            params![capability, label, revert.to_string(), origin, now()],
        );
        self.db.last_insert_rowid()
    }

    /// The most recent change not yet undone (or a given one): (id, capability, label, revert).
    pub fn pending_undo(&self, id: Option<i64>) -> Option<(i64, String, String, Value)> {
        let row = |r: &rusqlite::Row| -> rusqlite::Result<(i64, String, String, String)> { Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)) };
        let found = match id {
            Some(id) => self
                .db
                .query_row("SELECT id, capability, label, revert FROM undo WHERE id = ?1 AND done = 0", [id], row)
                .optional(),
            None => self
                .db
                .query_row("SELECT id, capability, label, revert FROM undo WHERE done = 0 ORDER BY id DESC LIMIT 1", [], row)
                .optional(),
        };
        found.ok().flatten().map(|(i, c, l, r)| (i, c, l, serde_json::from_str(&r).unwrap_or(Value::Null)))
    }

    /// The changes of one task or canvas not yet undone, newest first.
    pub fn pending_for(&self, origin: &str) -> Vec<i64> {
        let mut st = match self.db.prepare("SELECT id FROM undo WHERE origin = ?1 AND done = 0 ORDER BY id DESC") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([origin], |r| r.get(0)).map(|rows| rows.flatten().collect()).unwrap_or_default()
    }

    pub fn mark_undone(&self, id: i64) {
        let _ = self.db.execute("UPDATE undo SET done = 1 WHERE id = ?1", [id]);
    }

    pub fn undo_list(&self, limit: usize) -> Vec<Value> {
        let mut st = match self.db.prepare("SELECT id, capability, label, done, created, origin FROM undo ORDER BY id DESC LIMIT ?1") {
            Ok(s) => s,
            Err(_) => return vec![],
        };
        st.query_map([limit as i64], |r| {
            Ok(json!({"id": r.get::<_, i64>(0)?, "capability": r.get::<_, String>(1)?, "label": r.get::<_, String>(2)?,
                      "done": r.get::<_, i64>(3)? != 0, "created": r.get::<_, i64>(4)?, "origin": r.get::<_, String>(5)?}))
        })
        .map(|rows| rows.flatten().collect())
        .unwrap_or_default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn memories_canvases_versions_and_undo() {
        let m = Memory::in_memory().unwrap();
        let id = m.remember("  I prefer dark mode  ").unwrap();
        assert_eq!(m.memories()[0]["text"], "I prefer dark mode");
        assert!(m.edit_memory(id, "I like dark mode").unwrap());
        assert!(m.forget(id).unwrap());
        assert!(m.memories().is_empty());

        assert_eq!(m.save_canvas("c1", "Disk", &json!({"v": 1})).unwrap(), 1);
        assert_eq!(m.save_canvas("c1", "ignored", &json!({"v": 2})).unwrap(), 2);
        assert_eq!(m.canvas("c1", None).unwrap()["v"], 2);
        assert_eq!(m.rollback("c1", 1).unwrap(), Some(3));
        assert_eq!(m.canvas("c1", None).unwrap()["v"], 1);
        assert_eq!(m.canvas_versions("c1").len(), 3);
        assert!(m.rename_canvas("c1", "Storage").unwrap());
        assert_eq!(m.canvases()[0]["name"], "Storage");

        let first = m.push_undo("appearance.set_dark", "Light again", &json!({}), "util-appearance");
        let u = m.push_undo("audio.set_volume", "Volume 30% → 80%", &json!({"volume": 0.3}), "util-appearance");
        assert_eq!(m.pending_undo(None).unwrap().0, u);
        assert_eq!(m.pending_for("util-appearance"), vec![u, first]);
        m.mark_undone(u);
        assert_eq!(m.pending_undo(None).unwrap().0, first);
        m.mark_undone(first);
        assert!(m.pending_undo(None).is_none());

        m.add_turn("user", "hi", "ollama").unwrap();
        m.add_turn("assistant", "hello", "ollama").unwrap();
        assert_eq!(m.recent_turns(10).len(), 2);
        assert_eq!(m.recent_turns(1)[0].1, "hello");

        m.audit("audio.set_volume", "reversible", &json!({}), "ok", "canvas");
        assert_eq!(m.audit_log(5).len(), 1);
        m.clear().unwrap();
        assert!(m.canvases().is_empty() && m.audit_log(5).is_empty());
    }
}
