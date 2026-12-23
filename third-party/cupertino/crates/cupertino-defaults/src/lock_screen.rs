use std::{io, path::Path};

use crate::conf::{self, Key, Problem, parse_switch, switch_text};
use crate::notch::{CLOCK_STYLES, LockSettings, MEDIA_LAYOUTS};

pub const LAYOUTS: &[&str] = &["classic", "depth", "editorial", "glance", "big", "banner", "corner", "card"];
pub const WEIGHTS: &[&str] = &["auto", "light", "regular", "bold"];
pub const TIME_FORMATS: &[&str] = &["24", "12"];

#[derive(Clone, Debug, PartialEq)]
pub struct ClockOptions {
    pub weight: String,
    pub format: String,
    pub date: bool,
    pub greeting: bool,
    pub widgets: bool,
}

impl Default for ClockOptions {
    fn default() -> Self {
        Self { weight: "auto".into(), format: "24".into(), date: true, greeting: false, widgets: false }
    }
}

type Screen = (LockSettings, ClockOptions);

macro_rules! choice {
    ($name:literal, $part:tt, $field:ident, $options:expr) => {
        Key {
            name: $name,
            read: |s, v| if $options.contains(&v) {
                s.$part.$field = v.into();
                Ok(())
            } else { Err(format!("unexpected value {v:?}")) },
            write: |s| Some(s.$part.$field.clone()),
            keep: |s, g| s.$part.$field = g.$part.$field.clone(),
        }
    };
}

macro_rules! switch {
    ($name:literal, $part:tt, $field:ident) => {
        Key {
            name: $name,
            read: |s, v| parse_switch(v).map(|b| s.$part.$field = b),
            write: |s| Some(switch_text(s.$part.$field)),
            keep: |s, g| s.$part.$field = g.$part.$field,
        }
    };
}

const KEYS: &[Key<Screen>] = &[
    choice!("Layout", 0, layout, LAYOUTS),
    choice!("MediaLayout", 0, media_layout, MEDIA_LAYOUTS),
    choice!("ClockStyle", 0, clock_style, CLOCK_STYLES),
    Key {
        name: "Wallpaper",
        read: |s, v| if v.is_empty() || v.starts_with('/') {
            s.0.wallpaper = v.into();
            Ok(())
        } else { Err(format!("expected an absolute path or nothing, got {v:?}")) },
        write: |s| Some(s.0.wallpaper.clone()),
        keep: |s, g| s.0.wallpaper = g.0.wallpaper.clone(),
    },
    switch!("Depth", 0, depth),
    switch!("MotionArt", 0, motion_art),
    switch!("ShowLyricsLocked", 0, show_lyrics_locked),
    switch!("ShowQueueLocked", 0, show_queue_locked),
    switch!("ShowControlsLocked", 0, show_controls_locked),
    choice!("ClockWeight", 1, weight, WEIGHTS),
    choice!("TimeFormat", 1, format, TIME_FORMATS),
    switch!("ShowDate", 1, date),
    switch!("ShowGreeting", 1, greeting),
    switch!("ShowWidgets", 1, widgets),
];

pub fn load(path: &Path, last_good: Option<&Screen>) -> io::Result<(Screen, Vec<Problem>)> {
    conf::load(path, KEYS, &Screen::default(), last_good, None)
}

pub fn store(path: &Path, screen: &Screen) -> io::Result<Vec<Problem>> {
    conf::store(path, KEYS, &Screen::default(), None, screen)
}
