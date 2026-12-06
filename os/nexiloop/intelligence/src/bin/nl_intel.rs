use nexiloop_intelligence::{
    broker::{collect_live_snapshot, CapabilityBroker},
    canvas::{build_instant_canvas, validate_canvas},
    hardware::{hardware_presets, probe_hardware},
    harness::{discover_harnesses, models_dir},
    memory::{write_atomic, MemoryStore},
};
use serde_json::{json, Value};
use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::Command;

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let cmd = args.first().map(String::as_str).unwrap_or("status");

    match cmd {
        "status" => {
            let hw = probe_hardware();
            let disc = discover_harnesses(&hw, true, None);
            println!(
                "{}",
                serde_json::to_string_pretty(&json!({
                    "hardware": hw,
                    "active": disc.active,
                    "harnesses": disc.harnesses.len(),
                    "local_models_dir": disc.local_models_dir,
                    "local_model_bytes": disc.local_model_bytes,
                }))
                .unwrap()
            );
        }
        "harnesses" => {
            let hw = probe_hardware();
            let disc = discover_harnesses(&hw, true, None);
            println!("{}", serde_json::to_string_pretty(&disc).unwrap());
        }
        "presets" => {
            let hw = probe_hardware();
            println!(
                "{}",
                serde_json::to_string_pretty(&hardware_presets(&hw)).unwrap()
            );
        }
        "ask" => {
            let prompt = args[1..].join(" ");
            let snap = collect_live_snapshot(None);
            if let Some(spec) = build_instant_canvas(&prompt, &snap) {
                let allowed = CapabilityBroker::registered_actions();
                let v = validate_canvas(&spec, &allowed);
                println!(
                    "{}",
                    serde_json::to_string_pretty(&json!({
                        "ok": v.valid,
                        "provenance": "live",
                        "canvas": spec,
                    }))
                    .unwrap()
                );
            } else {
                println!(
                    "{}",
                    serde_json::to_string_pretty(&json!({
                        "ok": true,
                        "provenance": "ai",
                        "text": "Instant router did not match a built-in dashboard; start nl-intelligenced with a local model or installed harness.",
                    }))
                    .unwrap()
                );
            }
        }
        "action" => {
            let act = args.get(1).map(String::as_str).unwrap_or("");
            let arg_val: Value = args
                .get(2)
                .and_then(|s| serde_json::from_str(s).ok())
                .unwrap_or(Value::Null);
            let broker = CapabilityBroker::new(MemoryStore::default_root());
            let out = broker.execute(act, &arg_val);
            println!("{}", serde_json::to_string_pretty(&out).unwrap());
            if !out.ok {
                std::process::exit(1);
            }
        }
        "enable" => {
            set_enabled(true);
            let _ = Command::new("systemctl")
                .args(["--user", "enable", "--now", "nl-intelligenced.service"])
                .status();
            println!("nL Intelligence enabled.");
        }
        "disable" => {
            set_enabled(false);
            let _ = Command::new("systemctl")
                .args(["--user", "disable", "--now", "nl-intelligenced.service"])
                .status();
            println!("nL Intelligence disabled and background daemon stopped.");
        }
        "provision" => {
            let preset_id = args.get(1).map(String::as_str).unwrap_or("");
            let hw = probe_hardware();
            let presets = hardware_presets(&hw);
            let Some(p) = presets.iter().find(|x| x.id == preset_id) else {
                eprintln!("Unknown preset '{preset_id}'. Run `nl-intel presets` to list options.");
                std::process::exit(1);
            };
            let dir = models_dir();
            let _ = fs::create_dir_all(&dir);
            let dst = dir.join(&p.filename);
            println!(
                "Downloading {} (~{} MB) to {}...",
                p.name,
                p.size_mb,
                dst.display()
            );
            let st = Command::new("curl")
                .args(["-fL", "--progress-bar", "-o", &dst.display().to_string(), &p.download_url])
                .status();
            match st {
                Ok(s) if s.success() => println!("Provisioned {}", dst.display()),
                _ => {
                    let _ = fs::remove_file(&dst);
                    eprintln!("Download failed or cancelled; cleaned up partial file.");
                    std::process::exit(1);
                }
            }
        }
        _ => {
            eprintln!("Usage: nl-intel <status|harnesses|presets|ask <prompt>|action <name> [json]|enable|disable|provision <preset-id>>");
            std::process::exit(2);
        }
    }
}

fn set_enabled(on: bool) {
    let base = env::var("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|_| PathBuf::from(env::var("HOME").unwrap_or_else(|_| "/tmp".into())).join(".config"));
    let p = base.join("nexiloop/intelligence.json");
    let mut val: Value = fs::read_to_string(&p)
        .ok()
        .and_then(|s| serde_json::from_str(&s).ok())
        .unwrap_or_else(|| json!({"enabled": false, "allow_cli_harnesses": true}));
    val["enabled"] = json!(on);
    let _ = write_atomic(&p, &serde_json::to_string_pretty(&val).unwrap());
}
