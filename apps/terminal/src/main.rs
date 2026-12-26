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

mod agent_cli;

mod plugins;

mod program_status;

mod session;

mod term_settings;

mod workspace;

use std::{path::Path, time::Duration};
use zgx_desktop::{Application, FontData, Glass, Titlebar, WindowOptions};
use zgx_script::{Capability, ScriptHost, Value};

const TITLE: &str = "Terminal";
const APP_ID: &str = "nexiloop-terminal";
const WIDTH: f64 = 1180.;
const HEIGHT: f64 = 760.;

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = std::env::args_os().skip(1);
    let mode = args.next();
    if mode.as_deref().is_some_and(|a| a == "--session-daemon") {
        session::daemon(args.collect());
    }
    if mode.as_deref().is_some_and(|a| a == "--attach") {
        let id = args.next().unwrap_or_default();
        let cwd = args
            .skip_while(|a| a != "--cwd")
            .nth(1)
            .unwrap_or_default();
        session::attach(&id.to_string_lossy(), &cwd.to_string_lossy());
    }
    // nexiloop: one window owns the saved layout and its sessions; a second app
    // started while it runs (Ctrl+Alt+T again, or a launcher that started it
    // twice) gets state of its own, so neither restores the other's panes as
    // its own nor ends the other's shells on a fresh start.
    if mode.as_deref().is_some_and(|a| a == "-e") {
        let argv: Vec<_> = args.collect();
        if argv.first().is_none_or(|program| program.is_empty()) {
            return Err("usage: nexiloop-terminal -e COMMAND [ARG ...]".into());
        }
        session::command_instance(&argv)?;
    } else {
        session::claim_instance();
        session::ensure_daemon();
    }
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
            host.on_error(|message| eprintln!("nexiloop-terminal: {message}"));
            // The script's view of the window: its corner radius (panes
            // stay concentric with it) and where the app was started.
            let radius = host.shared("window_radius", 10.);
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
            // The Terminal's settings (src/term_settings.rs): read once, saved
            // from the Settings sheet (components/settings.luau).
            let settings = host.shared(
                "settings",
                Value::from_json(&term_settings::Settings::load().to_json().to_string()).unwrap_or(Value::Nil),
            );
            host.action("save_settings", move |value| {
                let parsed = serde_json::from_str::<serde_json::Value>(&value.to_json()).unwrap_or_default();
                let clean = term_settings::Settings::from_json(&parsed);
                if let Err(e) = clean.save() {
                    eprintln!("nexiloop-terminal: could not save settings: {e}");
                }
                settings.set(Value::from_json(&clean.to_json().to_string()).unwrap_or(Value::Nil));
            });
            // The side panel's workspace (src/workspace.rs): files, Git
            // changes and one file's diff, read on request, never written.
            let ws = host.shared("workspace", Value::Nil);
            let ws_diff = host.shared("workspace_diff", "");
            host.action("workspace_scan", move |dir| {
                if let Value::Str(dir) = dir {
                    let json = workspace::published(Path::new(&dir.to_string())).to_string();
                    ws.set(Value::from_json(&json).unwrap_or(Value::Nil));
                }
            });
            host.action("workspace_diff", move |req| {
                if let (Some(Value::Str(dir)), Some(Value::Str(path))) = (req.field("dir"), req.field("path")) {
                    let text = workspace::diff(Path::new(&dir.to_string()), &path.to_string());
                    ws_diff.set(text.as_str().into());
                }
            });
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
            // The window lights (components/lights.luau): zoom follows the
            // window's own maximized state, Alt-click on it goes full screen,
            // and `ui.window.active` / `ui.window.maximized` grey them while
            // the window is inactive and pick the restore glyph.
            let (window, maximized) = (cx.window.clone(), cx.maximized.clone());
            host.action("zoom_window", move |_| {
                window.set_maximized(!maximized.with_untracked(|now| *now));
            });
            let (window, full) = (cx.window.clone(), cx.window_info.fullscreen.clone());
            host.action("fullscreen_window", move |_| {
                window.set_fullscreen(!full.with_untracked(|now| *now));
            });
            host.window_state(&cx.ui);
            host.window_maximized(cx.maximized.clone());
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

            // Agent Mode (src/agent_cli.rs, ui/components/agent_mode.luau):
            // toggled in place from the titlebar, or opened at start with
            // NEXILOOP_TERM_AGENT=1. The CLI runs on its own thread; a newer
            // request or Stop ends the one before it.
            host.shared(
                "start_agent_mode",
                Value::Bool(std::env::var("NEXILOOP_TERM_AGENT").as_deref() == Ok("1")),
            );
            // `nexiloop-vouy ask`: the agent and a first prompt for this window.
            host.shared(
                "start_agent_provider",
                std::env::var("NEXILOOP_TERM_AGENT_PROVIDER").unwrap_or_default().as_str(),
            );
            host.shared(
                "start_agent_prompt",
                std::env::var("NEXILOOP_TERM_AGENT_PROMPT").unwrap_or_default().as_str(),
            );
            let agent_reply = host.shared("agent_reply", "");
            let agent_reply_seq = host.shared("agent_reply_seq", "");
            let agent_runtime = agent_cli::AgentRuntime::new();
            let (agent_tx, mut agent_rx) = zgx::task::latest::<(u64, String)>();
            {
                let rt = agent_runtime.clone();
                cx.tasks.spawn(async move {
                    while let Some((gen_id, text)) = agent_rx.recv().await {
                        if rt.is_current(gen_id) {
                            agent_reply.set(text.as_str().into());
                            let seq = gen_id.to_string();
                            agent_reply_seq.set(seq.as_str().into());
                        }
                    }
                });
            }
            {
                let rt = agent_runtime.clone();
                host.action("agent_stop", move |_| {
                    rt.cancel_current();
                });
            }
            {
                let rt = agent_runtime.clone();
                host.action("agent_run", move |req| {
                    let prompt = match req.field("prompt") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => return,
                    };
                    let model = match req.field("model") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => "Default".to_string(),
                    };
                    let effort = match req.field("effort") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => "Medium".to_string(),
                    };
                    let auto = match req.field("auto") {
                        Some(Value::Bool(b)) => *b,
                        _ => true,
                    };
                    let provider = match req.field("provider") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => "auto".to_string(),
                    };
                    let cwd = match req.field("cwd") {
                        Some(Value::Str(s)) => s.to_string(),
                        _ => String::new(),
                    };
                    let gen_id = rt.cancel_current();
                    let tx = agent_tx.clone();
                    let rt_thread = rt.clone();
                    let agent_req = agent_cli::AgentRequest { prompt, model, effort, auto, provider, cwd };
                    std::thread::spawn(move || {
                        if let Some(text) = agent_cli::run_request(&rt_thread, gen_id, &agent_req) {
                            tx.send((gen_id, text));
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
