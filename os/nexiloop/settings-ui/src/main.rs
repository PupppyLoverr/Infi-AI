//! Cupertino-style settings front end. Each pane writes Cutefish's config
//! through nexiloop-settingsd. The window is a real framebuffer; pass
//! `--screenshot FILE` to also store that framebuffer as a PNG.

use std::env;
use std::fs;
use std::path::PathBuf;
use std::process::ExitCode;
use std::time::{Duration, Instant};

use ab_glyph::{Font, FontVec, PxScale, ScaleFont};
use minifb::{MouseButton, MouseMode, Window, WindowOptions};
use nexiloop_settingsd::{apply_pane, file_for};

const WIDTH: usize = 980;
const HEIGHT: usize = 640;

struct Control {
    label: &'static str,
    group: &'static str,
    key: &'static str,
    options: &'static [&'static str],
}

struct Page {
    title: &'static str,
    blurb: &'static str,
    controls: &'static [Control],
}

fn pages() -> &'static [Page] {
    const MATERIAL: &[&str] = &["normal", "acrylic", "glass"];
    const LOCK: &[&str] = &["classic", "depth", "lyrics", "playing", "editorial", "glance"];
    const BOOL: &[&str] = &["false", "true"];
    const WALLS: &[&str] = &[
        "/usr/share/backgrounds/nexiloop/sea-sunset.png",
        "/usr/share/backgrounds/nexiloop/abstract.jpg",
        "/usr/share/backgrounds/nexiloop/boat-sunset.jpg",
        "/usr/share/backgrounds/nexiloop/sunset-street.jpg",
        "/usr/share/backgrounds/nexiloop/wave.jpg",
    ];
    const DOCK: &[&str] = &["48", "54", "64"];
    const TERM: &[&str] = &["nexiloop-terminal", "cutefish-terminal"];
    &[
        Page { title: "Appearance", blurb: "Liquid Glass material, rim and vibrancy.", controls: &[
            Control { label: "Material", group: "Appearance", key: "Material", options: MATERIAL },
            Control { label: "Rim", group: "Appearance", key: "Rim", options: &["1.0", "1.4", "2.0"] },
            Control { label: "Vibrancy", group: "Appearance", key: "Vibrancy", options: &["0.35", "0.5", "0.7"] },
        ]},
        Page { title: "Desktop & Dock", blurb: "Icon size, magnification and edge.", controls: &[
            Control { label: "Icon size", group: "Dock", key: "IconSize", options: DOCK },
            Control { label: "Magnify", group: "Dock", key: "MagnifiedIconSize", options: &["0", "72", "96"] },
        ]},
        Page { title: "Control Center", blurb: "Panel material.", controls: &[
            Control { label: "Material", group: "ControlCenter", key: "Material", options: MATERIAL },
        ]},
        Page { title: "Menu Bar", blurb: "Compact menu bar.", controls: &[
            Control { label: "Compact", group: "MenuBar", key: "Compact", options: BOOL },
        ]},
        Page { title: "Wallpaper", blurb: "The five nexiloop wallpapers.", controls: &[
            Control { label: "Picture", group: "Appearance", key: "Wallpaper", options: WALLS },
        ]},
        Page { title: "Displays", blurb: "Output scale written for the session.", controls: &[
            Control { label: "Scale", group: "Displays", key: "Scale", options: &["1", "1.5", "2"] },
        ]},
        Page { title: "Wi-Fi", blurb: "Radios stay with NetworkManager. This is the preference.", controls: &[
            Control { label: "Enabled", group: "WiFi", key: "Enabled", options: BOOL },
        ]},
        Page { title: "Bluetooth", blurb: "BlueZ stays the stack. This is the preference.", controls: &[
            Control { label: "Enabled", group: "Bluetooth", key: "Enabled", options: BOOL },
        ]},
        Page { title: "Sound", blurb: "Session volume preference.", controls: &[
            Control { label: "Volume", group: "Sound", key: "Volume", options: &["0", "0.5", "1"] },
        ]},
        Page { title: "Battery", blurb: "Low power preference.", controls: &[
            Control { label: "Low power", group: "Battery", key: "LowPower", options: BOOL },
        ]},
        Page { title: "Accessibility", blurb: "Reduce motion.", controls: &[
            Control { label: "Reduce motion", group: "Accessibility", key: "ReduceMotion", options: BOOL },
        ]},
        Page { title: "Lock Screen", blurb: "Depth, lyrics, playing next, classic, editorial, glance.", controls: &[
            Control { label: "Layout", group: "LockScreen", key: "Layout", options: LOCK },
        ]},
        Page { title: "Notifications", blurb: "Banners.", controls: &[
            Control { label: "Banners", group: "Notifications", key: "Banners", options: BOOL },
        ]},
        Page { title: "Focus", blurb: "Focus filters notifications.", controls: &[
            Control { label: "Focus", group: "Focus", key: "Enabled", options: BOOL },
        ]},
        Page { title: "Keyboard", blurb: "Key repeat.", controls: &[
            Control { label: "Repeat", group: "Keyboard", key: "Repeat", options: BOOL },
        ]},
        Page { title: "General", blurb: "Machine name.", controls: &[
            Control { label: "Hostname", group: "General", key: "Hostname", options: &["nexiloop", "studio"] },
        ]},
        Page { title: "Mac Apps", blurb: "Darling now. Reef is the later backend.", controls: &[
            Control { label: "Backend", group: "MacApps", key: "Backend", options: &["darling", "reef"] },
        ]},
        Page { title: "Windows Apps", blurb: "Wine, DXVK and Proton prefixes.", controls: &[
            Control { label: "Backend", group: "WindowsApps", key: "Backend", options: &["wine", "proton"] },
        ]},
        Page { title: "Default Apps", blurb: "nexiloop Terminal is the default. Terminal (Basic) is the fallback.", controls: &[
            Control { label: "Terminal", group: "DefaultApps", key: "Terminal", options: TERM },
        ]},
    ]
}

struct Face {
    font: FontVec,
}

impl Face {
    fn load() -> Self {
        let candidates = [
            "/usr/share/fonts/truetype/inter/Inter-Regular.otf",
            "/usr/share/fonts/truetype/inter/Inter[opsz,wght].ttf",
            "/usr/share/fonts/opentype/inter/Inter-Regular.otf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        ];
        for path in candidates {
            if let Ok(bytes) = fs::read(path) {
                if let Ok(font) = FontVec::try_from_vec(bytes) {
                    return Self { font };
                }
            }
        }
        // A last-resort face so the window still draws if no font package is present.
        Self { font: FontVec::try_from_vec(include_bytes!("../../../../apps/terminal/fonts/Geist.ttf").to_vec()).expect("geist") }
    }

    fn text(&self, buf: &mut [u32], text: &str, x: i32, y: i32, px: f32, color: u32) {
        let scale = PxScale::from(px);
        let font = self.font.as_scaled(scale);
        let mut cursor = x as f32;
        for ch in text.chars() {
            let glyph = font.scaled_glyph(ch);
            let glyph_id = glyph.id;
            if let Some(outline) = font.outline_glyph(glyph) {
                let bounds = outline.px_bounds();
                outline.draw(|gx, gy, coverage| {
                    let px = cursor as i32 + bounds.min.x as i32 + gx as i32;
                    let py = y + bounds.min.y as i32 + gy as i32;
                    if px >= 0 && py >= 0 && (px as usize) < WIDTH && (py as usize) < HEIGHT {
                        blend(&mut buf[py as usize * WIDTH + px as usize], color, coverage);
                    }
                });
            }
            cursor += font.h_advance(glyph_id);
        }
    }
}

fn blend(pixel: &mut u32, color: u32, coverage: f32) {
    let a = coverage.clamp(0.0, 1.0);
    let mix = |dst: u32, src: u32| -> u32 {
        (dst as f32 * (1.0 - a) + src as f32 * a) as u32
    };
    let sr = (color >> 16) & 0xff;
    let sg = (color >> 8) & 0xff;
    let sb = color & 0xff;
    let dr = (*pixel >> 16) & 0xff;
    let dg = (*pixel >> 8) & 0xff;
    let db = *pixel & 0xff;
    *pixel = (mix(dr, sr) << 16) | (mix(dg, sg) << 8) | mix(db, sb);
}

fn fill(buf: &mut [u32], x: i32, y: i32, w: i32, h: i32, color: u32) {
    for yy in y.max(0)..(y + h).min(HEIGHT as i32) {
        for xx in x.max(0)..(x + w).min(WIDTH as i32) {
            buf[yy as usize * WIDTH + xx as usize] = color;
        }
    }
}

fn round_rect(buf: &mut [u32], x: i32, y: i32, w: i32, h: i32, radius: i32, color: u32) {
    for yy in y.max(0)..(y + h).min(HEIGHT as i32) {
        for xx in x.max(0)..(x + w).min(WIDTH as i32) {
            let lx = xx - x;
            let ly = yy - y;
            let inside = corner_inside(lx, ly, w, h, radius);
            if inside {
                buf[yy as usize * WIDTH + xx as usize] = color;
            }
        }
    }
}

fn corner_inside(lx: i32, ly: i32, w: i32, h: i32, radius: i32) -> bool {
    let r = radius;
    let (cx, cy) = if lx < r && ly < r {
        (r, r)
    } else if lx >= w - r && ly < r {
        (w - r - 1, r)
    } else if lx < r && ly >= h - r {
        (r, h - r - 1)
    } else if lx >= w - r && ly >= h - r {
        (w - r - 1, h - r - 1)
    } else {
        return true;
    };
    let dx = lx - cx;
    let dy = ly - cy;
    dx * dx + dy * dy <= r * r
}

struct Hit {
    kind: HitKind,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
}

enum HitKind {
    Page(usize),
    Option { group: &'static str, key: &'static str, value: &'static str },
}

fn paint(buf: &mut [u32], face: &Face, page_index: usize) -> Vec<Hit> {
    buf.fill(0x00F2F2F7);
    fill(buf, 0, 0, 240, HEIGHT as i32, 0x00E8E8ED);
    let mut hits = Vec::new();
    face.text(buf, "Settings", 24, 36, 22.0, 0x001C1C1E);
    let pages = pages();
    for (index, page) in pages.iter().enumerate() {
        let y = 64 + index as i32 * 28;
        if index == page_index {
            round_rect(buf, 12, y - 18, 216, 26, 8, 0x00007AFF);
            face.text(buf, page.title, 24, y, 14.0, 0x00FFFFFF);
        } else {
            face.text(buf, page.title, 24, y, 14.0, 0x001C1C1E);
        }
        hits.push(Hit { kind: HitKind::Page(index), x: 12, y: y - 18, w: 216, h: 26 });
    }
    let page = &pages[page_index];
    face.text(buf, page.title, 272, 48, 28.0, 0x001C1C1E);
    face.text(buf, page.blurb, 272, 84, 14.0, 0x00636368);
    let mut y = 130;
    for control in page.controls {
        face.text(buf, control.label, 272, y, 16.0, 0x001C1C1E);
        y += 28;
        let mut x = 272;
        for option in control.options {
            let label = option.rsplit('/').next().unwrap_or(option);
            let w = 16 + label.len() as i32 * 8;
            round_rect(buf, x, y - 16, w, 28, 8, 0x00FFFFFF);
            face.text(buf, label, x + 8, y + 2, 13.0, 0x001C1C1E);
            hits.push(Hit {
                kind: HitKind::Option { group: control.group, key: control.key, value: option },
                x,
                y: y - 16,
                w,
                h: 28,
            });
            x += w + 8;
            if x > WIDTH as i32 - 40 {
                x = 272;
                y += 36;
            }
        }
        y += 48;
    }
    hits
}

fn write_png(path: &str, buf: &[u32]) -> Result<(), png::EncodingError> {
    let file = fs::File::create(path).map_err(|e| png::EncodingError::IoError(e))?;
    let mut encoder = png::Encoder::new(file, WIDTH as u32, HEIGHT as u32);
    encoder.set_color(png::ColorType::Rgb);
    encoder.set_depth(png::BitDepth::Eight);
    let mut writer = encoder.write_header()?;
    let mut rgb = Vec::with_capacity(WIDTH * HEIGHT * 3);
    for pixel in buf {
        rgb.push((pixel >> 16) as u8);
        rgb.push((pixel >> 8) as u8);
        rgb.push(*pixel as u8);
    }
    writer.write_image_data(&rgb)
}

fn current(group: &str, key: &str) -> Option<String> {
    let file = if group == "Dock" || group == "MenuBar" { "shell.conf" } else { "services.conf" };
    nexiloop_settingsd::Store::open(file_for(file)).ok()?.get(group, key).map(str::to_string)
}

fn main() -> ExitCode {
    let mut args = env::args().skip(1);
    let mut page = 0usize;
    let mut shot: Option<String> = None;
    let mut seconds = 0u64;
    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--page" => {
                page = args.next().and_then(|v| v.parse().ok()).unwrap_or(0);
            }
            "--screenshot" => shot = args.next(),
            "--seconds" => seconds = args.next().and_then(|v| v.parse().ok()).unwrap_or(0),
            "--self-test" => {
                for (index, pane) in pages().iter().enumerate() {
                    for control in pane.controls {
                        let value = control.options[0];
                        if let Err(error) = apply_pane(&file_for(file_of(control.group)), control.group, control.key, value) {
                            eprintln!("{error}");
                            return ExitCode::from(1);
                        }
                        if current(control.group, control.key).as_deref() != Some(value) {
                            eprintln!("pane {} did not persist {}/{}", index, control.group, control.key);
                            return ExitCode::from(1);
                        }
                    }
                }
                println!("settings: {} panes persisted", pages().len());
                return ExitCode::SUCCESS;
            }
            _ => {}
        }
    }
    page = page.min(pages().len() - 1);
    let face = Face::load();
    let mut window = match Window::new("Settings", WIDTH, HEIGHT, WindowOptions { resize: false, ..WindowOptions::default() }) {
        Ok(window) => window,
        Err(error) => {
            eprintln!("settings window: {error}");
            return ExitCode::from(1);
        }
    };
    let mut buffer = vec![0u32; WIDTH * HEIGHT];
    let mut hits = paint(&mut buffer, &face, page);
    let started = Instant::now();
    let limit = if seconds == 0 { None } else { Some(Duration::from_secs(seconds)) };
    let mut down = false;
    while window.is_open() {
        if let Some(limit) = limit {
            if started.elapsed() >= limit {
                break;
            }
        }
        let pressed = window.get_mouse_down(MouseButton::Left);
        if pressed && !down {
            if let Some((x, y)) = window.get_mouse_pos(MouseMode::Discard) {
                if let Some(hit) = hits.iter().find(|hit| x >= hit.x as f32 && y >= hit.y as f32 && x < (hit.x + hit.w) as f32 && y < (hit.y + hit.h) as f32) {
                    match hit.kind {
                        HitKind::Page(index) => page = index,
                        HitKind::Option { group, key, value } => {
                            let _ = apply_pane(&file_for(file_of(group)), group, key, value);
                        }
                    }
                    hits = paint(&mut buffer, &face, page);
                }
            }
        }
        down = pressed;
        if window.update_with_buffer(&buffer, WIDTH, HEIGHT).is_err() {
            break;
        }
    }
    if let Some(path) = shot {
        if let Err(error) = write_png(&path, &buffer) {
            eprintln!("screenshot: {error}");
            return ExitCode::from(1);
        }
        println!("wrote {path}");
    }
    let _ = PathBuf::from(page.to_string());
    ExitCode::SUCCESS
}

fn file_of(group: &str) -> &'static str {
    if group == "Dock" || group == "MenuBar" { "shell.conf" } else { "services.conf" }
}
