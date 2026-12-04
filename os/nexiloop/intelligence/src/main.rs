//! nl-intelligenced: nL Intelligence for nexiloopOS.
//!
//!   nl-intelligenced [serve]           run the service (systemd user unit nl-intelligenced.service);
//!                                      leaves at once when nL Intelligence is off
//!   nl-intelligenced status|harnesses|packs|canvases|memories|audit
//!   nl-intelligenced ask TEXT          ask, streaming the answer
//!   nl-intelligenced utility NAME [ARG] | drop PATH | open CANVAS-ID
//!   nl-intelligenced enable|disable    turn it on or off (starts or stops the user unit)
//!   nl-intelligenced validate FILE     check an nl.canvas.v1 file offline
//!   nl-intelligenced selftest          offline checks: canvas validator, broker policy, memory

mod broker;
mod canvas;
mod config;
mod daemon;
mod gguf;
mod harness;
mod http;
mod memory;
mod provision;
mod utility;
mod voice;

use serde_json::{json, Value};
use std::time::Duration;
use zbus::blocking::{connection, Connection};

fn serve(force: bool) -> Result<(), String> {
    let cfg = config::load();
    if !cfg.enabled && !force {
        eprintln!("nL Intelligence is off; nothing to do (turn it on in Settings › nL Intelligence)");
        return Ok(());
    }
    let mem = memory::Memory::open(&config::data_dir().join("memory.db")).map_err(|e| format!("memory: {e}"))?;
    let unload = Duration::from_secs(cfg.unload_after_minutes * 60);
    let engine = daemon::Engine::new(cfg, mem);
    let conn = connection::Builder::session()
        .and_then(|b| b.name(daemon::NAME))
        .and_then(|b| b.serve_at(daemon::PATH, daemon::Service { engine: engine.clone() }))
        .and_then(|b| b.build())
        .map_err(|e| format!("session bus: {e}"))?;
    let _ = engine.conn.set(conn);
    eprintln!("nl-intelligenced: serving {} at {}", daemon::NAME, daemon::PATH);
    loop {
        std::thread::sleep(Duration::from_secs(2));
        // An idle model is unloaded: its RAM goes back to the system.
        harness::reap_managed(unload);
        let s = engine.shared.lock().unwrap();
        if s.quit {
            break;
        }
    }
    harness::stop_managed();
    Ok(())
}

fn proxy_call(method: &str, body: &(impl serde::Serialize + zbus::zvariant::DynamicType)) -> Result<zbus::message::Message, String> {
    let c = Connection::session().map_err(|e| e.to_string())?;
    c.call_method(Some(daemon::NAME), daemon::PATH, Some(daemon::NAME), method, body).map_err(|e| match e {
        zbus::Error::MethodError(name, msg, _) if name.as_str().ends_with("ServiceUnknown") || name.as_str().ends_with("NameHasNoOwner") => {
            format!("nL Intelligence isn't running{}", msg.map(|m| format!(" ({m})")).unwrap_or_default())
        }
        other => other.to_string(),
    })
}

fn call_text(method: &str, body: &(impl serde::Serialize + zbus::zvariant::DynamicType)) -> Result<String, String> {
    proxy_call(method, body)?.body().deserialize::<String>().map_err(|e| e.to_string())
}

fn pretty(text: &str) -> String {
    serde_json::from_str::<Value>(text).map(|v| serde_json::to_string_pretty(&v).unwrap_or_default()).unwrap_or_else(|_| text.to_string())
}

fn systemctl(args: &[&str]) {
    let _ = std::process::Command::new("systemctl").arg("--user").args(args).status();
}

fn ask(prompt: &str) -> Result<(), String> {
    let c = Connection::session().map_err(|e| e.to_string())?;
    let rule = zbus::MatchRule::builder()
        .msg_type(zbus::message::Type::Signal)
        .interface(daemon::NAME)
        .and_then(|b| b.path(daemon::PATH))
        .map_err(|e| e.to_string())?
        .build();
    let it = zbus::blocking::MessageIterator::for_match_rule(rule, &c, Some(64)).map_err(|e| e.to_string())?;
    let id: u32 = c
        .call_method(Some(daemon::NAME), daemon::PATH, Some(daemon::NAME), "Ask", &(prompt,))
        .map_err(|e| e.to_string())?
        .body()
        .deserialize()
        .map_err(|e| e.to_string())?;
    use std::io::Write;
    for msg in it {
        let Ok(msg) = msg else { continue };
        let h = msg.header();
        let member = h.member().map(|m| m.to_string()).unwrap_or_default();
        match member.as_str() {
            "Delta" => {
                if let Ok((t, text)) = msg.body().deserialize::<(u32, String)>() {
                    if t == id {
                        print!("{text}");
                        let _ = std::io::stdout().flush();
                    }
                }
            }
            "CanvasReady" => {
                if let Ok((t, c)) = msg.body().deserialize::<(u32, String)>() {
                    if t == id {
                        let v: Value = serde_json::from_str(&c).unwrap_or_default();
                        eprintln!("\n[canvas {} · {} · {}]", v["id"].as_str().unwrap_or(""), v["title"].as_str().unwrap_or(""), v["provenance"].as_str().unwrap_or(""));
                    }
                }
            }
            "Finished" => {
                if let Ok((t, status, text)) = msg.body().deserialize::<(u32, String, String)>() {
                    if t == id {
                        println!();
                        if status != "done" {
                            return Err(format!("{status}: {text}"));
                        }
                        return Ok(());
                    }
                }
            }
            _ => {}
        }
    }
    Ok(())
}

/// Offline checks the image test runs: no bus, no network, no model.
fn selftest() -> Result<(), String> {
    let ok = |c: &Value| canvas::validate(c, "ai", &broker::registered);
    // Malformed canvases are rejected.
    let bad = [
        json!({"schema": "nl.canvas.v2", "title": "x", "root": {"type": "text", "text": "x"}}),
        json!({"schema": "nl.canvas.v1", "title": "x", "root": {"type": "script", "src": "rm -rf ~"}}),
        json!({"schema": "nl.canvas.v1", "title": "x", "root": {"type": "button", "label": "Wipe", "action": {"capability": "shell.run", "args": {"cmd": "rm -rf ~"}}}}),
        json!({"schema": "nl.canvas.v1", "title": "x", "root": {"type": "image_preview", "path": "/etc/shadow"}}),
        json!({"schema": "nl.canvas.v1", "title": "x", "root": {"type": "text", "text": "x", "onload": "fetch()"}}),
    ];
    for b in &bad {
        if ok(b).is_ok() {
            return Err(format!("accepted a malformed canvas: {b}"));
        }
    }
    // A model can't mark its canvas live.
    let c = ok(&json!({"schema": "nl.canvas.v1", "title": "x", "provenance": "live", "root": {"type": "metric", "label": "CPU", "value": "99", "provenance": "live"}}))
        .map_err(|e| format!("{e:?}"))?;
    if c["provenance"] != "ai" || c["root"]["provenance"] != "ai" {
        return Err("an AI canvas was promoted to live".into());
    }
    // Every utility canvas validates as live.
    for (name, _) in utility::UTILITIES {
        if *name == "git" {
            continue;
        }
        let u = utility::build(name, &broker::Context { bus: None }, None)?;
        canvas::validate(&u, "live", &broker::registered).map_err(|e| format!("{name}: {e:?}"))?;
    }
    // The broker has no shell, and privileged actions fail closed without the notch.
    if broker::CAPABILITIES.iter().any(|c| c.name.contains("shell") || c.name.contains("exec")) {
        return Err("a shell capability exists".into());
    }
    if broker::confirm(None, "test", "test") {
        return Err("an approval passed with nobody to click".into());
    }
    let m = memory::Memory::in_memory().map_err(|e| e.to_string())?;
    m.remember("selftest").map_err(|e| e.to_string())?;
    println!("selftest: ok ({} capabilities, {} canvas types)", broker::CAPABILITIES.len(), canvas::CATALOG.len());
    Ok(())
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let a = |i: usize| args.get(i).cloned().unwrap_or_default();
    let r: Result<(), String> = match a(0).as_str() {
        "" | "serve" => serve(args.iter().any(|x| x == "--force")),
        "status" => call_text("Status", &()).map(|t| println!("{}", pretty(&t))),
        "harnesses" => call_text("Harnesses", &(true,)).map(|t| println!("{}", pretty(&t))),
        "packs" => call_text("Packs", &()).map(|t| println!("{}", pretty(&t))),
        "canvases" => call_text("Canvases", &()).map(|t| println!("{}", pretty(&t))),
        "memories" => call_text("Memories", &()).map(|t| println!("{}", pretty(&t))),
        "audit" => call_text("Audit", &(50u32,)).map(|t| println!("{}", pretty(&t))),
        "capabilities" => call_text("Capabilities", &()).map(|t| println!("{}", pretty(&t))),
        "ask" => ask(&args[1..].join(" ")),
        "utility" => call_text("Utility", &(a(1).as_str(), a(2).as_str())).map(|t| println!("{}", pretty(&t))),
        "drop" => call_text("Drop", &(a(1).as_str(),)).map(|t| println!("{}", pretty(&t))),
        "open" => {
            // Pinned canvases open from the launcher: start the service if it isn't running.
            if proxy_call("Status", &()).is_err() {
                systemctl(&["start", "nl-intelligenced.service"]);
                std::thread::sleep(Duration::from_millis(600));
            }
            call_text("OpenCanvas", &(a(1).as_str(),)).map(|t| println!("{}", pretty(&t)))
        }
        "enable" => {
            let mut c = config::load();
            c.enabled = true;
            config::save(&c).map_err(|e| e.to_string()).map(|_| systemctl(&["enable", "--now", "nl-intelligenced.service"]))
        }
        "disable" => {
            let mut c = config::load();
            c.enabled = false;
            let _ = proxy_call("Quit", &());
            config::save(&c).map_err(|e| e.to_string()).map(|_| systemctl(&["disable", "--now", "nl-intelligenced.service"]))
        }
        "validate" => std::fs::read_to_string(a(1)).map_err(|e| e.to_string()).and_then(|t| {
            let v: Value = serde_json::from_str(&t).map_err(|e| format!("not JSON: {e}"))?;
            match canvas::validate(&v, "ai", &broker::registered) {
                Ok(_) => {
                    println!("valid");
                    Ok(())
                }
                Err(errs) => Err(errs.iter().map(|e| e.to_string()).collect::<Vec<_>>().join("\n")),
            }
        }),
        "selftest" => selftest(),
        "--help" | "-h" | "help" => {
            println!("{}", include_str!("main.rs").lines().take_while(|l| l.starts_with("//!")).map(|l| l.trim_start_matches("//!").trim_start_matches(' ')).collect::<Vec<_>>().join("\n"));
            Ok(())
        }
        other => Err(format!("unknown command {other} (try --help)")),
    };
    if let Err(e) = r {
        eprintln!("nl-intelligenced: {e}");
        std::process::exit(1);
    }
}
