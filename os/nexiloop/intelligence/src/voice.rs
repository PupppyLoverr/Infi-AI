use crate::harness::{bin_exists, models_dir};
use serde::{Deserialize, Serialize};
use std::fs;
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct VoiceStatus {
    pub stt_runtime: String,
    pub stt_model_ready: bool,
    pub tts_runtime: String,
    pub tts_model_ready: bool,
    pub recording: bool,
    pub speaking: bool,
    pub voice_assets_bytes: u64,
}

pub struct VoiceEngine {
    recorder: Arc<Mutex<Option<Child>>>,
    speaker: Arc<Mutex<Option<Child>>>,
    capture_wav: PathBuf,
}

impl Default for VoiceEngine {
    fn default() -> Self {
        Self::new()
    }
}

impl VoiceEngine {
    pub fn new() -> Self {
        let run = std::env::var("XDG_RUNTIME_DIR").unwrap_or_else(|_| "/tmp".into());
        Self {
            recorder: Arc::new(Mutex::new(None)),
            speaker: Arc::new(Mutex::new(None)),
            capture_wav: PathBuf::from(run).join("nl-intelligence-ptt.wav"),
        }
    }

    pub fn status(&self) -> VoiceStatus {
        let dir = models_dir();
        let stt_model = dir.join("ggml-tiny.en-q5_1.bin");
        let tts_model = dir.join("en_US-amy-low.onnx");
        let mut bytes = 0u64;
        for p in [&stt_model, &tts_model] {
            if let Ok(m) = fs::metadata(p) {
                bytes += m.len();
            }
        }
        let stt_runtime = if bin_exists("whisper-cli") {
            "whisper.cpp".into()
        } else {
            "not installed".into()
        };
        let tts_runtime = if bin_exists("piper") && tts_model.exists() {
            "piper (neural)".into()
        } else if bin_exists("espeak-ng") {
            "espeak-ng (lightweight)".into()
        } else {
            "not installed".into()
        };
        VoiceStatus {
            stt_runtime,
            stt_model_ready: stt_model.exists(),
            tts_runtime,
            tts_model_ready: tts_model.exists() || bin_exists("espeak-ng"),
            recording: self.recorder.lock().map(|g| g.is_some()).unwrap_or(false),
            speaking: self.speaker.lock().map(|g| g.is_some()).unwrap_or(false),
            voice_assets_bytes: bytes,
        }
    }

    /// Explicit push-to-talk start (never continuously listens).
    pub fn start_push_to_talk(&self) -> Result<(), String> {
        let mut guard = self.recorder.lock().map_err(|_| "lock poisoned")?;
        if guard.is_some() {
            return Ok(());
        }
        let _ = fs::remove_file(&self.capture_wav);
        let child = if bin_exists("pw-record") {
            Command::new("pw-record")
                .args([
                    "--rate",
                    "16000",
                    "--channels",
                    "1",
                    "--format",
                    "s16",
                    &self.capture_wav.display().to_string(),
                ])
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .spawn()
                .map_err(|e| format!("pw-record failed: {e}"))?
        } else if bin_exists("arecord") {
            Command::new("arecord")
                .args([
                    "-f",
                    "S16_LE",
                    "-r",
                    "16000",
                    "-c",
                    "1",
                    &self.capture_wav.display().to_string(),
                ])
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .spawn()
                .map_err(|e| format!("arecord failed: {e}"))?
        } else {
            return Err("no PipeWire (pw-record) or ALSA (arecord) recorder available".into());
        };
        *guard = Some(child);
        Ok(())
    }

    pub fn stop_and_transcribe(&self) -> Result<String, String> {
        if let Ok(mut guard) = self.recorder.lock() {
            if let Some(mut child) = guard.take() {
                let _ = child.kill();
                let _ = child.wait();
            }
        }
        let model = models_dir().join("ggml-tiny.en-q5_1.bin");
        if !model.exists() {
            return Err(format!(
                "local Whisper model not provisioned at {}",
                model.display()
            ));
        }
        if !bin_exists("whisper-cli") {
            return Err("whisper-cli runtime not installed".into());
        }
        let out = Command::new("whisper-cli")
            .args([
                "-m",
                &model.display().to_string(),
                "-f",
                &self.capture_wav.display().to_string(),
                "--no-timestamps",
            ])
            .output()
            .map_err(|e| format!("whisper-cli failed: {e}"))?;
        let _ = fs::remove_file(&self.capture_wav);
        if !out.status.success() {
            return Err(String::from_utf8_lossy(&out.stderr).trim().to_string());
        }
        Ok(String::from_utf8_lossy(&out.stdout).trim().to_string())
    }

    pub fn speak(&self, text: &str) -> Result<(), String> {
        self.cancel();
        let clean = text.trim();
        if clean.is_empty() {
            return Ok(());
        }
        let mut guard = self.speaker.lock().map_err(|_| "lock poisoned")?;
        let piper_model = models_dir().join("en_US-amy-low.onnx");
        if bin_exists("piper") && piper_model.exists() {
            let wav = self.capture_wav.with_file_name("tts-out.wav");
            let mut p = Command::new("piper")
                .args([
                    "--model",
                    &piper_model.display().to_string(),
                    "--output_file",
                    &wav.display().to_string(),
                ])
                .stdin(Stdio::piped())
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .spawn()
                .map_err(|e| format!("piper failed: {e}"))?;
            if let Some(mut sin) = p.stdin.take() {
                use std::io::Write;
                let _ = sin.write_all(clean.as_bytes());
            }
            let _ = p.wait();
            if wav.exists() && bin_exists("pw-play") {
                if let Ok(child) = Command::new("pw-play")
                    .arg(&wav)
                    .stdout(Stdio::null())
                    .stderr(Stdio::null())
                    .spawn()
                {
                    *guard = Some(child);
                    return Ok(());
                }
            }
        }
        if bin_exists("espeak-ng") {
            let child = Command::new("espeak-ng")
                .args(["-s", "165", clean])
                .stdout(Stdio::null())
                .stderr(Stdio::null())
                .spawn()
                .map_err(|e| format!("espeak-ng failed: {e}"))?;
            *guard = Some(child);
            return Ok(());
        }
        Err("no local TTS engine installed (install piper or espeak-ng)".into())
    }

    pub fn cancel(&self) {
        if let Ok(mut g) = self.recorder.lock() {
            if let Some(mut c) = g.take() {
                let _ = c.kill();
                let _ = c.wait();
            }
        }
        if let Ok(mut g) = self.speaker.lock() {
            if let Some(mut c) = g.take() {
                let _ = c.kill();
                let _ = c.wait();
            }
        }
        let _ = fs::remove_file(&self.capture_wav);
    }
}
