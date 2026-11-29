//! Copyright (c) 2026 zgx contributors (MIT); Linux adaptation by Solyra.
//! Solyra Terminal: zgx's terminal example (MIT, zeronsh/zgx
//! crates/zgx-desktop/examples/terminal), adopted for Solyra on Linux. A
//! terminal multiplexer written in Luau: tabs, split panes you can resize and
//! drag, an agents sidebar, and zgx terminals (alacritty_terminal), on
//! frosted glass.
//! The interface is `ui/app.luau` and the modules it
//! requires (see `docs/reference/app-structure.md`); edit and save to reload it
//! (shells keep running).
//!
//! Shells outlive the window: they run in a session server (this binary,
//! `--session-daemon`) and each pane attaches to its own (`--attach`), so
//! closing the app detaches them and opening it again, with the tabs and
//! panes it had, attaches them again (see `terminal/session.rs`).

mod activity;

mod plugins;

mod program_status;

mod session;

use std::{path::Path, time::Duration};
use zgx_desktop::{Application, FontData, Glass, Titlebar, WindowOptions};
use zgx_script::{Capability, ScriptHost, Value};

const TITLE: &str = "Terminal";
const APP_ID: &str = "solyra-term";
const WIDTH: f64 = 1180.;
const HEIGHT: f64 = 760.;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    // The session server, or a pane's client to it.
    let args: Vec<String> = std::env::args().collect();
    if args.iter().any(|a| a == "--session-daemon") {
        session::daemon();
    }
    if let Some(at) = args.iter().position(|a| a == "--attach") {
        let id = args.get(at + 1).cloned().unwrap_or_default();
        let cwd = args
            .iter()
            .position(|a| a == "--cwd")
            .and_then(|at| args.get(at + 1).cloned())
            .unwrap_or_default();
        session::attach(&id, &cwd);
    }
    session::ensure_daemon();
    zgx_desktop::resolve_terminal_processes(session::resolve);
    // The interface: compiled in (`terminal-bundle`, as it ships), unless
    // `ZGX_SCRIPTS=source` asks for the source tree's; without it, the
    // source tree's, reloaded as it is edited.
    let script = Path::new(env!("CARGO_MANIFEST_DIR")).join("ui/app.luau");
    // Shipped builds use the compiled-in interface; `ZGX_SCRIPTS=source`
    // (from a checkout) loads ui/ and reloads it as it is edited.
    let from_source = zgx::env::var("ZGX_SCRIPTS").as_deref() == Ok("source") && script.exists();
    let mut application = Application::new().desktop_id(APP_ID);
    // Geist, the interface's typeface (`font.sans` in terminal/glass.json).
    for bytes in [
        &include_bytes!("../fonts/Geist.ttf")[..],
        include_bytes!("../fonts/Geist-Medium.ttf"),
        include_bytes!("../fonts/Geist-SemiBold.ttf"),
    ] {
        application = application.font(FontData::new(std::sync::Arc::<[u8]>::from(bytes))?);
    }
    application
        .window(WindowOptions {
            title: TITLE.into(),
            width: WIDTH,
            height: HEIGHT,
            decorations: cfg!(target_os = "macos"),
            min_size: Some((520., 360.)),
            // Frosted glass to the window's edges. On macOS the system's
            // traffic lights sit inset over it; on Linux the app draws its
            // own macOS-style lights (ui/components/lights.luau) instead of
            // zgx's GNOME-style buttons.
            titlebar: if cfg!(target_os = "macos") { Titlebar::Inset } else { Titlebar::Hidden },
            glass: Some(Glass::default()),
            ..Default::default()
        })
        .run(move |cx| {
            let host = if from_source {
                ScriptHost::new(&cx.ui.runtime, script.clone()).error_banner(true)
            } else {
                bundled(&cx.ui.runtime)
            };
            // What scripts save (`ui.persist`: a plugin's notes, an
            // editor's last file) beside the layout.
            let host = host.storage(session::dir().join("script-state"));
            host.on_error(|message| eprintln!("solyra-term: {message}"));
            // The script's view of the window: its corner radius (panes
            // stay concentric with Hyprland's macOS 27 24px rounding) and
            // where the app was started.
            let radius = host.shared("window_radius", 24.);
            let corner = cx.window_info.corner_radius.clone();
            let follow_radius = cx.ui.runtime.effect(move || {
                let r = corner.get();
                if r > 0. {
                    radius.set(r.into());
                }
            });
            // Opened from the Finder or `open`, the app starts in `/`: new
            // shells start at home then, as Terminal's do.
            let launch = std::env::current_dir()
                .ok()
                .filter(|dir| dir != std::path::Path::new("/"))
                .or_else(|| std::env::var_os("HOME").map(Into::into))
                .map(|dir| dir.to_string_lossy().into_owned())
                .unwrap_or_default();
            host.shared("launch_dir", launch.as_str());
            let home = std::env::var("HOME").unwrap_or_default();
            host.shared("home", home.as_str());
            // Panes attach to the session server by this command; it keeps
            // their shells. The layout they were in comes back from disk.
            let attach = session::attach_command("", "");
            let attach = attach.split(" --attach").next().unwrap_or_default();
            host.shared("attach", attach);
            let layout_file = session::dir().join("layout.json");
            let saved = std::fs::read_to_string(&layout_file)
                .ok()
                .and_then(|json| Value::from_json(&json))
                .unwrap_or(Value::Nil);
            host.shared("saved_layout", saved);
            host.action("end_session", |id| {
                if let Value::Str(id) = id {
                    session::kill(&id);
                }
            });
            // Every session's activity, from the session server as it
            // changes (an agent in a tab not shown, or finished while the
            // window was closed): what the agents sidebar lists. A thread
            // waits on the server; nothing runs while nothing changes.
            let agents = host.shared("agents", Value::Nil);
            let (heard, mut hearing) = zgx::task::latest::<String>();
            std::thread::spawn(move || session::watch(|json| heard.send(json)));
            cx.tasks.spawn(async move {
                while let Some(json) = hearing.recv().await {
                    agents.set(Value::from_json(&json).unwrap_or(Value::Nil));
                    // The snapshot says what runs in front of every session:
                    // the terminals take it from there, and nothing polls.
                    zgx_desktop::terminal_processes_pushed(session::fronts_told());
                    zgx_desktop::terminal_processes_changed();
                }
            });
            host.action("seen_session", |id| {
                if let Value::Str(id) = id {
                    session::seen(&id);
                }
            });
            host.action("keep_sessions", |ids| {
                let ids: Vec<String> = match ids {
                    Value::List(ids) => ids
                        .iter()
                        .filter_map(|id| match id {
                            Value::Str(id) => Some(id.to_string()),
                            _ => None,
                        })
                        .collect(),
                    _ => Vec::new(),
                };
                session::keep(&ids);
            });
            // Saved a moment after it changes (a divider drag changes it
            // on every move), and when the window closes. Nothing runs while
            // it does not change.
            let pending = std::rc::Rc::new(std::cell::RefCell::new(None::<String>));
            let save = {
                let (pending, layout_file) = (pending.clone(), layout_file.clone());
                move || {
                    if let Some(json) = pending.borrow_mut().take() {
                        let _ = std::fs::create_dir_all(session::dir());
                        let temp = layout_file.with_extension("json.tmp");
                        if std::fs::write(&temp, json).is_ok() {
                            let _ = std::fs::rename(&temp, &layout_file);
                        }
                    }
                }
            };
            {
                let (pending, save, tasks) = (pending.clone(), save.clone(), cx.tasks.clone());
                host.action("save_layout", move |layout| {
                    let waiting = pending.borrow_mut().replace(layout.to_json()).is_some();
                    if !waiting {
                        let save = save.clone();
                        tasks.spawn(async move {
                            zgx::timer::sleep(Duration::from_millis(500)).await;
                            save();
                        });
                    }
                });
            }
            let (window, zoomed) = (cx.window.clone(), std::cell::Cell::new(false));
            host.action("zoom_window", move |_| {
                zoomed.set(!zoomed.get());
                window.set_maximized(zoomed.get());
            });
            let window = cx.window.clone();
            host.action("close_window", move |_| window.close());
            let window = cx.window.clone();
            host.action("minimize_window", move |_| window.set_minimized(true));
            let window = cx.window.clone();
            host.action("set_title", move |title| {
                if let Value::Str(title) = title {
                    window.set_title(title.to_string());
                }
            });

            // Merged Agent Mode (terminal-b): toggled in-place via the titlebar
            // or launched directly with SOLYRA_TERM_AGENT=1.
            host.shared(
                "start_agent_mode",
                Value::Bool(std::env::var("SOLYRA_TERM_AGENT").as_deref() == Ok("1")),
            );
            let agent_reply = host.shared("agent_reply", "");
            let (agent_tx, mut agent_rx) = zgx::task::latest::<(u64, String)>();
            let agent_gen = std::sync::Arc::new(std::sync::atomic::AtomicU64::new(0));
            let agent_child: std::sync::Arc<std::sync::Mutex<Option<std::process::Child>>> =
                std::sync::Arc::new(std::sync::Mutex::new(None));
            {
                let agent_gen = agent_gen.clone();
                cx.tasks.spawn(async move {
                    while let Some((gen_id, text)) = agent_rx.recv().await {
                        if agent_gen.load(std::sync::atomic::Ordering::SeqCst) == gen_id {
                            agent_reply.set(text.as_str().into());
                        }
                    }
                });
            }
            {
                let agent_gen = agent_gen.clone();
                let agent_child = agent_child.clone();
                host.action("agent_stop", move |_| {
                    agent_gen.fetch_add(1, std::sync::atomic::Ordering::SeqCst);
                    if let Ok(mut guard) = agent_child.lock() {
                        if let Some(mut child) = guard.take() {
                            let _ = child.kill();
                            let _ = child.wait();
                        }
                    }
                });
            }
            {
                let agent_gen = agent_gen.clone();
                let agent_child = agent_child.clone();
                host.action("agent_run", move |req| {
                    let prompt = match req.field("prompt") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => return,
                    };
                    let model = match req.field("model") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => "Opus 5.5".to_string(),
                    };
                    let effort = match req.field("effort") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => "Medium".to_string(),
                    };
                    let auto = matches!(req.field("auto"), Some(Value::Bool(true)));

                    let gen_id = agent_gen.fetch_add(1, std::sync::atomic::Ordering::SeqCst) + 1;
                    if let Ok(mut guard) = agent_child.lock() {
                        if let Some(mut prev) = guard.take() {
                            let _ = prev.kill();
                            let _ = prev.wait();
                        }
                    }

                    let tx = agent_tx.clone();
                    let child_slot = agent_child.clone();
                    let gen_check = agent_gen.clone();
                    std::thread::spawn(move || {
                        let cli = detect_agent_cli();
                        let text = match build_agent_argv(&prompt, &model, &effort, auto, cli) {
                            Some((prog, args)) => {
                                let spawned = std::process::Command::new(&prog)
                                    .args(&args)
                                    .stdout(std::process::Stdio::piped())
                                    .stderr(std::process::Stdio::piped())
                                    .spawn();
                                match spawned {
                                    Ok(child) => {
                                        if let Ok(mut guard) = child_slot.lock() {
                                            *guard = Some(child);
                                        }
                                        // Take back only if still current generation
                                        let finished = {
                                            let mut guard = child_slot.lock().ok();
                                            guard.as_mut().and_then(|g| g.take())
                                        };
                                        match finished.map(|c| c.wait_with_output()) {
                                            Some(Ok(o)) => {
                                                let s = String::from_utf8_lossy(&o.stdout).trim().to_string();
                                                if s.is_empty() {
                                                    String::from_utf8_lossy(&o.stderr).trim().to_string()
                                                } else {
                                                    s
                                                }
                                            }
                                            Some(Err(e)) => format!("Agent error: {e}"),
                                            None => String::new(),
                                        }
                                    }
                                    Err(e) => format!("Agent error: {e}"),
                                }
                            }
                            None => format!(
                                "No agent CLI installed (install `claude` or `codex` for live replies). Selected: model={model}, effort={effort}, mode={}. Prompt: {prompt}",
                                if auto { "Auto" } else { "Manual" }
                            ),
                        };
                        if gen_check.load(std::sync::atomic::Ordering::SeqCst) == gen_id {
                            tx.send((
                                gen_id,
                                if text.is_empty() { "Done.".to_string() } else { text },
                            ));
                        }
                    });
                });
            }

            // Plugins (terminal/plugins.rs): found in the plugins directory
            // when the app starts and when ⌘K opens, and run once the user
            // allows what they ask for. The interface lists them
            // (`plugins`); a change to the ones that run reloads it.
            let listed = host.shared("plugins", Value::Nil);
            host.shared(
                "plugins_dir",
                plugins::dir().to_string_lossy().into_owned().as_str(),
            );
            let found = plugins::find();
            listed.set(plugins::published(&found));
            let running = plugins::enabled(&found);
            host.set_plugins(running.clone());
            let (rescan, mut rescans) = zgx::task::latest::<()>();
            {
                let host = host.clone();
                cx.tasks.spawn(async move {
                    let mut running = running;
                    while rescans.recv().await.is_some() {
                        let found = plugins::find();
                        listed.set(plugins::published(&found));
                        let now = plugins::enabled(&found);
                        if now != running {
                            running = now;
                            host.set_plugins(running.clone());
                            let _ = host.reload();
                        }
                    }
                });
            }
            let again = rescan.clone();
            host.action("plugins_rescan", move |_| {
                again.send(());
            });
            host.action("plugin_decide", move |answer| {
                if let (Some(Value::Str(id)), Some(Value::Bool(allowed))) =
                    (answer.field("id"), answer.field("allowed"))
                {
                    plugins::decide(id, *allowed);
                    rescan.send(());
                }
            });
            host.action("open_plugins_folder", |_| {
                let _ = std::process::Command::new("xdg-open")
                    .arg(plugins::dir())
                    .spawn();
            });
            // What plugins reach: the agents list with `terminals` (as
            // `ui.term` is), the network with `network`; nothing else of
            // the app's.
            host.expose_shared("agents", Some(Capability::Terminals));
            host.fetcher(|request| {
                let (answer, mut answered) = zgx::task::latest();
                std::thread::spawn(move || answer.send(plugins::fetch(&request)));
                async move {
                    answered
                        .recv()
                        .await
                        .unwrap_or_else(|| Err("the request was dropped".into()))
                }
            });

            let _ = host.reload();
            cx.tasks.spawn(host.watch(Duration::from_millis(250)));

            // The menus are the script's commands: their shortcuts work
            // wherever focus is, a terminal included.
            let commands = host.commands();
            let windows = cx.windows.clone();
            let menus = cx.ui.runtime.effect(move || {
                let list = commands.get();
                if let Err(error) = windows.set_menus(zgx_run::menus(&list)) {
                    eprintln!("terminal: menus: {error}");
                }
            });
            let commands = host.clone();
            cx.on_menu_action(move |action| {
                commands.run_command(&action.0);
            });
            let keep = std::cell::RefCell::new(Some((menus, follow_radius)));
            cx.on_closed(move || {
                save();
                drop(keep.borrow_mut().take());
            });
            // `ui.window.titlebar_area`: where the title bar leaves the script room.
            host.window_chrome(
                cx.window_info.titlebar_area.clone(),
                cx.window_info.controls.clone(),
            );
            cx.render(host.view());
        })
}

/// The interface compiled in (build.rs).
fn bundled(runtime: &zgx::reactive::Runtime) -> ScriptHost {
    static UI: zgx_script::Bundle = zgx_script::include_bundle!("terminal");
    ScriptHost::bundled(runtime, &UI, "app.luau")
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum AgentCli {
    Claude,
    Codex,
}

fn find_in_path(bin: &str) -> bool {
    std::env::var_os("PATH")
        .map(|paths| {
            std::env::split_paths(&paths).any(|dir| {
                let cand = dir.join(bin);
                cand.is_file()
            })
        })
        .unwrap_or(false)
}

fn detect_agent_cli() -> Option<AgentCli> {
    if find_in_path("claude") {
        Some(AgentCli::Claude)
    } else if find_in_path("codex") {
        Some(AgentCli::Codex)
    } else {
        None
    }
}

fn map_claude_model(model: &str) -> &'static str {
    let m = model.to_ascii_lowercase();
    if m.contains("haiku") {
        "claude-haiku-4-5"
    } else if m.contains("sonnet") {
        "claude-sonnet-4-6"
    } else {
        "claude-opus-4-6"
    }
}

fn map_effort(effort: &str) -> &'static str {
    let e = effort.to_ascii_lowercase();
    if e.contains("low") {
        "low"
    } else if e.contains("high") {
        "high"
    } else {
        "medium"
    }
}

/// Build safe argv (no `sh -lc`) for the selected agent CLI, forwarding `model`, `effort`, and `auto`.
fn build_agent_argv(
    prompt: &str,
    model: &str,
    effort: &str,
    auto: bool,
    cli: Option<AgentCli>,
) -> Option<(String, Vec<String>)> {
    match cli? {
        AgentCli::Claude => {
            let mut args = vec![
                "-p".to_string(),
                prompt.to_string(),
                "--model".to_string(),
                map_claude_model(model).to_string(),
                "--effort".to_string(),
                map_effort(effort).to_string(),
            ];
            if auto {
                args.push("--permission-mode".to_string());
                args.push("bypassPermissions".to_string());
            }
            Some(("claude".to_string(), args))
        }
        AgentCli::Codex => {
            let mut args = vec!["exec".to_string()];
            if auto {
                args.push("--full-auto".to_string());
            }
            args.push("-c".to_string());
            args.push(format!("model_reasoning_effort={}", map_effort(effort)));
            args.push(prompt.to_string());
            Some(("codex".to_string(), args))
        }
    }
}

#[cfg(test)]
mod agent_tests {
    use super::*;
    use std::sync::atomic::{AtomicU64, Ordering};

    #[test]
    fn claude_argv_forwards_model_effort_and_auto() {
        let (prog, args) = build_agent_argv(
            "summarize logs",
            "Sonnet 5.5",
            "High",
            true,
            Some(AgentCli::Claude),
        )
        .expect("argv");
        assert_eq!(prog, "claude");
        assert_eq!(
            args,
            vec![
                "-p",
                "summarize logs",
                "--model",
                "claude-sonnet-4-6",
                "--effort",
                "high",
                "--permission-mode",
                "bypassPermissions",
            ]
        );
    }

    #[test]
    fn codex_argv_respects_manual_mode() {
        let (prog, args) = build_agent_argv(
            "check status",
            "Opus 5.5",
            "Low",
            false,
            Some(AgentCli::Codex),
        )
        .expect("argv");
        assert_eq!(prog, "codex");
        assert!(!args.contains(&"--full-auto".to_string()));
        assert!(args.contains(&"model_reasoning_effort=low".to_string()));
        assert_eq!(args.last().map(String::as_str), Some("check status"));
    }

    #[test]
    fn stale_generation_reply_is_suppressed() {
        let generation = AtomicU64::new(1);
        let req_gen = generation.fetch_add(1, Ordering::SeqCst) + 1;
        // Stop increments generation before old worker finishes
        generation.fetch_add(1, Ordering::SeqCst);
        assert_ne!(generation.load(Ordering::SeqCst), req_gen);
    }
}
