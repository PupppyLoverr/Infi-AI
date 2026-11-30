//! `nexiloop-wl-glass`: shared Liquid Glass / Acrylic / Normal material engine
//! and Cutefish private Wayland protocol (`cutefish_surface_blur_v1` &
//! `cutefish_window_hints_v1`) client bindings for Rust applications on
//! nexiloopOS (nexiloop Terminal and Cupertino Settings).

use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum MaterialMode {
    Normal,
    Acrylic,
    Glass,
}

impl Default for MaterialMode {
    fn default() -> Self {
        Self::Glass
    }
}

impl MaterialMode {
    pub fn parse(raw: &str) -> Option<Self> {
        match raw.trim().to_ascii_lowercase().as_str() {
            "normal" | "solid" | "opaque" => Some(Self::Normal),
            "acrylic" | "frosted" | "blur" => Some(Self::Acrylic),
            "glass" | "liquid" | "liquid-glass" => Some(Self::Glass),
            _ => None,
        }
    }

    pub fn as_str(self) -> &'static str {
        match self {
            Self::Normal => "normal",
            Self::Acrylic => "acrylic",
            Self::Glass => "glass",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SurfaceRole {
    TopBar,
    Dock,
    ControlCenter,
    Notch,
    Terminal,
    Settings,
    Overlays,
    Window,
}

impl SurfaceRole {
    pub fn config_key(self) -> &'static str {
        match self {
            Self::TopBar => "topBar",
            Self::Dock => "dock",
            Self::ControlCenter => "controlCenter",
            Self::Notch => "notch",
            Self::Terminal => "terminal",
            Self::Settings => "settings",
            Self::Overlays => "overlays",
            Self::Window => "window",
        }
    }
}

/// Physical parameters matching `cutefish_surface_blur_v1` and `cutefish::render::GlassParams`.
#[derive(Debug, Clone, Copy, PartialEq, Serialize, Deserialize)]
pub struct GlassSpec {
    pub mode: MaterialMode,
    pub corner_radius: i32,
    pub blur_sigma: f64,
    pub plain_sigma: f64,
    pub bevel: f64,
    pub depth: f64,
    pub ior: f64,
    pub profile: f64,
    pub displacement: f64,
    pub chroma: f64,
    pub light_angle: f64,
    pub specular_intensity: f64,
    pub shininess: f64,
    pub sheen: f64,
    pub saturation: f64,
    pub rim: f64,
    pub tint_r: f64,
    pub tint_g: f64,
    pub tint_b: f64,
    pub tint_a: f64,
}

impl GlassSpec {
    /// Compute the exact optical preset for a given mode, surface, and theme.
    ///
    /// Matches nexiloopOS Liquid Glass tokens:
    /// - `Normal`: no compositor blur/lens; high-contrast opaque body.
    /// - `Acrylic`: smooth Gaussian backdrop blur (`plain_sigma=30`) with matte frost tint.
    /// - `Glass`: Cutefish physical refraction lens + 1.4 px specular rim + adaptive contrast scrim.
    pub fn for_surface(
        mode: MaterialMode,
        role: SurfaceRole,
        dark_mode: bool,
        increased_contrast: bool,
        intensity_0_100: u8,
    ) -> Self {
        let strength = (intensity_0_100.min(100) as f64) / 100.0;
        let corner_radius = match role {
            SurfaceRole::TopBar => 0,
            SurfaceRole::Dock => 24,
            SurfaceRole::ControlCenter => 24,
            SurfaceRole::Notch => 22,
            SurfaceRole::Terminal | SurfaceRole::Settings | SurfaceRole::Window => 14,
            SurfaceRole::Overlays => 18,
        };
        let (tr, tg, tb) = if dark_mode {
            (0.11, 0.12, 0.15)
        } else {
            (0.97, 0.98, 1.00)
        };

        match mode {
            MaterialMode::Normal => Self {
                mode,
                corner_radius,
                blur_sigma: 0.0,
                plain_sigma: 0.0,
                bevel: 0.0,
                depth: 0.0,
                ior: 1.0,
                profile: 2.0,
                displacement: 0.0,
                chroma: 0.0,
                light_angle: 50.0,
                specular_intensity: 0.0,
                shininess: 0.0,
                sheen: 0.0,
                saturation: 1.0,
                rim: 0.0,
                tint_r: tr,
                tint_g: tg,
                tint_b: tb,
                tint_a: 1.0,
            },
            MaterialMode::Acrylic => {
                let base_alpha: f64 = if dark_mode { 0.72 } else { 0.78 };
                let alpha = if increased_contrast {
                    (base_alpha + 0.14).min(0.95)
                } else {
                    base_alpha
                };
                Self {
                    mode,
                    corner_radius,
                    blur_sigma: 0.0,
                    plain_sigma: 22.0 + 14.0 * strength,
                    bevel: 0.0,
                    depth: 0.0,
                    ior: 1.0,
                    profile: 2.0,
                    displacement: 0.0,
                    chroma: 0.0,
                    light_angle: 50.0,
                    specular_intensity: 0.0,
                    shininess: 0.0,
                    sheen: 0.0,
                    saturation: 1.12,
                    rim: 0.8,
                    tint_r: tr,
                    tint_g: tg,
                    tint_b: tb,
                    tint_a: alpha,
                }
            }
            MaterialMode::Glass => {
                let base_alpha: f64 = match role {
                    SurfaceRole::Terminal => if dark_mode { 0.78 } else { 0.84 },
                    SurfaceRole::Settings => if dark_mode { 0.68 } else { 0.74 },
                    SurfaceRole::ControlCenter | SurfaceRole::Overlays => {
                        if dark_mode { 0.56 } else { 0.62 }
                    }
                    SurfaceRole::Dock | SurfaceRole::TopBar | SurfaceRole::Notch => {
                        if dark_mode { 0.48 } else { 0.54 }
                    }
                    SurfaceRole::Window => if dark_mode { 0.64 } else { 0.70 },
                };
                let alpha = if increased_contrast {
                    (base_alpha + 0.18).min(0.94)
                } else {
                    base_alpha
                };
                Self {
                    mode,
                    corner_radius,
                    blur_sigma: 3.5 + 3.0 * strength,
                    plain_sigma: 18.0 + 12.0 * strength,
                    bevel: 14.0,
                    depth: 16.0,
                    ior: 1.7,
                    profile: 2.5,
                    displacement: 18.0 + 18.0 * strength,
                    chroma: 0.035,
                    light_angle: 50.0,
                    specular_intensity: 0.28,
                    shininess: 44.0,
                    sheen: 0.12,
                    saturation: 1.24,
                    rim: 1.4,
                    tint_r: tr,
                    tint_g: tg,
                    tint_b: tb,
                    tint_a: alpha,
                }
            }
        }
    }

    pub fn uses_compositor_blur(&self) -> bool {
        self.mode != MaterialMode::Normal
    }

    pub fn uses_glass_lens(&self) -> bool {
        self.mode == MaterialMode::Glass
    }
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct LookState {
    #[serde(default)]
    pub appearance_mode: MaterialMode,
    #[serde(default)]
    pub component_appearance: BTreeMap<String, String>,
    #[serde(default = "default_true")]
    pub dark: bool,
    #[serde(default = "default_glass")]
    pub glass: u8,
    #[serde(default)]
    pub reduce_transparency: bool,
    #[serde(default)]
    pub increased_contrast: bool,
    #[serde(default = "default_accent")]
    pub accent_name: String,
}

fn default_true() -> bool {
    true
}

fn default_glass() -> u8 {
    50
}

fn default_accent() -> String {
    "blue".to_string()
}

impl LookState {
    pub fn default_config_paths() -> Vec<PathBuf> {
        let base = std::env::var_os("XDG_CONFIG_HOME")
            .map(PathBuf::from)
            .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".config")))
            .unwrap_or_else(|| PathBuf::from("/tmp"));
        vec![
            base.join("nexiloop").join("look.json"),
            base.join("solyra").join("look.json"),
        ]
    }

    pub fn load_from_path(path: &Path) -> Option<Self> {
        let text = fs::read_to_string(path).ok()?;
        serde_json::from_str(&text).ok()
    }

    pub fn load_default() -> Self {
        for p in Self::default_config_paths() {
            if let Some(st) = Self::load_from_path(&p) {
                return st;
            }
        }
        Self {
            appearance_mode: MaterialMode::Glass,
            component_appearance: BTreeMap::new(),
            dark: true,
            glass: 50,
            reduce_transparency: false,
            increased_contrast: false,
            accent_name: "blue".to_string(),
        }
    }

    pub fn effective_mode(&self, role: SurfaceRole) -> MaterialMode {
        if self.reduce_transparency {
            return MaterialMode::Normal;
        }
        if let Some(raw) = self.component_appearance.get(role.config_key()) {
            if !raw.eq_ignore_ascii_case("inherit") {
                if let Some(parsed) = MaterialMode::parse(raw) {
                    return parsed;
                }
            }
        }
        self.appearance_mode
    }

    pub fn spec_for(&self, role: SurfaceRole) -> GlassSpec {
        let mode = self.effective_mode(role);
        GlassSpec::for_surface(mode, role, self.dark, self.increased_contrast, self.glass)
    }
}

/// Wayland client bindings for `cutefish_surface_blur_v1` & `cutefish_window_hints_v1`.
#[cfg(target_os = "linux")]
pub mod wayland {
    use super::GlassSpec;

    pub mod blur_protocol {
        use wayland_client;
        use wayland_client::protocol::*;

        pub mod __interfaces {
            use wayland_client::protocol::__interfaces::*;
            wayland_scanner::generate_interfaces!("protocols/cutefish-surface-blur-v1.xml");
        }
        use self::__interfaces::*;

        wayland_scanner::generate_client_code!("protocols/cutefish-surface-blur-v1.xml");
    }

    pub mod hints_protocol {
        use wayland_client;
        use wayland_client::protocol::*;

        pub mod __interfaces {
            use wayland_client::protocol::__interfaces::*;
            wayland_scanner::generate_interfaces!("protocols/cutefish-window-hints-v1.xml");
        }
        use self::__interfaces::*;

        wayland_scanner::generate_client_code!("protocols/cutefish-window-hints-v1.xml");
    }

    use blur_protocol::cutefish_surface_blur_v1::CutefishSurfaceBlurV1;
    use wayland_client::protocol::wl_surface::WlSurface;

    /// Apply a `GlassSpec` onto a `wl_surface` bound to `cutefish_surface_blur_v1`.
    pub fn apply_surface_material(
        blur: &CutefishSurfaceBlurV1,
        surface: &WlSurface,
        width: i32,
        height: i32,
        spec: &GlassSpec,
    ) {
        if !spec.uses_compositor_blur() || width <= 0 || height <= 0 {
            blur.unset_glass(surface);
            blur.unset(surface);
            return;
        }

        blur.set(surface, 0, 0, width, height, spec.corner_radius.max(0));
        if spec.uses_glass_lens() {
            blur.set_glass(surface);
            blur.set_glass_material(
                surface,
                spec.blur_sigma,
                spec.bevel,
                spec.depth,
                spec.ior,
                spec.profile,
                spec.displacement,
                spec.chroma,
            );
            blur.set_glass_lighting(
                surface,
                spec.light_angle,
                spec.specular_intensity,
                spec.shininess,
                spec.sheen,
                0.0,
                4.0,
            );
            blur.set_glass_saturation(surface, spec.saturation);
            blur.set_glass_rim(surface, (spec.rim / 2.0).clamp(0.0, 1.0));
            blur.set_glass_tint(
                surface,
                spec.tint_r,
                spec.tint_g,
                spec.tint_b,
                spec.tint_a,
            );
        } else {
            blur.unset_glass(surface);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reduce_transparency_forces_normal_everywhere() {
        let mut st = LookState::load_default();
        st.appearance_mode = MaterialMode::Glass;
        st.component_appearance
            .insert("terminal".to_string(), "acrylic".to_string());
        st.reduce_transparency = true;
        assert_eq!(st.effective_mode(SurfaceRole::Terminal), MaterialMode::Normal);
        assert_eq!(st.effective_mode(SurfaceRole::Settings), MaterialMode::Normal);
        let spec = st.spec_for(SurfaceRole::Terminal);
        assert!(!spec.uses_compositor_blur());
        assert!(!spec.uses_glass_lens());
        assert_eq!(spec.tint_a, 1.0);
    }

    #[test]
    fn per_surface_override_wins_over_global() {
        let mut st = LookState::load_default();
        st.appearance_mode = MaterialMode::Glass;
        st.component_appearance
            .insert("settings".to_string(), "acrylic".to_string());
        st.component_appearance
            .insert("terminal".to_string(), "inherit".to_string());
        assert_eq!(st.effective_mode(SurfaceRole::Settings), MaterialMode::Acrylic);
        assert_eq!(st.effective_mode(SurfaceRole::Terminal), MaterialMode::Glass);

        let acrylic = st.spec_for(SurfaceRole::Settings);
        assert!(acrylic.uses_compositor_blur());
        assert!(!acrylic.uses_glass_lens());

        let glass = st.spec_for(SurfaceRole::Terminal);
        assert!(glass.uses_compositor_blur());
        assert!(glass.uses_glass_lens());
        assert!((glass.rim - 1.4).abs() < 1e-6);
    }

    #[test]
    fn increased_contrast_raises_scrim_alpha() {
        let base = GlassSpec::for_surface(MaterialMode::Glass, SurfaceRole::ControlCenter, true, false, 50);
        let hi = GlassSpec::for_surface(MaterialMode::Glass, SurfaceRole::ControlCenter, true, true, 50);
        assert!(hi.tint_a > base.tint_a);
        assert!(hi.tint_a <= 0.94);
    }
}
