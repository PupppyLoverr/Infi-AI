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

pub const IDLE_SHAPES: &[&str] = &["auto", "squircle", "dot", "hardware", "hidden"];
/// The notch's look: `material` follows Material alone (as before presets).
pub const THEMES: &[&str] = &["material", "midnight", "graphite", "light", "accent", "glass", "auto"];
pub const ACCENTS: &[&str] = &["blue", "purple", "pink", "red", "orange", "yellow", "green", "teal", "graphite", "wallpaper"];
pub const ROUNDNESS: &[&str] = &["square", "soft", "round", "full"];
pub const SIZES: &[&str] = &["compact", "regular", "large"];
pub const SPEEDS: &[&str] = &["slow", "normal", "fast", "off"];
pub const TAB_LABELS: &[&str] = &["hover", "always", "never"];
pub const MATERIALS: &[&str] = &["black", "glass", "acrylic"];
pub const GLASS_TONES: &[&str] = &["auto", "light", "dark"];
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
    "capture", "remover", "battery", "network", "downloads", "timers", "worldclock", "reminders", "calc", "camera",
    "translate", "upnext", "agents",
];
/// A home row is four units wide: a small widget takes one, a medium (`id:m`) two.
pub const DASHBOARD_UNITS: u32 = 4;
pub const AI_PROVIDERS: &[&str] = &["claude", "codex", "cursor", "gemini", "grok"];
pub const LOCK_LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance"];
/// Full Art is `depth` in the file (the plan's name).
pub const MEDIA_LAYOUTS: &[&str] = &["depth", "lyrics", "playing-next", "off"];
pub const CLOCK_STYLES: &[&str] = &["line", "large"];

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
    pub open_on: String,
    pub expand_on_drag: bool,
    pub hide_in_fullscreen: bool,
    pub sounds: bool,
    pub hud: bool,
    pub theme: String,
    pub accent: String,
    pub roundness: String,
    pub size: String,
    pub animation_speed: String,
    pub show_tabs: bool,
    pub tab_labels: String,
    /// The home row's widgets, in order: `id` (small) or `id:m` (medium), four units at most.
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
    /// World Clock's zones (IANA names), in order.
    pub world_clocks: Vec<String>,
    /// Mirror shows the camera flipped, as a mirror does.
    pub mirror_flip: bool,
}

const ISLAND_KEYS: &[Key<IslandSettings>] = &[
    switch_key!("Enabled", enabled),
    choice_key!("IdleShape", idle_shape, IDLE_SHAPES),
    choice_key!("Material", material, MATERIALS),
    choice_key!("GlassTone", glass_tone, GLASS_TONES),
    choice_key!("OpenOn", open_on, OPEN_ON),
    switch_key!("ExpandOnDrag", expand_on_drag),
    switch_key!("HideInFullscreen", hide_in_fullscreen),
    switch_key!("Sounds", sounds),
    switch_key!("HUD", hud),
    choice_key!("Theme", theme, THEMES),
    choice_key!("Accent", accent, ACCENTS),
    choice_key!("Roundness", roundness, ROUNDNESS),
    choice_key!("Size", size, SIZES),
    choice_key!("AnimationSpeed", animation_speed, SPEEDS),
    switch_key!("ShowTabs", show_tabs),
    choice_key!("TabLabels", tab_labels, TAB_LABELS),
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
    list_key!("WorldClocks", world_clocks),
    switch_key!("MirrorFlip", mirror_flip),
];

impl IslandSettings {
    /// What the notch does with no file (the notch's own defaults).
    pub fn unset() -> Self {
        Self {
            enabled: true,
            idle_shape: "auto".into(),
            material: "black".into(),
            glass_tone: "auto".into(),
            open_on: "click".into(),
            expand_on_drag: true,
            hide_in_fullscreen: false,
            sounds: true,
            hud: true,
            theme: "material".into(),
            accent: "blue".into(),
            roundness: "round".into(),
            size: "regular".into(),
            animation_speed: "normal".into(),
            show_tabs: true,
            tab_labels: "hover".into(),
            dashboard: ["media:m", "calendar", "weather"].map(String::from).to_vec(),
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
            world_clocks: ["Europe/London", "America/New_York", "Asia/Tokyo"].map(String::from).to_vec(),
            mirror_flip: true,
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
            self.dashboard.retain(|w| dashboard_id(w) != id);
        }
    }

    /// The units the home row uses (small 1, medium 2).
    pub fn dashboard_units(&self) -> u32 {
        self.dashboard.iter().map(|w| if dashboard_medium(w) { 2 } else { 1 }).sum()
    }

    /// Adds a small widget at the end of the home row; false when it is there or the row is full.
    pub fn dashboard_add(&mut self, id: &str) -> bool {
        if self.dashboard.iter().any(|w| dashboard_id(w) == id) || self.dashboard_units() + 1 > DASHBOARD_UNITS {
            return false;
        }
        self.dashboard.push(id.to_string());
        true
    }

    /// Makes a home row widget medium or small; false when it would not fit.
    pub fn dashboard_resize(&mut self, id: &str, medium: bool) -> bool {
        let Some(i) = self.dashboard.iter().position(|w| dashboard_id(w) == id) else { return false };
        let was = dashboard_medium(&self.dashboard[i]);
        if was == medium {
            return true;
        }
        if medium && self.dashboard_units() + 1 > DASHBOARD_UNITS {
            return false;
        }
        self.dashboard[i] = if medium { format!("{id}:m") } else { id.to_string() };
        true
    }

    /// Moves a home row widget one place left (-1) or right (1).
    pub fn dashboard_move(&mut self, id: &str, by: i32) -> bool {
        let Some(i) = self.dashboard.iter().position(|w| dashboard_id(w) == id) else { return false };
        let j = i as i32 + by;
        if j < 0 || j as usize >= self.dashboard.len() {
            return false;
        }
        self.dashboard.swap(i, j as usize);
        true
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

/// The widget of a home row entry (`calendar`, `media:m`).
pub fn dashboard_id(entry: &str) -> &str {
    entry.split(':').next().unwrap_or("").trim()
}

pub fn dashboard_medium(entry: &str) -> bool {
    entry.split(':').nth(1).is_some_and(|s| s.trim() == "m")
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
        assert_eq!(s.dashboard, vec!["media:m", "weather"]);
        s.set_widget("calendar", true);
        assert_eq!(s.catalog, WIDGETS.iter().map(|w| w.to_string()).collect::<Vec<_>>());
        s.set_provider("gemini", false);
        s.set_provider("gemini", true);
        assert_eq!(s.ai_providers, AI_PROVIDERS.iter().map(|p| p.to_string()).collect::<Vec<_>>());
    }

    #[test]
    fn theme_keys_and_home_row_units() {
        let (s, problems) = IslandSettings::parse(
            "Theme = light\nAccent = teal\nRoundness = full\nSize = large\nAnimationSpeed = off\nShowTabs = off\nTabLabels = always\nIdleShape = hidden\nWorldClocks = Asia/Tokyo, Europe/Paris\nTheme2 = x\nSize = huge\n",
            None,
        );
        assert_eq!((s.theme.as_str(), s.accent.as_str(), s.roundness.as_str()), ("light", "teal", "full"));
        assert_eq!(s.size, "regular", "a bad value keeps the default");
        assert_eq!((s.animation_speed.as_str(), s.show_tabs, s.tab_labels.as_str()), ("off", false, "always"));
        assert_eq!(s.idle_shape, "hidden");
        assert_eq!(s.world_clocks, vec!["Asia/Tokyo", "Europe/Paris"]);
        assert!(!problems.is_empty());

        let mut d = IslandSettings::unset();
        assert_eq!(d.dashboard_units(), 4);
        assert!(!d.dashboard_add("battery"), "the row is full");
        assert!(d.dashboard_resize("media", false));
        assert!(d.dashboard_add("battery"));
        assert_eq!(d.dashboard, vec!["media", "calendar", "weather", "battery"]);
        assert!(!d.dashboard_resize("calendar", true));
        assert!(d.dashboard_move("battery", -1));
        assert_eq!(d.dashboard[2], "battery");
        d.set_widget("battery", false);
        assert_eq!(d.dashboard_units(), 3);
        assert_eq!(dashboard_id("media:m"), "media");
        assert!(dashboard_medium("media:m") && !dashboard_medium("media"));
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
