use std::{fs, path::PathBuf, process::Command};

struct Scratch(PathBuf);

impl Scratch {
    fn new() -> Self {
        for n in 0..1000 {
            let path =
                std::env::temp_dir().join(format!("nexiloop-opt-in-{}-{n}", std::process::id()));
            match fs::create_dir(&path) {
                Ok(()) => return Self(path),
                Err(err) if err.kind() == std::io::ErrorKind::AlreadyExists => {}
                Err(err) => panic!("create test directory: {err}"),
            }
        }
        panic!("no free test directory");
    }
}

impl Drop for Scratch {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[test]
fn starting_the_daemon_does_not_grant_consent() {
    let off = r#"{"enabled":false,"allow_cli_harnesses":false,"selection":null}"#;
    let on = r#"{"enabled":true,"allow_cli_harnesses":false,"selection":null}"#;
    for (initial, expects_bus) in [
        (None, false),
        (Some(off), false),
        (Some("{invalid"), false),
        (Some(on), true),
    ] {
        let tmp = Scratch::new();
        let config = tmp.0.join("config");
        let path = config.join("nexiloop/intelligence.json");
        let data = tmp.0.join("data");
        if let Some(contents) = initial {
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(&path, contents).unwrap();
        }
        let result = Command::new(env!("CARGO_BIN_EXE_nl-intelligenced"))
            .env("HOME", &tmp.0)
            .env("XDG_CONFIG_HOME", &config)
            .env("XDG_DATA_HOME", &data)
            .env(
                "DBUS_SESSION_BUS_ADDRESS",
                format!("unix:path={}", tmp.0.join("no-bus").display()),
            )
            .output()
            .unwrap();
        if expects_bus {
            assert!(
                !result.status.success(),
                "an opted-in daemon should attempt to connect to the absent bus"
            );
        } else {
            assert!(
                result.status.success(),
                "an unapproved daemon must return before opening D-Bus"
            );
            assert!(
                !data.exists(),
                "an unapproved daemon must not initialize its data store"
            );
        }
        match initial {
            Some(contents) => assert_eq!(fs::read_to_string(&path).unwrap(), contents),
            None => assert!(!path.exists()),
        }
    }
}
