use nexiloop_settingsd::{read_ini, sync_all_panes, BridgePaths, ALL_PANES};
use std::fs;
use std::path::PathBuf;
use std::time::{SystemTime, UNIX_EPOCH};

fn temp_root(tag: &str) -> PathBuf {
    let nanos = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap()
        .as_nanos();
    let dir = std::env::temp_dir().join(format!("nexiloop-settingsd-{tag}-{nanos}"));
    fs::create_dir_all(dir.join("cupertino")).unwrap();
    dir
}

#[test]
fn all_19_settings_panes_sync_to_cutefish_config() {
    let root = temp_root("all19");
    let paths = BridgePaths::new(&root);

    let fixtures: &[(&str, &str)] = &[
        ("appearance.conf", "theme = dark\naccent = green\nmaterial = glass\nglass = 55\nfont = Inter\nfont_size = 10\nicon_theme = nexiloop\n"),
        ("dock.conf", "position = bottom\nautohide = false\nmagnification = true\nicon_size = 52\nstage_manager = true\nlayout_style = macos\n"),
        ("control-center.conf", "material = acrylic\nnotch_material = glass\nagents_enabled = true\n"),
        ("menubar.conf", "style = compact\nclock_24h = true\nshow_date = true\nshow_seconds = false\n"),
        ("wallpaper.conf", "path = /usr/share/backgrounds/nexiloop/macos27-golden-gate-4k.jpg\n"),
        ("displays.conf", "scale = 2.0\nnight_shift = true\n"),
        ("wifi.conf", "enabled = true\n"),
        ("bluetooth.conf", "powered = true\n"),
        ("sound.conf", "volume = 72\n"),
        ("battery.conf", "profile = balanced\n"),
        ("accessibility.conf", "reduce_transparency = false\nreduce_motion = true\nincrease_contrast = true\n"),
        ("lock-screen.conf", "layout = editorial\nidle_timeout_sec = 300\n"),
        ("notifications.conf", "banners = true\n"),
        ("focus.conf", "mode = work\n"),
        ("keyboard.conf", "shortcut_convention = macos\n"),
        ("general.conf", "greeting_rotate = true\n"),
        ("mac-apps.conf", "backend = darling\n"),
        ("windows-apps.conf", "proton_enabled = true\n"),
        ("default-apps.conf", "terminal = solyra-term\nbrowser = nexiloop-ask\nfiles = cutefish-filemanager\n"),
    ];

    for (name, body) in fixtures {
        fs::write(paths.cupertino_file(name), body).unwrap();
    }

    let rep = sync_all_panes(&paths).unwrap();
    assert!(rep.updated_shell_conf);
    assert!(rep.updated_services_conf);
    assert!(rep.updated_look_json);
    assert!(rep.updated_default_apps);
    for pane in ALL_PANES {
        assert!(
            rep.panes_synced.iter().any(|p| p == pane),
            "pane `{pane}` was not synced"
        );
    }

    let shell = read_ini(&paths.cutefish_shell_conf());
    assert_eq!(shell["Material"]["Mode"], "glass");
    assert_eq!(shell["Dock"]["Magnification"], "true");
    assert_eq!(shell["WindowManager"]["StageManager"], "true");
    assert_eq!(shell["ControlCenter"]["Material"], "acrylic");
    assert_eq!(shell["MenuBar"]["Style"], "compact");
    assert_eq!(shell["LockScreen"]["Layout"], "editorial");
    assert_eq!(shell["Accessibility"]["IncreaseContrast"], "true");

    let services = read_ini(&paths.cutefish_services_conf());
    assert_eq!(services["Appearance"]["DarkMode"], "true");
    assert_eq!(services["Appearance"]["AccentColor"], "2");
    assert_eq!(services["Appearance"]["Font"], "Inter");
    assert_eq!(services["DefaultApps"]["Terminal"], "solyra-term");
    assert_eq!(services["MacApps"]["backend"], "darling");
    assert_eq!(services["WindowsApps"]["proton_enabled"], "true");

    let look: serde_json::Value =
        serde_json::from_str(&fs::read_to_string(paths.nexiloop_look_json()).unwrap()).unwrap();
    assert_eq!(look["appearanceMode"], "glass");
    assert_eq!(look["barStyle"], "compact");
    assert_eq!(look["lockLayout"], "editorial");
    assert_eq!(look["componentAppearance"]["controlCenter"], "acrylic");

    // Second run with unchanged configs must be a clean no-op
    let rep2 = sync_all_panes(&paths).unwrap();
    assert!(!rep2.updated_shell_conf);
    assert!(!rep2.updated_services_conf);
    assert!(!rep2.updated_look_json);

    let _ = fs::remove_dir_all(&root);
}
