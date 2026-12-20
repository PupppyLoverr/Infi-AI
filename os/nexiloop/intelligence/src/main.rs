use nexiloop_intelligence::{
    broker::{collect_live_snapshot, CapabilityBroker},
    canvas::{build_instant_canvas, validate_canvas, CanvasSpec},
    hardware::{hardware_presets, probe_hardware},
    harness::{discover_harnesses, infer, ActiveSelection},
    memory::{unix_now, write_atomic, MemoryCategory, MemoryStore},
    voice::VoiceEngine,
};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::fs;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use zbus::{blocking::connection::Builder, interface};

#[derive(Debug, Clone, Serialize, Deserialize)]
struct PersistedConfig {
    enabled: bool,
    allow_cli_harnesses: bool,
    selection: Option<ActiveSelection>,
}

impl Default for PersistedConfig {
    fn default() -> Self {
        Self {
            enabled: false,
            allow_cli_harnesses: true,
            selection: None,
        }
    }
}

struct DaemonState {
    config: PersistedConfig,
    visual_state: String, // idle | listening | processing | generating_ui | executing | awaiting_approval | completed | failed | cancelled
    last_canvas: Option<CanvasSpec>,
    last_response: String,
    active_task_id: Option<String>,
}

struct IntelligenceService {
    state: Arc<Mutex<DaemonState>>,
    cancelled: Arc<AtomicBool>,
    memory: Arc<MemoryStore>,
    broker: Arc<CapabilityBroker>,
    voice: Arc<VoiceEngine>,
}

fn config_path() -> PathBuf {
    let base = std::env::var("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|_| {
            PathBuf::from(std::env::var("HOME").unwrap_or_else(|_| "/tmp".into())).join(".config")
        });
    base.join("nexiloop/intelligence.json")
}

fn load_config() -> PersistedConfig {
    fs::read_to_string(config_path())
        .ok()
        .and_then(|s| serde_json::from_str(&s).ok())
        .unwrap_or_default()
}

fn save_config(cfg: &PersistedConfig) {
    let _ = write_atomic(
        &config_path(),
        &serde_json::to_string_pretty(cfg).unwrap_or_default(),
    );
}

fn self_rss_kb() -> u64 {
    fs::read_to_string("/proc/self/status")
        .ok()
        .and_then(|s| {
            s.lines()
                .find_map(|l| l.strip_prefix("VmRSS:"))
                .and_then(|v| v.split_whitespace().next())
                .and_then(|n| n.parse::<u64>().ok())
        })
        .unwrap_or(0)
}

#[interface(name = "org.nexiloop.Intelligence")]
impl IntelligenceService {
    fn status(&self) -> String {
        let hw = probe_hardware();
        let st = self.state.lock().unwrap();
        let disc = discover_harnesses(&hw, st.config.allow_cli_harnesses, st.config.selection.as_ref());
        let voice = self.voice.status();
        json!({
            "enabled": st.config.enabled,
            "allow_cli_harnesses": st.config.allow_cli_harnesses,
            "visual_state": st.visual_state,
            "active": disc.active,
            "hardware": hw,
            "daemon_rss_kb": self_rss_kb(),
            "local_model_bytes": disc.local_model_bytes,
            "voice": voice,
            "has_canvas": st.last_canvas.is_some(),
        })
        .to_string()
    }

    fn discover_harnesses(&self) -> String {
        let hw = probe_hardware();
        let st = self.state.lock().unwrap();
        let disc = discover_harnesses(&hw, st.config.allow_cli_harnesses, st.config.selection.as_ref());
        serde_json::to_string(&disc).unwrap_or_else(|_| "{}".into())
    }

    fn presets(&self) -> String {
        let hw = probe_hardware();
        serde_json::to_string(&hardware_presets(&hw)).unwrap_or_else(|_| "[]".into())
    }

    fn select_model(&self, harness_id: &str, model_id: &str, context_window: u32, effort: &str) -> String {
        let mut st = self.state.lock().unwrap();
        let prev_harness = st
            .config
            .selection
            .as_ref()
            .map(|s| s.harness_id.clone())
            .unwrap_or_default();
        let sel = ActiveSelection {
            harness_id: harness_id.into(),
            model_id: model_id.into(),
            context_window: context_window.max(2048),
            effort: effort.into(),
        };
        st.config.selection = Some(sel.clone());
        save_config(&st.config);
        let handoff = if !prev_harness.is_empty() && prev_harness != harness_id {
            Some(format!("Your next message continues this task with {harness_id}."))
        } else {
            None
        };
        json!({ "ok": true, "active": sel, "handoff_banner": handoff }).to_string()
    }

    fn set_allow_cli_harnesses(&self, allow: bool) -> String {
        let mut st = self.state.lock().unwrap();
        st.config.allow_cli_harnesses = allow;
        save_config(&st.config);
        json!({ "ok": true, "allow_cli_harnesses": allow }).to_string()
    }

    fn ask(&self, prompt: &str) -> String {
        self.cancelled.store(false, Ordering::Relaxed);
        let task_id = format!("task-{}", unix_now());
        {
            let mut st = self.state.lock().unwrap();
            st.visual_state = "processing".into();
            st.active_task_id = Some(task_id.clone());
        }

        let snap = collect_live_snapshot(None);
        if let Some(spec) = build_instant_canvas(prompt, &snap) {
            let allowed = CapabilityBroker::registered_actions();
            let v = validate_canvas(&spec, &allowed);
            if v.valid {
                let mut st = self.state.lock().unwrap();
                st.visual_state = "completed".into();
                st.last_canvas = Some(spec.clone());
                st.last_response = format!("Rendered live '{}' canvas.", spec.title);
                if self.memory.is_category_enabled(MemoryCategory::TaskHistory) {
                    let _ = self.memory.add(
                        MemoryCategory::TaskHistory,
                        spec.title.clone(),
                        prompt.to_string(),
                        "instant-local".into(),
                    );
                }
                return json!({
                    "ok": true,
                    "task_id": task_id,
                    "visual_state": "completed",
                    "provenance": "live",
                    "harness_id": "instant-local",
                    "model_id": "instant-v1",
                    "text": st.last_response,
                    "canvas": spec,
                })
                .to_string();
            }
        }

        let active = {
            let hw = probe_hardware();
            let st = self.state.lock().unwrap();
            discover_harnesses(&hw, st.config.allow_cli_harnesses, st.config.selection.as_ref()).active
        };

        match infer(&active, prompt, &self.cancelled) {
            Ok(text) => {
                let mut st = self.state.lock().unwrap();
                st.visual_state = "completed".into();
                st.last_response = text.clone();
                if self.memory.is_category_enabled(MemoryCategory::TaskHistory) {
                    let _ = self.memory.add(
                        MemoryCategory::TaskHistory,
                        prompt.chars().take(48).collect(),
                        text.chars().take(400).collect(),
                        active.harness_id.clone(),
                    );
                }
                json!({
                    "ok": true,
                    "task_id": task_id,
                    "visual_state": "completed",
                    "provenance": "ai",
                    "harness_id": active.harness_id,
                    "model_id": active.model_id,
                    "text": text,
                    "canvas": Value::Null,
                })
                .to_string()
            }
            Err(err) => {
                let mut st = self.state.lock().unwrap();
                let next_state = if err == "cancelled" { "cancelled" } else { "failed" };
                st.visual_state = next_state.into();
                json!({
                    "ok": false,
                    "task_id": task_id,
                    "visual_state": next_state,
                    "error": err,
                })
                .to_string()
            }
        }
    }

    fn cancel(&self) -> String {
        self.cancelled.store(true, Ordering::Relaxed);
        self.voice.cancel();
        let mut st = self.state.lock().unwrap();
        st.visual_state = "cancelled".into();
        json!({ "ok": true, "visual_state": "cancelled" }).to_string()
    }

    fn execute_action(&self, action: &str, arg_json: &str) -> String {
        let arg: Value = serde_json::from_str(arg_json).unwrap_or(Value::Null);
        let outcome = self.broker.execute(action, &arg);
        if outcome.requires_approval {
            if let Ok(mut st) = self.state.lock() {
                st.visual_state = "awaiting_approval".into();
            }
        }
        serde_json::to_string(&outcome).unwrap_or_else(|_| "{}".into())
    }

    fn undo_last(&self) -> String {
        let outcome = self.broker.execute("undo.last", &Value::Null);
        serde_json::to_string(&outcome).unwrap_or_else(|_| "{}".into())
    }

    fn last_canvas(&self) -> String {
        let st = self.state.lock().unwrap();
        match &st.last_canvas {
            Some(c) => serde_json::to_string(c).unwrap_or_else(|_| "{}".into()),
            None => "{}".into(),
        }
    }

    fn list_canvases(&self) -> String {
        serde_json::to_string(&self.memory.list_canvases()).unwrap_or_else(|_| "[]".into())
    }

    fn save_canvas(&self, id: &str, name: &str, spec_json: &str) -> String {
        let Ok(spec) = serde_json::from_str::<CanvasSpec>(spec_json) else {
            return json!({"ok": false, "error": "invalid canvas JSON"}).to_string();
        };
        let allowed = CapabilityBroker::registered_actions();
        let v = validate_canvas(&spec, &allowed);
        if !v.valid {
            return json!({"ok": false, "errors": v.errors}).to_string();
        }
        match self.memory.save_canvas(id, name, spec) {
            Ok(app) => json!({"ok": true, "app": app}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn rename_canvas(&self, id: &str, new_name: &str) -> String {
        match self.memory.rename_canvas(id, new_name) {
            Ok(ok) => json!({"ok": ok}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn restore_canvas_version(&self, id: &str, version: u32) -> String {
        match self.memory.restore_canvas_version(id, version) {
            Ok(Some(spec)) => json!({"ok": true, "spec": spec}).to_string(),
            Ok(None) => json!({"ok": false, "error": "version not found"}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn delete_canvas(&self, id: &str) -> String {
        match self.memory.delete_canvas(id) {
            Ok(ok) => json!({"ok": ok}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn pin_canvas_app(&self, id: &str) -> String {
        match self.memory.pin_canvas_desktop(id) {
            Ok(Some(p)) => json!({"ok": true, "desktop": p.display().to_string()}).to_string(),
            Ok(None) => json!({"ok": false, "error": "canvas not found"}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn memory_list(&self, category: &str) -> String {
        let cat = if category.is_empty() { None } else { MemoryCategory::from_str(category) };
        serde_json::to_string(&self.memory.list(cat)).unwrap_or_else(|_| "[]".into())
    }

    fn memory_search(&self, query: &str, category: &str) -> String {
        let cat = if category.is_empty() { None } else { MemoryCategory::from_str(category) };
        serde_json::to_string(&self.memory.search(query, cat)).unwrap_or_else(|_| "[]".into())
    }

    fn memory_add(&self, category: &str, title: &str, content: &str, source: &str) -> String {
        let Some(cat) = MemoryCategory::from_str(category) else {
            return json!({"ok": false, "error": "invalid category"}).to_string();
        };
        match self.memory.add(cat, title.into(), content.into(), source.into()) {
            Ok(e) => json!({"ok": true, "entry": e}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn memory_delete(&self, id: &str) -> String {
        match self.memory.delete(id) {
            Ok(ok) => json!({"ok": ok}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn memory_clear(&self, category: &str) -> String {
        let cat = if category.is_empty() { None } else { MemoryCategory::from_str(category) };
        match self.memory.clear(cat) {
            Ok(n) => json!({"ok": true, "removed": n}).to_string(),
            Err(e) => json!({"ok": false, "error": e.to_string()}).to_string(),
        }
    }

    fn memory_export(&self) -> String {
        self.memory.export_json()
    }

    fn voice_start_ptt(&self) -> String {
        if let Ok(mut st) = self.state.lock() {
            st.visual_state = "listening".into();
        }
        match self.voice.start_push_to_talk() {
            Ok(()) => json!({"ok": true, "recording": true}).to_string(),
            Err(e) => json!({"ok": false, "error": e}).to_string(),
        }
    }

    fn voice_stop_transcribe(&self) -> String {
        match self.voice.stop_and_transcribe() {
            Ok(text) => {
                if let Ok(mut st) = self.state.lock() {
                    st.visual_state = "idle".into();
                }
                json!({"ok": true, "text": text}).to_string()
            }
            Err(e) => {
                if let Ok(mut st) = self.state.lock() {
                    st.visual_state = "failed".into();
                }
                json!({"ok": false, "error": e}).to_string()
            }
        }
    }

    fn voice_speak(&self, text: &str) -> String {
        match self.voice.speak(text) {
            Ok(()) => json!({"ok": true}).to_string(),
            Err(e) => json!({"ok": false, "error": e}).to_string(),
        }
    }
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let cfg = load_config();
    // A service launch is not consent. Standalone Enable writes the preference.
    if !cfg.enabled {
        return Ok(());
    }

    let root = MemoryStore::default_root();
    let memory = Arc::new(MemoryStore::open(root.clone())?);
    let broker = Arc::new(CapabilityBroker::new(root));
    let voice = Arc::new(VoiceEngine::new());

    let svc = IntelligenceService {
        state: Arc::new(Mutex::new(DaemonState {
            config: cfg,
            visual_state: "idle".into(),
            last_canvas: None,
            last_response: String::new(),
            active_task_id: None,
        })),
        cancelled: Arc::new(AtomicBool::new(false)),
        memory,
        broker,
        voice,
    };

    let _conn = Builder::session()?
        .name("org.nexiloop.Intelligence")?
        .serve_at("/Intelligence", svc)?
        .build()?;

    loop {
        std::thread::sleep(std::time::Duration::from_secs(3600));
    }
}
