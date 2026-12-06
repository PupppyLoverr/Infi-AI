//! The Notch pane, the lock screen's music rows and the Dock layout picker (nexiloop §4.4).
use cupertino_settings::controls::{Control, Value};
use cupertino_settings::pane_notch::*;
use cupertino_settings::panes::{ControlId, Effect};
use cupertino_settings::settings::{File, Settings};
use cupertino_defaults::notch::{IslandSettings, LockSettings};

fn settings() -> Settings {
    let s = Settings::load(&cupertino_settings::settings::Paths::default(), 1080.0).unwrap();
    assert_eq!(s.island, IslandSettings::unset());
    assert_eq!(s.lock, LockSettings::unset());
    s
}

#[test]
fn every_row_of_the_notch_pane_commits_a_store_of_island_conf() {
    let mut s = settings();
    for section in notch_sections(&s.clone()) {
        for r in section.rows {
            let ControlId::Notch(n) = r.id else { continue };
            // the buttons run a helper; the preview is only shown
            if matches!(n, Notch::OnDemand(_) | Notch::Preview) {
                continue;
            }
            let v = match r.control {
                Control::Switch { on } => Value::Bool(!on),
                _ => Value::Index(1),
            };
            let effects = change(n, v, &mut s);
            // widening a place of a full row of narrow widgets has no room, and a place emptied by an
            // earlier row of this loop has no widget: nothing to store
            if let Notch::DashboardMedium(place) = n {
                if effects.is_empty() {
                    assert!(s.island.dashboard_units() == 4 || place >= s.island.dashboard.len(), "{:?}", s.island.dashboard);
                    continue;
                }
            }
            assert_eq!(effects, vec![Effect::Store(File::Island)], "{n:?}");
        }
    }
}

#[test]
fn the_music_layout_segments_write_the_plan_names() {
    let mut s = settings();
    change(Notch::MediaLayout, Value::Index(1), &mut s);
    assert_eq!(s.lock.media_layout, "lyrics");
    change(Notch::MediaLayout, Value::Index(0), &mut s);
    assert_eq!(s.lock.media_layout, "depth");
    change(Notch::ShowQueue, Value::Bool(false), &mut s);
    assert!(!s.lock.show_queue_locked);
}

#[test]
fn a_dashboard_widget_shows_in_one_place_only() {
    let mut s = settings();
    assert_eq!(s.island.dashboard, ["media:m", "calendar", "weather"]);
    // place 3 gets Now Playing: it leaves place 1 (and takes place 3's size)
    change(Notch::Dashboard(2), Value::Index(1), &mut s);
    assert_eq!(s.island.dashboard, ["calendar", "media"]);
}

#[test]
fn the_home_row_keeps_to_four_units() {
    let mut s = settings();
    // the row is full (a wide Now Playing and two more): a fourth place narrows the wide one
    change(Notch::Dashboard(3), Value::Index(14), &mut s);
    assert_eq!(s.island.dashboard, ["media", "calendar", "weather", "battery"]);
    // wide does not fit now
    assert!(change(Notch::DashboardMedium(1), Value::Bool(true), &mut s).is_empty());
    change(Notch::Dashboard(3), Value::Index(0), &mut s);
    assert_eq!(change(Notch::DashboardMedium(1), Value::Bool(true), &mut s), vec![Effect::Store(File::Island)]);
    assert_eq!(s.island.dashboard, ["media", "calendar:m", "weather"]);
}

#[test]
fn the_theme_rows_write_island_conf_and_the_preview_follows() {
    let mut s = settings();
    // Liquid Glass on a black notch also makes the material glass
    change(Notch::Theme, Value::Index(4), &mut s);
    assert_eq!((s.island.theme.as_str(), s.island.material.as_str()), ("glass", "glass"));
    change(Notch::Theme, Value::Index(2), &mut s);
    change(Notch::Accent, Value::Index(6), &mut s);
    change(Notch::Roundness, Value::Index(3), &mut s);
    change(Notch::IdleShape, Value::Index(3), &mut s);
    assert_eq!(
        (s.island.theme.as_str(), s.island.accent.as_str(), s.island.roundness.as_str(), s.island.idle_shape.as_str()),
        ("light", "green", "full", "hidden")
    );
    let open = notch_mock(&s.island, "light", true, true);
    assert_eq!(open.body, [242, 242, 247, 255]);
    assert_eq!(open.ink, [0, 0, 0]);
    assert_eq!(open.accent, [48, 209, 88]);
    assert!(open.capsule && open.idle == 3 && open.large);
    // the tab names row goes with the tab strip
    let rows = |s: &Settings| notch_sections(s).iter().flat_map(|x| x.rows.clone()).filter(|r| r.id == ControlId::Notch(Notch::TabLabels)).count();
    assert_eq!(rows(&s), 1);
    change(Notch::ShowTabs, Value::Bool(false), &mut s);
    assert_eq!(rows(&s), 0);
}

#[test]
fn the_taskbar_options_show_only_with_the_taskbar() {
    let mut s = settings();
    // the layout picker and the big clock switch
    assert_eq!(dock_layout_section(&s).rows.len(), 2);
    change(Notch::DockLayout, Value::Index(1), &mut s);
    assert_eq!(s.dock.layout.as_deref(), Some("taskbar"));
    assert_eq!(dock_layout_section(&s).rows.len(), 1 + 1 + 3 + 2 + 1);
    change(Notch::TaskbarWidget(1), Value::Bool(false), &mut s);
    assert_eq!(s.dock.taskbar_widgets.as_deref().unwrap(), ["weather", "media"]);
}

#[test]
fn the_weather_place_and_big_clock_are_settings() {
    let mut s = settings();
    assert_eq!(s.island.weather_place, "Melbourne");
    change(Notch::WeatherPlace, Value::Index(1), &mut s);
    assert_eq!(s.island.weather_place, "Sydney");
    change(Notch::BigClock, Value::Bool(true), &mut s);
    assert_eq!(s.dock.big_clock, Some(true));
}

#[test]
fn the_ondemand_buttons_name_the_helper_component() {
    let mut s = settings();
    let e = change(Notch::OnDemand(1), Value::Index(0), &mut s);
    assert!(matches!(e.as_slice(), [Effect::OnDemand { component: "segment", .. }]));
}

#[test]
fn the_weather_section_follows_the_notch_section() {
    let s = settings();
    let headers: Vec<Option<String>> =
        cupertino_settings::pane_notch::notch_sections(&s).into_iter().map(|x| x.header).collect();
    assert_eq!(headers.get(1).cloned().flatten().as_deref(), Some("Weather"), "{headers:?}");
}
