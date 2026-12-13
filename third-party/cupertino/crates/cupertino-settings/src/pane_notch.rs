//! nexiloop: the Notch pane (`island.conf`), the Lock Screen pane's music, layout and privacy rows (`lock.conf`), the
//! Dock layout picker with the taskbar's options (`dock.conf`), and the on-demand components (plan §4.4, S01–S05).

use std::path::{Path, PathBuf};

use cupertino_defaults::notch::{
    AI_PROVIDERS, CLOCK_STYLES, CLOCK_WEIGHTS, TIME_FORMATS, GLASS_TONES, NOTCH_ACCENTS, NOTCH_CORNERS, NOTCH_ICONS, NOTCH_IDLE_SIZES, NOTCH_TINTS,
    NOTCH_WIDGET_COLORS, IDLE_SHAPES, LOCK_LAYOUTS, MATERIALS, MEDIA_LAYOUTS,
    OPEN_ON, WEATHER_PLACE_NAMES, WIDGETS,
};

use crate::controls::{Control, Value};
use crate::panes::{row, Backend, ControlId, Effect, Row, Section};
use crate::settings::{File, Settings};

/// A control of the rows of this module.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Notch {
    Enabled,
    IdleShape,
    Material,
    GlassTone,
    GlassStrength,
    FrostStrength,
    Accent,
    Tint,
    Glow,
    Corners,
    Icons,
    IdleSize,
    WidgetColors,
    OpenOn,
    ExpandOnDrag,
    HideInFullscreen,
    Sounds,
    Hud,
    /// A widget of [`WIDGETS`] in the catalogue: on or off.
    Widget(usize),
    /// A slot (0–2) of the home dashboard.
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
    ClockWeight,
    TimeFormat,
    ShowDate,
    ShowGreeting,
    ShowWidgets,
    WallpaperBlur,
    DockLayout,
    TaskbarAlign,
    /// A widget of [`TASKBAR_WIDGETS`] on the taskbar's widget strip.
    TaskbarWidget(usize),
    TaskbarTray,
    TaskbarClock,
    WeatherPlace,
    BigClock,
    /// A card of [`cupertino_defaults::dock::DESKTOP_WIDGETS`] on the desktop.
    DesktopWidget(usize),
    DesktopWidgetSize,
    IntelligenceEnabled,
    IntelligenceLaunchCanvas,
    IntelligenceClearMemory,
}

const SHAPE_NAMES: &[&str] = &["Automatic", "Squircle", "Dot", "Hardware notch"];
const MATERIAL_NAMES: &[&str] = &["Black", "Liquid Glass", "Acrylic", "Frosted Glass"];
const TONE_NAMES: &[&str] = &["Automatic", "Light", "Dark"];
const ACCENT_NAMES: &[&str] = &[
    "None", "Blue", "Indigo", "Purple", "Pink", "Red", "Orange", "Yellow", "Green", "Teal",
];
const TINT_NAMES: &[&str] = &[
    "Black", "Graphite", "Midnight", "Plum", "Forest", "Espresso", "Ocean",
];
const CORNER_NAMES: &[&str] = &["Squircle", "Soft", "Sharp"];
const ICON_NAMES: &[&str] = &["As designed", "Outline", "Filled"];
const IDLE_SIZE_NAMES: &[&str] = &["Small", "Regular", "Large"];
const WIDGET_COLOR_NAMES: &[&str] = &["Colourful", "Accent", "Monochrome"];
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
    "Battery",
    "Network",
    "Timer",
    "World Clock",
    "Reminders",
    "Downloads",
    "Controls",
    "Markets",
    "Calculator",
    "Hi-Fi",
];
const PROVIDER_NAMES: &[&str] = &["Claude", "Codex", "Cursor", "Gemini", "Grok"];
const LAYOUT_NAMES: &[&str] = &["Classic", "Depth", "Editorial", "Glance", "Big Clock", "Banner", "Corner", "Glass Card"];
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
const DESKTOP_WIDGET_NAMES: &[&str] =
    &["Calendar", "Weather", "Battery", "System", "World Clock", "Reminders", "Notes", "Now Playing", "Photos", "Hi-Fi"];
const DESKTOP_WIDGET_SIZE_NAMES: &[&str] = &["Small", "Medium", "Large"];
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
    Component {
        id: "intelligence",
        name: "nL Intelligence",
        what: "Local-first AI daemon, Universal Harness Bridge & nL Canvas (disabled by default)",
        size: "4.0 MB",
        marker: "/usr/bin/nl-intelligenced",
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

/// The Notch pane.
pub fn notch_sections(settings: &Settings) -> Vec<Section> {
    let s = &settings.island;
    let key = |k| Backend::Key(File::Island, k);
    let id = ControlId::Notch;
    let footer = Some("Changes apply to the notch right away.".to_string());
    let theme = Section {
        header: header("Theme"),
        rows: vec![
            row(id(Notch::Accent), "Accent colour", popup(ACCENT_NAMES, pos(NOTCH_ACCENTS, &s.accent)), key("Accent")),
            row(id(Notch::Tint), "Body tint", popup(TINT_NAMES, pos(NOTCH_TINTS, &s.tint)), key("Tint")),
            row(id(Notch::Glow), "Accent glow when open", switch(s.glow), key("Glow")),
        ],
        footer: None,
    };
    let icons = Section {
        header: header("Icons"),
        rows: vec![
            row(
                id(Notch::Icons),
                "Icon style",
                Control::Segmented { segments: ICON_NAMES.to_vec(), selected: pos(NOTCH_ICONS, &s.icons) },
                key("Icons"),
            ),
            row(
                id(Notch::WidgetColors),
                "Widget colours",
                Control::Segmented {
                    segments: WIDGET_COLOR_NAMES.to_vec(),
                    selected: pos(NOTCH_WIDGET_COLORS, &s.widget_colors),
                },
                key("WidgetColors"),
            ),
        ],
        footer: Some("Right-click a widget in the notch's widget grid to give it its own colour.".to_string()),
    };
    let mut out = vec![
        Section {
            header: header("Preview"),
            rows: vec![row(
                ControlId::Reading,
                "",
                Control::NotchPreview {
                    material: pos(MATERIALS, &s.material),
                    strength: if s.material == "frosted" { s.frost_strength } else { s.glass_strength },
                    light: s.glass_tone == "light",
                    tint: pos(NOTCH_TINTS, &s.tint),
                    corners: pos(NOTCH_CORNERS, &s.corners),
                    size: pos(NOTCH_IDLE_SIZES, &s.idle_size),
                    shape: pos(IDLE_SHAPES, &s.idle_shape),
                    enabled: s.enabled,
                },
                key("Material"),
            )],
            footer,
        },
        Section {
            header: header("Material"),
            rows: vec![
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
                    "Liquid Glass tone",
                    popup(TONE_NAMES, pos(GLASS_TONES, &s.glass_tone)),
                    key("GlassTone"),
                ),
                row(
                    id(Notch::GlassStrength),
                    "Liquid Glass intensity",
                    Control::Slider {
                        value: f64::from(s.glass_strength) / 100.0,
                        stops: None,
                        marks: &[0.6],
                        labels: ("Subtle", "Strong"),
                    },
                    key("GlassStrength"),
                ),
                row(
                    id(Notch::FrostStrength),
                    "Frosted Glass intensity",
                    Control::Slider {
                        value: f64::from(s.frost_strength) / 100.0,
                        stops: None,
                        marks: &[0.6],
                        labels: ("Subtle", "Strong"),
                    },
                    key("FrostStrength"),
                ),
            ],
            footer: None,
        },
        theme,
        Section {
            header: header("Layout"),
            rows: vec![
                row(id(Notch::Enabled), "Show the notch", switch(s.enabled), key("Enabled")),
                row(id(Notch::IdleShape), "Shape when idle", popup(SHAPE_NAMES, pos(IDLE_SHAPES, &s.idle_shape)), key("IdleShape")),
                row(id(Notch::IdleSize), "Size when idle",
                    Control::Segmented { segments: IDLE_SIZE_NAMES.to_vec(), selected: pos(NOTCH_IDLE_SIZES, &s.idle_size) },
                    key("IdleSize")),
                row(id(Notch::Corners), "Corners",
                    Control::Segmented { segments: CORNER_NAMES.to_vec(), selected: pos(NOTCH_CORNERS, &s.corners) },
                    key("Corners")),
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
            footer: None,
        },
        icons,
    ];
    // the dashboard: three slots, each any enabled widget or none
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
    let mut rows: Vec<Row> = (0..3)
        .map(|slot| {
            let selected = s
                .dashboard
                .get(slot)
                .map(|w| pos(WIDGETS, w) + 1)
                .unwrap_or(0);
            row(
                id(Notch::Dashboard(slot)),
                format!("Home, place {}", slot + 1),
                Control::Popup {
                    choices: dash_names.clone(),
                    selected,
                },
                key("Dashboard"),
            )
        })
        .collect();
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
        footer: Some("Widgets that are off leave the notch's catalogue and its home.".to_string()),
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
    out.push(intelligence_section());
    out.push(ondemand_section());
    out
}

fn intelligence_enabled() -> bool {
    let Some(home) = std::env::var_os("HOME") else {
        return false;
    };
    let path = PathBuf::from(home).join(".config/nexiloop/intelligence.json");
    std::fs::read_to_string(path)
        .map(|s| s.contains("\"enabled\": true") || s.contains("\"enabled\":true"))
        .unwrap_or(false)
}

pub fn intelligence_section() -> Section {
    let enabled = intelligence_enabled();
    let installed = Path::new("/usr/bin/nl-intelligenced").exists();
    Section {
        header: header("nL Intelligence"),
        rows: vec![
            with_detail(
                row(
                    ControlId::Notch(Notch::IntelligenceEnabled),
                    "Enable nL Intelligence",
                    switch(enabled),
                    Backend::Service("nl-intel"),
                ),
                if enabled {
                    "Active · Local-first daemon running · 0 cloud required".to_string()
                } else {
                    "Disabled · 0 MB RAM · Stock notch unchanged".to_string()
                },
            ),
            with_detail(
                row(
                    ControlId::Notch(Notch::IntelligenceLaunchCanvas),
                    "nL Canvas Workspace",
                    Control::Button {
                        title: "Open".to_string(),
                    },
                    Backend::Service("nl-canvas"),
                ),
                if installed {
                    "Interactive local generative UI, Zeron harness picker & saved Canvases"
                        .to_string()
                } else {
                    "Install nL Intelligence below to enable".to_string()
                },
            ),
            row(
                ControlId::Notch(Notch::IntelligenceClearMemory),
                "Clear Local Memory",
                Control::Button {
                    title: "Clear".to_string(),
                },
                Backend::Service("nl-intel"),
            ),
        ],
        footer: Some(
            "Optional local-first AI add-on (~4 MB). Disabling stops nl-intelligenced immediately (0 MB RAM)."
                .to_string(),
        ),
    }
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
            header: header("Preview"),
            rows: vec![row(
                ControlId::Reading,
                "",
                Control::LockPreview {
                    layout: pos(LOCK_LAYOUTS, &s.layout),
                    weight: pos(CLOCK_WEIGHTS, &s.clock_weight),
                    twelve_hour: s.time_format == "12",
                    date: s.show_date,
                    greeting: s.show_greeting,
                    widgets: s.show_widgets,
                    blur: s.wallpaper_blur,
                },
                key("Layout"),
            )],
            footer: None,
        },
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
            header: header("Clock & Date"),
            rows: vec![
                row(
                    id(Notch::ClockWeight),
                    "Clock weight",
                    Control::Segmented {
                        segments: vec!["Auto", "Light", "Regular", "Bold"],
                        selected: pos(CLOCK_WEIGHTS, &s.clock_weight),
                    },
                    key("ClockWeight"),
                ),
                row(
                    id(Notch::TimeFormat),
                    "Time",
                    Control::Segmented {
                        segments: vec!["24-hour", "12-hour"],
                        selected: pos(TIME_FORMATS, &s.time_format),
                    },
                    key("TimeFormat"),
                ),
                row(id(Notch::ShowDate), "Show date", switch(s.show_date), key("ShowDate")),
                row(id(Notch::ShowGreeting), "Show greeting", switch(s.show_greeting), key("ShowGreeting")),
                with_detail(
                    row(id(Notch::ShowWidgets), "Show widgets", switch(s.show_widgets), key("ShowWidgets")),
                    "Battery, weather, your next reminder and the song, on one line by the clock.",
                ),
                row(
                    id(Notch::WallpaperBlur),
                    "Wallpaper blur",
                    Control::Slider {
                        value: f64::from(s.wallpaper_blur) / 100.0,
                        stops: None,
                        marks: &[],
                        labels: ("Sharp", "Blurred"),
                    },
                    key("WallpaperBlur"),
                ),
            ],
            footer: Some("These apply to the lock screen and, for your account, the login screen. The blur shows from the next lock.".to_string()),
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

fn desktop_widget_list(settings: &Settings) -> Vec<String> {
    settings.dock.desktop_widgets.clone().unwrap_or_else(|| vec!["calendar".to_string(), "weather".to_string()])
}

/// The cards on the desktop: which ones show, and how large.
pub fn desktop_widgets_section(settings: &Settings) -> Section {
    use cupertino_defaults::dock::{DESKTOP_WIDGETS, DESKTOP_WIDGET_SIZES};
    let key = |k| Backend::Key(File::Dock, k);
    let id = ControlId::Notch;
    let shown = desktop_widget_list(settings);
    let mut rows = vec![row(
        id(Notch::DesktopWidgetSize),
        "Widget size",
        Control::Segmented {
            segments: DESKTOP_WIDGET_SIZE_NAMES.to_vec(),
            selected: pos(DESKTOP_WIDGET_SIZES, settings.dock.desktop_widget_size.as_deref().unwrap_or("medium")),
        },
        key("DesktopWidgetSize"),
    )];
    rows.extend(DESKTOP_WIDGETS.iter().enumerate().map(|(i, w)| {
        row(id(Notch::DesktopWidget(i)), DESKTOP_WIDGET_NAMES[i], switch(shown.iter().any(|x| x == w)), key("DesktopWidgets"))
    }));
    Section {
        header: header("Desktop Widgets"),
        rows,
        footer: Some("Glass cards on the right of the desktop. They dim while a window is open.".to_string()),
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
    let percent = || match value {
        Value::Fraction(f) => (f.clamp(0.0, 1.0) * 100.0).round() as u32,
        other => panic!("{n:?} is a slider, not {other:?}"),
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
        Notch::IdleShape => choose!(s.idle_shape, IDLE_SHAPES, island),
        Notch::Material => choose!(s.material, MATERIALS, island),
        Notch::GlassTone => choose!(s.glass_tone, GLASS_TONES, island),
        Notch::GlassStrength => {
            s.glass_strength = percent();
            island
        }
        Notch::FrostStrength => {
            s.frost_strength = percent();
            island
        }
        Notch::Accent => choose!(s.accent, NOTCH_ACCENTS, island),
        Notch::Tint => choose!(s.tint, NOTCH_TINTS, island),
        Notch::Glow => {
            s.glow = b();
            island
        }
        Notch::Corners => choose!(s.corners, NOTCH_CORNERS, island),
        Notch::Icons => choose!(s.icons, NOTCH_ICONS, island),
        Notch::IdleSize => choose!(s.idle_size, NOTCH_IDLE_SIZES, island),
        Notch::WidgetColors => choose!(s.widget_colors, NOTCH_WIDGET_COLORS, island),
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
            let mut slots: Vec<Option<String>> =
                (0..3).map(|k| s.dashboard.get(k).cloned()).collect();
            let Some(place) = slots.get_mut(slot) else {
                return Vec::new();
            };
            *place = if choice == 0 { None } else { pick(WIDGETS, choice - 1) };
            // a widget shows once: a pick moves it out of another place
            if let Some(w) = slots[slot].clone() {
                for (k, other) in slots.iter_mut().enumerate() {
                    if k != slot && other.as_deref() == Some(w.as_str()) {
                        *other = None;
                    }
                }
                if !s.catalog.contains(&w) {
                    s.set_widget(&w, true);
                }
            }
            s.dashboard = slots.into_iter().flatten().collect();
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
        Notch::IntelligenceEnabled => {
            let cmd = if b() { "enable" } else { "disable" };
            let _ = std::process::Command::new("nl-intel").arg(cmd).spawn();
            Vec::new()
        }
        Notch::IntelligenceLaunchCanvas => {
            let _ = std::process::Command::new("nl-canvas").spawn();
            Vec::new()
        }
        Notch::IntelligenceClearMemory => {
            if let Some(home) = std::env::var_os("HOME") {
                let p = PathBuf::from(home).join(".local/share/nexiloop/intelligence/memory.json");
                let _ = std::fs::remove_file(p);
            }
            Vec::new()
        }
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
        Notch::ClockWeight => choose!(l.clock_weight, CLOCK_WEIGHTS, lock),
        Notch::TimeFormat => choose!(l.time_format, TIME_FORMATS, lock),
        Notch::ShowDate => {
            l.show_date = b();
            lock
        }
        Notch::ShowWidgets => {
            l.show_widgets = b();
            lock
        }
        Notch::ShowGreeting => {
            l.show_greeting = b();
            lock
        }
        Notch::WallpaperBlur => {
            l.wallpaper_blur = percent();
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
        Notch::DesktopWidget(w) => {
            let Some(name) = cupertino_defaults::dock::DESKTOP_WIDGETS.get(w) else {
                return Vec::new();
            };
            let mut list = desktop_widget_list(settings);
            // The cards keep the order they were dragged into; a card turned on goes last.
            list.retain(|x| x != name);
            if b() {
                list.push(name.to_string());
            }
            settings.dock.desktop_widgets = Some(list);
            dock
        }
        Notch::DesktopWidgetSize => match pick(cupertino_defaults::dock::DESKTOP_WIDGET_SIZES, i()) {
            Some(v) => {
                settings.dock.desktop_widget_size = Some(v);
                dock
            }
            None => Vec::new(),
        },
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
