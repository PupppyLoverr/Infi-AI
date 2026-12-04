//! The Appearance pane's rows that nexiloop adds.
use cupertino_settings::controls::{Control, Value};
use cupertino_settings::live::Live;
use cupertino_settings::pane_extras::appearance_sections;
use cupertino_settings::panes::{change, ControlId, Effect};
use cupertino_settings::settings::{File, Paths, Settings};

#[test]
fn rounded_screen_corners_are_an_appearance_switch_stored_in_dock_conf() {
    let mut s = Settings::load(&Paths::default(), 1080.0).unwrap();
    let row = appearance_sections(&s, false)
        .into_iter()
        .flat_map(|sec| sec.rows)
        .find(|r| r.id == ControlId::ScreenCorners)
        .expect("the switch is on the Appearance pane");
    assert!(matches!(row.control, Control::Switch { on: false }), "off by default");
    let effects = change(ControlId::ScreenCorners, Value::Bool(true), &mut s, &Live::default());
    assert_eq!(effects, vec![Effect::Store(File::Dock)]);
    assert_eq!(s.dock.screen_corners, Some(true));
}
