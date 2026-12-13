//! nexiloop Mac Apps / Windows Apps / Default Apps panes.
use cupertino_settings::compat::*;
use cupertino_settings::pane::PaneId;

#[test]
fn the_three_nexiloop_panes_have_keys() {
    for (id, key) in [(PaneId::MacApps, "mac-apps"), (PaneId::WindowsApps, "windows-apps"), (PaneId::DefaultApps, "default-apps")] {
        assert_eq!(id.key(), key);
        assert_eq!(PaneId::from_key(key), Some(id));
    }
}

#[test]
fn registry_rows_read_the_three_outcomes() {
    let text = r#"[{"id":"a","name":"Hex Fiend","path":"/x","outcome":{"outcome":"runs","backend":"reef"}},
        {"id":"b","name":"Slack","path":"/y","outcome":{"outcome":"linux-build","name":"Slack","how":"flatpak"}},
        {"id":"c","name":"Final Cut","path":"/z","outcome":{"outcome":"unsupported","reason":"needs Metal","report":"u"}}]"#;
    let rows = parse_registry(text);
    assert_eq!(rows[0].status, "Ready to open");
    assert_eq!(rows[1].status, "Linux build: Slack");
    assert_eq!(rows[2].status, "Can’t run: needs Metal");
    assert!(parse_registry("not json").is_empty());
}

#[test]
fn conf_values_are_set_and_read() {
    let t = with_conf_value("# nexiloop\nbrowser=x\n", "terminal", "cutefish-terminal.desktop");
    assert_eq!(conf_value(&t, "terminal").as_deref(), Some("cutefish-terminal.desktop"));
    assert_eq!(conf_value(&t, "browser").as_deref(), Some("x"));
    let t2 = with_conf_value(&t, "terminal", "nexiloop-terminal.desktop");
    assert_eq!(t2.matches("terminal=").count(), 1);
}
