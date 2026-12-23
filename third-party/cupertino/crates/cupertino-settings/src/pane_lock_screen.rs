use cupertino_defaults::lock_screen::{LAYOUTS, TIME_FORMATS, WEIGHTS};

use crate::controls::{Control, Value};
use crate::panes::{Backend, ControlId, Effect, Section, row};
use crate::settings::{File, Settings};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LockControl { Layout, Weight, Format, Date, Greeting, Widgets }

pub fn sections(settings: &Settings) -> Vec<Section> {
    use LockControl::*;
    let choice = |name: &str, labels: &[&str], keys: &[&str]| Control::Popup {
        choices: labels.iter().map(|s| s.to_string()).collect(),
        selected: keys.iter().position(|key| *key == name).unwrap_or(0),
    };
    let row = |id, label, control, key| row(ControlId::LockScreen(id), label, control, Backend::Key(File::Lock, key));
    let mut sections = crate::pane_notch::lock_sections(settings);
    sections[0].rows[0] = row(Layout, "With no music", choice(&settings.lock.layout,
        &["Classic", "Depth", "Editorial", "Glance", "Big Clock", "Banner", "Corner", "Glass Card"], LAYOUTS), "Layout");
    let clock = &settings.lock_clock;
    sections.insert(1, Section {
        header: Some("Clock and Widgets".into()),
        rows: vec![
            row(Weight, "Clock weight", choice(&clock.weight, &["Automatic", "Light", "Regular", "Bold"], WEIGHTS), "ClockWeight"),
            row(Format, "Time format", choice(&clock.format, &["24-hour", "12-hour"], TIME_FORMATS), "TimeFormat"),
            row(Date, "Show date", Control::Switch { on: clock.date }, "ShowDate"),
            row(Greeting, "Show greeting", Control::Switch { on: clock.greeting }, "ShowGreeting"),
            row(Widgets, "Show widget line", Control::Switch { on: clock.widgets }, "ShowWidgets"),
        ],
        footer: None,
    });
    sections
}

pub fn change(control: LockControl, value: Value, settings: &mut Settings) -> Vec<Effect> {
    use LockControl::*;
    let clock = &mut settings.lock_clock;
    match (control, value) {
        (Layout | Weight | Format, Value::Index(i)) => {
            let (field, choices) = match control {
                Layout => (&mut settings.lock.layout, LAYOUTS),
                Weight => (&mut clock.weight, WEIGHTS),
                _ => (&mut clock.format, TIME_FORMATS),
            };
            let Some(value) = choices.get(i) else { return Vec::new() };
            *field = (*value).into();
        }
        (Date, Value::Bool(on)) => clock.date = on,
        (Greeting, Value::Bool(on)) => clock.greeting = on,
        (Widgets, Value::Bool(on)) => clock.widgets = on,
        _ => return Vec::new(),
    }
    vec![Effect::Store(File::Lock)]
}
