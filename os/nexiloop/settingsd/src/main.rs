use std::env;
use std::process::ExitCode;

use nexiloop_settingsd::{apply_pane, file_for, pane_keys, Store};

fn main() -> ExitCode {
    let mut args = env::args().skip(1);
    let Some(command) = args.next() else {
        eprintln!("usage: nexiloop-settingsd get Group/Key | set Group/Key value | dump | self-test");
        return ExitCode::from(2);
    };
    match command.as_str() {
        "self-test" => match self_test() {
            Ok(()) => {
                println!("settingsd: {} pane keys round-tripped", pane_keys().len());
                ExitCode::SUCCESS
            }
            Err(error) => {
                eprintln!("settingsd self-test: {error}");
                ExitCode::from(1)
            }
        },
        "dump" => {
            for file in ["services.conf", "shell.conf"] {
                let path = file_for(file);
                println!("# {}", path.display());
                match Store::open(&path) {
                    Ok(store) => print!("{}", store.to_ini()),
                    Err(error) => eprintln!("{error}"),
                }
            }
            ExitCode::SUCCESS
        }
        "get" => {
            let Some(spec) = args.next() else {
                eprintln!("get needs Group/Key");
                return ExitCode::from(2);
            };
            let Some((group, key)) = spec.split_once('/') else {
                eprintln!("key must be Group/Key");
                return ExitCode::from(2);
            };
            let file = file_of(group);
            match Store::open(file_for(file)).and_then(|store| {
                Ok(store.get(group, key).map(str::to_string))
            }) {
                Ok(Some(value)) => {
                    println!("{value}");
                    ExitCode::SUCCESS
                }
                Ok(None) => ExitCode::from(1),
                Err(error) => {
                    eprintln!("{error}");
                    ExitCode::from(1)
                }
            }
        }
        "set" => {
            let Some(spec) = args.next() else {
                eprintln!("set needs Group/Key value");
                return ExitCode::from(2);
            };
            let Some(value) = args.next() else {
                eprintln!("set needs a value");
                return ExitCode::from(2);
            };
            let Some((group, key)) = spec.split_once('/') else {
                eprintln!("key must be Group/Key");
                return ExitCode::from(2);
            };
            match apply_pane(&file_for(file_of(group)), group, key, &value) {
                Ok(()) => ExitCode::SUCCESS,
                Err(error) => {
                    eprintln!("{error}");
                    ExitCode::from(1)
                }
            }
        }
        other => {
            eprintln!("unknown command {other}");
            ExitCode::from(2)
        }
    }
}

fn file_of(group: &str) -> &'static str {
    pane_keys()
        .iter()
        .find(|(candidate, _, _, _)| *candidate == group)
        .map(|(_, _, file, _)| *file)
        .unwrap_or(if group == "Dock" || group == "MenuBar" { "shell.conf" } else { "services.conf" })
}

fn self_test() -> Result<(), String> {
    let dir = std::env::temp_dir().join(format!("nexiloop-settingsd-bin-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    unsafe { std::env::set_var("NEXILOOP_CONFIG_HOME", &dir); }
    for (group, key, _, value) in pane_keys() {
        apply_pane(&file_for(file_of(group)), group, key, value).map_err(|e| e.to_string())?;
        let store = Store::open(file_for(file_of(group))).map_err(|e| e.to_string())?;
        if store.get(group, key) != Some(*value) {
            return Err(format!("{group}/{key} did not persist"));
        }
    }
    let _ = std::fs::remove_dir_all(&dir);
    Ok(())
}
