use serde::{Deserialize, Serialize};
use std::fs;
use std::path::Path;

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct HardwareProfile {
    pub total_ram_mb: u64,
    pub available_ram_mb: u64,
    pub cpu_cores: usize,
    pub arch: String,
    pub has_avx2: bool,
    pub has_neon: bool,
    pub has_gpu_render_node: bool,
    pub recommended_preset: String,
    pub max_safe_context: u32,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ProvisionPreset {
    pub id: String,
    pub name: String,
    pub kind: String, // "llm" | "voice"
    pub description: String,
    pub size_mb: u64,
    pub est_ram_mb: u64,
    pub quant: String,
    pub filename: String,
    pub download_url: String,
    pub recommended: bool,
    pub fits_hardware: bool,
}

pub fn probe_hardware() -> HardwareProfile {
    let (total_kb, avail_kb) = read_meminfo();
    let total_ram_mb = total_kb / 1024;
    let available_ram_mb = avail_kb / 1024;
    let cpuinfo = fs::read_to_string("/proc/cpuinfo").unwrap_or_default();
    let cpu_cores = std::thread::available_parallelism()
        .map(|n| n.get())
        .unwrap_or(1);
    let arch = std::env::consts::ARCH.to_string();
    let has_avx2 = cpuinfo.contains("avx2");
    let has_neon = arch == "aarch64" || cpuinfo.contains("asimd") || cpuinfo.contains("neon");
    let has_gpu_render_node = Path::new("/dev/dri/renderD128").exists();

    let recommended_preset = if total_ram_mb >= 7500 {
        "balanced-3b".to_string()
    } else if total_ram_mb >= 3500 {
        "lite-1.5b".to_string()
    } else {
        "zero-model".to_string()
    };

    let max_safe_context = if total_ram_mb >= 15000 {
        32768
    } else if total_ram_mb >= 7500 {
        16384
    } else if total_ram_mb >= 3500 {
        8192
    } else {
        4096
    };

    HardwareProfile {
        total_ram_mb,
        available_ram_mb,
        cpu_cores,
        arch,
        has_avx2,
        has_neon,
        has_gpu_render_node,
        recommended_preset,
        max_safe_context,
    }
}

pub fn hardware_presets(hw: &HardwareProfile) -> Vec<ProvisionPreset> {
    vec![
        ProvisionPreset {
            id: "lite-1.5b".into(),
            name: "nL Lite (Qwen2.5 1.5B Instruct)".into(),
            kind: "llm".into(),
            description: "Fast offline assistant & nL Canvas generation for 4 GB+ devices".into(),
            size_mb: 1050,
            est_ram_mb: 1450,
            quant: "Q4_K_M".into(),
            filename: "qwen2.5-1.5b-instruct-q4_k_m.gguf".into(),
            download_url: "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/main/qwen2.5-1.5b-instruct-q4_k_m.gguf".into(),
            recommended: hw.recommended_preset == "lite-1.5b",
            fits_hardware: hw.total_ram_mb >= 3072,
        },
        ProvisionPreset {
            id: "balanced-3b".into(),
            name: "nL Balanced (Qwen2.5 3B Instruct)".into(),
            kind: "llm".into(),
            description: "Higher-accuracy local reasoning, code diffs & rich Canvases for 8 GB+ devices".into(),
            size_mb: 2050,
            est_ram_mb: 2800,
            quant: "Q4_K_M".into(),
            filename: "qwen2.5-3b-instruct-q4_k_m.gguf".into(),
            download_url: "https://huggingface.co/Qwen/Qwen2.5-3B-Instruct-GGUF/resolve/main/qwen2.5-3b-instruct-q4_k_m.gguf".into(),
            recommended: hw.recommended_preset == "balanced-3b",
            fits_hardware: hw.total_ram_mb >= 6144,
        },
        ProvisionPreset {
            id: "voice-whisper-tiny".into(),
            name: "Offline Voice STT (Whisper tiny.en Q5)".into(),
            kind: "voice".into(),
            description: "100% offline push-to-talk speech recognition (~31 MB)".into(),
            size_mb: 31,
            est_ram_mb: 140,
            quant: "Q5_1".into(),
            filename: "ggml-tiny.en-q5_1.bin".into(),
            download_url: "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en-q5_1.bin".into(),
            recommended: true,
            fits_hardware: hw.total_ram_mb >= 1024,
        },
        ProvisionPreset {
            id: "voice-piper-amy".into(),
            name: "Offline Voice TTS (Piper Neural Amy)".into(),
            kind: "voice".into(),
            description: "Natural local neural speech output (~18 MB, falls back to espeak-ng)".into(),
            size_mb: 18,
            est_ram_mb: 90,
            quant: "ONNX".into(),
            filename: "en_US-amy-low.onnx".into(),
            download_url: "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/amy/low/en_US-amy-low.onnx".into(),
            recommended: true,
            fits_hardware: hw.total_ram_mb >= 1024,
        },
    ]
}

fn read_meminfo() -> (u64, u64) {
    let text = fs::read_to_string("/proc/meminfo").unwrap_or_default();
    let mut total = 4096 * 1024;
    let mut avail = 2048 * 1024;
    for line in text.lines() {
        if let Some(rest) = line.strip_prefix("MemTotal:") {
            if let Some(v) = rest.split_whitespace().next().and_then(|s| s.parse::<u64>().ok()) {
                total = v;
            }
        } else if let Some(rest) = line.strip_prefix("MemAvailable:") {
            if let Some(v) = rest.split_whitespace().next().and_then(|s| s.parse::<u64>().ok()) {
                avail = v;
            }
        }
    }
    (total, avail)
}
