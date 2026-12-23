use cupertino_settings::controls::Value;
use cupertino_settings::live::Live;
use cupertino_settings::pane_extras::desktop_widgets_section;
use cupertino_settings::panes::{change, Effect};
use cupertino_settings::settings::{File, Paths, Settings};

#[test]
fn controls_preserve_card_order_and_store_dock_settings() {
    let mut settings = Settings::load(&Paths::default(), 1080.0).unwrap();
    settings.dock.desktop_widgets = Some(vec!["weather".into(), "calendar".into()]);
    let section = desktop_widgets_section(&settings);
    let photos = section.rows.iter().find(|r| r.label == "Photos").unwrap();
    let live = Live::default();
    assert_eq!(change(photos.id, Value::Bool(true), &mut settings, &live), vec![Effect::Store(File::Dock)]);
    assert_eq!(settings.dock.desktop_widgets.as_ref().unwrap(), &["weather", "calendar", "photos"]);
    assert_eq!(change(section.rows[0].id, Value::Index(2), &mut settings, &live), vec![Effect::Store(File::Dock)]);
    assert_eq!(settings.dock.desktop_widget_size.as_deref(), Some("large"));
}
