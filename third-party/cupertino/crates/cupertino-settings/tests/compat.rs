//! nexiloop Mac Apps / Windows Apps / Default Apps panes.
use cupertino_settings::compat::*;
use cupertino_settings::pane::PaneId;
use std::ffi::OsStr;
use std::fs;
use std::path::{Path, PathBuf};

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

#[test]
fn terminal_config_ignores_relative_and_empty_overrides() {
    let home = Some(OsStr::new("/home/fixture"));
    assert_eq!(
        terminal_config_dir(Some(OsStr::new("/config/fixture")), home).as_deref(),
        Some(Path::new("/config/fixture")),
    );
    for xdg in ["", "relative", "./relative"] {
        assert_eq!(
            terminal_config_dir(Some(OsStr::new(xdg)), home).as_deref(),
            Some(Path::new("/home/fixture/.config")),
        );
    }
    assert_eq!(terminal_config_dir(None, None), None);
}

#[test]
fn terminal_reader_skips_invalid_or_unavailable_entries_before_falling_back() {
    let list = "# nexiloop-terminal.desktop\n-nexiloop-terminal.desktop\nfoo.desktop\n+nexiloop-terminal:some-action\ncutefish-terminal.desktop\n";
    let legacy = "terminal=nexiloop-terminal\n";
    assert_eq!(choose_terminal(list, legacy, |_, canonical| canonical), Some(0));
    assert_eq!(
        choose_terminal(list, legacy, |id, _| id == "cutefish-terminal.desktop"),
        Some(1),
    );
    assert_eq!(
        choose_terminal("unavailable.desktop", "terminal=cutefish-terminal\n", |_, _| true),
        Some(1),
    );
    assert_eq!(choose_terminal("", "", |_, _| true), Some(0));
    assert_eq!(choose_terminal(list, legacy, |_, _| false), None);
}

fn terminal_test_directory(name: &str) -> PathBuf {
    let dir = std::env::temp_dir().join(format!("cupertino-terminal-{name}-{}", std::process::id()));
    fs::create_dir(&dir).unwrap();
    dir
}

#[test]
fn terminal_writer_preserves_unrelated_entries_and_reuses_existing_lock_protocol() {
    let dir = terminal_test_directory("write");
    let list = dir.join("xdg-terminals.list");
    let legacy = dir.join("default-apps.conf");
    let lock = dir.join("xdg-terminals.list.lock");
    let original = b"# Keep me\r\n\n+unknown.desktop:monitor\r\n -cutefish-terminal.desktop\n+nexiloop-terminal:gnome\n+nexiloop-terminal.desktop:agent\n\xfflast";
    fs::write(&list, original).unwrap();
    fs::write(&legacy, "browser=unchanged\nterminal=cutefish-terminal.desktop\n").unwrap();
    fs::write(&lock, format!("{}\ncutefish-settings\nfixture\n", std::process::id())).unwrap();
    assert_eq!(
        write_terminal_preference(&list, 0).unwrap_err().kind(),
        std::io::ErrorKind::AlreadyExists,
    );
    assert_eq!(fs::read(&list).unwrap(), original);
    fs::write(&lock, format!("{}\ncutefish-settings\nfixture\n", libc::pid_t::MAX)).unwrap();
    write_terminal_preference(&list, 0).unwrap();
    assert!(!lock.exists());
    let expected = b"nexiloop-terminal.desktop\n# Keep me\r\n\n+unknown.desktop:monitor\r\n -cutefish-terminal.desktop\n\xfflast";
    assert_eq!(fs::read(&list).unwrap(), expected);
    write_terminal_preference(&list, 0).unwrap();
    assert_eq!(fs::read(&list).unwrap(), expected);
    assert_eq!(
        fs::read_to_string(&legacy).unwrap(),
        "browser=unchanged\nterminal=cutefish-terminal.desktop\n",
    );
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn terminal_writer_refuses_to_replace_an_oversized_file() {
    let dir = terminal_test_directory("oversized");
    let list = dir.join("xdg-terminals.list");
    for len in [64 * 1024, 64 * 1024 + 1] {
        let original = vec![b'a'; len];
        fs::write(&list, &original).unwrap();
        assert_eq!(
            write_terminal_preference(&list, 1).unwrap_err().kind(),
            std::io::ErrorKind::InvalidData,
        );
        assert_eq!(fs::read(&list).unwrap(), original);
        assert!(!dir.join("xdg-terminals.list.lock").exists());
    }
    fs::remove_dir_all(dir).unwrap();
}
