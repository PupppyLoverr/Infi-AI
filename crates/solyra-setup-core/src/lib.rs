//! First-boot setup: what the wizard may ask for, and exactly which commands
//! applying it runs.
//!
//! The wizard (unprivileged) writes a request file; `solyra-setup-apply`
//! (root, started by systemd only while `/var/lib/solyra/setup-done` is
//! absent) validates it again from scratch, so a bad request file cannot do
//! more than a bad wizard could. Nothing here trusts its input.

use serde_json::Value;

pub const REQUEST_PATH: &str = "/var/lib/solyra/setup-request.json";
pub const DONE_PATH: &str = "/var/lib/solyra/setup-done";

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Request {
    pub username: String,
    pub full_name: String,
    pub password: String,
    pub hostname: String,
    /// IANA zone, e.g. "Australia/Melbourne".
    pub timezone: String,
    /// XKB layout, e.g. "us".
    pub keymap: String,
    pub dark: bool,
    /// "normal" | "acrylic" | "glass"
    pub material: String,
    /// Catalogue ids of the AI tools to install after Setup (may be empty).
    pub ai_tools: Vec<String>,
    /// "ask" | "firefox"
    pub browser: String,
    /// Agents may control the desktop; they use the isolated Agent Desktop by default.
    pub agents_control: bool,
    pub agents_isolated: bool,
    /// Accessibility, from Setup's Accessibility page.
    pub reduce_motion: bool,
    pub reduce_transparency: bool,
    pub increase_contrast: bool,
    pub larger_text: bool,
    pub screen_reader: bool,
    /// Focus from 10 pm to 7 am.
    pub focus_schedule: bool,
    /// A folder to copy into the new home (another Linux home, a backup), or "".
    pub migrate_from: String,
}

const RESERVED: &[&str] = &[
    "root", "bin", "daemon", "sys", "adm", "sync", "shutdown", "halt", "mail", "nobody", "greetd",
    "solyra-agent", "systemd-network", "polkitd", "dbus", "sshd",
];

pub fn validate_username(u: &str) -> Result<(), String> {
    let mut chars = u.chars();
    let ok_first = chars.next().is_some_and(|c| c.is_ascii_lowercase());
    if !ok_first || u.len() > 31 || !u.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '_' || c == '-') {
        return Err("Use 1 to 31 lowercase letters, digits, - or _, starting with a letter.".into());
    }
    if RESERVED.contains(&u) || u.starts_with("systemd") {
        return Err(format!("\"{u}\" is reserved for the system."));
    }
    Ok(())
}

pub fn validate_full_name(n: &str) -> Result<(), String> {
    if n.chars().count() > 64 || n.chars().any(|c| c.is_control() || c == ':' || c == ',') {
        return Err("The name may have up to 64 characters and no : or , .".into());
    }
    Ok(())
}

pub fn validate_password(p: &str) -> Result<(), String> {
    let n = p.chars().count();
    if !(8..=128).contains(&n) {
        return Err("The password needs 8 to 128 characters.".into());
    }
    if p.chars().any(char::is_control) {
        return Err("The password cannot contain control characters.".into());
    }
    Ok(())
}

pub fn validate_hostname(h: &str) -> Result<(), String> {
    let ok = !h.is_empty()
        && h.len() <= 63
        && !h.starts_with('-')
        && !h.ends_with('-')
        && h.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '-');
    if ok { Ok(()) } else { Err("Use lowercase letters, digits and - (up to 63), not starting or ending with -.".into()) }
}

pub fn validate_timezone(z: &str) -> Result<(), String> {
    let ok = !z.is_empty()
        && z.len() <= 64
        && !z.contains("..")
        && !z.starts_with('/')
        && z.chars().all(|c| c.is_ascii_alphanumeric() || "/_+-".contains(c));
    if ok { Ok(()) } else { Err(format!("unknown time zone {z:?}")) }
}

pub fn validate_keymap(k: &str) -> Result<(), String> {
    if (2..=16).contains(&k.len()) && k.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '_') {
        Ok(())
    } else {
        Err(format!("unknown keyboard layout {k:?}"))
    }
}

pub fn validate_tool_id(t: &str) -> Result<(), String> {
    if (1..=32).contains(&t.len()) && t.chars().all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == '-') {
        Ok(())
    } else {
        Err(format!("bad tool id {t:?}"))
    }
}

pub fn validate(r: &Request) -> Result<(), String> {
    validate_username(&r.username)?;
    validate_full_name(&r.full_name)?;
    validate_password(&r.password)?;
    validate_hostname(&r.hostname)?;
    validate_timezone(&r.timezone)?;
    validate_keymap(&r.keymap)?;
    if !["normal", "acrylic", "glass"].contains(&r.material.as_str()) {
        return Err(format!("unknown material {:?}", r.material));
    }
    if !["ask", "firefox"].contains(&r.browser.as_str()) {
        return Err(format!("unknown browser {:?}", r.browser));
    }
    if r.ai_tools.len() > 40 {
        return Err("too many AI tools".into());
    }
    for t in &r.ai_tools {
        validate_tool_id(t)?;
    }
    validate_migrate_from(&r.migrate_from)
}

/// Only an absolute folder under /home, /run/media or /mnt, without `..`.
pub fn validate_migrate_from(p: &str) -> Result<(), String> {
    if p.is_empty() {
        return Ok(());
    }
    let ok = (p.starts_with("/home/") || p.starts_with("/run/media/") || p.starts_with("/mnt/"))
        && !p.split('/').any(|c| c == "..")
        && p.len() < 256
        && !p.chars().any(char::is_control);
    if ok { Ok(()) } else { Err(format!("cannot import from {p:?}")) }
}

pub fn parse_request(json: &str) -> Result<Request, String> {
    let v: Value = serde_json::from_str(json).map_err(|e| format!("not valid JSON: {e}"))?;
    let s = |k: &str| v.get(k).and_then(Value::as_str).map(str::to_string).ok_or(format!("missing {k}"));
    let b = |k: &str, d: bool| v.get(k).and_then(Value::as_bool).unwrap_or(d);
    let tools = v
        .get("ai_tools")
        .and_then(Value::as_array)
        .map(|a| a.iter().filter_map(|x| x.as_str().map(str::to_string)).collect())
        .unwrap_or_default();
    let r = Request {
        username: s("username")?,
        full_name: s("full_name").unwrap_or_default(),
        password: s("password")?,
        hostname: s("hostname")?,
        timezone: s("timezone").unwrap_or_else(|_| "Australia/Melbourne".into()),
        keymap: s("keymap").unwrap_or_else(|_| "us".into()),
        dark: b("dark", true),
        material: s("material").unwrap_or_else(|_| "glass".into()),
        ai_tools: tools,
        browser: s("browser").unwrap_or_else(|_| "firefox".into()),
        agents_control: b("agents_control", true),
        agents_isolated: b("agents_isolated", false),
        reduce_motion: b("reduce_motion", false),
        reduce_transparency: b("reduce_transparency", false),
        increase_contrast: b("increase_contrast", false),
        larger_text: b("larger_text", false),
        screen_reader: b("screen_reader", false),
        focus_schedule: b("focus_schedule", false),
        migrate_from: s("migrate_from").unwrap_or_default(),
    };
    validate(&r)?;
    Ok(r)
}

#[derive(Debug, PartialEq, Eq)]
pub struct Cmd {
    pub program: &'static str,
    pub args: Vec<String>,
    /// Sent on stdin, never on the command line (so it is not in `ps`).
    pub stdin: Option<String>,
}

/// The exact commands that apply a validated request, in order.
pub fn plan(r: &Request) -> Vec<Cmd> {
    let home = format!("/home/{}", r.username);
    let owner = format!("{0}:{0}", r.username);
    let look = serde_json::json!({
        "dark": r.dark,
        "appearanceMode": r.material,
        "hidden": { "topBar": ["search"] },
        "reduceMotion": r.reduce_motion,
        "reduceTransparency": r.reduce_transparency,
        "increasedContrast": r.increase_contrast,
        "largerText": r.larger_text,
        "screenReader": r.screen_reader,
        "focusSchedule": if r.focus_schedule { serde_json::json!({ "from": "22:00", "to": "07:00" }) } else { serde_json::Value::Null },
    });
    let policy = serde_json::json!({
        "allowDesktopControl": r.agents_control,
        "defaultDesktop": if r.agents_isolated { "isolated" } else { "shared" },
    });
    let tools = serde_json::json!({ "install": r.ai_tools });
    let browser = if r.browser == "ask" { "ask.desktop" } else { "firefox.desktop" };
    let mime = format!(
        "[Default Applications]\ntext/html={browser}\nx-scheme-handler/http={browser}\nx-scheme-handler/https={browser}\n"
    );
    let file = |path: String, body: String| Cmd {
        program: "install",
        args: vec!["-D".into(), "-m".into(), "644".into(), "-o".into(), r.username.clone(), "-g".into(), r.username.clone(), "/dev/stdin".into(), path],
        stdin: Some(body),
    };
    let greetd = format!(
        "[terminal]\nvt = 1\n\n[default_session]\ncommand = \"agreety --cmd start-hyprland\"\nuser = \"greeter\"\n\n[initial_session]\ncommand = \"start-hyprland\"\nuser = \"{}\"\n",
        r.username
    );
    let mut cmds = vec![
        Cmd {
            program: "useradd",
            args: ["-m", "-s", "/bin/bash", "-G", "wheel,input,video", "-c", r.full_name.as_str(), "--", r.username.as_str()].map(String::from).to_vec(),
            stdin: None,
        },
        Cmd { program: "chpasswd", args: vec![], stdin: Some(format!("{}:{}\n", r.username, r.password)) },
        Cmd { program: "hostnamectl", args: vec!["set-hostname".into(), r.hostname.clone()], stdin: None },
        Cmd { program: "timedatectl", args: vec!["set-timezone".into(), r.timezone.clone()], stdin: None },
        Cmd { program: "localectl", args: vec!["set-x11-keymap".into(), r.keymap.clone()], stdin: None },
        file(format!("{home}/.config/solyra/look.json"), look.to_string() + "\n"),
        file(format!("{home}/.config/solyra/agent-policy.json"), policy.to_string() + "\n"),
        file(format!("{home}/.config/nexiloop/ai-tools.json"), tools.to_string() + "\n"),
        file(format!("{home}/.config/mimeapps.list"), mime),
        Cmd {
            program: "install",
            args: vec!["-D".into(), "-m".into(), "644".into(), "/dev/stdin".into(), "/etc/greetd/config.toml".into()],
            stdin: Some(greetd),
        },
    ];
    if !r.migrate_from.is_empty() {
        // Copy the old home's files in without overwriting what Setup just wrote.
        cmds.push(Cmd { program: "cp", args: vec!["-a".into(), "--update=none".into(), format!("{}/.", r.migrate_from), home.clone()], stdin: None });
    }
    cmds.push(Cmd { program: "chown", args: vec!["-R".into(), owner, home], stdin: None });
    cmds
}

#[cfg(test)]
mod tests {
    use super::*;

    fn good() -> Request {
        Request {
            username: "ada".into(),
            full_name: "Ada Lovelace".into(),
            password: "correct horse".into(),
            hostname: "ada-laptop".into(),
            timezone: "Australia/Melbourne".into(),
            keymap: "us".into(),
            dark: true,
            material: "glass".into(),
            ai_tools: vec!["claude-code".into(), "pi".into()],
            browser: "ask".into(),
            agents_control: true,
            agents_isolated: true,
            reduce_motion: false,
            reduce_transparency: false,
            increase_contrast: false,
            larger_text: false,
            screen_reader: false,
            focus_schedule: true,
            migrate_from: String::new(),
        }
    }

    #[test]
    fn a_good_request_validates() {
        assert!(validate(&good()).is_ok());
    }

    #[test]
    fn usernames() {
        for ok in ["a", "ada", "a_b-c9"] {
            assert!(validate_username(ok).is_ok(), "{ok}");
        }
        for bad in ["", "Ada", "1ada", "-a", "a b", "a;rm", "root", "greetd", "systemd-x", &"a".repeat(32), "añ"] {
            assert!(validate_username(bad).is_err(), "{bad:?}");
        }
    }

    #[test]
    fn passwords_names_and_hostnames() {
        assert!(validate_password("short").is_err());
        assert!(validate_password("has\nnewline1").is_err());
        assert!(validate_password(&"x".repeat(129)).is_err());
        assert!(validate_password("a perfectly fine passphrase").is_ok());
        assert!(validate_full_name("Ada: Countess").is_err());
        assert!(validate_full_name("Ada, Countess").is_err());
        assert!(validate_full_name("").is_ok());
        for bad in ["", "-a", "a-", "A", "a_b", "a.b", &"a".repeat(64)] {
            assert!(validate_hostname(bad).is_err(), "{bad:?}");
        }
        assert!(validate_hostname("solyra-1").is_ok());
    }

    #[test]
    fn the_plan_never_puts_the_password_on_a_command_line() {
        let r = good();
        let p = plan(&r);
        assert_eq!(p[0].program, "useradd");
        assert_eq!(p[0].args.last().unwrap(), "ada");
        assert!(p[0].args.contains(&"--".to_string()), "option parsing is ended before the name");
        for c in &p {
            assert!(c.args.iter().all(|a| !a.contains(&r.password)), "{c:?}");
        }
        assert_eq!(p[1].stdin.as_deref(), Some("ada:correct horse\n"));
    }

    #[test]
    fn parsing_validates_and_rejects_shapes() {
        let j = r#"{"username":"ada","full_name":"Ada","password":"correct horse","hostname":"h1"}"#;
        assert_eq!(parse_request(j).unwrap().username, "ada");
        assert!(parse_request("nope").is_err());
        assert!(parse_request(r#"{"username":"ada"}"#).unwrap_err().contains("password"));
        assert!(parse_request(r#"{"username":"root","password":"correct horse","hostname":"h"}"#).is_err());
    }

    #[test]
    fn new_fields_are_validated() {
        let ok = r#"{"username":"ada","password":"correct horse","hostname":"h1","timezone":"Europe/London","keymap":"gb","material":"acrylic","ai_tools":["pi","omp","fx"],"browser":"ask"}"#;
        let r = parse_request(ok).unwrap();
        assert_eq!((r.timezone.as_str(), r.keymap.as_str(), r.material.as_str()), ("Europe/London", "gb", "acrylic"));
        for bad in [
            r#"{"username":"ada","password":"correct horse","hostname":"h1","timezone":"../../etc/passwd"}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","keymap":"us;rm"}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","material":"chrome"}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","ai_tools":["Bad Tool"]}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","browser":"netscape"}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","migrate_from":"/etc"}"#,
            r#"{"username":"ada","password":"correct horse","hostname":"h1","migrate_from":"/home/x/../../etc"}"#,
        ] {
            assert!(parse_request(bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn plan_writes_the_choices_into_the_new_home() {
        let p = plan(&good());
        let paths: Vec<&String> = p.iter().filter(|c| c.program == "install").map(|c| c.args.last().unwrap()).collect();
        assert!(paths.iter().any(|x| x.as_str() == "/home/ada/.config/solyra/look.json"));
        assert!(paths.iter().any(|x| x.as_str() == "/home/ada/.config/nexiloop/ai-tools.json"));
        assert!(paths.iter().any(|x| x.as_str() == "/etc/greetd/config.toml"));
        let look = p.iter().find(|c| c.args.last().map(String::as_str) == Some("/home/ada/.config/solyra/look.json")).unwrap();
        assert!(look.stdin.as_deref().unwrap().contains("\"appearanceMode\":\"glass\""));
        let tools = p.iter().find(|c| c.args.last().map(String::as_str) == Some("/home/ada/.config/nexiloop/ai-tools.json")).unwrap();
        assert!(tools.stdin.as_deref().unwrap().contains("claude-code"));
    }
}
