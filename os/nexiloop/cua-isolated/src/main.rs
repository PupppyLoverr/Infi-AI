// nexiloop-cua-isolated
//
// The handle every harness uses for the isolated computer. It builds a
// private desktop (its own home, runtime directory and temporary files),
// hides the person's files, starts the Cutefish compositor on that
// desktop, and then becomes the MCP server. The tools are the normal
// computer-use tools plus run_command, read_file, write_file, remove_path
// and reset_isolated, which only reach this machine.

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;

const HANDLE: &str = "nexiloop-cua-isolated";
const INSIDE_HOME: &str = "/home/cua";
const INSIDE_RUNTIME: &str = "/run/user/cua";

struct Layout {
    home: PathBuf,
    runtime: PathBuf,
    passwd: PathBuf,
    compositor: PathBuf,
    server: PathBuf,
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    if args.iter().any(|arg| arg == "--help" || arg == "-h") {
        println!(
            "{HANDLE}\n\n\
             Speaks MCP on stdin/stdout. The server runs inside an isolated\n\
             Cutefish desktop that does not mount the person's home.\n\n\
             --self-test   prove the jail hides the person's files\n\
             --print-mcp   print the MCP server record for a harness"
        );
        return;
    }
    if args.iter().any(|arg| arg == "--print-mcp") {
        println!("{}", mcp_record());
        return;
    }
    if args.iter().any(|arg| arg == "--self-test") {
        match self_test() {
            Ok(message) => {
                println!("{message}");
                return;
            }
            Err(error) => {
                eprintln!("{HANDLE}: {error}");
                std::process::exit(1);
            }
        }
    }
    if let Err(error) = exec_isolated() {
        eprintln!("{HANDLE}: {error}");
        std::process::exit(1);
    }
}

fn mcp_record() -> String {
    format!(
        "{{\n  \"mcpServers\": {{\n    \"{HANDLE}\": {{\n      \"command\": \"{HANDLE}\",\n      \"args\": [],\n      \"transport\": \"stdio\"\n    }}\n  }}\n}}"
    )
}

fn state_dir() -> PathBuf {
    env::var_os("NEXILOOP_CUA_STATE")
        .map(PathBuf::from)
        .unwrap_or_else(|| {
            let base = env::var_os("XDG_STATE_HOME")
                .map(PathBuf::from)
                .or_else(|| env::var_os("HOME").map(|home| PathBuf::from(home).join(".local/state")))
                .unwrap_or_else(|| PathBuf::from("/tmp"));
            base.join("nexiloop").join("cua-isolated")
        })
}

fn layout() -> Result<Layout, String> {
    let state = state_dir();
    let home = state.join("home");
    let runtime = state.join("runtime");
    fs::create_dir_all(&home).map_err(|e| format!("cannot create {}: {e}", home.display()))?;
    fs::create_dir_all(&runtime).map_err(|e| format!("cannot create {}: {e}", runtime.display()))?;
    let passwd = state.join("passwd");
    write_passwd(&passwd)?;
    Ok(Layout {
        home,
        runtime,
        passwd,
        compositor: find_compositor()?,
        server: find_server()?,
    })
}

fn write_passwd(path: &Path) -> Result<(), String> {
    let uid = id_number("-u")?;
    let gid = id_number("-g")?;
    let body = format!("cua:x:{uid}:{gid}:nexiloop isolated:/home/cua:/bin/sh\n");
    fs::write(path, body).map_err(|e| format!("cannot write {}: {e}", path.display()))
}

fn id_number(flag: &str) -> Result<String, String> {
    let output = Command::new("id").arg(flag).output().map_err(|e| format!("id: {e}"))?;
    if !output.status.success() {
        return Err("cannot read the user id".into());
    }
    let text = String::from_utf8_lossy(&output.stdout).trim().to_string();
    if text.is_empty() {
        return Err("cannot read the user id".into());
    }
    Ok(text)
}

fn find_compositor() -> Result<PathBuf, String> {
    if let Some(path) = env::var_os("NEXILOOP_COMPOSITOR") {
        return existing(PathBuf::from(path), "NEXILOOP_COMPOSITOR");
    }
    for candidate in ["/usr/local/bin/cutefish-compositor", "/usr/bin/cutefish-compositor"] {
        let path = PathBuf::from(candidate);
        if path.is_file() {
            return Ok(path);
        }
    }
    Err("cutefish-compositor is not installed".into())
}

fn find_server() -> Result<PathBuf, String> {
    if let Some(path) = env::var_os("NEXILOOP_CUA_SERVER") {
        return existing(PathBuf::from(path), "NEXILOOP_CUA_SERVER");
    }
    for candidate in ["/usr/local/bin/cutefish-computer-use", "/usr/bin/cutefish-computer-use"] {
        let path = PathBuf::from(candidate);
        if path.is_file() {
            return Ok(path);
        }
    }
    Err("cutefish-computer-use is not installed. Build os/cutefish/computer-use and set NEXILOOP_CUA_SERVER.".into())
}

fn existing(path: PathBuf, name: &str) -> Result<PathBuf, String> {
    if path.is_file() {
        Ok(path)
    } else {
        Err(format!("{name} is not a program: {}", path.display()))
    }
}

fn bwrap_args(layout: &Layout) -> Vec<String> {
    let mut args = vec![
        "--die-with-parent".into(),
        "--unshare-user".into(),
        "--unshare-pid".into(),
        "--unshare-ipc".into(),
        "--unshare-uts".into(),
        "--clearenv".into(),
        "--setenv".into(),
        "HOME".into(),
        INSIDE_HOME.into(),
        "--setenv".into(),
        "XDG_RUNTIME_DIR".into(),
        INSIDE_RUNTIME.into(),
        "--setenv".into(),
        "XDG_CONFIG_HOME".into(),
        format!("{INSIDE_HOME}/.config"),
        "--setenv".into(),
        "XDG_CACHE_HOME".into(),
        format!("{INSIDE_HOME}/.cache"),
        "--setenv".into(),
        "XDG_DATA_HOME".into(),
        format!("{INSIDE_HOME}/.local/share"),
        "--setenv".into(),
        "WAYLAND_DISPLAY".into(),
        "wayland-cua".into(),
        "--setenv".into(),
        "PATH".into(),
        "/nexiloop-bin:/usr/local/bin:/usr/bin:/bin".into(),
        "--setenv".into(),
        "LANG".into(),
        "C.UTF-8".into(),
        "--setenv".into(),
        "NEXILOOP_CUA_ISOLATED".into(),
        "1".into(),
        "--setenv".into(),
        "NEXILOOP_CUA_ROOT".into(),
        INSIDE_HOME.into(),
        "--setenv".into(),
        "NEXILOOP_CUA_HANDLE".into(),
        HANDLE.into(),
        "--setenv".into(),
        "LIBGL_ALWAYS_SOFTWARE".into(),
        "1".into(),
        "--setenv".into(),
        "GALLIUM_DRIVER".into(),
        "llvmpipe".into(),
    ];
    for (source, target) in [
        ("/usr", "/usr"),
        ("/lib", "/lib"),
        ("/lib64", "/lib64"),
        ("/bin", "/bin"),
        ("/sbin", "/sbin"),
        ("/etc", "/etc"),
        ("/usr/local", "/usr/local"),
    ] {
        if Path::new(source).exists() {
            args.extend([
                "--ro-bind".into(),
                source.into(),
                target.into(),
            ]);
        }
    }
    args.extend([
        "--dir".into(),
        "/nexiloop-bin".into(),
        "--ro-bind".into(),
        layout.compositor.display().to_string(),
        "/nexiloop-bin/cutefish-compositor".into(),
        "--ro-bind".into(),
        layout.server.display().to_string(),
        "/nexiloop-bin/cutefish-computer-use".into(),
        "--ro-bind".into(),
        layout.passwd.display().to_string(),
        "/etc/passwd".into(),
        "--bind".into(),
        layout.home.display().to_string(),
        INSIDE_HOME.into(),
        "--bind".into(),
        layout.runtime.display().to_string(),
        INSIDE_RUNTIME.into(),
        "--tmpfs".into(),
        "/tmp".into(),
        "--dev".into(),
        "/dev".into(),
        "--proc".into(),
        "/proc".into(),
        "--chdir".into(),
        INSIDE_HOME.into(),
    ]);
    args
}

fn start_script() -> String {
    format!(
        "#!/bin/sh\n\
         set -eu\n\
         mkdir -p \"$HOME\" \"$XDG_RUNTIME_DIR\" \"$HOME/.config\" \"$HOME/.cache\"\n\
         chmod 700 \"$XDG_RUNTIME_DIR\"\n\
         if command -v dbus-daemon >/dev/null 2>&1; then\n\
           dbus-daemon --session --address=\"unix:path=$XDG_RUNTIME_DIR/bus\" --fork --nopidfile\n\
           export DBUS_SESSION_BUS_ADDRESS=\"unix:path=$XDG_RUNTIME_DIR/bus\"\n\
         fi\n\
         cutefish-compositor --no-drm --no-xwayland --socket \"$WAYLAND_DISPLAY\" --headless-outputs=1 --computer-control-client /nexiloop-bin/cutefish-computer-use &\n\
         i=0\n\
         while [ ! -S \"$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY\" ]; do\n\
           i=$((i + 1))\n\
           if [ \"$i\" -gt 100 ]; then\n\
             echo '{HANDLE}: the isolated compositor did not open a socket' >&2\n\
             exit 1\n\
           fi\n\
           sleep 0.1\n\
         done\n\
         exec cutefish-computer-use\n"
    )
}

fn exec_isolated() -> Result<(), String> {
    let layout = layout()?;
    let script = layout.home.join(".nexiloop-cua-start");
    fs::write(&script, start_script()).map_err(|e| e.to_string())?;
    let mut args = bwrap_args(&layout);
    args.extend([
        "--ro-bind".into(),
        script.display().to_string(),
        "/nexiloop-cua-start".into(),
        "--".into(),
        "/bin/sh".into(),
        "/nexiloop-cua-start".into(),
    ]);
    use std::os::unix::process::CommandExt;
    let error = Command::new("bwrap").args(&args).exec();
    Err(format!("cannot enter the isolated desktop: {error}"))
}

fn self_test() -> Result<String, String> {
    let layout = layout()?;
    let marker = "cua-isolated-ok";
    let _ = fs::remove_file(layout.home.join(marker));
    let mut args = bwrap_args(&layout);
    args.extend([
        "--".into(),
        "/bin/sh".into(),
        "-c".into(),
        format!(
            "test ! -e /home/ubuntu && test ! -e /workspace && echo {marker} > \"$HOME/{marker}\""
        ),
    ]);
    let status = Command::new("bwrap")
        .args(&args)
        .status()
        .map_err(|e| format!("bubblewrap: {e}"))?;
    if !status.success() {
        return Err(format!("jail check failed ({status})"));
    }
    let written = fs::read_to_string(layout.home.join(marker)).map_err(|e| e.to_string())?;
    if written.trim() != marker {
        return Err("the isolated home did not receive the marker".into());
    }
    let _ = fs::remove_file(layout.home.join(marker));
    Ok(format!(
        "{HANDLE}: jail hides /home/ubuntu and /workspace; isolated home is {}",
        layout.home.display()
    ))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_jail_does_not_bind_the_person_home() {
        let layout = Layout {
            home: PathBuf::from("/tmp/nexiloop-cua-home"),
            runtime: PathBuf::from("/tmp/nexiloop-cua-runtime"),
            passwd: PathBuf::from("/tmp/nexiloop-cua-passwd"),
            compositor: PathBuf::from("/usr/local/bin/cutefish-compositor"),
            server: PathBuf::from("/usr/local/bin/cutefish-computer-use"),
        };
        let args = bwrap_args(&layout);
        let joined = args.join(" ");
        assert!(joined.contains("--unshare-pid"));
        assert!(joined.contains("--clearenv"));
        assert!(joined.contains("NEXILOOP_CUA_ISOLATED"));
        assert!(!joined.contains("--bind /home/ubuntu"));
        assert!(!joined.contains("--bind /workspace"));
        assert!(joined.contains("--bind /tmp/nexiloop-cua-home /home/cua"));
    }

    #[test]
    fn mcp_record_uses_the_handle() {
        let record = mcp_record();
        assert!(record.contains("\"nexiloop-cua-isolated\""));
        assert!(record.contains("\"transport\": \"stdio\""));
    }
}
