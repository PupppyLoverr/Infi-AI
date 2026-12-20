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
            // On-demand rows act on a service, not on island.conf.
            if matches!(n, Notch::OnDemand(_)) {
                continue;
            }
            let v = match r.control {
                Control::Switch { on } => Value::Bool(!on),
                Control::Slider { .. } => Value::Fraction(0.25),
                _ => Value::Index(1),
            };
            assert_eq!(change(n, v, &mut s), vec![Effect::Store(File::Island)], "{n:?}");
        }
    }
}

#[test]
fn intelligence_settings_are_standalone_and_not_in_the_notch_pane() {
    let s = settings();
    let is_intelligence_control = |id: &ControlId| {
        matches!(
            id,
            ControlId::Notch(
                Notch::IntelligenceEnabled
                    | Notch::IntelligenceLaunchCanvas
                    | Notch::IntelligenceClearMemory
            )
        )
    };
    assert!(!notch_sections(&s)
        .iter()
        .flat_map(|x| &x.rows)
        .any(|r| is_intelligence_control(&r.id)));
    let standalone = standalone_intelligence_sections();
    let rows: Vec<_> = standalone.iter().flat_map(|x| &x.rows).collect();
    assert_eq!(rows.len(), 3);
    assert!(rows.iter().all(|r| is_intelligence_control(&r.id)));
    assert_eq!(
        COMPONENTS.iter().map(|c| c.id).collect::<Vec<_>>(),
        ["ocr", "segment", "pdfshrink"],
    );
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
    assert_eq!(s.island.dashboard, ["media", "calendar", "weather"]);
    // place 3 gets Now Playing: it leaves place 1
    change(Notch::Dashboard(2), Value::Index(1), &mut s);
    assert_eq!(s.island.dashboard, ["calendar", "media"]);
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
fn desktop_widgets_are_switched_on_and_off_in_order() {
    let mut s = settings();
    assert_eq!(desktop_widgets_section(&s).rows.len(), 1 + 10);
    change(Notch::DesktopWidget(3), Value::Bool(true), &mut s);
    change(Notch::DesktopWidget(0), Value::Bool(false), &mut s);
    assert_eq!(s.dock.desktop_widgets.as_deref().unwrap(), ["weather", "system"]);
    change(Notch::DesktopWidgetSize, Value::Index(2), &mut s);
    assert_eq!(s.dock.desktop_widget_size.as_deref(), Some("large"));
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
    let layout = headers.iter().position(|h| h.as_deref() == Some("Layout")).unwrap();
    let weather = headers.iter().position(|h| h.as_deref() == Some("Weather")).unwrap();
    assert!(layout < weather, "{headers:?}");
}

#[test]
fn choosing_frosted_glass_updates_the_preview_and_stores_the_material() {
    let mut s = settings();
    assert_eq!(change(Notch::Material, Value::Index(3), &mut s), vec![Effect::Store(File::Island)]);
    assert_eq!(s.island.material, "frosted");
    let sections = notch_sections(&s);
    assert!(matches!(sections[0].rows[0].control, Control::NotchPreview { material: 3, .. }));
}

#[test]
fn the_glass_intensity_sliders_store_a_percentage_and_survive_a_round_trip() {
    let mut s = settings();
    assert_eq!((s.island.glass_strength, s.island.frost_strength), (60, 60));
    assert_eq!(change(Notch::GlassStrength, Value::Fraction(0.85), &mut s), vec![Effect::Store(File::Island)]);
    assert_eq!(change(Notch::FrostStrength, Value::Fraction(1.7), &mut s), vec![Effect::Store(File::Island)]);
    assert_eq!((s.island.glass_strength, s.island.frost_strength), (85, 100));
    let (read, problems) = cupertino_defaults::notch::IslandSettings::parse("GlassStrength = 85\nFrostStrength = 140\n", None);
    assert_eq!((read.glass_strength, read.frost_strength), (85, 60));
    assert_eq!(problems.len(), 1);
}
