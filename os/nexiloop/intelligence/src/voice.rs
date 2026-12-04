//! Optional push-to-talk: PipeWire records while the key or button is held (`pw-record`), the
//! Offline Voice model turns it into text (whisper.cpp), and answers can be read out (piper with a
//! voice in the data folder, else espeak-ng). Off unless the user turns voice on; nothing listens
//! between presses.

use crate::config::data_dir;
use std::path::PathBuf;
use std::process::{Child, Command, Stdio};
use std::sync::Mutex;
use std::time::Duration;

fn on_path(name: &str) -> Option<PathBuf> {
    let path = std::env::var_os("PATH")?;
    std::env::split_paths(&path).map(|d| d.join(name)).find(|p| p.is_file())
}

pub fn stt_binary() -> Option<PathBuf> {
    ["whisper-cli", "whisper-cpp", "whisper.cpp", "whisper"].iter().find_map(|n| on_path(n))
}

pub fn tts_binary() -> Option<PathBuf> {
    on_path("piper").filter(|_| piper_voice().is_some()).or_else(|| on_path("espeak-ng"))
}

fn piper_voice() -> Option<PathBuf> {
    std::fs::read_dir(data_dir().join("voice")).ok()?.flatten().map(|e| e.path()).find(|p| p.extension().is_some_and(|e| e == "onnx"))
}

pub fn stt_model() -> Option<PathBuf> {
    let p = data_dir().join("voice/ggml-tiny.en-q8_0.bin");
    p.is_file().then_some(p)
}

pub fn status() -> serde_json::Value {
    serde_json::json!({
        "recorder": on_path("pw-record").is_some(),
        "recogniser": stt_binary().map(|p| p.to_string_lossy().to_string()),
        "model": stt_model().is_some(),
        "speech": tts_binary().map(|p| p.to_string_lossy().to_string()),
        "listening": RECORDING.lock().unwrap().is_some(),
    })
}

static RECORDING: Mutex<Option<(Child, PathBuf)>> = Mutex::new(None);

fn wav_path() -> PathBuf {
    std::env::var_os("XDG_RUNTIME_DIR").map(PathBuf::from).unwrap_or_else(std::env::temp_dir).join("nl-intelligence-ptt.wav")
}

pub fn start_listening() -> Result<(), String> {
    if stt_binary().is_none() || stt_model().is_none() {
        return Err("Voice needs the Offline Voice pack and whisper.cpp (Settings › nL Intelligence)".into());
    }
    let mut g = RECORDING.lock().unwrap();
    if g.is_some() {
        return Ok(());
    }
    let wav = wav_path();
    let _ = std::fs::remove_file(&wav);
    let child = Command::new("pw-record")
        .args(["--rate", "16000", "--channels", "1", "--format", "s16"])
        .arg(&wav)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map_err(|e| format!("pw-record: {e}"))?;
    *g = Some((child, wav));
    Ok(())
}

/// Stops recording and returns what was said.
pub fn stop_listening() -> Result<String, String> {
    let (mut child, wav) = RECORDING.lock().unwrap().take().ok_or("not listening")?;
    // SIGINT lets pw-record finish the WAV header.
    let _ = Command::new("kill").args(["-INT", &child.id().to_string()]).status();
    for _ in 0..40 {
        if matches!(child.try_wait(), Ok(Some(_))) {
            break;
        }
        std::thread::sleep(Duration::from_millis(50));
    }
    let _ = child.kill();
    let _ = child.wait();
    let text = transcribe(&wav);
    let _ = std::fs::remove_file(&wav);
    text
}

pub fn transcribe(wav: &std::path::Path) -> Result<String, String> {
    let bin = stt_binary().ok_or("whisper.cpp is not installed")?;
    let model = stt_model().ok_or("the Offline Voice pack is not installed")?;
    let threads = std::thread::available_parallelism().map(|n| n.get().min(4)).unwrap_or(2).to_string();
    let out = Command::new(bin)
        .args(["-m"])
        .arg(&model)
        .args(["-f"])
        .arg(wav)
        .args(["-nt", "-np", "-l", "en", "-t", &threads])
        .stdin(Stdio::null())
        .output()
        .map_err(|e| format!("whisper: {e}"))?;
    if !out.status.success() {
        return Err("speech recognition failed".into());
    }
    Ok(clean_transcript(&String::from_utf8_lossy(&out.stdout)))
}

/// whisper.cpp prints blank lines and markers like [BLANK_AUDIO]; keep the words.
pub fn clean_transcript(s: &str) -> String {
    let mut out = String::new();
    for l in s.lines() {
        let mut t = l.trim().to_string();
        while let (Some(a), Some(b)) = (t.find('['), t.find(']')) {
            if b < a {
                break;
            }
            t.replace_range(a..=b, "");
        }
        let t = t.trim();
        if !t.is_empty() {
            if !out.is_empty() {
                out.push(' ');
            }
            out.push_str(t);
        }
    }
    out
}

pub fn speak(text: &str) -> Result<(), String> {
    let text: String = text.chars().filter(|c| !c.is_control() || *c == '\n').take(2000).collect();
    if let (Some(piper), Some(voice)) = (on_path("piper"), piper_voice()) {
        let wav = wav_path().with_file_name("nl-intelligence-say.wav");
        let mut child = Command::new(piper)
            .arg("--model")
            .arg(&voice)
            .arg("--output_file")
            .arg(&wav)
            .stdin(Stdio::piped())
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .spawn()
            .map_err(|e| e.to_string())?;
        if let Some(mut i) = child.stdin.take() {
            use std::io::Write;
            let _ = i.write_all(text.as_bytes());
        }
        let _ = child.wait();
        let _ = Command::new("pw-play").arg(&wav).status();
        let _ = std::fs::remove_file(&wav);
        return Ok(());
    }
    let espeak = on_path("espeak-ng").ok_or("no speech output installed (espeak-ng)")?;
    // "--" ends options: the text can't be read as one.
    Command::new(espeak).args(["-s", "165", "--"]).arg(&text).stdout(Stdio::null()).stderr(Stdio::null()).spawn().map(|_| ()).map_err(|e| e.to_string())
}

#[cfg(test)]
mod tests {
    #[test]
    fn transcript_cleanup() {
        assert_eq!(super::clean_transcript("\n [BLANK_AUDIO]\n  Turn on dark mode. \n"), "Turn on dark mode.");
        assert_eq!(super::clean_transcript("[00:00.000 --> 00:02.000] hi"), "hi");
    }
}
