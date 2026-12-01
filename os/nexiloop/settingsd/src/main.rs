//! `nexiloop-settingsd` executable: serves `org.cupertino.Session1` on Linux
//! D-Bus and keeps Cutefish's `shell.conf` / `services.conf` + `look.json` in
//! lockstep with Cupertino Settings. Supports `--sync-once` for deterministic tests.

use nexiloop_settingsd::{sync_all_panes, BridgePaths};
use std::env;
use std::thread;
use std::time::Duration;

fn main() {
    let args: Vec<String> = env::args().collect();
    let paths = BridgePaths::from_env();

    if args.iter().any(|a| a == "--sync-once") {
        match sync_all_panes(&paths) {
            Ok(rep) => {
                println!(
                    "synced panes={} shell={} services={} look={} default_apps={}",
                    rep.panes_synced.join(","),
                    rep.updated_shell_conf,
                    rep.updated_services_conf,
                    rep.updated_look_json,
                    rep.updated_default_apps
                );
            }
            Err(e) => {
                eprintln!("nexiloop-settingsd: sync failed: {e}");
                std::process::exit(1);
            }
        }
        return;
    }

    #[cfg(target_os = "linux")]
    let _dbus_conn = start_dbus_session_interface(paths.clone());

    loop {
        if let Err(e) = sync_all_panes(&paths) {
            eprintln!("nexiloop-settingsd: sync error: {e}");
        }
        thread::sleep(Duration::from_secs(1));
    }
}

#[cfg(target_os = "linux")]
fn start_dbus_session_interface(paths: BridgePaths) -> Option<zbus::blocking::Connection> {
    use nexiloop_settingsd::{atomic_write, read_kv};
    use std::collections::HashMap;
    use zbus::interface;

    struct CupertinoSession {
        paths: BridgePaths,
    }

    #[interface(name = "org.cupertino.Session1")]
    impl CupertinoSession {
        #[zbus(property)]
        fn appearance(&self) -> String {
            let kv = read_kv(&self.paths.cupertino_file("appearance.conf"));
            kv.get("theme")
                .cloned()
                .unwrap_or_else(|| "dark".to_string())
        }

        #[zbus(property)]
        fn accessibility(&self) -> HashMap<String, String> {
            read_kv(&self.paths.cupertino_file("accessibility.conf"))
        }

        fn set_appearance(&self, mode: String) -> zbus::fdo::Result<()> {
            let p = self.paths.cupertino_file("appearance.conf");
            let mut kv = read_kv(&p);
            kv.insert("theme".into(), mode);
            let body: String = kv.into_iter().map(|(k, v)| format!("{k} = {v}\n")).collect();
            atomic_write(&p, body.as_bytes()).map_err(|e| zbus::fdo::Error::Failed(e.to_string()))?;
            let _ = sync_all_panes(&self.paths);
            Ok(())
        }

        fn set_accessibility(&self, key: String, value: String) -> zbus::fdo::Result<()> {
            let p = self.paths.cupertino_file("accessibility.conf");
            let mut kv = read_kv(&p);
            kv.insert(key, value);
            let body: String = kv.into_iter().map(|(k, v)| format!("{k} = {v}\n")).collect();
            atomic_write(&p, body.as_bytes()).map_err(|e| zbus::fdo::Error::Failed(e.to_string()))?;
            let _ = sync_all_panes(&self.paths);
            Ok(())
        }
    }

    zbus::blocking::connection::Builder::session()
        .ok()?
        .name("org.cupertino.Session1")
        .ok()?
        .serve_at("/org/cupertino/Session1", CupertinoSession { paths })
        .ok()?
        .build()
        .ok()
}
