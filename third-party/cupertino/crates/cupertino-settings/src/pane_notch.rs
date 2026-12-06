//! nexiloop: the Notch pane (`island.conf`), the Lock Screen pane's music, layout and privacy rows (`lock.conf`), the
//! Dock layout picker with the taskbar's options (`dock.conf`), and the on-demand components (plan §4.4, S01–S05).

use std::path::{Path, PathBuf};

use cupertino_defaults::notch::{
    dashboard_id, dashboard_medium, IslandSettings, ACCENTS, AI_PROVIDERS, CLOCK_STYLES, DASHBOARD_UNITS, GLASS_TONES,
    LOCK_LAYOUTS, MATERIALS, MEDIA_LAYOUTS, OPEN_ON, ROUNDNESS, SIZES, SPEEDS, TAB_LABELS,
    WEATHER_PLACE_NAMES, WIDGETS,
};

use crate::controls::{Control, NotchMock, SwatchKind, Value};
use crate::panes::{row, Backend, ControlId, Effect, Row, Section};
use crate::settings::{File, Settings};

/// A control of the rows of this module.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Notch {
    Enabled,
    IdleShape,
    Material,
    GlassTone,
    OpenOn,
    ExpandOnDrag,
    HideInFullscreen,
    Sounds,
    Hud,
    /// The live preview: shown only.
    Preview,
    Theme,
    Accent,
    Roundness,
    Size,
    AnimationSpeed,
    ShowTabs,
    TabLabels,
    /// A place (0–3) of the home row: its widget's size.
    DashboardMedium(usize),
    MirrorFlip,
    /// A widget of [`WIDGETS`] in the catalogue: on or off.
    Widget(usize),
    /// A place (0–3) of the home row.
    Dashboard(usize),
    LyricsOnline,
    PomodoroFocus,
    PomodoroBreak,
    PomodoroAutoBreak,
    PomodoroSound,
    /// A provider of [`AI_PROVIDERS`]: shown in the AI usage page or not.
    Provider(usize),
    AiRefresh,
    /// A component of [`COMPONENTS`]: its install or remove button.
    OnDemand(usize),
    LockLayout,
    MediaLayout,
    Depth,
    MotionArt,
    ClockStyle,
    LockWallpaper,
    ShowLyrics,
    ShowQueue,
    ShowControls,
    DockLayout,
    TaskbarAlign,
    /// A widget of [`TASKBAR_WIDGETS`] on the taskbar's widget strip.
    TaskbarWidget(usize),
    TaskbarTray,
    TaskbarClock,
    WeatherPlace,
    BigClock,
}

/// The idle shapes as segments: pill, notch, dot, hidden (Automatic shows as Pill).
const IDLE_SEGMENTS: &[&str] = &["squircle", "hardware", "dot", "hidden"];
const IDLE_SEGMENT_NAMES: &[&str] = &["Pill", "Notch", "Dot", "Hidden"];
/// The theme swatches, in the order shown: the looks after "material" (which shows as Midnight or Liquid Glass).
const THEME_SWATCHES: &[&str] = &["midnight", "graphite", "light", "accent", "glass", "auto"];
const THEME_NAMES: &[&str] = &["Midnight", "Graphite", "Light", "Accent Tint", "Liquid Glass", "Automatic"];
const ACCENT_NAMES: &[&str] =
    &["Blue", "Purple", "Pink", "Red", "Orange", "Yellow", "Green", "Teal", "Graphite", "From the wallpaper"];
const ACCENT_RGB: &[[u8; 3]] = &[
    [10, 132, 255],
    [191, 90, 242],
    [255, 55, 95],
    [255, 69, 58],
    [255, 159, 10],
    [255, 214, 10],
    [48, 209, 88],
    [64, 200, 224],
    [152, 152, 157],
];
const ROUNDNESS_NAMES: &[&str] = &["Square", "Soft", "Round", "Capsule"];
const SIZE_NAMES: &[&str] = &["Compact", "Regular", "Large"];
const SPEED_NAMES: &[&str] = &["Slow", "Normal", "Fast", "Off"];
const TAB_LABEL_NAMES: &[&str] = &["On hover", "Always", "Never"];
const MATERIAL_NAMES: &[&str] = &["Black", "Liquid Glass", "Acrylic"];
const TONE_NAMES: &[&str] = &["Automatic", "Light", "Dark"];
const OPEN_NAMES: &[&str] = &["Click", "Hover"];
const WIDGET_NAMES: &[&str] = &[
    "Now Playing",
    "Calendar",
    "Weather",
    "Pomodoro",
    "Shelf",
    "Clipboard",
    "Notes",
    "System",
    "Storage",
    "Audio Output",
    "AI Usage",
    "Text Capture",
    "Remover",
    "Battery & Devices",
    "Network",
    "Downloads",
    "Clock (timers, stopwatch, alarms)",
    "World Clock",
    "Reminders",
    "Calculator & Units",
    "Mirror (camera)",
    "Translate",
    "Up Next",
    "Agent Spaces (Hi-Fi)",
];
const PROVIDER_NAMES: &[&str] = &["Claude", "Codex", "Cursor", "Gemini", "Grok"];
const LAYOUT_NAMES: &[&str] = &["Classic", "Depth", "Editorial", "Glance"];
/// The music layouts as segments (ref-16); `off` keeps the no-music layout while music plays.
const MEDIA_NAMES: &[&str] = &["Full Art", "Lyrics", "Playing Next", "Off"];
const CLOCK_NAMES: &[&str] = &["One line", "Large"];
const FOCUS_MINUTES: &[u32] = &[15, 20, 25, 30, 45, 50, 60, 90];
const BREAK_MINUTES: &[u32] = &[3, 5, 10, 15, 20, 30];
const REFRESH_MINUTES: &[u32] = &[1, 2, 5, 10, 15, 30, 60];
const DOCK_LAYOUTS: &[&str] = &["macos", "taskbar"];
const DOCK_LAYOUT_NAMES: &[&str] = &["macOS Dock", "Taskbar"];
const ALIGNS: &[&str] = &["center", "left"];
const ALIGN_NAMES: &[&str] = &["Centre", "Left"];
pub const TASKBAR_WIDGETS: &[&str] = &["weather", "stocks", "media"];
const TASKBAR_WIDGET_NAMES: &[&str] = &["Weather", "Stocks", "Now Playing"];

/// An on-demand component: its id for `ondemand-install`, its name, what it brings, its approximate size, and the file
/// whose presence means it is installed.
pub struct Component {
    pub id: &'static str,
    pub name: &'static str,
    pub what: &'static str,
    pub size: &'static str,
    pub marker: &'static str,
}

pub const COMPONENTS: &[Component] = &[
    Component {
        id: "ocr",
        name: "Text Capture",
        what: "Tesseract OCR with the English model",
        size: "10.3 MB",
        marker: "/usr/bin/tesseract",
    },
    Component {
        id: "segment",
        name: "Remover and Lock Screen Depth",
        what: "ONNX Runtime with the U²-Netp model",
        size: "21.2 MB",
        marker: "/usr/share/nexiloop/models/u2netp.onnx",
    },
    Component {
        id: "pdfshrink",
        name: "Shelf PDF Compression",
        what: "Ghostscript",
        size: "about 20 MB",
        marker: "/usr/bin/gs",
    },
];

/// The helper the install and remove buttons run through pkexec.
pub const ONDEMAND_HELPER: &str = "/usr/lib/nexiloop/ondemand-install";

fn pos(choices: &[&str], value: &str) -> usize {
    choices.iter().position(|c| *c == value).unwrap_or(0)
}

fn popup(names: &[&str], selected: usize) -> Control {
    Control::Popup {
        choices: names.iter().map(|n| n.to_string()).collect(),
        selected,
    }
}

fn minutes_popup(table: &[u32], value: u32) -> Control {
    let mut choices: Vec<String> = table.iter().map(|m| format!("{m} min")).collect();
    let selected = match table.iter().position(|m| *m == value) {
        Some(i) => i,
        None => {
            choices.push(format!("{value} min"));
            table.len()
        }
    };
    Control::Popup { choices, selected }
}

fn switch(on: bool) -> Control {
    Control::Switch { on }
}

fn with_detail(mut r: Row, detail: impl Into<String>) -> Row {
    r.detail = Some(detail.into());
    r
}

fn header(text: &str) -> Option<String> {
    Some(text.to_string())
}

fn home() -> PathBuf {
    std::env::var_os("HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from("/"))
}

/// Whether the provider's CLI has signed in on this machine: only whether its credential file exists (the notch
/// reads the plan and quota; this pane never opens a token).
pub fn provider_signed_in(provider: &str, home: &Path) -> bool {
    let config = std::env::var_os("XDG_CONFIG_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| home.join(".config"));
    let files: Vec<PathBuf> = match provider {
        "claude" => vec![home.join(".claude/.credentials.json")],
        "codex" => vec![home.join(".codex/auth.json")],
        "cursor" => vec![
            config.join("Cursor/User/globalStorage/state.vscdb"),
            home.join(".config/cursor/auth.json"),
        ],
        "gemini" => vec![home.join(".gemini/oauth_creds.json")],
        "grok" => vec![home.join(".grok/auth.json")],
        _ => Vec::new(),
    };
    files.iter().any(|f| f.exists())
}

pub fn installed(c: &Component) -> bool {
    Path::new(c.marker).exists()
}

fn mix(a: [u8; 3], b: [u8; 3], t: f64) -> [u8; 3] {
    let m = |x: u8, y: u8| (f64::from(x) + (f64::from(y) - f64::from(x)) * t).round() as u8;
    [m(a[0], b[0]), m(a[1], b[1]), m(a[2], b[2])]
}

/// The accent the notch draws with (the wallpaper's shows as blue here: the notch picks it from the picture).
fn accent_rgb(accent: &str) -> [u8; 3] {
    ACCENTS.iter().position(|a| *a == accent).and_then(|i| ACCENT_RGB.get(i)).copied().unwrap_or(ACCENT_RGB[0])
}

/// The theme the notch shows: a preset, or for `material` the material's own look.
fn effective_theme(s: &IslandSettings) -> &str {
    match s.theme.as_str() {
        "material" => {
            if s.material == "black" {
                "midnight"
            } else {
                "glass"
            }
        }
        t => t,
    }
}

/// A mock of the notch in a theme, with the pane's other choices (accent, roundness, idle shape, tabs, size).
pub fn notch_mock(s: &IslandSettings, theme: &str, expanded: bool, large: bool) -> NotchMock {
    let accent = accent_rgb(&s.accent);
    let light_glass = s.glass_tone == "light";
    let (body, ink): ([u8; 4], [u8; 3]) = match theme {
        "graphite" => ([44, 44, 46, 255], [255, 255, 255]),
        "light" => ([242, 242, 247, 255], [0, 0, 0]),
        "accent" => {
            let c = mix([11, 11, 13], accent, 0.30);
            ([c[0], c[1], c[2], 255], [255, 255, 255])
        }
        "glass" => {
            let acrylic = s.material == "acrylic";
            if light_glass {
                ([255, 255, 255, if acrylic { 199 } else { 117 }], [0, 0, 0])
            } else {
                ([0, 0, 0, if acrylic { 184 } else { 107 }], [255, 255, 255])
            }
        }
        _ => ([0, 0, 0, 255], [255, 255, 255]),
    };
    let idle = match s.idle_shape.as_str() {
        "hardware" => 1,
        "dot" => 2,
        "hidden" => 3,
        _ => 0,
    };
    NotchMock {
        body,
        ink,
        accent,
        roundness: match s.roundness.as_str() {
            "square" => 35,
            "soft" => 65,
            _ => 100,
        },
        capsule: s.roundness == "full",
        idle,
        expanded,
        tabs: s.show_tabs,
        split: theme == "auto",
        large,
        scale: match s.size.as_str() {
            "compact" => 90,
            "large" => 112,
            _ => 100,
        },
    }
}

/// The Notch pane.
pub fn notch_sections(settings: &Settings) -> Vec<Section> {
    let s = &settings.island;
    let key = |k| Backend::Key(File::Island, k);
    let id = ControlId::Notch;
    let footer = Some("Changes apply to the notch right away.".to_string());
    let mut out = vec![
        Section {
            header: None,
            rows: vec![
                row(id(Notch::Enabled), "Show the notch", switch(s.enabled), key("Enabled")),
                row(
                    id(Notch::Material),
                    "Material",
                    Control::Segmented {
                        segments: MATERIAL_NAMES.to_vec(),
                        selected: pos(MATERIALS, &s.material),
                    },
                    key("Material"),
                ),
                row(
                    id(Notch::GlassTone),
                    "Glass tone",
                    popup(TONE_NAMES, pos(GLASS_TONES, &s.glass_tone)),
                    key("GlassTone"),
                ),
                row(
                    id(Notch::OpenOn),
                    "Open on",
                    Control::Segmented {
                        segments: OPEN_NAMES.to_vec(),
                        selected: pos(OPEN_ON, &s.open_on),
                    },
                    key("OpenOn"),
                ),
                row(
                    id(Notch::ExpandOnDrag),
                    "Expand when dragging files",
                    switch(s.expand_on_drag),
                    key("ExpandOnDrag"),
                ),
                row(
                    id(Notch::HideInFullscreen),
                    "Hide in full screen",
                    switch(s.hide_in_fullscreen),
                    key("HideInFullscreen"),
                ),
                row(id(Notch::Sounds), "Play sounds", switch(s.sounds), key("Sounds")),
                row(
                    id(Notch::Hud),
                    "Show volume and brightness in the notch",
                    switch(s.hud),
                    key("HUD"),
                ),
            ],
            footer: footer.clone(),
        },
    ];
    // the home row: four places, each any enabled widget or none
    let mut dash_names: Vec<String> = vec!["None".to_string()];
    dash_names.extend(WIDGET_NAMES.iter().map(|n| n.to_string()));
    out.push(Section {
        header: header("Weather"),
        rows: vec![row(
            id(Notch::WeatherPlace),
            "Location",
            Control::Popup {
                choices: WEATHER_PLACE_NAMES.iter().map(|p| p.to_string()).collect(),
                selected: pos(WEATHER_PLACE_NAMES, &s.weather_place),
            },
            key("WeatherPlace"),
        )],
        footer: Some("The weather widget's forecast comes from Open-Meteo for this place, every 30 minutes.".to_string()),
    });
    // Appearance: the preview first, then everything it shows.
    let theme = effective_theme(s);
    let selected_theme = THEME_SWATCHES.iter().position(|t| *t == theme).unwrap_or(0);
    let mut accents: Vec<(String, SwatchKind)> = ACCENT_RGB
        .iter()
        .enumerate()
        .map(|(i, c)| (ACCENT_NAMES[i].to_string(), SwatchKind::Color(*c)))
        .collect();
    accents.push((ACCENT_NAMES[9].to_string(), SwatchKind::Multicolor));
    let idle_segment = IDLE_SEGMENTS.iter().position(|v| *v == s.idle_shape).unwrap_or(0);
    let mut look = vec![
        with_detail(
            row(
                id(Notch::Preview),
                "Preview",
                Control::Swatches {
                    items: vec![
                        ("Open".to_string(), SwatchKind::Notch(notch_mock(s, theme, true, true))),
                        ("Idle".to_string(), SwatchKind::Notch(notch_mock(s, theme, false, true))),
                    ],
                    selected: usize::MAX,
                },
                key("Theme"),
            ),
            "The notch with the choices below, open and idle.",
        ),
        row(
            id(Notch::Theme),
            "Theme",
            Control::Swatches {
                items: THEME_SWATCHES
                    .iter()
                    .enumerate()
                    .map(|(i, t)| (THEME_NAMES[i].to_string(), SwatchKind::Notch(notch_mock(s, t, true, false))))
                    .collect(),
                selected: selected_theme,
            },
            key("Theme"),
        ),
        row(
            id(Notch::Accent),
            "Accent colour",
            Control::Swatches {
                items: accents,
                selected: pos(ACCENTS, &s.accent),
            },
            key("Accent"),
        ),
        row(
            id(Notch::Roundness),
            "Corners",
            Control::Segmented { segments: ROUNDNESS_NAMES.to_vec(), selected: pos(ROUNDNESS, &s.roundness) },
            key("Roundness"),
        ),
        row(
            id(Notch::Size),
            "Size",
            Control::Segmented { segments: SIZE_NAMES.to_vec(), selected: pos(SIZES, &s.size) },
            key("Size"),
        ),
        row(
            id(Notch::IdleShape),
            "Shape when idle",
            Control::Segmented { segments: IDLE_SEGMENT_NAMES.to_vec(), selected: idle_segment },
            key("IdleShape"),
        ),
        row(
            id(Notch::AnimationSpeed),
            "Animation speed",
            Control::Segmented { segments: SPEED_NAMES.to_vec(), selected: pos(SPEEDS, &s.animation_speed) },
            key("AnimationSpeed"),
        ),
        row(id(Notch::ShowTabs), "Show the tab strip", switch(s.show_tabs), key("ShowTabs")),
    ];
    if s.show_tabs {
        look.push(row(
            id(Notch::TabLabels),
            "Tab names",
            Control::Segmented { segments: TAB_LABEL_NAMES.to_vec(), selected: pos(TAB_LABELS, &s.tab_labels) },
            key("TabLabels"),
        ));
    }
    out.push(Section {
        header: header("Appearance"),
        rows: look,
        footer: Some(
            "Automatic follows the wallpaper: light on a bright picture, dark on a dark one. Reduce Motion in \
             Accessibility also turns the notch's animation off."
                .to_string(),
        ),
    });
    let mut rows: Vec<Row> = Vec::new();
    for slot in 0..DASHBOARD_UNITS as usize {
        let entry = s.dashboard.get(slot);
        let selected = entry.map(|w| pos(WIDGETS, dashboard_id(w)) + 1).unwrap_or(0);
        rows.push(row(
            id(Notch::Dashboard(slot)),
            format!("Home, place {}", slot + 1),
            Control::Popup { choices: dash_names.clone(), selected },
            key("Dashboard"),
        ));
        if let Some(w) = entry {
            rows.push(row(
                id(Notch::DashboardMedium(slot)),
                format!("Place {}: wide", slot + 1),
                switch(dashboard_medium(w)),
                key("Dashboard"),
            ));
        }
    }
    rows.extend(WIDGETS.iter().enumerate().map(|(i, w)| {
        row(
            id(Notch::Widget(i)),
            WIDGET_NAMES[i],
            switch(s.catalog.iter().any(|c| c == w)),
            key("Catalog"),
        )
    }));
    out.push(Section {
        header: header("Widgets"),
        rows,
        footer: Some(format!(
            "The home row is {} spaces wide: a widget takes one, a wide one two ({} used). Right-click the notch to \
             arrange it there. Widgets that are off leave the notch's catalogue and its home.",
            DASHBOARD_UNITS,
            s.dashboard_units()
        )),
    });
    out.push(Section {
        header: header("World Clock and Mirror"),
        rows: vec![
            row(
                ControlId::Reading,
                "Cities",
                Control::Text {
                    value: if s.world_clocks.is_empty() {
                        "None".to_string()
                    } else {
                        s.world_clocks.iter().map(|z| z.rsplit('/').next().unwrap_or(z).replace('_', " ")).collect::<Vec<_>>().join(", ")
                    },
                },
                key("WorldClocks"),
            ),
            row(id(Notch::MirrorFlip), "Mirror flips the camera", switch(s.mirror_flip), key("MirrorFlip")),
        ],
        footer: Some("Add and order cities in the notch's World Clock. Mirror opens the camera only while it shows.".to_string()),
    });
    out.push(Section {
        header: header("Now Playing"),
        rows: vec![with_detail(
            row(
                id(Notch::LyricsOnline),
                "Find lyrics online",
                switch(s.lyrics_online),
                key("LyricsOnline"),
            ),
            "Looks up synced lyrics at LRCLIB when a song has no .lrc file beside it.",
        )],
        footer: None,
    });
    out.push(Section {
        header: header("Pomodoro"),
        rows: vec![
            row(
                id(Notch::PomodoroFocus),
                "Focus",
                minutes_popup(FOCUS_MINUTES, s.pomodoro_focus),
                key("Pomodoro.Focus"),
            ),
            row(
                id(Notch::PomodoroBreak),
                "Break",
                minutes_popup(BREAK_MINUTES, s.pomodoro_break),
                key("Pomodoro.Break"),
            ),
            row(
                id(Notch::PomodoroAutoBreak),
                "Start the break by itself",
                switch(s.pomodoro_auto_break),
                key("Pomodoro.AutoBreak"),
            ),
            row(
                id(Notch::PomodoroSound),
                "Chime at the end",
                switch(s.pomodoro_sound),
                key("Pomodoro.Sound"),
            ),
        ],
        footer: None,
    });
    let list = |l: &[String]| {
        if l.is_empty() {
            "None".to_string()
        } else {
            l.join(", ")
        }
    };
    out.push(Section {
        header: header("Shelf"),
        rows: vec![
            row(
                ControlId::Reading,
                "Tracked folders",
                Control::Text {
                    value: list(&s.shelf_tracked),
                },
                key("Shelf.Tracked"),
            ),
            row(
                ControlId::Reading,
                "Pinned folders",
                Control::Text {
                    value: list(&s.shelf_pinned),
                },
                key("Shelf.Pinned"),
            ),
        ],
        footer: Some("Pin a folder from the shelf's own menu in the notch.".to_string()),
    });
    let h = home();
    let mut ai: Vec<Row> = AI_PROVIDERS
        .iter()
        .enumerate()
        .map(|(i, p)| {
            let status = if provider_signed_in(p, &h) {
                "Signed in · the plan and quota show in the notch"
            } else {
                "Not signed in"
            };
            with_detail(
                row(
                    id(Notch::Provider(i)),
                    PROVIDER_NAMES[i],
                    switch(s.ai_providers.iter().any(|x| x == p)),
                    key("AI.Providers"),
                ),
                status,
            )
        })
        .collect();
    ai.push(row(
        id(Notch::AiRefresh),
        "Refresh every",
        minutes_popup(REFRESH_MINUTES, s.ai_refresh),
        key("AI.Refresh"),
    ));
    out.push(Section {
        header: header("AI Usage"),
        rows: ai,
        footer: Some(
            "Reads each CLI's own sign-in on this computer; tokens are refreshed in memory and never written."
                .to_string(),
        ),
    });
    out.push(ondemand_section());
    out
}

/// The on-demand components with their install and remove buttons (S05).
pub fn ondemand_section() -> Section {
    Section {
        header: header("On-Demand Components"),
        rows: COMPONENTS
            .iter()
            .enumerate()
            .map(|(i, c)| {
                let on = installed(c);
                with_detail(
                    row(
                        ControlId::Notch(Notch::OnDemand(i)),
                        c.name,
                        Control::Button {
                            title: if on { "Remove" } else { "Install" }.to_string(),
                        },
                        Backend::Service("ondemand-install"),
                    ),
                    format!(
                        "{} · {} · {}",
                        if on { "Installed" } else { "Not installed" },
                        c.what,
                        c.size
                    ),
                )
            })
            .collect(),
        footer: Some(
            "Installing downloads from the Debian archive (and the model from its pinned release) and asks for your password."
                .to_string(),
        ),
    }
}

/// The pictures the lock screen can show besides the desktop's.
pub fn lock_pictures() -> Vec<PathBuf> {
    let mut out: Vec<PathBuf> = ["/usr/share/backgrounds/cutefishos", "/usr/share/backgrounds/nexiloop"]
        .iter()
        .filter_map(|d| std::fs::read_dir(d).ok())
        .flatten()
        .flatten()
        .map(|e| e.path())
        .filter(|p| {
            p.extension()
                .and_then(|e| e.to_str())
                .is_some_and(|e| matches!(e.to_ascii_lowercase().as_str(), "jpg" | "jpeg" | "png"))
                && !p.file_name().is_some_and(|n| n == "default.jpg")
        })
        .collect();
    out.sort();
    out.dedup();
    out
}

fn picture_name(p: &Path) -> String {
    p.file_stem()
        .and_then(|s| s.to_str())
        .unwrap_or("Picture")
        .replace(['-', '_'], " ")
}

/// The Lock Screen pane's layout, music, wallpaper and privacy sections, after its display-sleep rows.
pub fn lock_sections(settings: &Settings) -> Vec<Section> {
    let s = &settings.lock;
    let key = |k| Backend::Key(File::Lock, k);
    let id = ControlId::Notch;
    let pictures = lock_pictures();
    let mut names = vec!["Same as desktop".to_string()];
    names.extend(pictures.iter().map(|p| picture_name(p)));
    let wallpaper = if s.wallpaper.is_empty() {
        0
    } else {
        match pictures.iter().position(|p| p.as_os_str() == s.wallpaper.as_str()) {
            Some(i) => i + 1,
            None => {
                names.push(picture_name(Path::new(&s.wallpaper)));
                names.len() - 1
            }
        }
    };
    vec![
        Section {
            header: header("Layout"),
            rows: vec![
                row(
                    id(Notch::LockLayout),
                    "With no music",
                    popup(LAYOUT_NAMES, pos(LOCK_LAYOUTS, &s.layout)),
                    key("Layout"),
                ),
                row(
                    id(Notch::MediaLayout),
                    "While music plays",
                    Control::Segmented {
                        segments: MEDIA_NAMES.to_vec(),
                        selected: pos(MEDIA_LAYOUTS, &s.media_layout),
                    },
                    key("MediaLayout"),
                ),
                with_detail(
                    row(id(Notch::Depth), "Depth effect", switch(s.depth), key("Depth")),
                    "The album art's subject stands over the clock (needs Remover and Lock Screen Depth).",
                ),
                with_detail(
                    row(id(Notch::MotionArt), "Motion art", switch(s.motion_art), key("MotionArt")),
                    "The album art drifts slowly; uses more power.",
                ),
                row(
                    id(Notch::ClockStyle),
                    "Clock",
                    Control::Segmented {
                        segments: CLOCK_NAMES.to_vec(),
                        selected: pos(CLOCK_STYLES, &s.clock_style),
                    },
                    key("ClockStyle"),
                ),
                row(
                    id(Notch::LockWallpaper),
                    "Wallpaper",
                    Control::Popup {
                        choices: names,
                        selected: wallpaper,
                    },
                    key("Wallpaper"),
                ),
            ],
            footer: None,
        },
        Section {
            header: header("While Locked"),
            rows: vec![
                row(
                    id(Notch::ShowLyrics),
                    "Show lyrics",
                    switch(s.show_lyrics_locked),
                    key("ShowLyricsLocked"),
                ),
                row(
                    id(Notch::ShowQueue),
                    "Show what plays next",
                    switch(s.show_queue_locked),
                    key("ShowQueueLocked"),
                ),
                row(
                    id(Notch::ShowControls),
                    "Allow playback controls",
                    switch(s.show_controls_locked),
                    key("ShowControlsLocked"),
                ),
            ],
            footer: Some("Turned off, the lock screen shows only the song and its art.".to_string()),
        },
    ]
}

/// The Dock layout picker, and the taskbar's options while Taskbar is chosen (W01).
pub fn dock_layout_section(settings: &Settings) -> Section {
    let d = &settings.dock;
    let key = |k| Backend::Key(File::Dock, k);
    let id = ControlId::Notch;
    let layout = d.layout.as_deref().unwrap_or("macos");
    let mut rows = vec![row(
        id(Notch::DockLayout),
        "Dock layout",
        Control::Segmented {
            segments: DOCK_LAYOUT_NAMES.to_vec(),
            selected: pos(DOCK_LAYOUTS, layout),
        },
        key("Layout"),
    )];
    if layout == "taskbar" {
        rows.push(row(
            id(Notch::TaskbarAlign),
            "Taskbar alignment",
            Control::Segmented {
                segments: ALIGN_NAMES.to_vec(),
                selected: pos(ALIGNS, d.taskbar_align.as_deref().unwrap_or("center")),
            },
            key("TaskbarAlign"),
        ));
        let widgets = d
            .taskbar_widgets
            .clone()
            .unwrap_or_else(|| TASKBAR_WIDGETS.iter().map(|w| w.to_string()).collect());
        rows.extend(TASKBAR_WIDGETS.iter().enumerate().map(|(i, w)| {
            row(
                id(Notch::TaskbarWidget(i)),
                format!("{} widget", TASKBAR_WIDGET_NAMES[i]),
                switch(widgets.iter().any(|x| x == w)),
                key("TaskbarWidgets"),
            )
        }));
        rows.push(row(
            id(Notch::TaskbarTray),
            "System tray capsule",
            switch(d.taskbar_tray.unwrap_or(true)),
            key("TaskbarTray"),
        ));
        rows.push(row(
            id(Notch::TaskbarClock),
            "Clock capsule",
            switch(d.taskbar_clock.unwrap_or(true)),
            key("TaskbarClock"),
        ));
    }
    rows.push(with_detail(
        row(id(Notch::BigClock), "Big clock on the desktop", switch(d.big_clock.unwrap_or(false)), key("BigClock")),
        "A large clock on the wallpaper, under the windows.",
    ));
    Section {
        header: header("Layout"),
        rows,
        footer: Some(if layout == "taskbar" {
            "A full-width bar with the apps in the middle, widgets on the left and the tray and clock on the right."
                .to_string()
        } else {
            "The Dock floats at the edge of the screen with magnification.".to_string()
        }),
    }
}

fn toggle(list: &mut Vec<String>, item: &str, on: bool, order: &[&str]) {
    list.retain(|x| x != item);
    if on {
        list.push(item.to_string());
        list.sort_by_key(|x| order.iter().position(|o| o == x).unwrap_or(usize::MAX));
    }
}

fn pick(table: &[&str], i: usize) -> Option<String> {
    table.get(i).map(|s| s.to_string())
}

/// The change a control of this module commits.
pub fn change(n: Notch, value: Value, settings: &mut Settings) -> Vec<Effect> {
    let b = || match value {
        Value::Bool(b) => b,
        other => panic!("{n:?} is a switch, not {other:?}"),
    };
    let i = || match value {
        Value::Index(i) => i,
        other => panic!("{n:?} is a choice, not {other:?}"),
    };
    let island = vec![Effect::Store(File::Island)];
    let lock = vec![Effect::Store(File::Lock)];
    let dock = vec![Effect::Store(File::Dock)];
    let s = &mut settings.island;
    let l = &mut settings.lock;
    macro_rules! choose {
        ($field:expr, $table:expr, $effects:expr) => {{
            match pick($table, i()) {
                Some(v) => {
                    $field = v;
                    $effects
                }
                None => Vec::new(),
            }
        }};
    }
    macro_rules! minutes {
        ($field:expr, $table:expr) => {{
            match $table.get(i()) {
                Some(m) => {
                    $field = *m;
                    island
                }
                None => Vec::new(),
            }
        }};
    }
    match n {
        Notch::Enabled => {
            s.enabled = b();
            island
        }
        Notch::IdleShape => choose!(s.idle_shape, IDLE_SEGMENTS, island),
        Notch::Preview => Vec::new(),
        Notch::Theme => match pick(THEME_SWATCHES, i()) {
            Some(t) => {
                // Liquid Glass needs a glass material; the others draw their own body.
                if t == "glass" && s.material == "black" {
                    s.material = "glass".into();
                }
                s.theme = t;
                island
            }
            None => Vec::new(),
        },
        Notch::Accent => choose!(s.accent, ACCENTS, island),
        Notch::Roundness => choose!(s.roundness, ROUNDNESS, island),
        Notch::Size => choose!(s.size, SIZES, island),
        Notch::AnimationSpeed => choose!(s.animation_speed, SPEEDS, island),
        Notch::ShowTabs => {
            s.show_tabs = b();
            island
        }
        Notch::TabLabels => choose!(s.tab_labels, TAB_LABELS, island),
        Notch::MirrorFlip => {
            s.mirror_flip = b();
            island
        }
        Notch::DashboardMedium(slot) => {
            let Some(w) = s.dashboard.get(slot).map(|w| dashboard_id(w).to_string()) else {
                return Vec::new();
            };
            let wide = b();
            if wide && !s.dashboard_resize(&w, true) {
                // make room: another wide widget narrows first
                let others: Vec<String> = s
                    .dashboard
                    .iter()
                    .filter(|x| dashboard_medium(x) && dashboard_id(x) != w)
                    .map(|x| dashboard_id(x).to_string())
                    .collect();
                for o in others {
                    s.dashboard_resize(&o, false);
                    if s.dashboard_resize(&w, true) {
                        return island;
                    }
                }
                // four narrow widgets: there is no room without taking one away
                return Vec::new();
            }
            if !wide {
                s.dashboard_resize(&w, false);
            }
            island
        }
        Notch::Material => choose!(s.material, MATERIALS, island),
        Notch::GlassTone => choose!(s.glass_tone, GLASS_TONES, island),
        Notch::OpenOn => choose!(s.open_on, OPEN_ON, island),
        Notch::ExpandOnDrag => {
            s.expand_on_drag = b();
            island
        }
        Notch::HideInFullscreen => {
            s.hide_in_fullscreen = b();
            island
        }
        Notch::Sounds => {
            s.sounds = b();
            island
        }
        Notch::Hud => {
            s.hud = b();
            island
        }
        Notch::Widget(w) => {
            let Some(name) = WIDGETS.get(w) else {
                return Vec::new();
            };
            s.set_widget(name, b());
            island
        }
        Notch::Dashboard(slot) => {
            let choice = i();
            let places = DASHBOARD_UNITS as usize;
            let mut slots: Vec<Option<String>> = (0..places).map(|k| s.dashboard.get(k).cloned()).collect();
            if slot >= places {
                return Vec::new();
            }
            // a new pick keeps the place's size
            let medium = slots[slot].as_deref().is_some_and(dashboard_medium);
            slots[slot] = if choice == 0 {
                None
            } else {
                pick(WIDGETS, choice - 1).map(|w| if medium { format!("{w}:m") } else { w })
            };
            // a widget shows once: a pick moves it out of another place
            if let Some(w) = slots[slot].as_deref().map(|w| dashboard_id(w).to_string()) {
                for (k, other) in slots.iter_mut().enumerate() {
                    if k != slot && other.as_deref().map(dashboard_id) == Some(w.as_str()) {
                        *other = None;
                    }
                }
                if !s.catalog.contains(&w) {
                    s.set_widget(&w, true);
                }
            }
            let mut row: Vec<String> = slots.into_iter().flatten().collect();
            // four units at most: wide widgets narrow from the end, then the last ones leave
            let units = |r: &[String]| r.iter().map(|w| if dashboard_medium(w) { 2 } else { 1 }).sum::<u32>();
            while units(&row) > DASHBOARD_UNITS {
                if let Some(k) = row.iter().rposition(|w| dashboard_medium(w)) {
                    row[k] = dashboard_id(&row[k]).to_string();
                } else {
                    row.pop();
                }
            }
            s.dashboard = row;
            island
        }
        Notch::LyricsOnline => {
            s.lyrics_online = b();
            island
        }
        Notch::PomodoroFocus => minutes!(s.pomodoro_focus, FOCUS_MINUTES),
        Notch::PomodoroBreak => minutes!(s.pomodoro_break, BREAK_MINUTES),
        Notch::PomodoroAutoBreak => {
            s.pomodoro_auto_break = b();
            island
        }
        Notch::PomodoroSound => {
            s.pomodoro_sound = b();
            island
        }
        Notch::Provider(p) => {
            let Some(name) = AI_PROVIDERS.get(p) else {
                return Vec::new();
            };
            s.set_provider(name, b());
            island
        }
        Notch::AiRefresh => minutes!(s.ai_refresh, REFRESH_MINUTES),
        Notch::OnDemand(c) => match COMPONENTS.get(c) {
            Some(comp) => vec![Effect::OnDemand {
                component: comp.id,
                remove: installed(comp),
            }],
            None => Vec::new(),
        },
        Notch::LockLayout => choose!(l.layout, LOCK_LAYOUTS, lock),
        Notch::MediaLayout => choose!(l.media_layout, MEDIA_LAYOUTS, lock),
        Notch::Depth => {
            l.depth = b();
            lock
        }
        Notch::MotionArt => {
            l.motion_art = b();
            lock
        }
        Notch::ClockStyle => choose!(l.clock_style, CLOCK_STYLES, lock),
        Notch::LockWallpaper => {
            let choice = i();
            if choice == 0 {
                l.wallpaper.clear();
            } else {
                match lock_pictures().get(choice - 1) {
                    Some(p) => l.wallpaper = p.to_string_lossy().into_owned(),
                    // the file's own picture, shown as the last item: nothing changes
                    None => return Vec::new(),
                }
            }
            lock
        }
        Notch::ShowLyrics => {
            l.show_lyrics_locked = b();
            lock
        }
        Notch::ShowQueue => {
            l.show_queue_locked = b();
            lock
        }
        Notch::ShowControls => {
            l.show_controls_locked = b();
            lock
        }
        Notch::DockLayout => match pick(DOCK_LAYOUTS, i()) {
            Some(v) => {
                settings.dock.layout = Some(v);
                dock
            }
            None => Vec::new(),
        },
        Notch::TaskbarAlign => match pick(ALIGNS, i()) {
            Some(v) => {
                settings.dock.taskbar_align = Some(v);
                dock
            }
            None => Vec::new(),
        },
        Notch::TaskbarWidget(w) => {
            let Some(name) = TASKBAR_WIDGETS.get(w) else {
                return Vec::new();
            };
            let mut list = settings
                .dock
                .taskbar_widgets
                .clone()
                .unwrap_or_else(|| TASKBAR_WIDGETS.iter().map(|w| w.to_string()).collect());
            toggle(&mut list, name, b(), TASKBAR_WIDGETS);
            settings.dock.taskbar_widgets = Some(list);
            dock
        }
        Notch::TaskbarTray => {
            settings.dock.taskbar_tray = Some(b());
            dock
        }
        Notch::TaskbarClock => {
            settings.dock.taskbar_clock = Some(b());
            dock
        }
        Notch::WeatherPlace => match pick(WEATHER_PLACE_NAMES, i()) {
            Some(v) => {
                s.weather_place = v;
                island
            }
            None => Vec::new(),
        },
        Notch::BigClock => {
            settings.dock.big_clock = Some(b());
            dock
        }
    }
}
