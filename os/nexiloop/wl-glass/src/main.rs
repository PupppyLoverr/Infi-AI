use std::process::ExitCode;

fn main() -> ExitCode {
    let arg = std::env::args().nth(1).unwrap_or_default();
    if arg == "self-test" {
        let material = nexiloop_wl_glass::GlassMaterial::default();
        if nexiloop_wl_glass::from_fixed(material.fixed()[7]) < 1.39 {
            eprintln!("rim fixed-point drifted");
            return ExitCode::from(1);
        }
        match nexiloop_wl_glass::probe() {
            Ok(globals) => println!(
                "wayland: blur={} hints={} ({} globals)",
                globals.blur(),
                globals.hints(),
                globals.names.len()
            ),
            Err(error) => println!("wayland: no display ({error})"),
        }
        println!("wl-glass: fixed-point material ok");
        return ExitCode::SUCCESS;
    }
    match nexiloop_wl_glass::probe() {
        Ok(globals) => {
            println!("cutefish_surface_blur_v1: {}", globals.blur());
            println!("cutefish_window_hints_v1: {}", globals.hints());
            for name in globals.names.iter().filter(|name| name.starts_with("cutefish")) {
                println!("{name}");
            }
            ExitCode::SUCCESS
        }
        Err(error) => {
            eprintln!("{error}");
            ExitCode::from(1)
        }
    }
}
