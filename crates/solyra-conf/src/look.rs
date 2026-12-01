//! The shell's look and behaviour options, as stored in `shell.conf`.
//!
//! Shared by the panel (which obeys them) and Settings (which edits them), so
//! the two always agree on names and defaults. Unknown or malformed values
//! fall back to the default rather than failing.

use crate::get;

macro_rules! choice {
    ($(#[$m:meta])* $name:ident { $($variant:ident = $key:literal / $label:literal),+ $(,)? } default $def:ident) => {
        $(#[$m])*
        #[derive(Clone, Copy, Debug, PartialEq, Eq)]
        pub enum $name { $($variant),+ }
        impl $name {
            pub const ALL: &'static [$name] = &[$($name::$variant),+];
            pub fn as_str(self) -> &'static str { match self { $($name::$variant => $key),+ } }
            pub fn label(self) -> &'static str { match self { $($name::$variant => $label),+ } }
            pub fn parse(raw: &str) -> Option<Self> {
                match raw.trim().to_ascii_lowercase().as_str() { $($key => Some($name::$variant),)+ _ => None }
            }
            pub fn index(self) -> usize { Self::ALL.iter().position(|v| *v == self).unwrap_or(0) }
        }
        impl Default for $name { fn default() -> Self { $name::$def } }
    };
}

choice! {
    /// The top bar.
    BarStyle {
        MenuBar = "menubar" / "Menu bar",
        Compact = "compact" / "Compact",
        Hidden = "hidden" / "Hidden",
    } default MenuBar
}

choice! {
    /// The black shape at the top centre that carries live activity.
    NotchStyle {
        Notch = "notch" / "Notch",
        Island = "island" / "Dynamic Island",
        Off = "off" / "Off",
    } default Island
}

choice! {
    /// Dock layout.
    DockKind {
        Solyra = "solyra" / "Solyra",
        Floating = "macos" / "Floating",
        Taskbar = "windows" / "Taskbar",
        Minimal = "minimal" / "Minimal",
    } default Floating
}

choice! {
    /// Which screen edge the dock sits on.
    DockPosition {
        Bottom = "bottom" / "Bottom",
        Left = "left" / "Left",
        Right = "right" / "Right",
    } default Bottom
}

choice! {
    /// The lock screen's layout (Dashboard = large clock, avatars, media glance;
    /// Media = Droppy fullscreen ambient album art + synced live lyrics).
    LockStyle {
        Solyra = "solyra" / "Solyra",
        Classic = "classic" / "Centred",
        Corner = "corner" / "Clock corner",
        Dashboard = "dashboard" / "Dashboard",
        Media = "media" / "Ambient Media",
    } default Classic
}

choice! {
    /// macOS 27 icon appearance in the Dock and Launcher.
    IconStyle {
        Default = "default" / "Default",
        Dark = "dark" / "Dark",
        Tinted = "tinted" / "Tinted",
        Clear = "clear" / "Clear",
    } default Default
}

choice! {
    /// How the desktop is arranged for humans vs agent-forward work.
    DesktopMode {
        Standard = "standard" / "Standard",
        Agent = "agent" / "Agent workspace",
    } default Standard
}

choice! {
    /// Global rendering appearance mode across Solyra surfaces.
    ///
    /// - **Normal**: crisp, high-contrast surfaces with minimal/no backdrop blur.
    /// - **Acrylic**: controlled translucent tint with backdrop blur and fine grain.
    /// - **Glass**: Cupertino / macOS 27 Liquid Glass with backdrop-aware tinting,
    ///   refraction lensing, and directional specular highlights.
    AppearanceMode {
        Normal = "normal" / "Normal",
        Acrylic = "acrylic" / "Acrylic",
        Glass = "glass" / "Glass",
    } default Glass
}

choice! {
    /// Per-component appearance override: either inherit the global mode or pin
    /// a component to Normal, Acrylic, or Glass independently.
    ComponentAppearance {
        Inherit = "inherit" / "Inherit Global",
        Normal = "normal" / "Normal",
        Acrylic = "acrylic" / "Acrylic",
        Glass = "glass" / "Glass",
    } default Inherit
}

impl AppearanceMode {
    /// Map the 3-mode appearance system to legacy panel `Material`.
    pub fn to_material(self) -> Material {
        match self {
            Self::Normal => Material::Solid,
            Self::Acrylic => Material::Acrylic,
            Self::Glass => Material::Glass,
        }
    }

    pub fn from_material(m: Material) -> Self {
        match m {
            Material::Solid => Self::Normal,
            Material::Acrylic => Self::Acrylic,
            Material::Glass | Material::Clear => Self::Glass,
        }
    }
}

impl ComponentAppearance {
    pub fn resolve(self, global: AppearanceMode) -> AppearanceMode {
        match self {
            Self::Inherit => global,
            Self::Normal => AppearanceMode::Normal,
            Self::Acrylic => AppearanceMode::Acrylic,
            Self::Glass => AppearanceMode::Glass,
        }
    }
}

choice! {
    /// What a shell surface is made of. Solid is an opaque fill; See-through
    /// is a light tint with the desktop sharp behind it; Glass blurs what is
    /// behind it and adds a lit edge; Acrylic blurs, takes its tint from the
    /// wallpaper and adds a fine grain. Blur and grain are drawn by the
    /// compositor (layer rules keyed on the surface's namespace suffix).
    Material {
        Solid = "solid" / "Solid",
        Clear = "clear" / "See-through",
        Glass = "glass" / "Glass",
        Acrylic = "acrylic" / "Acrylic",
    } default Glass
}

/// Everything appearance-related the shell reads from `shell.conf` / `look.json`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Look {
    pub bar: BarStyle,
    pub notch: NotchStyle,
    pub dock: DockKind,
    pub dock_autohide: bool,
    pub dock_magnify: bool,
    pub dock_position: DockPosition,
    /// The notch opens when the pointer rests on it (pearOS), not only on click.
    pub notch_hover: bool,
    /// Spotlight opens inside the notch / Dynamic Island (MacBook Pro style)
    /// instead of as a separate capsule mid-screen.
    pub spotlight_in_notch: bool,
    /// Calendar and weather cards at the top left of the desktop.
    pub desktop_widgets: bool,
    /// The dock, notch, Spotlight and Control Centre come from solyra-web
    /// (Tauri + React); the panel keeps the bar, lock, widgets and services.
    pub web_shell: bool,
    pub show_workspaces: bool,
    pub clock_24h: bool,
    pub show_date: bool,
    pub show_seconds: bool,
    pub reduced_motion: bool,
    pub opaque: bool,
    pub increased_contrast: bool,
    /// 0 disables lensing, 100 is native, 200 is double. Accessibility.
    pub refraction_intensity: u8,
    /// Same scale as refraction, applied to compositor frost.
    pub blur_intensity: u8,
    /// macOS 27 Liquid Glass tint slider: 0 = ultraclear, 35 = balanced, 100 = fully tinted.
    pub glass_tint: u8,
    /// macOS 27 icon appearance (Default, Dark, Tinted, Clear).
    pub icon_style: IconStyle,
    pub lock: LockStyle,
    pub desktop: DesktopMode,
    /// Global appearance mode: Normal, Acrylic, or Glass.
    pub appearance_mode: AppearanceMode,
    /// Per-component appearance overrides (Inherit, Normal, Acrylic, Glass).
    pub top_bar_appearance: ComponentAppearance,
    pub dock_appearance: ComponentAppearance,
    pub control_center_appearance: ComponentAppearance,
    pub finder_appearance: ComponentAppearance,
    pub notch_appearance: ComponentAppearance,
    pub overlays_appearance: ComponentAppearance,
    pub bar_material: Material,
    pub dock_material: Material,
    pub notch_material: Material,
    /// Accent name (`solyra_tokens::Accent::parse` understands it).
    pub accent: String,
}

impl Default for Look {
    fn default() -> Self {
        Self {
            bar: BarStyle::default(),
            notch: NotchStyle::default(),
            dock: DockKind::default(),
            dock_autohide: false,
            dock_magnify: true,
            dock_position: DockPosition::Bottom,
            notch_hover: true,
            spotlight_in_notch: true,
            desktop_widgets: true,
            web_shell: false,
            show_workspaces: false,
            clock_24h: true,
            show_date: true,
            show_seconds: false,
            reduced_motion: false,
            opaque: false,
            increased_contrast: false,
            refraction_intensity: 100,
            blur_intensity: 100,
            glass_tint: 35,
            icon_style: IconStyle::default(),
            lock: LockStyle::default(),
            desktop: DesktopMode::default(),
            appearance_mode: AppearanceMode::Glass,
            top_bar_appearance: ComponentAppearance::Inherit,
            dock_appearance: ComponentAppearance::Inherit,
            control_center_appearance: ComponentAppearance::Inherit,
            finder_appearance: ComponentAppearance::Inherit,
            notch_appearance: ComponentAppearance::Inherit,
            overlays_appearance: ComponentAppearance::Inherit,
            bar_material: Material::Glass,
            dock_material: Material::Glass,
            notch_material: Material::Solid,
            accent: "blue".into(),
        }
    }
}

fn flag(text: &str, key: &str, default: bool) -> bool {
    match get(text, key).map(|v| v.to_ascii_lowercase()) {
        Some(v) if matches!(v.as_str(), "1" | "true" | "yes" | "on") => true,
        Some(v) if matches!(v.as_str(), "0" | "false" | "no" | "off") => false,
        _ => default,
    }
}

impl Look {
    pub fn from_conf(text: &str) -> Self {
        let d = Look::default();
        Self {
            bar: get(text, "bar_style")
                .and_then(BarStyle::parse)
                .unwrap_or(d.bar),
            notch: get(text, "notch_style")
                .and_then(NotchStyle::parse)
                .unwrap_or(d.notch),
            dock: get(text, "dock_style")
                .and_then(|v| match v {
                    "hybrid" => Some(DockKind::Solyra),
                    "mac" => Some(DockKind::Floating),
                    "win" | "taskbar" => Some(DockKind::Taskbar),
                    other => DockKind::parse(other),
                })
                .unwrap_or(d.dock),
            dock_autohide: flag(text, "dock_autohide", d.dock_autohide),
            dock_magnify: flag(text, "dock_magnify", d.dock_magnify),
            dock_position: get(text, "dock_position")
                .and_then(DockPosition::parse)
                .unwrap_or(d.dock_position),
            notch_hover: flag(text, "notch_hover", d.notch_hover),
            spotlight_in_notch: flag(text, "spotlight_in_notch", d.spotlight_in_notch),
            desktop_widgets: flag(text, "desktop_widgets", d.desktop_widgets),
            web_shell: flag(text, "web_shell", d.web_shell),
            show_workspaces: flag(text, "show_workspaces", d.show_workspaces),
            clock_24h: flag(text, "clock_24h", d.clock_24h),
            show_date: flag(text, "show_date", d.show_date),
            show_seconds: flag(text, "show_seconds", d.show_seconds),
            reduced_motion: flag(text, "reduced_motion", d.reduced_motion),
            opaque: flag(text, "opaque", d.opaque),
            increased_contrast: flag(text, "increased_contrast", d.increased_contrast),
            refraction_intensity: get(text, "refraction_intensity")
                .and_then(|v| v.parse().ok())
                .unwrap_or(d.refraction_intensity),
            blur_intensity: get(text, "blur_intensity")
                .and_then(|v| v.parse().ok())
                .unwrap_or(d.blur_intensity),
            glass_tint: get(text, "glass_tint")
                .and_then(|v| v.parse::<u8>().ok())
                .map(|v| v.min(100))
                .unwrap_or(d.glass_tint),
            icon_style: get(text, "icon_style")
                .and_then(IconStyle::parse)
                .unwrap_or(d.icon_style),
            lock: get(text, "lock_style")
                .and_then(LockStyle::parse)
                .unwrap_or(d.lock),
            desktop: get(text, "desktop_mode")
                .and_then(DesktopMode::parse)
                .unwrap_or(d.desktop),
            appearance_mode: get(text, "appearance_mode")
                .and_then(AppearanceMode::parse)
                .unwrap_or(d.appearance_mode),
            top_bar_appearance: get(text, "top_bar_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.top_bar_appearance),
            dock_appearance: get(text, "dock_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.dock_appearance),
            control_center_appearance: get(text, "control_center_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.control_center_appearance),
            finder_appearance: get(text, "finder_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.finder_appearance),
            notch_appearance: get(text, "notch_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.notch_appearance),
            overlays_appearance: get(text, "overlays_appearance")
                .and_then(ComponentAppearance::parse)
                .unwrap_or(d.overlays_appearance),
            bar_material: get(text, "bar_material")
                .and_then(Material::parse)
                .unwrap_or(d.bar_material),
            dock_material: get(text, "dock_material")
                .and_then(Material::parse)
                .unwrap_or(d.dock_material),
            notch_material: get(text, "notch_material")
                .and_then(Material::parse)
                .unwrap_or(d.notch_material),
            accent: get(text, "accent").map(str::to_string).unwrap_or(d.accent),
        }
    }

    /// Key/value pairs for `crate::update`, every look key included.
    pub fn pairs(&self) -> Vec<(&'static str, Option<String>)> {
        let b = |v: bool| Some(if v { "1" } else { "0" }.to_string());
        vec![
            ("bar_style", Some(self.bar.as_str().into())),
            ("notch_style", Some(self.notch.as_str().into())),
            ("dock_style", Some(self.dock.as_str().into())),
            ("dock_autohide", b(self.dock_autohide)),
            ("dock_magnify", b(self.dock_magnify)),
            ("dock_position", Some(self.dock_position.as_str().into())),
            ("notch_hover", b(self.notch_hover)),
            ("spotlight_in_notch", b(self.spotlight_in_notch)),
            ("desktop_widgets", b(self.desktop_widgets)),
            ("web_shell", b(self.web_shell)),
            ("show_workspaces", b(self.show_workspaces)),
            ("clock_24h", b(self.clock_24h)),
            ("show_date", b(self.show_date)),
            ("show_seconds", b(self.show_seconds)),
            ("reduced_motion", b(self.reduced_motion)),
            ("opaque", b(self.opaque)),
            ("increased_contrast", b(self.increased_contrast)),
            (
                "refraction_intensity",
                Some(self.refraction_intensity.to_string()),
            ),
            ("blur_intensity", Some(self.blur_intensity.to_string())),
            ("glass_tint", Some(self.glass_tint.to_string())),
            ("icon_style", Some(self.icon_style.as_str().into())),
            ("lock_style", Some(self.lock.as_str().into())),
            ("desktop_mode", Some(self.desktop.as_str().into())),
            ("appearance_mode", Some(self.appearance_mode.as_str().into())),
            ("top_bar_appearance", Some(self.top_bar_appearance.as_str().into())),
            ("dock_appearance", Some(self.dock_appearance.as_str().into())),
            ("control_center_appearance", Some(self.control_center_appearance.as_str().into())),
            ("finder_appearance", Some(self.finder_appearance.as_str().into())),
            ("notch_appearance", Some(self.notch_appearance.as_str().into())),
            ("overlays_appearance", Some(self.overlays_appearance.as_str().into())),
            ("bar_material", Some(self.bar_material.as_str().into())),
            ("dock_material", Some(self.dock_material.as_str().into())),
            ("notch_material", Some(self.notch_material.as_str().into())),
            ("accent", Some(self.accent.clone())),
        ]
    }

    /// Resolve a component's effective appearance mode, honouring global
    /// appearance and accessibility (`opaque` / Reduce Transparency -> Normal).
    pub fn effective_appearance(&self, comp: ComponentAppearance) -> AppearanceMode {
        if self.opaque {
            AppearanceMode::Normal
        } else {
            comp.resolve(self.appearance_mode)
        }
    }

    /// The material a surface really uses: "Solid surfaces" (the
    /// accessibility switch) overrides every per-surface choice.
    pub fn material(&self, chosen: Material) -> Material {
        if self.opaque { Material::Solid } else { chosen }
    }

    /// Map `Look` + theme/wallpaper into `~/.config/solyra/look.json` (used live
    /// by Quickshell `Theme.qml`, Hyprland `hyprland.lua`, and Cupertino Finder).
    /// Writes atomically via a temporary sibling file so live watchers never
    /// observe a half-written JSON document.
    pub fn write_look_json(&self, dark: bool, wallpaper_path: Option<&str>) -> std::io::Result<()> {
        let Some(path) = crate::config_path("look.json") else {
            return Ok(());
        };
        self.write_look_json_to(&path, dark, wallpaper_path)
    }

    pub fn write_look_json_to(
        &self,
        path: &std::path::Path,
        dark: bool,
        wallpaper_path: Option<&str>,
    ) -> std::io::Result<()> {
        if let Some(dir) = path.parent() {
            std::fs::create_dir_all(dir)?;
        }
        let layout_style = match (self.dock, self.dock_position) {
            (DockKind::Taskbar, _) => "taskbar",
            (DockKind::Minimal, _) => "minimal",
            (_, DockPosition::Left) => "unity",
            _ => "macos",
        };
        let esc = |s: &str| {
            let mut out = String::with_capacity(s.len());
            for ch in s.chars() {
                match ch {
                    '\\' => out.push_str("\\\\"),
                    '"' => out.push_str("\\\""),
                    '\n' => out.push_str("\\n"),
                    '\r' => out.push_str("\\r"),
                    '\t' => out.push_str("\\t"),
                    c if (c as u32) < 0x20 => {}
                    c => out.push(c),
                }
            }
            out
        };
        let wp = wallpaper_path.unwrap_or("");
        let body = format!(
            "{{\n\
             \x20\x20\"appearanceMode\": \"{}\",\n\
             \x20\x20\"componentAppearance\": {{\n\
             \x20\x20\x20\x20\"topBar\": \"{}\",\n\
             \x20\x20\x20\x20\"dock\": \"{}\",\n\
             \x20\x20\x20\x20\"controlCenter\": \"{}\",\n\
             \x20\x20\x20\x20\"finder\": \"{}\",\n\
             \x20\x20\x20\x20\"notch\": \"{}\",\n\
             \x20\x20\x20\x20\"overlays\": \"{}\"\n\
             \x20\x20}},\n\
             \x20\x20\"glass\": {},\n\
             \x20\x20\"refractionIntensity\": {},\n\
             \x20\x20\"blurIntensity\": {},\n\
             \x20\x20\"reduceMotion\": {},\n\
             \x20\x20\"reduceTransparency\": {},\n\
             \x20\x20\"increasedContrast\": {},\n\
             \x20\x20\"showBorders\": {},\n\
             \x20\x20\"dark\": {},\n\
             \x20\x20\"accent\": \"{}\",\n\
             \x20\x20\"barStyle\": \"{}\",\n\
             \x20\x20\"clock24h\": {},\n\
             \x20\x20\"showDate\": {},\n\
             \x20\x20\"showSeconds\": {},\n\
             \x20\x20\"hideNotch\": {},\n\
             \x20\x20\"widgets\": {},\n\
             \x20\x20\"dockMagnify\": {},\n\
             \x20\x20\"dockAutohide\": {},\n\
             \x20\x20\"layoutStyle\": \"{}\",\n\
             \x20\x20\"wallpaperPath\": \"{}\"\n\
             }}\n",
            self.appearance_mode.as_str(),
            self.top_bar_appearance.as_str(),
            self.dock_appearance.as_str(),
            self.control_center_appearance.as_str(),
            self.finder_appearance.as_str(),
            self.notch_appearance.as_str(),
            self.overlays_appearance.as_str(),
            self.glass_tint.min(100),
            self.refraction_intensity.min(200),
            self.blur_intensity.min(200),
            self.reduced_motion,
            self.opaque,
            self.increased_contrast,
            self.increased_contrast,
            dark,
            esc(&self.accent),
            self.bar.as_str(),
            self.clock_24h,
            self.show_date,
            self.show_seconds,
            self.notch == NotchStyle::Off,
            self.desktop_widgets,
            self.dock_magnify,
            self.dock_autohide,
            layout_style,
            esc(wp),
        );
        let tmp = path.with_extension("json.tmp");
        std::fs::write(&tmp, body)?;
        std::fs::rename(&tmp, &path)
    }

    /// Write compositor layer-rule overrides for accessibility (optional
    /// include from `solyra-config.kdl`).
    pub fn write_glass_kdl(&self) -> std::io::Result<()> {
        let Some(path) = crate::config_path("glass.kdl") else {
            return Ok(());
        };
        if let Some(dir) = path.parent() {
            std::fs::create_dir_all(dir)?;
        }
        let refraction = if self.opaque {
            0.0
        } else {
            11.0 * (self.refraction_intensity as f64 / 100.0)
        };
        let passes = if self.opaque {
            1
        } else {
            ((3.0 * self.blur_intensity as f64 / 100.0).round() as u8).clamp(1, 6)
        };
        let sat = if self.increased_contrast { 1.55 } else { 1.35 };
        let body = format!(
            "// Generated by Solyra Settings / panel. Do not edit.\n\
             layer-rule {{\n\
             \tmatch namespace=r#\"\\.glass$\"#\n\
             \tbackground-effect {{\n\
             \t\tblur-passes {passes}\n\
             \t\trefraction {refraction:.1}\n\
             \t\tsaturation {sat:.2}\n\
             \t}}\n\
             }}\n"
        );
        std::fs::write(path, body)
    }

    /// strftime pattern for the clock.
    pub fn clock_format(&self) -> &'static str {
        match (self.clock_24h, self.show_seconds) {
            (true, false) => "%H:%M",
            (true, true) => "%H:%M:%S",
            (false, false) => "%-I:%M %p",
            (false, true) => "%-I:%M:%S %p",
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn defaults_when_empty_or_garbage() {
        assert_eq!(Look::from_conf(""), Look::default());
        assert_eq!(
            Look::from_conf("bar_style=sideways\nclock_24h=maybe\n"),
            Look::default()
        );
    }

    #[test]
    fn round_trips_through_the_file_format() {
        let mut l = Look::default();
        l.bar = BarStyle::Compact;
        l.notch = NotchStyle::Island;
        l.dock = DockKind::Minimal;
        l.dock_autohide = true;
        l.clock_24h = false;
        l.lock = LockStyle::Corner;
        l.accent = "teal".into();
        l.bar_material = Material::Acrylic;
        l.dock_material = Material::Clear;
        l.notch_material = Material::Glass;
        l.increased_contrast = true;
        l.refraction_intensity = 50;
        l.blur_intensity = 150;
        l.glass_tint = 70;
        l.icon_style = IconStyle::Clear;
        let text = crate::merge("theme=dark\n", &l.pairs());
        assert_eq!(Look::from_conf(&text), l);
        assert!(text.starts_with("theme=dark\n"), "foreign keys are kept");
    }

    #[test]
    fn old_dock_names_still_work() {
        assert_eq!(Look::from_conf("dock_style=hybrid").dock, DockKind::Solyra);
        assert_eq!(Look::from_conf("dock_style=macos").dock, DockKind::Floating);
        assert_eq!(
            Look::from_conf("dock_style=windows").dock,
            DockKind::Taskbar
        );
    }

    #[test]
    fn clock_formats() {
        let mut l = Look::default();
        assert_eq!(l.clock_format(), "%H:%M");
        l.clock_24h = false;
        l.show_seconds = true;
        assert_eq!(l.clock_format(), "%-I:%M:%S %p");
    }

    #[test]
    fn every_choice_parses_its_own_name() {
        for v in BarStyle::ALL {
            assert_eq!(BarStyle::parse(v.as_str()), Some(*v));
        }
        for v in NotchStyle::ALL {
            assert_eq!(NotchStyle::parse(v.as_str()), Some(*v));
        }
        for v in DockKind::ALL {
            assert_eq!(DockKind::parse(v.as_str()), Some(*v));
        }
        for v in LockStyle::ALL {
            assert_eq!(LockStyle::parse(v.as_str()), Some(*v));
        }
        assert_eq!(
            Look::from_conf("lock_style=dashboard").lock,
            LockStyle::Dashboard
        );
        for v in DesktopMode::ALL {
            assert_eq!(DesktopMode::parse(v.as_str()), Some(*v));
        }
        for v in Material::ALL {
            assert_eq!(Material::parse(v.as_str()), Some(*v));
        }
    }

    #[test]
    fn solid_surfaces_switch_overrides_materials() {
        let mut l = Look::default();
        assert_eq!(l.material(l.bar_material), Material::Glass);
        assert_eq!(
            l.effective_appearance(l.control_center_appearance),
            AppearanceMode::Glass
        );
        l.opaque = true;
        assert_eq!(l.material(l.bar_material), Material::Solid);
        assert_eq!(
            l.effective_appearance(ComponentAppearance::Acrylic),
            AppearanceMode::Normal
        );
    }

    #[test]
    fn global_and_component_appearance_modes_resolve_and_round_trip() {
        let mut l = Look::default();
        l.appearance_mode = AppearanceMode::Acrylic;
        l.dock_appearance = ComponentAppearance::Glass;
        l.top_bar_appearance = ComponentAppearance::Normal;
        l.control_center_appearance = ComponentAppearance::Inherit;
        l.finder_appearance = ComponentAppearance::Normal;
        l.notch_appearance = ComponentAppearance::Glass;
        l.overlays_appearance = ComponentAppearance::Acrylic;

        assert_eq!(l.effective_appearance(l.top_bar_appearance), AppearanceMode::Normal);
        assert_eq!(l.effective_appearance(l.dock_appearance), AppearanceMode::Glass);
        assert_eq!(l.effective_appearance(l.control_center_appearance), AppearanceMode::Acrylic);
        assert_eq!(l.effective_appearance(l.finder_appearance), AppearanceMode::Normal);
        assert_eq!(l.effective_appearance(l.notch_appearance), AppearanceMode::Glass);
        assert_eq!(l.effective_appearance(l.overlays_appearance), AppearanceMode::Acrylic);

        let text = crate::merge("", &l.pairs());
        let parsed = Look::from_conf(&text);
        assert_eq!(parsed, l);
    }

    #[test]
    fn write_look_json_syncs_appearance_and_component_overrides() {
        let dir = tempfile_dir();
        let target = dir.join("solyra/look.json");
        let mut l = Look::default();
        l.appearance_mode = AppearanceMode::Acrylic;
        l.dock_appearance = ComponentAppearance::Glass;
        l.control_center_appearance = ComponentAppearance::Normal;
        l.bar = BarStyle::Compact;
        l.write_look_json_to(&target, true, Some("/usr/share/backgrounds/solyra/alpine.jpg"))
            .unwrap();
        let text = std::fs::read_to_string(&target).unwrap();
        assert!(text.contains("\"appearanceMode\": \"acrylic\""), "{text}");
        assert!(text.contains("\"dock\": \"glass\""), "{text}");
        assert!(text.contains("\"controlCenter\": \"normal\""), "{text}");
        assert!(text.contains("\"barStyle\": \"compact\""), "{text}");
        assert!(text.contains("\"dark\": true"), "{text}");
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn glass_kdl_scales_refraction_and_blur() {
        let dir = tempfile_dir();
        let prev = std::env::var_os("XDG_CONFIG_HOME");
        std::env::set_var("XDG_CONFIG_HOME", &dir);
        let mut l = Look::default();
        l.refraction_intensity = 50;
        l.blur_intensity = 150;
        l.increased_contrast = true;
        l.write_glass_kdl().unwrap();
        let text = std::fs::read_to_string(dir.join("solyra/glass.kdl")).unwrap();
        assert!(text.contains("refraction 5.5"), "{text}");
        assert!(text.contains("blur-passes 5"), "{text}");
        assert!(text.contains("saturation 1.55"), "{text}");
        l.opaque = true;
        l.write_glass_kdl().unwrap();
        let text = std::fs::read_to_string(dir.join("solyra/glass.kdl")).unwrap();
        assert!(text.contains("refraction 0.0"), "{text}");
        match prev {
            Some(v) => std::env::set_var("XDG_CONFIG_HOME", v),
            None => std::env::remove_var("XDG_CONFIG_HOME"),
        }
        let _ = std::fs::remove_dir_all(&dir);
    }

    fn tempfile_dir() -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!(
            "solyra-look-{}-{}",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }
}
