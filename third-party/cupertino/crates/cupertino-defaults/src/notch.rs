//! nexiloop's notch and lock screen settings (master plan §4.4), written by the Notch and Lock Screen panes and
//! translated into `~/.config/nexiloop/shell.conf` by nexiloop-settingsd:
//!
//! * `island.conf` (`$CUPERTINO_ISLAND_CONF` overrides the path): [`IslandSettings`];
//! * `lock.conf` (`$CUPERTINO_LOCK_CONF`): [`LockSettings`].
//!
//! One `Key = value` per line; switches are `on`/`off`, lists comma-separated.

use std::io;
use std::path::{Path, PathBuf};

use crate::conf::{self, parse_switch, switch_text, Key, Problem};

pub const ISLAND_CONF_ENV: &str = "CUPERTINO_ISLAND_CONF";
pub const LOCK_CONF_ENV: &str = "CUPERTINO_LOCK_CONF";

pub const IDLE_SHAPES: &[&str] = &["auto", "squircle", "dot", "hardware"];
pub const MATERIALS: &[&str] = &["black", "glass", "acrylic", "frosted"];
pub const GLASS_TONES: &[&str] = &["auto", "light", "dark"];
/// Notch theme (the compositor's island theme): "none" keeps the stock colours.
pub const NOTCH_ACCENTS: &[&str] = &[
    "none", "blue", "indigo", "purple", "pink", "red", "orange", "yellow", "green", "teal",
];
pub const NOTCH_TINTS: &[&str] = &[
    "black", "graphite", "midnight", "plum", "forest", "espresso", "ocean",
];
pub const NOTCH_CORNERS: &[&str] = &["squircle", "soft", "sharp"];
pub const NOTCH_ICONS: &[&str] = &["auto", "linear", "bold"];
pub const NOTCH_IDLE_SIZES: &[&str] = &["small", "regular", "large"];
pub const NOTCH_WIDGET_COLORS: &[&str] = &["colour", "accent", "mono"];
pub const OPEN_ON: &[&str] = &["click", "hover"];
/// The places the weather widget can follow (Settings > Notch > Weather), with their coordinates:
/// written to ~/.config/nexiloop/weather.conf by settingsd for `nexiloop-weather` (Open-Meteo).
pub const WEATHER_PLACES: &[(&str, f64, f64)] = &[
    ("Melbourne", -37.81, 144.96),
    ("Sydney", -33.87, 151.21),
    ("Brisbane", -27.47, 153.03),
    ("Perth", -31.95, 115.86),
    ("Adelaide", -34.93, 138.60),
    ("Canberra", -35.28, 149.13),
    ("Hobart", -42.88, 147.33),
    ("Darwin", -12.46, 130.84),
    ("Auckland", -36.85, 174.76),
    ("Singapore", 1.35, 103.82),
    ("Tokyo", 35.68, 139.69),
    ("Delhi", 28.61, 77.21),
    ("Mumbai", 19.08, 72.88),
    ("Bengaluru", 12.97, 77.59),
    ("Dubai", 25.20, 55.27),
    ("London", 51.51, -0.13),
    ("Paris", 48.86, 2.35),
    ("Berlin", 52.52, 13.40),
    ("New York", 40.71, -74.01),
    ("San Francisco", 37.77, -122.42),
    ("Los Angeles", 34.05, -118.24),
    ("Toronto", 43.65, -79.38),
];
pub const WEATHER_PLACE_NAMES: &[&str] = &[
    "Melbourne", "Sydney", "Brisbane", "Perth", "Adelaide", "Canberra", "Hobart", "Darwin", "Auckland", "Singapore",
    "Tokyo", "Delhi", "Mumbai", "Bengaluru", "Dubai", "London", "Paris", "Berlin", "New York", "San Francisco",
    "Los Angeles", "Toronto",
];
/// The widgets of the notch's catalogue, in its order.
pub const WIDGETS: &[&str] = &[
    "media", "calendar", "weather", "pomodoro", "shelf", "clipboard", "notes", "system", "storage", "audio", "ai",
    "capture", "remover", "battery", "network", "timer", "worldclock", "reminders", "downloads", "controls", "markets",
    "calculator", "hifi",
];
pub const AI_PROVIDERS: &[&str] = &["claude", "codex", "cursor", "gemini", "grok"];
pub const LOCK_LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance", "big", "banner", "corner", "card"];
/// Full Art is `depth` in the file (the plan's name).
pub const MEDIA_LAYOUTS: &[&str] = &["depth", "lyrics", "playing-next", "off"];
pub const CLOCK_STYLES: &[&str] = &["line", "large"];
pub const CLOCK_WEIGHTS: &[&str] = &["auto", "light", "regular", "bold"];
pub const TIME_FORMATS: &[&str] = &["24", "12"];

fn choice(value: &str, choices: &[&str]) -> Result<String, String> {
    choices
        .iter()
        .find(|c| **c == value)
        .map(|c| c.to_string())
        .ok_or_else(|| format!("expected one of {}, got {value:?}", choices.join(", ")))
}

fn number(value: &str, lo: u32, hi: u32) -> Result<u32, String> {
    value
        .trim()
        .parse::<u32>()
        .ok()
        .filter(|n| (lo..=hi).contains(n))
        .ok_or_else(|| format!("expected a whole number from {lo} to {hi}, got {value:?}"))
}

macro_rules! switch_key {
    ($name:literal, $field:ident) => {
        Key {
            name: $name,
            read: |s, v| parse_switch(v).map(|on| s.$field = on),
            write: |s| Some(switch_text(s.$field)),
            keep: |s, g| s.$field = g.$field,
        }
    };
}
macro_rules! choice_key {
    ($name:literal, $field:ident, $choices:expr) => {
        Key {
            name: $name,
            read: |s, v| choice(v, $choices).map(|c| s.$field = c),
            write: |s| Some(s.$field.clone()),
            keep: |s, g| s.$field = g.$field.clone(),
        }
    };
}
macro_rules! list_key {
    ($name:literal, $field:ident) => {
        Key {
            name: $name,
            read: |s, v| {
                s.$field = conf::parse_list(v);
                Ok(())
            },
            write: |s| Some(s.$field.join(",")),
            keep: |s, g| s.$field = g.$field.clone(),
        }
    };
}
macro_rules! number_key {
    ($name:literal, $field:ident, $lo:expr, $hi:expr) => {
        Key {
            name: $name,
            read: |s, v| number(v, $lo, $hi).map(|n| s.$field = n),
            write: |s| Some(s.$field.to_string()),
            keep: |s, g| s.$field = g.$field,
        }
    };
}

/// Everything in `island.conf`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct IslandSettings {
    pub enabled: bool,
    pub idle_shape: String,
    pub material: String,
    pub glass_tone: String,
    /// How strong Liquid Glass and Frosted Glass look, 0–100.
    pub glass_strength: u32,
    pub frost_strength: u32,
    pub accent: String,
    pub tint: String,
    pub glow: bool,
    pub corners: String,
    pub icons: String,
    pub idle_size: String,
    pub widget_colors: String,
    pub open_on: String,
    pub expand_on_drag: bool,
    pub hide_in_fullscreen: bool,
    pub sounds: bool,
    pub hud: bool,
    /// The home dashboard's widgets, in order, at most 3.
    pub dashboard: Vec<String>,
    /// The catalogue's enabled widgets.
    pub catalog: Vec<String>,
    pub lyrics_online: bool,
    pub pomodoro_focus: u32,
    pub pomodoro_break: u32,
    pub pomodoro_auto_break: bool,
    pub pomodoro_sound: bool,
    pub shelf_tracked: Vec<String>,
    pub shelf_pinned: Vec<String>,
    pub ai_providers: Vec<String>,
    pub ai_refresh: u32,
    /// The weather widget's place, one of [`WEATHER_PLACE_NAMES`].
    pub weather_place: String,
}

const ISLAND_KEYS: &[Key<IslandSettings>] = &[
    switch_key!("Enabled", enabled),
    choice_key!("IdleShape", idle_shape, IDLE_SHAPES),
    choice_key!("Material", material, MATERIALS),
    choice_key!("GlassTone", glass_tone, GLASS_TONES),
    number_key!("GlassStrength", glass_strength, 0, 100),
    number_key!("FrostStrength", frost_strength, 0, 100),
    choice_key!("Accent", accent, NOTCH_ACCENTS),
    choice_key!("Tint", tint, NOTCH_TINTS),
    switch_key!("Glow", glow),
    choice_key!("Corners", corners, NOTCH_CORNERS),
    choice_key!("Icons", icons, NOTCH_ICONS),
    choice_key!("IdleSize", idle_size, NOTCH_IDLE_SIZES),
    choice_key!("WidgetColors", widget_colors, NOTCH_WIDGET_COLORS),
    choice_key!("OpenOn", open_on, OPEN_ON),
    switch_key!("ExpandOnDrag", expand_on_drag),
    switch_key!("HideInFullscreen", hide_in_fullscreen),
    switch_key!("Sounds", sounds),
    switch_key!("HUD", hud),
    list_key!("Dashboard", dashboard),
    list_key!("Catalog", catalog),
    switch_key!("LyricsOnline", lyrics_online),
    number_key!("Pomodoro.Focus", pomodoro_focus, 1, 180),
    number_key!("Pomodoro.Break", pomodoro_break, 1, 60),
    switch_key!("Pomodoro.AutoBreak", pomodoro_auto_break),
    switch_key!("Pomodoro.Sound", pomodoro_sound),
    list_key!("Shelf.Tracked", shelf_tracked),
    list_key!("Shelf.Pinned", shelf_pinned),
    list_key!("AI.Providers", ai_providers),
    number_key!("AI.Refresh", ai_refresh, 1, 120),
    choice_key!("WeatherPlace", weather_place, WEATHER_PLACE_NAMES),
];

impl IslandSettings {
    /// What the notch does with no file (the notch's own defaults).
    pub fn unset() -> Self {
        Self {
            enabled: true,
            idle_shape: "auto".into(),
            material: "black".into(),
            glass_tone: "auto".into(),
            glass_strength: 60,
            frost_strength: 60,
            accent: "none".into(),
            tint: "black".into(),
            glow: false,
            corners: "squircle".into(),
            icons: "auto".into(),
            idle_size: "regular".into(),
            widget_colors: "colour".into(),
            open_on: "click".into(),
            expand_on_drag: true,
            hide_in_fullscreen: false,
            sounds: true,
            hud: true,
            dashboard: ["media", "calendar", "weather"].map(String::from).to_vec(),
            catalog: WIDGETS.iter().map(|w| w.to_string()).collect(),
            lyrics_online: true,
            pomodoro_focus: 25,
            pomodoro_break: 5,
            pomodoro_auto_break: true,
            pomodoro_sound: true,
            shelf_tracked: Vec::new(),
            shelf_pinned: Vec::new(),
            ai_providers: AI_PROVIDERS.iter().map(|p| p.to_string()).collect(),
            ai_refresh: 5,
            weather_place: "Melbourne".into(),
        }
    }

    pub fn path() -> Option<PathBuf> {
        crate::config_file(ISLAND_CONF_ENV, "island.conf")
    }

    pub fn parse(text: &str, last_good: Option<&Self>) -> (Self, Vec<Problem>) {
        conf::read(&conf::ConfText::parse(text), ISLAND_KEYS, &Self::unset(), last_good, None)
    }

    pub fn load(path: &Path, last_good: Option<&Self>) -> io::Result<(Self, Vec<Problem>)> {
        conf::load(path, ISLAND_KEYS, &Self::unset(), last_good, None)
    }

    pub fn store(&self, path: &Path) -> io::Result<Vec<Problem>> {
        conf::store(path, ISLAND_KEYS, &Self::unset(), None, self)
    }

    /// Turns a catalogue widget on or off; a widget turned off also leaves the dashboard.
    pub fn set_widget(&mut self, id: &str, on: bool) {
        self.catalog.retain(|w| w != id);
        if on {
            // keep the catalogue's order
            let mut all: Vec<String> = Vec::new();
            for w in WIDGETS {
                if *w == id || self.catalog.iter().any(|c| c == w) {
                    all.push(w.to_string());
                }
            }
            self.catalog = all;
        } else {
            self.dashboard.retain(|w| w != id);
        }
    }

    pub fn set_provider(&mut self, id: &str, on: bool) {
        self.ai_providers.retain(|p| p != id);
        if on {
            self.ai_providers = AI_PROVIDERS
                .iter()
                .filter(|p| **p == id || self.ai_providers.iter().any(|q| q == *p))
                .map(|p| p.to_string())
                .collect();
        }
    }
}

impl Default for IslandSettings {
    fn default() -> Self {
        Self::unset()
    }
}

/// Everything in `lock.conf`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LockSettings {
    /// The layout with no music playing.
    pub layout: String,
    /// The layout while music plays: depth (Full Art), lyrics, playing-next, or off.
    pub media_layout: String,
    pub depth: bool,
    pub motion_art: bool,
    pub clock_style: String,
    /// Empty: follow the desktop's picture.
    pub wallpaper: String,
    pub show_lyrics_locked: bool,
    pub show_queue_locked: bool,
    pub show_controls_locked: bool,
    /// nexiloop: auto (the layout's own), light, regular or bold.
    pub clock_weight: String,
    /// 24 or 12.
    pub time_format: String,
    pub show_date: bool,
    pub show_greeting: bool,
    /// The line of battery, weather, next reminder and track by the clock.
    pub show_widgets: bool,
    /// 0 (sharp) to 100.
    pub wallpaper_blur: u32,
}

const LOCK_KEYS: &[Key<LockSettings>] = &[
    choice_key!("Layout", layout, LOCK_LAYOUTS),
    choice_key!("MediaLayout", media_layout, MEDIA_LAYOUTS),
    switch_key!("Depth", depth),
    switch_key!("MotionArt", motion_art),
    choice_key!("ClockStyle", clock_style, CLOCK_STYLES),
    Key {
        name: "Wallpaper",
        read: |s, v| {
            if v.is_empty() || v.starts_with('/') {
                s.wallpaper = v.to_string();
                Ok(())
            } else {
                Err(format!("expected an absolute path or nothing, got {v:?}"))
            }
        },
        write: |s| Some(s.wallpaper.clone()),
        keep: |s, g| s.wallpaper = g.wallpaper.clone(),
    },
    switch_key!("ShowLyricsLocked", show_lyrics_locked),
    switch_key!("ShowQueueLocked", show_queue_locked),
    switch_key!("ShowControlsLocked", show_controls_locked),
    choice_key!("ClockWeight", clock_weight, CLOCK_WEIGHTS),
    choice_key!("TimeFormat", time_format, TIME_FORMATS),
    switch_key!("ShowDate", show_date),
    switch_key!("ShowGreeting", show_greeting),
    switch_key!("ShowWidgets", show_widgets),
    number_key!("WallpaperBlur", wallpaper_blur, 0, 100),
];

impl LockSettings {
    pub fn unset() -> Self {
        Self {
            layout: "classic".into(),
            media_layout: "depth".into(),
            depth: true,
            // Off by default: the drift repaints the whole screen ten times a second.
            motion_art: false,
            clock_style: "line".into(),
            wallpaper: String::new(),
            show_lyrics_locked: true,
            show_queue_locked: true,
            show_controls_locked: true,
            clock_weight: "auto".into(),
            time_format: "24".into(),
            show_date: true,
            show_greeting: false,
            show_widgets: true,
            wallpaper_blur: 0,
        }
    }

    pub fn path() -> Option<PathBuf> {
        crate::config_file(LOCK_CONF_ENV, "lock.conf")
    }

    pub fn parse(text: &str, last_good: Option<&Self>) -> (Self, Vec<Problem>) {
        conf::read(&conf::ConfText::parse(text), LOCK_KEYS, &Self::unset(), last_good, None)
    }

    pub fn load(path: &Path, last_good: Option<&Self>) -> io::Result<(Self, Vec<Problem>)> {
        conf::load(path, LOCK_KEYS, &Self::unset(), last_good, None)
    }

    pub fn store(&self, path: &Path) -> io::Result<Vec<Problem>> {
        conf::store(path, LOCK_KEYS, &Self::unset(), None, self)
    }
}

impl Default for LockSettings {
    fn default() -> Self {
        Self::unset()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn island_round_trip_and_bad_lines() {
        let (s, problems) = IslandSettings::parse(
            "IdleShape = dot\nMaterial = glass\nDashboard = weather, media\nPomodoro.Focus = 30\nOpenOn = sideways\nAI.Refresh = 0\n",
            None,
        );
        assert_eq!(s.idle_shape, "dot");
        assert_eq!(s.material, "glass");
        assert_eq!(s.dashboard, vec!["weather", "media"]);
        assert_eq!(s.pomodoro_focus, 30);
        assert_eq!(s.open_on, "click");
        assert_eq!(s.ai_refresh, 5);
        assert_eq!(problems.len(), 2);
    }

    #[test]
    fn widgets_keep_catalogue_order_and_leave_the_dashboard() {
        let mut s = IslandSettings::unset();
        s.set_widget("calendar", false);
        assert!(!s.catalog.iter().any(|w| w == "calendar"));
        assert_eq!(s.dashboard, vec!["media", "weather"]);
        s.set_widget("calendar", true);
        assert_eq!(s.catalog, WIDGETS.iter().map(|w| w.to_string()).collect::<Vec<_>>());
        s.set_provider("gemini", false);
        s.set_provider("gemini", true);
        assert_eq!(s.ai_providers, AI_PROVIDERS.iter().map(|p| p.to_string()).collect::<Vec<_>>());
    }

    #[test]
    fn lock_store_writes_changed_keys() {
        let dir = std::env::temp_dir().join(format!("notch-conf-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("lock.conf");
        let mut s = LockSettings::unset();
        s.media_layout = "lyrics".into();
        s.show_queue_locked = false;
        s.store(&path).unwrap();
        let text = std::fs::read_to_string(&path).unwrap();
        assert!(text.contains("MediaLayout = lyrics") || text.contains("MediaLayout=lyrics"), "{text}");
        assert!(text.contains("ShowQueueLocked"), "{text}");
        let (back, problems) = LockSettings::load(&path, None).unwrap();
        assert!(problems.is_empty());
        assert_eq!(back, s);
        std::fs::remove_dir_all(&dir).ok();
    }
}
