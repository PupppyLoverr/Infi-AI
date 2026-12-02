// SPDX-FileCopyrightText: 2026 nexiloop
// SPDX-License-Identifier: BSD-3-Clause

//! nexiloop tools on the computer-use server: look, skins, scenes, undo,
//! ask_user, and an isolated agent desktop. Hide/show refuses critical
//! shell elements and requires an approval token.

use std::fs;
use std::path::PathBuf;
use std::process::{Command, Stdio};

use serde_json::{json, Value};

const CRITICAL: &[&str] = &[
    "menubar", "menu-bar", "dock", "lock", "close", "traffic", "password", "auth", "stop", "login",
];

#[derive(Clone, Debug)]
struct Look {
    material: String,
    rim: String,
    vibrancy: String,
    skin: String,
}

impl Default for Look {
    fn default() -> Self {
        Self { material: "glass".into(), rim: "1.4".into(), vibrancy: "0.5".into(), skin: "glass".into() }
    }
}

pub struct Nexiloop {
    look: Look,
    undo: Vec<Look>,
    pending_approval: Option<String>,
    approvals: Vec<String>,
    question: Option<String>,
    answer: Option<String>,
    agent: Option<std::process::Child>,
    config: PathBuf,
}

impl Default for Nexiloop {
    fn default() -> Self {
        let config = std::env::var_os("NEXILOOP_CONFIG_HOME")
            .map(PathBuf::from)
            .unwrap_or_else(|| PathBuf::from("/tmp"))
            .join("nexiloop-look.json");
        let mut tool = Self {
            look: Look::default(),
            undo: Vec::new(),
            pending_approval: None,
            approvals: Vec::new(),
            question: None,
            answer: None,
            agent: None,
            config,
        };
        tool.load();
        tool
    }
}

impl Nexiloop {
    pub fn schemas() -> Vec<Value> {
        vec![
            tool("look_schema", "The look keys the shell reads.", "{}"),
            tool("look_get", "Reads material, rim, vibrancy and skin.", "{}"),
            tool("look_set", "Sets one look key and keeps the previous value for undo.", r#"{"type":"object","properties":{"key":{"type":"string"},"value":{"type":"string"}},"required":["key","value"]}"#),
            tool("undo", "Restores the previous look.", "{}"),
            tool("skin_list", "Named skins.", "{}"),
            tool("skin_apply", "Applies a skin.", r#"{"type":"object","properties":{"name":{"type":"string"}},"required":["name"]}"#),
            tool("hide", "Hides a non-critical element after approval.", r#"{"type":"object","properties":{"element":{"type":"string"},"approval":{"type":"string"}},"required":["element"]}"#),
            tool("show", "Shows a non-critical element after approval.", r#"{"type":"object","properties":{"element":{"type":"string"},"approval":{"type":"string"}},"required":["element"]}"#),
            tool("scene_render", "Draws a declarative scene (rects, circles, particles) to a PNG. No code is executed.", r#"{"type":"object","properties":{"scene":{"type":"object"},"path":{"type":"string"}},"required":["scene","path"]}"#),
            tool("ask_user", "Records a question for the user.", r#"{"type":"object","properties":{"question":{"type":"string"}},"required":["question"]}"#),
            tool("answer_user", "Stores the user's answer.", r#"{"type":"object","properties":{"answer":{"type":"string"}},"required":["answer"]}"#),
            tool("agent_desktop_start", "Starts a nested cutefish-compositor for an agent desktop when the binary exists.", r#"{"type":"object","properties":{"socket":{"type":"string"}}}"#),
            tool("agent_desktop_stop", "Stops the nested compositor.", "{}"),
        ]
    }

    pub fn call(&mut self, name: &str, arguments: &Value) -> Option<Result<Value, String>> {
        let result = match name {
            "look_schema" => Ok(text("material, rim, vibrancy, skin")),
            "look_get" => Ok(json!({ "content": [{ "type": "text", "text": self.look_text() }] })),
            "look_set" => self.look_set(arguments),
            "undo" => self.undo(),
            "skin_list" => Ok(text("glass, forest, ocean, graphite, sunset, night")),
            "skin_apply" => self.skin(arguments),
            "hide" | "show" => self.visibility(name, arguments),
            "scene_render" => self.scene(arguments),
            "ask_user" => {
                let question = arguments.get("question").and_then(Value::as_str).unwrap_or("").to_string();
                if question.is_empty() {
                    Err("question is required".into())
                } else {
                    self.question = Some(question.clone());
                    Ok(text(&format!("Asked: {question}")))
                }
            }
            "answer_user" => {
                let answer = arguments.get("answer").and_then(Value::as_str).unwrap_or("").to_string();
                self.answer = Some(answer.clone());
                Ok(text(&format!("Answer recorded: {answer}")))
            }
            "agent_desktop_start" => self.agent_start(arguments),
            "agent_desktop_stop" => self.agent_stop(),
            _ => return None,
        };
        Some(result)
    }

    fn look_text(&self) -> String {
        format!(
            "material={} rim={} vibrancy={} skin={}",
            self.look.material, self.look.rim, self.look.vibrancy, self.look.skin
        )
    }

    fn look_set(&mut self, arguments: &Value) -> Result<Value, String> {
        let key = arguments.get("key").and_then(Value::as_str).unwrap_or("");
        let value = arguments.get("value").and_then(Value::as_str).unwrap_or("");
        if value.is_empty() {
            return Err("value is required".into());
        }
        self.undo.push(self.look.clone());
        match key {
            "material" => self.look.material = value.into(),
            "rim" => self.look.rim = value.into(),
            "vibrancy" => self.look.vibrancy = value.into(),
            "skin" => self.look.skin = value.into(),
            _ => return Err(format!("unknown look key {key}")),
        }
        self.save();
        Ok(text(&self.look_text()))
    }

    fn undo(&mut self) -> Result<Value, String> {
        let Some(previous) = self.undo.pop() else {
            return Err("nothing to undo".into());
        };
        self.look = previous;
        self.save();
        Ok(text(&self.look_text()))
    }

    fn skin(&mut self, arguments: &Value) -> Result<Value, String> {
        let name = arguments.get("name").and_then(Value::as_str).unwrap_or("");
        let (material, vibrancy) = match name {
            "glass" => ("glass", "0.5"),
            "forest" => ("acrylic", "0.45"),
            "ocean" => ("glass", "0.55"),
            "graphite" => ("normal", "0.3"),
            "sunset" => ("acrylic", "0.6"),
            "night" => ("normal", "0.2"),
            _ => return Err(format!("unknown skin {name}")),
        };
        self.undo.push(self.look.clone());
        self.look.skin = name.into();
        self.look.material = material.into();
        self.look.vibrancy = vibrancy.into();
        self.save();
        Ok(text(&self.look_text()))
    }

    fn visibility(&mut self, action: &str, arguments: &Value) -> Result<Value, String> {
        let element = arguments.get("element").and_then(Value::as_str).unwrap_or("").to_lowercase();
        if element.is_empty() {
            return Err("element is required".into());
        }
        if CRITICAL.iter().any(|word| element.contains(word)) {
            return Err(format!("refusing to {action} critical element {element}"));
        }
        let approval = arguments.get("approval").and_then(Value::as_str).unwrap_or("");
        if approval.is_empty() {
            let token = format!("approve-{}-{}", action, self.approvals.len() + 1);
            self.pending_approval = Some(token.clone());
            return Ok(text(&format!("approval required: {token}")));
        }
        if self.pending_approval.as_deref() != Some(approval) {
            return Err("approval token does not match".into());
        }
        self.pending_approval = None;
        self.approvals.push(format!("{action} {element}"));
        Ok(text(&format!("{action} {element}")))
    }

    fn scene(&self, arguments: &Value) -> Result<Value, String> {
        let scene = arguments.get("scene").cloned().unwrap_or(json!({}));
        let path = arguments.get("path").and_then(Value::as_str).unwrap_or("");
        if path.is_empty() {
            return Err("path is required".into());
        }
        if scene.to_string().contains("script") || scene.to_string().contains("eval") {
            return Err("scene rejected: no code execution".into());
        }
        render_scene(&scene, path)?;
        Ok(text(&format!("rendered {path}")))
    }

    fn agent_start(&mut self, arguments: &Value) -> Result<Value, String> {
        if self.agent.is_some() {
            return Err("an agent desktop is already running".into());
        }
        let socket = arguments.get("socket").and_then(Value::as_str).unwrap_or("nexiloop-agent");
        let binary = std::env::var("NEXILOOP_COMPOSITOR").unwrap_or_else(|_| "cutefish-compositor".into());
        match Command::new(&binary)
            .args(["--no-drm", "--socket", socket, "--headless-outputs=1"])
            .stdin(Stdio::null())
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .spawn()
        {
            Ok(child) => {
                let id = child.id();
                self.agent = Some(child);
                Ok(text(&format!("agent desktop pid {id} socket {socket}")))
            }
            Err(error) => Err(format!("agent desktop did not start ({binary}): {error}")),
        }
    }

    fn agent_stop(&mut self) -> Result<Value, String> {
        let Some(mut child) = self.agent.take() else {
            return Err("no agent desktop".into());
        };
        let _ = child.kill();
        let _ = child.wait();
        Ok(text("agent desktop stopped"))
    }

    fn save(&self) {
        if let Some(parent) = self.config.parent() {
            let _ = fs::create_dir_all(parent);
        }
        let body = json!({
            "material": self.look.material,
            "rim": self.look.rim,
            "vibrancy": self.look.vibrancy,
            "skin": self.look.skin,
        });
        let _ = fs::write(&self.config, body.to_string());
    }

    fn load(&mut self) {
        let Ok(text) = fs::read_to_string(&self.config) else { return };
        let Ok(value) = serde_json::from_str::<Value>(&text) else { return };
        if let Some(v) = value.get("material").and_then(Value::as_str) { self.look.material = v.into(); }
        if let Some(v) = value.get("rim").and_then(Value::as_str) { self.look.rim = v.into(); }
        if let Some(v) = value.get("vibrancy").and_then(Value::as_str) { self.look.vibrancy = v.into(); }
        if let Some(v) = value.get("skin").and_then(Value::as_str) { self.look.skin = v.into(); }
    }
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

fn render_scene(scene: &Value, path: &str) -> Result<(), String> {
    const W: usize = 320;
    const H: usize = 180;
    let mut pixels = vec![255u8; W * H * 4];
    let shapes = scene.get("shapes").and_then(Value::as_array).cloned().unwrap_or_default();
    for shape in shapes {
        let kind = shape.get("type").and_then(Value::as_str).unwrap_or("rect");
        let x = shape.get("x").and_then(Value::as_f64).unwrap_or(0.0) as i32;
        let y = shape.get("y").and_then(Value::as_f64).unwrap_or(0.0) as i32;
        let w = shape.get("w").and_then(Value::as_f64).unwrap_or(20.0) as i32;
        let h = shape.get("h").and_then(Value::as_f64).unwrap_or(20.0) as i32;
        let color = parse_color(shape.get("color").and_then(Value::as_str).unwrap_or("#222222"));
        match kind {
            "circle" => paint_circle(&mut pixels, W, x, y, w.max(h) / 2, color),
            _ => paint_rect(&mut pixels, W, H, x, y, w, h, color),
        }
    }
    if let Some(particles) = scene.get("particles").and_then(Value::as_array) {
        for particle in particles {
            let mut px = particle.get("x").and_then(Value::as_f64).unwrap_or(10.0);
            let mut py = particle.get("y").and_then(Value::as_f64).unwrap_or(10.0);
            let vx = particle.get("vx").and_then(Value::as_f64).unwrap_or(1.0);
            let vy = particle.get("vy").and_then(Value::as_f64).unwrap_or(0.4);
            let n = particle.get("n").and_then(Value::as_u64).unwrap_or(12).min(80) as i32;
            let color = parse_color(particle.get("color").and_then(Value::as_str).unwrap_or("#3366ff"));
            for _ in 0..n {
                paint_rect(&mut pixels, W, H, px as i32, py as i32, 2, 2, color);
                px += vx;
                py += vy;
            }
        }
    }
    let file = fs::File::create(path).map_err(|e| e.to_string())?;
    let mut encoder = png::Encoder::new(file, W as u32, H as u32);
    encoder.set_color(png::ColorType::Rgba);
    encoder.set_depth(png::BitDepth::Eight);
    let mut writer = encoder.write_header().map_err(|e| e.to_string())?;
    writer.write_image_data(&pixels).map_err(|e| e.to_string())?;
    Ok(())
}

fn parse_color(text: &str) -> [u8; 4] {
    let hex = text.trim_start_matches('#');
    if hex.len() == 6 {
        if let Ok(value) = u32::from_str_radix(hex, 16) {
            return [(value >> 16) as u8, (value >> 8) as u8, value as u8, 255];
        }
    }
    [34, 34, 34, 255]
}

fn paint_rect(pixels: &mut [u8], width: usize, height: usize, x: i32, y: i32, w: i32, h: i32, color: [u8; 4]) {
    for yy in y.max(0)..(y + h).min(height as i32) {
        for xx in x.max(0)..(x + w).min(width as i32) {
            let i = (yy as usize * width + xx as usize) * 4;
            pixels[i..i + 4].copy_from_slice(&color);
        }
    }
}

fn paint_circle(pixels: &mut [u8], width: usize, cx: i32, cy: i32, radius: i32, color: [u8; 4]) {
    let r = radius.max(1);
    for yy in (cy - r)..(cy + r) {
        for xx in (cx - r)..(cx + r) {
            let dx = xx - cx;
            let dy = yy - cy;
            if dx * dx + dy * dy <= r * r {
                paint_rect(pixels, width, 10_000, xx, yy, 1, 1, color);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hide_refuses_the_dock_and_requires_approval() {
        let mut tool = Nexiloop::default();
        assert!(tool.call("hide", &json!({"element":"dock"})).unwrap().is_err());
        let pending = tool.call("hide", &json!({"element":"shelf"})).unwrap().unwrap();
        let text = pending["content"][0]["text"].as_str().unwrap();
        let token = text.rsplit(' ').next().unwrap();
        assert!(tool.call("hide", &json!({"element":"shelf","approval":"nope"})).unwrap().is_err());
        assert!(tool.call("hide", &json!({"element":"shelf","approval":token})).unwrap().is_ok());
    }

    #[test]
    fn look_undo_and_scene() {
        let mut tool = Nexiloop::default();
        tool.call("look_set", &json!({"key":"material","value":"acrylic"})).unwrap().unwrap();
        tool.call("undo", &json!({})).unwrap().unwrap();
        let got = tool.call("look_get", &json!({})).unwrap().unwrap();
        assert!(got["content"][0]["text"].as_str().unwrap().contains("material=glass"));
        let path = std::env::temp_dir().join(format!("nexiloop-scene-{}.png", std::process::id()));
        tool.call("scene_render", &json!({
            "path": path,
            "scene": { "shapes": [{"type":"rect","x":4,"y":4,"w":20,"h":10,"color":"#112233"}], "particles": [{"x":8,"y":8,"vx":2,"vy":1,"n":5,"color":"#ff8800"}] }
        })).unwrap().unwrap();
        assert!(path.exists());
        let _ = fs::remove_file(path);
        assert!(tool.call("scene_render", &json!({"path":"/tmp/x.png","scene":{"script":"no"}})).unwrap().is_err());
    }
}
