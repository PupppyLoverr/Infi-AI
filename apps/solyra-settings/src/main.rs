//! Solyra System Settings — Cupertino-inspired Settings application.
//!
//! Edits Solyra's real configuration (`~/.config/solyra/shell.conf`,
//! `~/.config/solyra/look.json`, `~/.config/solyra/glass.kdl`,
//! `~/.config/solyra/defaults.toml`, PipeWire via `wpctl`, NetworkManager via
//! `nmcli`, BlueZ via `bluetoothctl`, Hyprland / niri display state, and AI
//! customisation rollback via `solyra-control`).
//!
//! Every change writes atomically to both `shell.conf` and `look.json` so
//! Quickshell (`Theme.qml`), Hyprland (`hyprland.lua`), Cupertino Finder, and
//! `solyra-panel` stay live-synchronised with zero drift.
//!
//! `--self-test` opens the window for two seconds and exits 0 (CI).

use std::{cell::RefCell, path::PathBuf, rc::Rc, time::Duration};

use zgx::{compose::prelude::*, reactive::Signal, scene::Color};
use zgx_components::segmented;
use zgx_desktop::{Application, FileDialogOptions, FileFilter, WindowOptions};

mod apps;
mod system;
mod wallpaper;

use apps::Role;
use solyra_conf::look::Look;
use solyra_ui::{cupertino_sidebar_item, grouped_card, setting_row, Style};

struct PageMeta {
    name: &'static str,
    glyph: &'static str,
    badge: Color,
    keywords: &'static str,
}

const PAGES: [PageMeta; 14] = [
    PageMeta { name: "Appearance",     glyph: "A", badge: Color(0x0a, 0x84, 0xff, 255), keywords: "glass acrylic normal theme dark light accent tint blur refraction" },
    PageMeta { name: "Desktop & Dock", glyph: "D", badge: Color(0x32, 0xad, 0xe6, 255), keywords: "topbar menu bar compact dock magnify autohide taskbar unity clock" },
    PageMeta { name: "Control Center", glyph: "C", badge: Color(0x5e, 0x5c, 0xe6, 255), keywords: "control center tiles sliders quick settings material" },
    PageMeta { name: "Notch",          glyph: "N", badge: Color(0x2c, 0x2c, 0x34, 255), keywords: "dynamic island notch hover spotlight live activities" },
    PageMeta { name: "Lock Screen",    glyph: "L", badge: Color(0x63, 0x63, 0x66, 255), keywords: "lock clock depth lyrics sign in password" },
    PageMeta { name: "Background",     glyph: "W", badge: Color(0x30, 0xb0, 0xc7, 255), keywords: "wallpaper image photo fit preset" },
    PageMeta { name: "Sound",          glyph: "S", badge: Color(0xff, 0x2d, 0x55, 255), keywords: "volume audio pipewire mute output speaker" },
    PageMeta { name: "Network",        glyph: "I", badge: Color(0x0a, 0x84, 0xff, 255), keywords: "wifi ethernet internet networkmanager" },
    PageMeta { name: "Bluetooth",      glyph: "B", badge: Color(0x00, 0x7a, 0xff, 255), keywords: "bluetooth airpods wireless devices" },
    PageMeta { name: "Displays",       glyph: "M", badge: Color(0xff, 0x9f, 0x0a, 255), keywords: "monitor resolution scale screen output" },
    PageMeta { name: "Accessibility",  glyph: "H", badge: Color(0x30, 0xd1, 0x58, 255), keywords: "reduce motion transparency contrast borders opaque" },
    PageMeta { name: "Default apps",   glyph: "P", badge: Color(0xff, 0x69, 0x2a, 255), keywords: "terminal finder files browser defaults" },
    PageMeta { name: "AI & Agents",    glyph: "✦", badge: Color(0xbf, 0x5a, 0xf2, 255), keywords: "ai agent customisation permissions undo rollback claude codex" },
    PageMeta { name: "About",          glyph: "i", badge: Color(0x8e, 0x8e, 0x93, 255), keywords: "version kernel os system info solyra" },
];

static GLOBAL_MODES: [(&str, &str); 3] = [
    ("normal", "Normal"),
    ("acrylic", "Acrylic"),
    ("glass", "Glass"),
];

static COMPONENT_MODES: [(&str, &str); 4] = [
    ("inherit", "Inherit"),
    ("normal", "Normal"),
    ("acrylic", "Acrylic"),
    ("glass", "Glass"),
];

static ACCENTS: [(&str, &str); 7] = [
    ("blue", "Blue"),
    ("teal", "Teal"),
    ("graphite", "Graphite"),
    ("green", "Green"),
    ("amber", "Amber"),
    ("rose", "Rose"),
    ("mauve", "Mauve"),
];

trait Put<T> {
    fn put(&self, value: T);
}

impl<T: PartialEq + 'static> Put<T> for Signal<T> {
    fn put(&self, value: T) {
        self.set(value);
    }
}

fn conf_path() -> Option<PathBuf> {
    solyra_conf::config_path("shell.conf")
}

fn defaults_path() -> Option<PathBuf> {
    solyra_conf::config_path("defaults.toml")
}

fn read(path: Option<PathBuf>) -> String {
    path.and_then(|p| std::fs::read_to_string(p).ok())
        .unwrap_or_default()
}

/// Write `pairs` atomically to `shell.conf`, regenerate `glass.kdl` and
/// `~/.config/solyra/look.json`, and trigger live compositor reload when
/// appearance parameters change.
fn save_conf(pairs: &[(&str, Option<String>)], status: &Signal<String>) {
    let Some(path) = conf_path() else {
        status.put("Cannot find your config folder (HOME is not set).".into());
        return;
    };
    match solyra_conf::update(&path, pairs) {
        Ok(()) => {
            let conf = read(conf_path());
            let look = Look::from_conf(&conf);
            let dark = solyra_conf::get(&conf, "theme") != Some("light");
            let wp = solyra_conf::get(&conf, "wallpaper_file");
            let _ = look.write_glass_kdl();
            if let Err(e) = look.write_look_json(dark, wp) {
                status.put(format!("Saved shell.conf but could not sync look.json: {e}"));
                return;
            }
            let touches_compositor = pairs.iter().any(|(k, _)| {
                matches!(
                    *k,
                    "appearance_mode"
                        | "opaque"
                        | "refraction_intensity"
                        | "blur_intensity"
                        | "top_bar_appearance"
                        | "dock_appearance"
                        | "control_center_appearance"
                        | "notch_appearance"
                        | "overlays_appearance"
                )
            });
            if touches_compositor {
                system::reload_compositor_appearance();
            }
            status.put(String::new());
        }
        Err(e) => status.put(format!("Could not save {}: {e}", path.display())),
    }
}

fn caption(t: impl Into<String>) -> View {
    text(t.into()).text_size(12.).opacity(0.68).text_wrap(true).w_full()
}

fn action(label: &str, on_click: impl Fn() + 'static) -> View {
    button()
        .px(13.)
        .h(30.)
        .rounded(8.)
        .items_center()
        .child(text(label.to_string()).text_size(12.))
        .on_click(on_click)
}

fn original_tool(label: &'static str, cmd: &'static [&'static str], status: Signal<String>) -> View {
    let installed = system::on_path(cmd[0]);
    let view = action(&format!("Open {label}…"), move || {
        if let Err(e) = system::launch(cmd) {
            status.put(format!("Could not open {label}: {e}"));
        }
    });
    if installed { view } else { view.opacity(0.42) }
}

fn conf_segmented(
    cx: &mut zgx::compose::Context,
    status: &Signal<String>,
    key: &'static str,
    label: &str,
    options: &'static [(&'static str, &'static str)],
    current: &str,
) -> View {
    let rt = cx.runtime();
    let sel = rt.signal(options.iter().position(|(v, _)| *v == current).unwrap_or(0));
    let (s, st) = (sel.clone(), status.clone());
    let last = Rc::new(RefCell::new(None::<usize>));
    cx.retain(rt.effect(move || {
        let v = s.get();
        if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
            save_conf(&[(key, Some(options[v.min(options.len() - 1)].0.into()))], &st);
        }
    }));
    segmented(label.to_string(), sel, options.iter().map(|(_, l)| *l))
}

fn conf_toggle(
    cx: &mut zgx::compose::Context,
    status: &Signal<String>,
    key: &'static str,
    label: &str,
    on: bool,
) -> View {
    let rt = cx.runtime();
    let val = rt.signal(on);
    let (v2, st) = (val.clone(), status.clone());
    let last = Rc::new(RefCell::new(None::<bool>));
    cx.retain(rt.effect(move || {
        let v = v2.get();
        if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
            save_conf(&[(key, Some(if v { "1" } else { "0" }.into()))], &st);
        }
    }));
    checkbox(label.to_string(), val)
}

fn scrolling(cx: &mut zgx::compose::Context, body: View) -> View {
    let offset = cx.runtime().signal(0f32);
    scroll(offset).grow().w_full().child(body.w_full().pr(12.))
}

fn appearance_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let conf = read(conf_path());
        let look = Look::from_conf(&conf);
        let theme_now = solyra_conf::get(&conf, "theme").unwrap_or("dark").to_string();
        let st_reset = status.clone();

        let global_card = grouped_card(
            &style,
            "Global Appearance Mode",
            vec![
                setting_row(
                    "Rendering Material",
                    Some("Normal: crisp opaque surfaces without blur · Acrylic: frosted translucent veil with grain · Glass: Cupertino optical refraction & specular edge lighting"),
                    conf_segmented(cx, &status, "appearance_mode", "Global appearance", &GLOBAL_MODES, look.appearance_mode.as_str()),
                ),
                setting_row(
                    "Theme",
                    Some("Applies live to the shell, Finder, Terminal, and System Settings"),
                    conf_segmented(cx, &status, "theme", "Theme", &[("dark", "Dark"), ("light", "Light")], &theme_now),
                ),
                setting_row(
                    "Accent Colour",
                    None,
                    conf_segmented(cx, &status, "accent", "Accent colour", &ACCENTS, &look.accent),
                ),
            ],
        );

        let overrides_card = grouped_card(
            &style,
            "Per-Component Overrides",
            vec![
                setting_row(
                    "Top Bar",
                    Some("Cutefish-inspired menu bar surface"),
                    conf_segmented(cx, &status, "top_bar_appearance", "Top Bar appearance", &COMPONENT_MODES, look.top_bar_appearance.as_str()),
                ),
                setting_row(
                    "Dock",
                    Some("Cutefish-inspired dock shelf & popovers"),
                    conf_segmented(cx, &status, "dock_appearance", "Dock appearance", &COMPONENT_MODES, look.dock_appearance.as_str()),
                ),
                setting_row(
                    "Control Center",
                    Some("Cupertino Control Center tiles & detail cards"),
                    conf_segmented(cx, &status, "control_center_appearance", "Control Center appearance", &COMPONENT_MODES, look.control_center_appearance.as_str()),
                ),
                setting_row(
                    "Finder",
                    Some("Cupertino Files sidebar & chrome"),
                    conf_segmented(cx, &status, "finder_appearance", "Finder appearance", &COMPONENT_MODES, look.finder_appearance.as_str()),
                ),
                setting_row(
                    "Notch / Dynamic Island",
                    Some("Floating live-activity notch & expanded drawer"),
                    conf_segmented(cx, &status, "notch_appearance", "Notch appearance", &COMPONENT_MODES, look.notch_appearance.as_str()),
                ),
                setting_row(
                    "Overlays & Popovers",
                    Some("Spotlight, Notifications, App Switcher, Snap Layouts"),
                    conf_segmented(cx, &status, "overlays_appearance", "Overlays appearance", &COMPONENT_MODES, look.overlays_appearance.as_str()),
                ),
            ],
        );

        let tuning_card = grouped_card(
            &style,
            "Glass & Blur Tuning",
            vec![
                setting_row(
                    "Glass Tint Density",
                    Some("0 = ultra clear · 35 = balanced Cupertino · 100 = dense tinted"),
                    conf_segmented(
                        cx,
                        &status,
                        "glass_tint",
                        "Glass tint",
                        &[("0", "Clear"), ("35", "Balanced"), ("70", "Tinted"), ("100", "Dense")],
                        match look.glass_tint {
                            0..=17 => "0",
                            18..=52 => "35",
                            53..=85 => "70",
                            _ => "100",
                        },
                    ),
                ),
                setting_row(
                    "Refraction Intensity",
                    Some("Edge lens bending on Glass surfaces"),
                    conf_segmented(
                        cx,
                        &status,
                        "refraction_intensity",
                        "Refraction",
                        &[("0", "Off"), ("50", "Low"), ("100", "Normal"), ("150", "High")],
                        &look.refraction_intensity.to_string(),
                    ),
                ),
                setting_row(
                    "Blur Intensity",
                    Some("Backdrop Kawase blur radius for Acrylic & Glass"),
                    conf_segmented(
                        cx,
                        &status,
                        "blur_intensity",
                        "Blur",
                        &[("50", "Soft"), ("100", "Normal"), ("150", "Heavy")],
                        &look.blur_intensity.to_string(),
                    ),
                ),
                setting_row(
                    "Restore Defaults",
                    Some("Reset global mode to Glass and all component overrides to Inherit"),
                    action("Restore Defaults", move || {
                        save_conf(
                            &[
                                ("appearance_mode", Some("glass".into())),
                                ("top_bar_appearance", Some("inherit".into())),
                                ("dock_appearance", Some("inherit".into())),
                                ("control_center_appearance", Some("inherit".into())),
                                ("finder_appearance", Some("inherit".into())),
                                ("notch_appearance", Some("inherit".into())),
                                ("overlays_appearance", Some("inherit".into())),
                                ("glass_tint", Some("35".into())),
                                ("refraction_intensity", Some("100".into())),
                                ("blur_intensity", Some("100".into())),
                                ("opaque", Some("0".into())),
                                ("increased_contrast", Some("0".into())),
                                ("reduced_motion", Some("0".into())),
                            ],
                            &st_reset,
                        );
                    }),
                ),
            ],
        );

        scrolling(
            cx,
            column()
                .gap(18.)
                .child(global_card)
                .child(overrides_card)
                .child(tuning_card)
                .child(caption("All appearance changes persist atomically to ~/.config/solyra/shell.conf and ~/.config/solyra/look.json and apply live.")),
        )
    })
}

fn desktop_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let look = Look::from_conf(&read(conf_path()));

        let bar_card = grouped_card(
            &style,
            "Top Bar (Cutefish Layout)",
            vec![
                setting_row(
                    "Bar Style",
                    Some("Standard 32 px menu bar, 26 px compact bar, or hidden"),
                    conf_segmented(cx, &status, "bar_style", "Top bar style", &[("menubar", "Menu Bar"), ("compact", "Compact"), ("hidden", "Hidden")], look.bar.as_str()),
                ),
                setting_row("24-Hour Clock", None, conf_toggle(cx, &status, "clock_24h", "Use 24-hour clock", look.clock_24h)),
                setting_row("Show Date", None, conf_toggle(cx, &status, "show_date", "Show day and date in top bar", look.show_date)),
                setting_row("Show Seconds", None, conf_toggle(cx, &status, "show_seconds", "Display seconds on the clock", look.show_seconds)),
            ],
        );

        let dock_card = grouped_card(
            &style,
            "Dock (Cutefish Layout & Physics)",
            vec![
                setting_row(
                    "Dock Style",
                    Some("Floating bottom shelf, full-width Taskbar, or Minimal"),
                    conf_segmented(cx, &status, "dock_style", "Dock style", &[("macos", "Floating"), ("windows", "Taskbar"), ("minimal", "Minimal")], look.dock.as_str()),
                ),
                setting_row(
                    "Screen Edge",
                    None,
                    conf_segmented(cx, &status, "dock_position", "Dock edge", &[("bottom", "Bottom"), ("left", "Left"), ("right", "Right")], look.dock_position.as_str()),
                ),
                setting_row("Magnification", Some("Smooth hover wave scaling along the dock"), conf_toggle(cx, &status, "dock_magnify", "Magnify icons on hover", look.dock_magnify)),
                setting_row("Auto-Hide", Some("Slide dock out of view until pointer reaches edge"), conf_toggle(cx, &status, "dock_autohide", "Automatically hide and show the Dock", look.dock_autohide)),
            ],
        );

        let widgets_card = grouped_card(
            &style,
            "Desktop Widgets",
            vec![
                setting_row("Show Desktop Widgets", Some("Calendar and weather cards on the desktop"), conf_toggle(cx, &status, "desktop_widgets", "Enable desktop widgets", look.desktop_widgets)),
                weather_city_row(cx, &status),
            ],
        );

        scrolling(cx, column().gap(18.).child(bar_card).child(dock_card).child(widgets_card))
    })
}

fn control_center_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let look = Look::from_conf(&read(conf_path()));
        let st_open = status.clone();
        let card = grouped_card(
            &style,
            "Control Center Surface",
            vec![
                setting_row(
                    "Control Center Material",
                    Some("Override the global appearance specifically for Control Center tiles and detail popovers"),
                    conf_segmented(cx, &status, "control_center_appearance", "Control Center material", &COMPONENT_MODES, look.control_center_appearance.as_str()),
                ),
                setting_row(
                    "Edit Tiles",
                    Some("Add, remove, or reorder Control Center modules directly in the live Control Center overlay"),
                    action("Open Control Center", move || {
                        if let Err(e) = system::run("qs", &["ipc", "call", "shell", "control"]) {
                            st_open.put(format!("Control Center IPC unavailable: {e}"));
                        }
                    }),
                ),
            ],
        );
        scrolling(cx, column().gap(18.).child(card))
    })
}

fn notch_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let look = Look::from_conf(&read(conf_path()));
        let card = grouped_card(
            &style,
            "Dynamic Island & Notch",
            vec![
                setting_row(
                    "Presentation",
                    Some("Floating Dynamic Island pill, flush bezel Notch, or Off"),
                    conf_segmented(cx, &status, "notch_style", "Notch style", &[("island", "Dynamic Island"), ("notch", "Notch"), ("off", "Off")], look.notch.as_str()),
                ),
                setting_row(
                    "Notch Material",
                    Some("Independent Normal, Acrylic, or Glass surface treatment for the Notch"),
                    conf_segmented(cx, &status, "notch_appearance", "Notch material", &COMPONENT_MODES, look.notch_appearance.as_str()),
                ),
                setting_row("Hover to Expand", Some("Peek active media, timers, and widgets when pointer rests on the Notch"), conf_toggle(cx, &status, "notch_hover", "Open Notch on hover", look.notch_hover)),
                setting_row("Spotlight Integration", Some("Hide the Notch cleanly whenever Spotlight search opens"), conf_toggle(cx, &status, "spotlight_in_notch", "Coordinate Notch with Spotlight", look.spotlight_in_notch)),
            ],
        );
        scrolling(
            cx,
            column()
                .gap(18.)
                .child(card)
                .child(caption("Priority queue: Agent approval prompts and security actions always take highest priority in the Notch and cannot be silently displaced by media or HUD updates.")),
        )
    })
}

fn weather_city_row(cx: &mut zgx::compose::Context, status: &Signal<String>) -> View {
    let now = solyra_conf::get(&read(conf_path()), "weather_city").unwrap_or("").to_string();
    let city = cx.runtime().signal(now);
    let (c2, st) = (city.clone(), status.clone());
    setting_row(
        "Weather City",
        Some("Uses Open-Meteo (no account required). Leave empty to disable."),
        row()
            .gap(8.)
            .items_center()
            .child(text_input("Weather city", city).w(180.).h(30.).px(10.).rounded(8.))
            .child(action("Save", move || {
                let v = c2.get().trim().replace(['\n', '='], " ");
                save_conf(&[("weather_city", if v.is_empty() { None } else { Some(v) })], &st);
            })),
    )
}

fn lock_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let look = Look::from_conf(&read(conf_path()));
        let st = status.clone();
        let card = grouped_card(
            &style,
            "Lock Screen Experience",
            vec![
                setting_row(
                    "Lock Screen Style",
                    Some("Full-Art Vision Clock Depth, Centred Classic, Clock Corner, or Ambient Media"),
                    conf_segmented(
                        cx,
                        &status,
                        "lock_style",
                        "Lock layout",
                        &[("solyra", "Solyra"), ("classic", "Centred"), ("corner", "Corner"), ("media", "Ambient Media")],
                        look.lock.as_str(),
                    ),
                ),
                setting_row(
                    "Test Lock Screen",
                    Some("Lock immediately (Super+L works at any time)"),
                    action("Lock Now", move || {
                        if let Err(e) = system::lock_session() {
                            st.put(format!("Could not lock session: {e}"));
                        }
                    }),
                ),
            ],
        );
        scrolling(cx, column().gap(18.).child(card))
    })
}

fn background_page(
    style: Style,
    status: Signal<String>,
    dialogs: zgx_desktop::FileDialogs,
    tasks: zgx_desktop::TaskSpawner,
) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let conf = read(conf_path());
        let mode_names = ["fill", "fit", "stretch", "center", "tile"];
        let mode = rt.signal(
            mode_names
                .iter()
                .position(|m| Some(*m) == solyra_conf::get(&conf, "wallpaper_mode"))
                .unwrap_or(0),
        );
        let current = rt.signal(
            solyra_conf::get(&conf, "wallpaper_file")
                .map(str::to_string)
                .unwrap_or_else(|| {
                    format!("Preset: {}", solyra_conf::get(&conf, "wallpaper").unwrap_or("golden-gate"))
                }),
        );
        let imported = rt.signal(
            wallpaper::store_dir()
                .map(|d| wallpaper::list(&d))
                .unwrap_or_default(),
        );

        let apply_file = {
            let (status, current, mode) = (status.clone(), current.clone(), mode.clone());
            Rc::new(move |path: PathBuf| {
                let m = mode_names[mode.get().min(4)];
                save_conf(
                    &[
                        ("wallpaper_file", Some(path.to_string_lossy().into_owned())),
                        ("wallpaper_mode", Some(m.into())),
                    ],
                    &status,
                );
                current.put(path.to_string_lossy().into_owned());
            })
        };

        let presets = ["golden-gate", "alpine-dawn", "cupertino-orb", "cupertino-lake", "galaxy", "liquid-abstract"]
            .into_iter()
            .fold(row().gap(8.).flex_wrap(), |r, name| {
                let (status, current) = (status.clone(), current.clone());
                r.child(action(&capitalise(name), move || {
                    save_conf(
                        &[("wallpaper", Some(name.into())), ("wallpaper_file", None)],
                        &status,
                    );
                    current.put(format!("Preset: {name}"));
                }))
            });

        let choose = {
            let (status, apply_file, imported, dialogs, tasks) = (
                status.clone(),
                apply_file.clone(),
                imported.clone(),
                dialogs.clone(),
                tasks.clone(),
            );
            action("Choose Image…", move || {
                let (status, apply_file, imported, dialogs) = (
                    status.clone(),
                    apply_file.clone(),
                    imported.clone(),
                    dialogs.clone(),
                );
                tasks.spawn(async move {
                    let opts = FileDialogOptions::new("Choose a wallpaper")
                        .filter(FileFilter::new("Images", ["png", "jpg", "jpeg", "webp"]));
                    match dialogs.open_file(opts).await {
                        Ok(Some(src)) => {
                            let Some(dir) = wallpaper::store_dir() else {
                                status.put("Cannot find your data folder (HOME is not set).".into());
                                return;
                            };
                            match wallpaper::import(&src, &dir) {
                                Ok(dest) => {
                                    apply_file(dest);
                                    imported.put(wallpaper::list(&dir));
                                }
                                Err(e) => status.put(e),
                            }
                        }
                        Ok(None) => {}
                        Err(e) => status.put(format!("Could not open file chooser: {e}")),
                    }
                });
            })
        };

        let card = grouped_card(
            &style,
            "Wallpaper",
            vec![
                setting_row(
                    "Active Wallpaper",
                    None,
                    text_signal({
                        let c = current.clone();
                        move || c.get()
                    })
                    .text_size(12.)
                    .opacity(0.75),
                ),
                setting_row("Presets", None, presets),
                setting_row("Custom Image", Some("Copied into ~/.local/share/solyra/wallpapers"), choose),
                setting_row("Display Fit", None, segmented("Fit", mode, ["Fill", "Fit", "Stretch", "Center", "Tile"])),
            ],
        );

        let list = {
            let (imported, apply_file, status) = (imported.clone(), apply_file.clone(), status.clone());
            switch(
                {
                    let imported = imported.clone();
                    move || imported.get()
                },
                move |files, _cx| {
                    if files.is_empty() {
                        return caption("Imported custom wallpapers appear here.");
                    }
                    files.into_iter().fold(column().gap(6.), |col, f| {
                        let name = f.file_name().and_then(|n| n.to_str()).unwrap_or("?").to_string();
                        let (apply_file, f1) = (apply_file.clone(), f.clone());
                        let (imported, status, f2) = (imported.clone(), status.clone(), f.clone());
                        col.child(
                            row()
                                .gap(8.)
                                .items_center()
                                .child(text(name).grow())
                                .child(action("Use", move || apply_file(f1.clone())))
                                .child(action("Remove", move || {
                                    let Some(dir) = wallpaper::store_dir() else { return };
                                    match wallpaper::remove(&dir, &f2) {
                                        Ok(()) => imported.put(wallpaper::list(&dir)),
                                        Err(e) => status.put(e),
                                    }
                                })),
                        )
                    })
                },
            )
        };

        scrolling(cx, column().gap(18.).child(card).child(list))
    })
}

fn capitalise(s: &str) -> String {
    s.split('-')
        .map(|part| {
            let mut c = part.chars();
            c.next()
                .map(|f| f.to_uppercase().collect::<String>() + c.as_str())
                .unwrap_or_default()
        })
        .collect::<Vec<_>>()
        .join(" ")
}

fn sound_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let initial = system::get_volume();
        let available = initial.is_some();
        let (vol, muted) = initial.unwrap_or((0, false));
        let level = rt.signal(f32::from(vol.min(100)));
        let mute = rt.signal(muted);
        {
            let (level, s) = (level.clone(), status.clone());
            let last = Rc::new(RefCell::new(None::<u8>));
            cx.retain(rt.effect(move || {
                let v = level.get().round() as u8;
                if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                    if let Err(e) = system::set_volume(v) {
                        s.put(e);
                    }
                }
            }));
        }
        {
            let (mute, s) = (mute.clone(), status.clone());
            let last = Rc::new(RefCell::new(None::<bool>));
            cx.retain(rt.effect(move || {
                let v = mute.get();
                if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                    if let Err(e) = system::set_mute(v) {
                        s.put(e);
                    }
                }
            }));
        }
        let rows = if available {
            vec![
                setting_row(
                    "Output Volume",
                    None,
                    row()
                        .gap(10.)
                        .items_center()
                        .child(slider("Output volume", level.clone(), 0.0..=100.0).w(240.))
                        .child(
                            text_signal({
                                let l = level.clone();
                                move || format!("{}%", l.get().round() as u8)
                            })
                            .text_size(12.),
                        ),
                ),
                setting_row("Mute Output", None, checkbox("Muted", mute)),
            ]
        } else {
            vec![caption("PipeWire (wpctl) did not respond. Sound controls are unavailable on this system.")]
        };
        let card = grouped_card(&style, "Output", rows);
        scrolling(
            cx,
            column()
                .gap(18.)
                .child(card)
                .child(original_tool("Volume Control", &["pavucontrol"], status.clone())),
        )
    })
}

fn network_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let wifi_now = system::wifi_enabled();
        let devices = system::network_devices();
        let mut rows: Vec<View> = Vec::new();
        if let Some(on) = wifi_now {
            let wifi_sig = rt.signal(on);
            let (ws, st) = (wifi_sig.clone(), status.clone());
            let last = Rc::new(RefCell::new(None::<bool>));
            cx.retain(rt.effect(move || {
                let v = ws.get();
                if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                    if let Err(e) = system::set_wifi(v) {
                        st.put(e);
                    }
                }
            }));
            rows.push(setting_row("Wi-Fi Radio", Some("Controlled via NetworkManager"), checkbox("Enabled", wifi_sig)));
        } else {
            rows.push(setting_row("Wi-Fi Radio", Some("No wireless radio responded via nmcli"), text("Unavailable").text_size(12.).opacity(0.55)));
        }
        match devices {
            None => rows.push(caption("NetworkManager (nmcli) is unavailable on this system.")),
            Some(d) if d.is_empty() => rows.push(caption("No active network devices found.")),
            Some(d) => {
                for dev in d {
                    let sub = if dev.connection.is_empty() {
                        format!("{} · {}", dev.kind, dev.state)
                    } else {
                        format!("{} · {} · {}", dev.kind, dev.state, dev.connection)
                    };
                    rows.push(setting_row(&dev.device, Some(&sub), text(dev.state).text_size(12.).opacity(0.75)));
                }
            }
        }
        let tool: &'static [&'static str] = if system::on_path("nm-connection-editor") {
            &["nm-connection-editor"]
        } else {
            &["solyra-term", "-e", "nmtui"]
        };
        let card = grouped_card(&style, "Interfaces", rows);
        scrolling(
            cx,
            column()
                .gap(18.)
                .child(card)
                .child(original_tool("Network Editor", tool, status.clone())),
        )
    })
}

fn bluetooth_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let bt = system::bluetooth_state();
        let rows = match bt {
            None => vec![setting_row(
                "Bluetooth Adapter",
                Some("No Bluetooth controller detected via bluetoothctl"),
                text("Unavailable").text_size(12.).opacity(0.55),
            )],
            Some(state) => {
                let sig = rt.signal(state.powered);
                let (s2, st) = (sig.clone(), status.clone());
                let last = Rc::new(RefCell::new(None::<bool>));
                cx.retain(rt.effect(move || {
                    let v = s2.get();
                    if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                        if let Err(e) = system::set_bluetooth(v) {
                            st.put(e);
                        }
                    }
                }));
                let mut r = vec![setting_row("Bluetooth Power", Some("BlueZ controller state"), checkbox("On", sig))];
                if state.devices.is_empty() {
                    r.push(caption("No paired Bluetooth devices found."));
                } else {
                    for (addr, name) in state.devices {
                        r.push(setting_row(&name, Some(&addr), text("Paired").text_size(12.).opacity(0.7)));
                    }
                }
                r
            }
        };
        scrolling(cx, column().gap(18.).child(grouped_card(&style, "Bluetooth", rows)))
    })
}

fn display_page(style: Style, status: Signal<String>) -> View {
    let rows = match system::display_summary() {
        Some(lines) => lines
            .into_iter()
            .map(|l| text(l).text_size(12.))
            .collect::<Vec<_>>(),
        None => vec![caption("No live compositor display info available (hyprctl / niri did not answer).")],
    };
    column()
        .gap(18.)
        .child(grouped_card(&style, "Connected Displays", rows))
        .child(original_tool("Config Folder", &["solyra-files", ".config/solyra"], status))
}

fn accessibility_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let look = Look::from_conf(&read(conf_path()));
        let card = grouped_card(
            &style,
            "Vision & Motion",
            vec![
                setting_row(
                    "Reduce Transparency",
                    Some("Forces Normal (opaque, zero-blur) rendering across every shell component and application"),
                    conf_toggle(cx, &status, "opaque", "Reduce transparency everywhere", look.opaque),
                ),
                setting_row(
                    "Reduce Motion",
                    Some("Disables spring overshoot, dock hover wave, and parallax animations"),
                    conf_toggle(cx, &status, "reduced_motion", "Reduce motion", look.reduced_motion),
                ),
                setting_row(
                    "Increase Contrast",
                    Some("Strengthens surface scrims, text legibility, and visible hairline borders"),
                    conf_toggle(cx, &status, "increased_contrast", "Increase contrast", look.increased_contrast),
                ),
            ],
        );
        scrolling(cx, column().gap(18.).child(card))
    })
}

fn default_apps_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let text_now = read(defaults_path());
        let mut rows = Vec::new();
        for role in Role::ALL {
            let options = apps::available(role, system::on_path);
            let current = apps::chosen(&text_now, role);
            let sel = rt.signal(options.iter().position(|c| c.bin == current).unwrap_or(0));
            let labels: Vec<String> = options
                .iter()
                .map(|c| {
                    if c.original {
                        format!("{} (fallback)", c.name)
                    } else {
                        c.name.to_string()
                    }
                })
                .collect();
            {
                let (sel, s) = (sel.clone(), status.clone());
                let last = Rc::new(RefCell::new(None::<usize>));
                cx.retain(rt.effect(move || {
                    let v = sel.get();
                    if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                        let bin = options[v.min(options.len() - 1)].bin;
                        let Some(path) = defaults_path() else {
                            s.put("Cannot find your config folder (HOME is not set).".into());
                            return;
                        };
                        let current = std::fs::read_to_string(&path).unwrap_or_default();
                        match apps::set(&current, role, bin) {
                            Ok(new) => {
                                if let Some(dir) = path.parent() {
                                    let _ = std::fs::create_dir_all(dir);
                                }
                                match std::fs::write(&path, new) {
                                    Ok(()) => s.put(String::new()),
                                    Err(e) => s.put(format!("Could not save {}: {e}", path.display())),
                                }
                            }
                            Err(e) => s.put(e),
                        }
                    }
                }));
            }
            rows.push(setting_row(role.label(), None, segmented(role.label(), sel, labels)));
        }
        let reset_status = status.clone();
        rows.push(setting_row(
            "Reset Default Apps",
            Some("Restores Cupertino Finder (solyra-files), Solyra Terminal (solyra-term), and Firefox"),
            action("Reset Defaults", move || {
                let Some(path) = defaults_path() else { return };
                let current = std::fs::read_to_string(&path).unwrap_or_default();
                match std::fs::write(&path, apps::reset_all(&current)) {
                    Ok(()) => reset_status.put("Default apps restored. Reopen this page to view.".into()),
                    Err(e) => reset_status.put(format!("Could not save {}: {e}", path.display())),
                }
            }),
        ));
        scrolling(cx, column().gap(18.).child(grouped_card(&style, "Default Applications", rows)))
    })
}

fn agent_conf_path() -> Option<PathBuf> {
    solyra_conf::config_path("agent.conf")
}

fn agents_page(style: Style, status: Signal<String>) -> View {
    component(move |cx| {
        let rt = cx.runtime();
        let conf = read(agent_conf_path());
        let wrap = rt.signal(solyra_conf::get(&conf, "wrap") != Some("0"));
        {
            let (wrap, s) = (wrap.clone(), status.clone());
            let last = Rc::new(RefCell::new(None::<bool>));
            cx.retain(rt.effect(move || {
                let v = wrap.get();
                if last.borrow_mut().replace(v).is_some_and(|p| p != v) {
                    let Some(path) = agent_conf_path() else {
                        s.put("Cannot find your config folder (HOME is not set).".into());
                        return;
                    };
                    match solyra_conf::update(&path, &[("wrap", Some(if v { "1" } else { "0" }.into()))]) {
                        Ok(()) => s.put("Open a new terminal for this to take effect.".into()),
                        Err(e) => s.put(format!("Could not save {}: {e}", path.display())),
                    }
                }
            }));
        }
        let preview = rt.signal(String::new());
        let (p1, s1) = (preview.clone(), status.clone());
        let (p2, s2) = (preview.clone(), status.clone());
        let (p3, s3) = (preview.clone(), status.clone());

        let custom_card = grouped_card(
            &style,
            "AI Desktop Customisation",
            vec![
                setting_row(
                    "Transactional Customisation",
                    Some("Authorised AI agents adjust appearance via validated schemas in solyra-control. Consequential actions require explicit Notch approval; every change can be undone."),
                    row()
                        .gap(8.)
                        .child(action("Undo Last AI Change", move || {
                            match system::run_capture("solyra-control", &["--customize-undo"]) {
                                Ok(t) => {
                                    p3.put(t.trim().to_string());
                                    s3.put(String::new());
                                }
                                Err(e) => s3.put(e),
                            }
                        })),
                ),
                setting_row(
                    "Notch Agent Integration",
                    Some("Surface Claude Code, Codex, Gemini, and OpenCode sessions & approvals in the Notch"),
                    checkbox("Show agents in Notch", wrap),
                ),
                setting_row(
                    "Claude Code Hooks",
                    Some("Forward permission requests to the Notch (backup kept automatically)"),
                    row()
                        .gap(8.)
                        .child(action("Preview", move || {
                            match system::run_capture("solyra-agent", &["install-hooks", "claude"]) {
                                Ok(t) => { p1.put(t); s1.put(String::new()); }
                                Err(e) => s1.put(e),
                            }
                        }))
                        .child(action("Install", move || {
                            match system::run_capture("solyra-agent", &["install-hooks", "claude", "--apply"]) {
                                Ok(t) => { p2.put(t.lines().last().unwrap_or("Done.").to_string()); s2.put(String::new()); }
                                Err(e) => s2.put(e),
                            }
                        })),
                ),
            ],
        );

        scrolling(
            cx,
            column()
                .gap(16.)
                .child(custom_card)
                .child(text_signal({ let p = preview.clone(); move || p.get() }).text_size(11.)),
        )
    })
}

fn about_page(style: Style) -> View {
    let name = system::pretty_name(&std::fs::read_to_string("/etc/os-release").unwrap_or_default())
        .unwrap_or_else(|| "Solyra OS".into());
    let kernel = std::fs::read_to_string("/proc/sys/kernel/osrelease").unwrap_or_default();
    let host = std::fs::read_to_string("/proc/sys/kernel/hostname").unwrap_or_default();
    let card = grouped_card(
        &style,
        "System Information",
        vec![
            setting_row("Operating System", None, text(name).text_size(13.)),
            setting_row("Kernel", None, text(if kernel.trim().is_empty() { "Unknown".into() } else { kernel.trim().to_string() }).text_size(13.)),
            setting_row("Host Name", None, text(if host.trim().is_empty() { "solyra".into() } else { host.trim().to_string() }).text_size(13.)),
            setting_row("Settings Version", None, text(format!("Solyra Settings {}", env!("CARGO_PKG_VERSION"))).text_size(13.)),
        ],
    );
    column().gap(18.).child(card)
}

fn start_page() -> usize {
    let args: Vec<String> = std::env::args().collect();
    let Some(name) = args.iter().position(|a| a == "--page").and_then(|i| args.get(i + 1)) else {
        return 0;
    };
    page_index(name)
}

fn page_index(name: &str) -> usize {
    let want = name.to_ascii_lowercase().replace(['-', '_'], " ");
    if want == "desktop" || want == "dock" {
        return 1;
    }
    PAGES
        .iter()
        .position(|p| p.name.to_ascii_lowercase() == want || p.name.to_ascii_lowercase().contains(&want))
        .unwrap_or(0)
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let self_test = std::env::args().any(|a| a == "--self-test");
    let style = solyra_ui::current();
    let theme = style.theme;
    Application::new()
        .window(WindowOptions {
            title: "System Settings".into(),
            width: 960.,
            height: 680.,
            min_size: Some((720., 460.)),
            transparent: style.glass,
            ..Default::default()
        })
        .run(move |cx| {
            let rt = cx.ui.runtime.clone();
            let initial = start_page();
            let page = rt.signal(initial);
            let history = Rc::new(RefCell::new(vec![initial]));
            let hist_pos = Rc::new(RefCell::new(0usize));
            let query = rt.signal(String::new());
            let status = rt.signal(String::new());
            let dialogs = cx.dialogs.clone();
            let tasks = cx.tasks.clone();

            let nav_to: Rc<dyn Fn(usize)> = {
                let page = page.clone();
                let history = history.clone();
                let hist_pos = hist_pos.clone();
                Rc::new(move |idx: usize| {
                    if page.get() == idx {
                        return;
                    }
                    let mut h = history.borrow_mut();
                    let mut pos = hist_pos.borrow_mut();
                    h.truncate(*pos + 1);
                    h.push(idx);
                    *pos = h.len() - 1;
                    page.set(idx);
                })
            };

            let go_back = {
                let page = page.clone();
                let history = history.clone();
                let hist_pos = hist_pos.clone();
                move || {
                    let mut pos = hist_pos.borrow_mut();
                    if *pos > 0 {
                        *pos -= 1;
                        let h = history.borrow();
                        page.set(h[*pos]);
                    }
                }
            };

            let go_fwd = {
                let page = page.clone();
                let history = history.clone();
                let hist_pos = hist_pos.clone();
                move || {
                    let h = history.borrow();
                    let mut pos = hist_pos.borrow_mut();
                    if *pos + 1 < h.len() {
                        *pos += 1;
                        page.set(h[*pos]);
                    }
                }
            };

            let sidebar_list = switch(
                {
                    let q = query.clone();
                    move || q.get().trim().to_ascii_lowercase()
                },
                {
                    let page = page.clone();
                    let nav_to = nav_to.clone();
                    move |q, _cx| {
                        let mut col = column().gap(2.).w_full();
                        for (i, meta) in PAGES.iter().enumerate() {
                            if !q.is_empty()
                                && !meta.name.to_ascii_lowercase().contains(&q)
                                && !meta.keywords.contains(&q)
                            {
                                continue;
                            }
                            let nav = nav_to.clone();
                            col = col.child(cupertino_sidebar_item(
                                &style,
                                meta.name,
                                meta.glyph,
                                meta.badge,
                                i,
                                page.clone(),
                                move |idx| nav(idx),
                            ));
                        }
                        col
                    }
                },
            );

            let sidebar = column()
                .gap(8.)
                .p(12.)
                .pt(14.)
                .w(236.)
                .h_full()
                .bg(style.sidebar_bg())
                .border_edges(zgx::scene::Insets { top: 0., right: 1., bottom: 0., left: 0. })
                .border_color(style.hairline())
                .child(
                    text_input("Search", query.clone())
                        .w_full()
                        .h(30.)
                        .px(10.)
                        .rounded(8.),
                )
                .child(sidebar_list.grow().w_full());

            let header = row()
                .w_full()
                .h(44.)
                .px(24.)
                .gap(10.)
                .items_center()
                .border_edges(zgx::scene::Insets { top: 0., right: 0., bottom: 1., left: 0. })
                .border_color(style.hairline())
                .child(
                    row()
                        .gap(4.)
                        .child(action("‹", go_back))
                        .child(action("›", go_fwd)),
                )
                .child(
                    text_signal({
                        let page = page.clone();
                        move || PAGES[page.get().min(PAGES.len() - 1)].name.to_string()
                    })
                    .text_size(17.)
                    .font_bold(),
                );

            let st = status.clone();
            let content = switch(
                {
                    let page = page.clone();
                    move || page.get()
                },
                move |i, _cx| match i {
                    0 => appearance_page(style, st.clone()),
                    1 => desktop_page(style, st.clone()),
                    2 => control_center_page(style, st.clone()),
                    3 => notch_page(style, st.clone()),
                    4 => lock_page(style, st.clone()),
                    5 => background_page(style, st.clone(), dialogs.clone(), tasks.clone()),
                    6 => sound_page(style, st.clone()),
                    7 => network_page(style, st.clone()),
                    8 => bluetooth_page(style, st.clone()),
                    9 => display_page(style, st.clone()),
                    10 => accessibility_page(style, st.clone()),
                    11 => default_apps_page(style, st.clone()),
                    12 => agents_page(style, st.clone()),
                    _ => about_page(style),
                },
            );

            cx.render(solyra_ui::scope(
                &style,
                {
                    let w_close = cx.window.clone();
                    let w_zoom = cx.window.clone();
                    let maxed = std::rc::Rc::new(std::cell::Cell::new(false));
                    let ctl = solyra_ui::chrome::WindowCtl {
                        close: std::rc::Rc::new(move || w_close.close()),
                        zoom: std::rc::Rc::new(move || {
                            let m = !maxed.get();
                            maxed.set(m);
                            w_zoom.set_maximized(m);
                        }),
                    };
                    let bar = solyra_ui::chrome::titlebar(&cx.ui.runtime.clone(), &style, "System Settings", ctl, None);
                    column()
                        .w_full()
                        .h_full()
                        .child(bar)
                        .child(
                            row()
                                .w_full()
                                .h_full()
                                .text_color(solyra_ui::color(theme.text))
                                .child(sidebar)
                                .child(
                                    column()
                                        .grow()
                                        .h_full()
                                        .bg(style.content_bg())
                                        .child(header)
                                        .child(
                                            column()
                                                .grow()
                                                .w_full()
                                                .p(24.)
                                                .gap(12.)
                                                .child(content.grow().w_full())
                                                .child(
                                                    text_signal({
                                                        let s = status.clone();
                                                        move || s.get()
                                                    })
                                                    .text_color(solyra_ui::color(theme.danger)),
                                                ),
                                        ),
                                )
                                .grow(),
                        )
                },
            ));

            if self_test {
                let window = cx.window.clone();
                cx.tasks.spawn(async move {
                    zgx::timer::sleep(Duration::from_secs(2)).await;
                    window.close();
                });
            }
        })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn page_index_resolves_names_and_aliases() {
        assert_eq!(page_index("appearance"), 0);
        assert_eq!(page_index("desktop"), 1);
        assert_eq!(page_index("dock"), 1);
        assert_eq!(page_index("control-center"), 2);
        assert_eq!(page_index("notch"), 3);
        assert_eq!(page_index("bluetooth"), 8);
        assert_eq!(page_index("accessibility"), 10);
        assert_eq!(page_index("about"), 13);
    }
}
