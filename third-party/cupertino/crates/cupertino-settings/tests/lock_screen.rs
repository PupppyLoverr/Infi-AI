use cupertino_settings::{
    controls::Value,
    pane_lock_screen::{LockControl, change, sections},
    settings::{File, Paths, Settings},
};

#[test]
fn layout_and_clock_options_round_trip_in_lock_conf() {
    let dir = std::env::temp_dir().join(format!("cupertino-lock-screen-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let file = dir.join("lock.conf");
    std::fs::write(&file, "MediaLayout = off\n").unwrap();
    let paths = Paths { lock: Some(file), ..Default::default() };
    let mut settings = Settings::load(&paths, 1080.).unwrap();
    for (index, layout) in ["big", "banner", "corner", "card"].into_iter().enumerate() {
        change(LockControl::Layout, Value::Index(index + 4), &mut settings);
        settings.store(&paths, File::Lock).unwrap();
        assert_eq!(Settings::load(&paths, 1080.).unwrap().lock.layout, layout);
    }
    for (control, value) in [
        (LockControl::Weight, Value::Index(3)),
        (LockControl::Format, Value::Index(1)),
        (LockControl::Date, Value::Bool(false)),
        (LockControl::Greeting, Value::Bool(true)),
        (LockControl::Widgets, Value::Bool(true)),
    ] {
        change(control, value, &mut settings);
    }
    settings.store(&paths, File::Lock).unwrap();
    let restored = Settings::load(&paths, 1080.).unwrap();
    assert_eq!(restored.lock.media_layout, "off");
    assert_eq!(restored.lock_clock, settings.lock_clock);
    assert_eq!(sections(&restored)[1].rows.len(), 5);
    std::fs::remove_dir_all(dir).unwrap();
}
