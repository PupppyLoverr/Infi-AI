//! nl-intelligenced: nL Intelligence for nexiloopOS.
//!
//!   nl-intelligenced [serve]           run the service (systemd user unit nl-intelligenced.service);
//!                                      leaves at once when nL Intelligence is off
//!   nl-intelligenced status|harnesses|packs|canvases|memories|audit
//!   nl-intelligenced ask TEXT          ask, streaming the answer
//!   nl-intelligenced translate --to LANG [--json] [--] TEXT   translate on this device (a local model)
//!   nl-intelligenced utility NAME [ARG] | drop PATH | open CANVAS-ID
//!   nl-intelligenced enable|disable    turn it on or off (starts or stops the user unit)
//!   nl-intelligenced provision PACK    download and check a pack (lite, balanced, voice, runtime, voice-runtime)
//!   nl-intelligenced remove PACK       delete a downloaded pack
//!   nl-intelligenced select HARNESS [MODEL [EFFORT [CONTEXT]]]   choose what answers ("-" keeps, "auto" = best local)
//!   nl-intelligenced voice on|off      push-to-talk
//!   nl-intelligenced delete-canvas ID  delete a saved canvas (and its launcher entry)
//!   nl-intelligenced forget ID | clear forget a memory | clear memories, canvases, audit and undo records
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

/// translate --to LANG [--json] [--] TEXT: the translation, or with --json the service's answer
/// ({"text", "source", "to", "harness"} or {"error"}) as one line.
fn translate_cli(args: &[String]) -> Result<(), String> {
    let (mut to, mut as_json, mut words, mut rest) = (String::from("en"), false, vec![], false);
    let mut i = 0;
    while i < args.len() {
        let a = &args[i];
        if rest {
            words.push(a.clone());
        } else if a == "--" {
            rest = true;
        } else if a == "--json" {
            as_json = true;
        } else if a == "--to" {
            i += 1;
            to = args.get(i).cloned().ok_or("--to needs a language code")?;
        } else if let Some(v) = a.strip_prefix("--to=") {
            to = v.to_string();
        } else {
            words.push(a.clone());
        }
        i += 1;
    }
    let text = words.join(" ");
    let reply = match call_text("Translate", &(text.as_str(), to.as_str())) {
        Ok(r) => r,
        Err(e) => serde_json::json!({"error": e}).to_string(),
    };
    let v: Value = serde_json::from_str(&reply).unwrap_or_default();
    if as_json {
        println!("{}", serde_json::to_string(&v).unwrap_or(reply));
        if v.get("error").is_some() {
            std::process::exit(1);
        }
        return Ok(());
    }
    match (v["text"].as_str(), v["error"].as_str()) {
        (Some(t), _) => {
            println!("{t}");
            Ok(())
        }
        (_, Some(e)) => Err(e.to_string()),
        _ => Err("no answer".into()),
    }
}

fn pretty(text: &str) -> String {
    serde_json::from_str::<Value>(text).map(|v| serde_json::to_string_pretty(&v).unwrap_or_default()).unwrap_or_else(|_| text.to_string())
}

fn systemctl(args: &[&str]) {
    let _ = std::process::Command::new("systemctl").arg("--user").args(args).status();
}

/// The memory database, opened directly: Settings reads and edits it while the service is off too.
fn memory() -> Result<memory::Memory, String> {
    memory::Memory::open(&config::data_dir().join("memory.db")).map_err(|e| format!("memory: {e}"))
}

fn print_json(v: Value) {
    println!("{}", serde_json::to_string_pretty(&v).unwrap_or_default());
}

/// Applies a config change and tells a running service.
fn configure(change: impl FnOnce(&mut config::Config)) -> Result<(), String> {
    let mut c = config::load();
    change(&mut c);
    config::save(&c).map_err(|e| e.to_string())?;
    let harness = if c.harness.is_empty() { "auto" } else { c.harness.as_str() };
    let _ = proxy_call("Select", &(harness, c.model.as_str(), c.effort.as_str(), c.context));
    let _ = proxy_call("SetVoice", &(c.voice,));
    Ok(())
}

fn provision_cli(pack: &str) -> Result<(), String> {
    use std::io::Write;
    let cancel = std::sync::atomic::AtomicBool::new(false);
    let mut last = -1.0f64;
    let msg = provision::install_recorded(pack, &cancel, &mut |f, d| {
        if (f - last).abs() >= 0.01 || f >= 1.0 {
            last = f;
            eprint!("\r{:>3.0}%  {d:<60}", f * 100.0);
            let _ = std::io::stderr().flush();
        }
    })?;
    eprintln!();
    println!("{msg}");
    Ok(())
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
        // Packs are files on disk: no service needed.
        "packs" => {
            print_json(provision::list());
            Ok(())
        }
        "canvases" => memory().map(|m| print_json(json!(m.canvases()))),
        "memories" => memory().map(|m| print_json(json!(m.memories()))),
        "audit" => memory().map(|m| print_json(json!(m.audit_log(a(1).parse().unwrap_or(50).clamp(1, 1000))))),
        "forget" => match a(1).parse::<i64>() {
            Ok(id) => memory()
                .and_then(|m| m.forget(id).map_err(|e| e.to_string()))
                .and_then(|gone| if gone { Ok(()) } else { Err(format!("no memory {id}")) }),
            Err(_) => Err("forget needs a memory id".into()),
        },
        "clear" => memory().and_then(|m| daemon::clear_all(&m).map_err(|e| e.to_string())),
        "provision" => provision_cli(&a(1)),
        "delete-canvas" => memory().and_then(|m| {
            daemon::remove_launcher_entry(&a(1));
            m.delete_canvas(&a(1)).map_err(|e| e.to_string()).and_then(|gone| if gone { Ok(()) } else { Err(format!("no canvas {}", a(1))) })
        }),
        "remove" => provision::remove_pack(&a(1)),
        "select" => {
            let keep = |s: String| if s == "-" { String::new() } else { s };
            let (h, m, e, ctx) = (keep(a(1)), keep(a(2)), keep(a(3)), a(4).parse::<u64>().unwrap_or(0));
            if !e.is_empty() && !harness::EFFORTS.contains(&e.as_str()) {
                Err(format!("effort is one of {}", harness::EFFORTS.join(", ")))
            } else {
                configure(|c| {
                    if h == "auto" {
                        c.harness = String::new();
                    } else if !h.is_empty() {
                        c.harness = h;
                    }
                    if !m.is_empty() {
                        c.model = m;
                    }
                    if !e.is_empty() {
                        c.effort = e;
                    }
                    if ctx > 0 {
                        c.context = ctx.clamp(512, 1 << 20);
                    }
                })
            }
        }
        "voice" => match a(1).as_str() {
            "on" | "off" => configure(|c| c.voice = a(1) == "on"),
            _ => Err("voice on|off".into()),
        },
        "capabilities" => call_text("Capabilities", &()).map(|t| println!("{}", pretty(&t))),
        "ask" => ask(&args[1..].join(" ")),
        "translate" => translate_cli(&args[1..]),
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
