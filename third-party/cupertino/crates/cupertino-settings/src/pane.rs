//! The panes of the minimum set (§3) and what the sidebar and the search know
//! of them: title, symbol, enclosure colour, how their settings reach the system, and the authored search entries.
//!
//! Pane ids are ours (kebab-case; also the `--pane` argument). The symbol and enclosure colour of each row are the
//! reference's mapped to the asset directory's `symbol.* names; the Battery enclosure
//! colour is not known (approximate: green). Section titles and index words are original English text (the
//! reference's `*.searchTerms` are not copied, §5).

/// One pane of the minimum set.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub enum PaneId {
    Account,
    General,
    MenuBar,
    Wifi,
    Bluetooth,
    Network,
    Vpn,
    Battery,
    Accessibility,
    Appearance,
    ControlPanel,
    DesktopDock,
    Displays,
    /// nexiloop: the notch (island) above the screen's top edge.
    Notch,
    Wallpaper,
    Sound,
    Notifications,
    Focus,
    LockScreen,
    Privacy,
    Search,
    Users,
    Keyboard,
    Mouse,
    Trackpad,
    MacApps,
    WindowsApps,
    DefaultApps,
    Intelligence,
}

/// The fill of a row's icon enclosure: a system colour of the design tokens (names).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Enclosure {
    Blue,
    Black,
    Gray,
    Pink,
    Indigo,
    Green,
    Red,
}

/// How a pane's settings reach the running system (§2).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Tier {
    /// A daemon or the server serves a runtime interface: the change applies at once.
    Live,
    /// A file the owning process reads; it applies when the process reloads it.
    File,
}

/// What the sidebar shows of a pane and what the search finds in it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Pane {
    pub id: PaneId,
    pub title: &'static str,
    /// The `symbol.*` template symbol inside the enclosure.
    pub symbol: &'static str,
    pub enclosure: Enclosure,
    pub tier: Tier,
    /// The pane's section titles, each findable by the search.
    pub sections: &'static [&'static str],
    /// Further words the search finds the pane by.
    pub words: &'static [&'static str],
}

const fn pane(
    id: PaneId,
    title: &'static str,
    symbol: &'static str,
    enclosure: Enclosure,
    tier: Tier,
    sections: &'static [&'static str],
    words: &'static [&'static str],
) -> Pane {
    Pane {
        id,
        title,
        symbol,
        enclosure,
        tier,
        sections,
        words,
    }
}

/// Every pane of the minimum set.
pub const PANES: [Pane; 29] = [
    pane(
        PaneId::Account,
        "Account",
        "symbol.privacy.fill",
        Enclosure::Gray,
        Tier::File,
        &["Account", "Login Options"],
        &["user", "name", "picture", "password", "sign in", "login"],
    ),
    pane(
        PaneId::General,
        "General",
        "symbol.computer.fill",
        Enclosure::Gray,
        Tier::File,
        &[
            "About",
            "Software Update",
            "Storage",
            "Date & Time",
            "Language & Region",
            "Login Items",
        ],
        &[
            "computer",
            "version",
            "disk",
            "timezone",
            "language",
            "startup",
            "autostart",
        ],
    ),
    pane(
        PaneId::MenuBar,
        "Menu Bar",
        "symbol.applications.fill",
        Enclosure::Gray,
        Tier::File,
        &[
            "Menu Bar",
            "Clock Options",
            "Recent Items",
            "Menu Bar Icons",
        ],
        &[
            "clock",
            "date",
            "time",
            "seconds",
            "24-hour",
            "background",
            "tray",
            "status icons",
            "recent",
        ],
    ),
    pane(
        PaneId::Wifi,
        "Wi-Fi",
        "symbol.wifi.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Known Networks", "Other Networks"],
        &["wireless", "internet", "join", "password", "hotspot"],
    ),
    pane(
        PaneId::Bluetooth,
        "Bluetooth",
        "symbol.bluetooth.fill",
        Enclosure::Blue,
        Tier::Live,
        &["My Devices", "Nearby Devices"],
        &["pair", "wireless", "headphones", "connect"],
    ),
    pane(
        PaneId::Network,
        "Network",
        "symbol.network.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Devices"],
        &["ethernet", "connection", "address", "interface"],
    ),
    pane(
        PaneId::Vpn,
        "VPN",
        "symbol.network.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Connections"],
        &[
            "virtual private network",
            "tunnel",
            "wireguard",
            "openvpn",
            "connect",
        ],
    ),
    pane(
        PaneId::Battery,
        "Battery",
        "symbol.battery.fill",
        Enclosure::Green,
        Tier::Live,
        &["Battery Level", "System Sleep"],
        &["power", "charge", "energy", "adapter"],
    ),
    pane(
        PaneId::Accessibility,
        "Accessibility",
        "symbol.accessibility.fill",
        Enclosure::Blue,
        Tier::Live,
        &[
            "Display",
            "Login Screen",
            "Screen Reader",
            "Pointer",
            "Keyboard",
        ],
        &[
            "screen reader",
            "read aloud",
            "speech",
            "reduce motion",
            "transparency",
            "contrast",
            "colour filter",
            "cursor",
            "pointer size",
            "shake mouse pointer to locate",
            "sticky keys",
            "slow keys",
            "mouse keys",
        ],
    ),
    pane(
        PaneId::Appearance,
        "Appearance",
        "symbol.appearance.fill",
        Enclosure::Black,
        Tier::Live,
        &["Appearance", "Accent", "Scroll Bars"],
        &[
            "dark",
            "light",
            "auto",
            "mode",
            "theme",
            "accent",
            "colour",
            "highlight",
            "sidebar icon size",
            "scroll bar",
            "click in the scroll bar",
            "schedule",
        ],
    ),
    pane(
        PaneId::ControlPanel,
        "Control Panel",
        "symbol.control-panel.fill",
        Enclosure::Gray,
        Tier::Live,
        &["Show in Menu Bar"],
        &[
            "wi-fi",
            "bluetooth",
            "battery",
            "focus",
            "menu bar",
            "modules",
        ],
    ),
    pane(
        PaneId::DesktopDock,
        "Desktop & Dock",
        "symbol.desktop.fill",
        Enclosure::Black,
        Tier::Live,
        &["Dock", "Windows", "Default Browser", "Hot Corners"],
        &[
            "double-click a window's title bar",
            "minimize into application icon",
            "animate opening applications",
            "indicators",
            "web browser",
            "size",
            "magnification",
            "position",
            "minimize",
            "hide",
            "recent applications",
        ],
    ),
    pane(
        PaneId::Displays,
        "Displays",
        "symbol.sun.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Resolution", "Brightness"],
        &["refresh rate", "rotation", "scale", "monitor"],
    ),
    pane(
        PaneId::Wallpaper,
        "Wallpaper",
        "symbol.photo.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Pictures", "Folders"],
        &[
            "background",
            "desktop",
            "picture",
            "photo",
            "image",
            "add folder",
            "add photo",
        ],
    ),
    pane(
        PaneId::Sound,
        "Sound",
        "symbol.speaker.high.fill",
        Enclosure::Pink,
        Tier::Live,
        &["Output"],
        &["volume", "mute", "speakers", "audio"],
    ),
    pane(
        PaneId::Notifications,
        "Notifications",
        "symbol.bell.fill",
        Enclosure::Red,
        Tier::File,
        &["Lock Screen", "Application Notifications"],
        &[
            "notifications",
            "lock screen",
            "previews",
            "show previews",
            "banners",
            "alerts",
        ],
    ),
    pane(
        PaneId::Focus,
        "Focus",
        "symbol.moon.fill",
        Enclosure::Indigo,
        Tier::Live,
        &["Do Not Disturb"],
        &["notifications", "silence", "quiet"],
    ),
    pane(
        PaneId::LockScreen,
        "Lock Screen",
        "symbol.lock-screen.fill",
        Enclosure::Black,
        Tier::File,
        &["Display Sleep", "Password", "Layout", "While Locked"],
        &[
            "lock", "inactive", "screen off", "music", "lyrics", "full art", "playing next", "depth",
            "clock", "wallpaper",
        ],
    ),
    pane(
        PaneId::Notch,
        "Notch",
        "symbol.control-panel.fill",
        Enclosure::Black,
        Tier::File,
        &["Weather", "Widgets", "Now Playing", "Pomodoro", "Shelf", "AI Usage", "On-Demand Components"],
        &[
            "island", "dynamic island", "notch", "media", "hud", "pomodoro", "shelf", "ai", "claude",
            "codex", "gemini", "grok", "cursor", "remover", "text capture", "ocr", "glass", "weather",
            "location",
        ],
    ),
    pane(
        PaneId::Privacy,
        "Privacy & Security",
        "symbol.privacy.fill",
        Enclosure::Blue,
        Tier::File,
        &["Clipboard Access", "Desktop Control", "Screen Capture"],
        &[
            "clipboard",
            "copy",
            "paste",
            "clipboard manager",
            "clipboard history",
            "data control",
            "automation",
            "remote control",
            "agent",
            "screenshot",
        ],
    ),
    pane(
        PaneId::Search,
        "Search",
        "symbol.document.fill",
        Enclosure::Gray,
        Tier::File,
        &["Results", "Files"],
        &[
            "launcher",
            "find",
            "applications",
            "folders",
            "calculator",
            "web",
            "exclude",
            "top hit",
        ],
    ),
    pane(
        PaneId::Users,
        "Users & Groups",
        "symbol.house.fill",
        Enclosure::Blue,
        Tier::Live,
        &["Users"],
        &[
            "accounts",
            "people",
            "administrator",
            "standard",
            "login",
            "home folder",
        ],
    ),
    pane(
        PaneId::Keyboard,
        "Keyboard",
        "symbol.keyboard.fill",
        Enclosure::Gray,
        Tier::Live,
        &["Key Repeat", "Modifier Keys", "Function Key"],
        &["repeat rate", "delay", "caps lock", "fn", "accents"],
    ),
    pane(
        PaneId::Mouse,
        "Mouse",
        "symbol.mouse.fill",
        Enclosure::Gray,
        Tier::Live,
        &["Tracking", "Scrolling"],
        &[
            "speed",
            "tracking speed",
            "acceleration",
            "pointer acceleration",
            "mouse resolution",
            "dpi",
            "natural scrolling",
            "pointer",
        ],
    ),
    pane(
        PaneId::Trackpad,
        "Trackpad",
        "symbol.trackpad.fill",
        Enclosure::Gray,
        Tier::Live,
        &["Tracking", "Scrolling"],
        &["speed", "tracking speed", "natural scrolling", "touchpad"],
    ),
    pane(
        PaneId::MacApps,
        "Mac Apps",
        "symbol.computer.fill",
        Enclosure::Gray,
        Tier::File,
        &["Compatibility Layer", "Installed Mac Apps"],
        &["mac", "dmg", "app bundle", "reef", "darling", "compatibility"],
    ),
    pane(
        PaneId::WindowsApps,
        "Windows Apps",
        "symbol.desktop.fill",
        Enclosure::Blue,
        Tier::File,
        &["Compatibility Layer", "Installed Windows Apps"],
        &["windows", "exe", "msi", "wine", "proton", "dxvk", "compatibility"],
    ),
    pane(
        PaneId::DefaultApps,
        "Default Apps",
        "symbol.applications.fill",
        Enclosure::Gray,
        Tier::File,
        &["Default Browser", "Terminal", "Documents"],
        &["default", "browser", "terminal", "open with", "handler"],
    ),
    pane(
        PaneId::Intelligence,
        "nL Intelligence",
        "symbol.control-panel.fill",
        Enclosure::Indigo,
        Tier::File,
        &["Model", "Downloads", "Voice", "Memory", "Saved Canvases", "Recent Actions", "Privacy"],
        &[
            "ai", "intelligence", "assistant", "model", "llm", "ollama", "llama", "local", "voice", "memory",
            "canvas", "harness", "agent", "nl",
        ],
    ),
];

impl PaneId {
    /// The pane with this id: every id has one.
    pub fn pane(self) -> &'static Pane {
        PANES
            .iter()
            .find(|p| p.id == self)
            .expect("every pane id is in PANES")
    }

    /// The title the window shows: the Battery row is "Energy Saver" on a machine without a battery
    /// (the row switches by predicate), "Battery" while that is not known.
    pub fn title(self, has_battery: Option<bool>) -> &'static str {
        match (self, has_battery) {
            (PaneId::Battery, Some(false)) => "Energy Saver",
            (pane, _) => pane.pane().title,
        }
    }

    /// The kebab-case id of the `--pane` argument.
    pub fn key(self) -> &'static str {
        match self {
            PaneId::Account => "account",
            PaneId::General => "general",
            PaneId::MenuBar => "menu-bar",
            PaneId::Wifi => "wifi",
            PaneId::Bluetooth => "bluetooth",
            PaneId::Network => "network",
            PaneId::Vpn => "vpn",
            PaneId::Battery => "battery",
            PaneId::Accessibility => "accessibility",
            PaneId::Appearance => "appearance",
            PaneId::ControlPanel => "control-panel",
            PaneId::DesktopDock => "desktop-dock",
            PaneId::Displays => "displays",
            PaneId::Wallpaper => "wallpaper",
            PaneId::Sound => "sound",
            PaneId::Notifications => "notifications",
            PaneId::Focus => "focus",
            PaneId::LockScreen => "lock-screen",
            PaneId::Notch => "notch",
            PaneId::Privacy => "privacy",
            PaneId::Search => "search",
            PaneId::Users => "users",
            PaneId::Keyboard => "keyboard",
            PaneId::Mouse => "mouse",
            PaneId::Trackpad => "trackpad",
            PaneId::MacApps => "mac-apps",
            PaneId::WindowsApps => "windows-apps",
            PaneId::DefaultApps => "default-apps",
            PaneId::Intelligence => "intelligence",
        }
    }

    /// The pane of a `--pane` argument; `None` for an unknown id.
    pub fn from_key(key: &str) -> Option<PaneId> {
        PANES.iter().map(|p| p.id).find(|id| id.key() == key)
    }
}

/// Every `symbol.*` name the sidebar draws, which the process requires of the asset directory at start.
pub fn symbols() -> Vec<&'static str> {
    PANES.iter().map(|p| p.symbol).collect()
}
