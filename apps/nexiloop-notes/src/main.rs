// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: GPL-3.0-only

// nexiloop Notes: a small, fast Markdown notepad drawn with GPUI. It opens a
// text file for writing, a Markdown file as rendered preview with the source
// one keystroke away, and any image the preview points at. No telemetry, no
// network, one window.

use std::fs;
use std::path::{Path, PathBuf};

use gpui::prelude::*;
use gpui::{
    div, px, rgb, App, Application, Bounds, Context, FocusHandle, FontWeight, IntoElement,
    KeyDownEvent, MouseButton, ObjectFit, Render, Window, WindowBounds, WindowOptions,
};

const BG: u32 = 0x131313;
const PANEL: u32 = 0x1B1B1D;
const SIDEBAR: u32 = 0x171719;
const INK: u32 = 0xECF6F4;
const MUTED: u32 = 0x8A8A8E;
const ACCENT: u32 = 0x8BCAB5;

#[derive(Clone, Copy, PartialEq, Eq)]
enum Mode {
    Preview,
    Text,
    Image,
}

struct Document {
    path: Option<PathBuf>,
    text: String,
    cursor: usize,
    dirty: bool,
}

impl Document {
    fn welcome() -> Self {
        Self {
            path: None,
            text: "# nexiloop Notes\n\nOpen a file to begin.\n\n- Markdown preview, source and images\n- Ctrl+S saves, Ctrl+E switches mode\n".into(),
            cursor: 0,
            dirty: false,
        }
    }

    fn open(path: &Path) -> Self {
        let text = fs::read_to_string(path).unwrap_or_default();
        Self {
            path: Some(path.to_path_buf()),
            cursor: text.len(),
            text,
            dirty: false,
        }
    }

    fn line_of(&self, offset: usize) -> (usize, usize) {
        let before = &self.text[..offset.min(self.text.len())];
        let line = before.matches('\n').count();
        let start = before.rfind('\n').map(|index| index + 1).unwrap_or(0);
        (line, start)
    }

    fn save(&mut self) -> Result<(), String> {
        let Some(path) = self.path.clone() else {
            return Err("no file".into());
        };
        fs::write(&path, self.text.as_bytes()).map_err(|error| error.to_string())?;
        self.dirty = false;
        Ok(())
    }

    fn insert(&mut self, text: &str) {
        self.text.insert_str(self.cursor, text);
        self.cursor += text.len();
        self.dirty = true;
    }

    fn backspace(&mut self) {
        if self.cursor == 0 {
            return;
        }
        let mut index = self.cursor - 1;
        while index > 0 && !self.text.is_char_boundary(index) {
            index -= 1;
        }
        self.text.replace_range(index..self.cursor, "");
        self.cursor = index;
        self.dirty = true;
    }

    fn delete(&mut self) {
        if self.cursor >= self.text.len() {
            return;
        }
        let mut end = self.cursor + 1;
        while end < self.text.len() && !self.text.is_char_boundary(end) {
            end += 1;
        }
        self.text.replace_range(self.cursor..end, "");
        self.dirty = true;
    }

    fn move_left(&mut self) {
        let mut index = self.cursor;
        while index > 0 {
            index -= 1;
            if self.text.is_char_boundary(index) {
                break;
            }
        }
        self.cursor = index;
    }

    fn move_right(&mut self) {
        let mut index = self.cursor;
        while index < self.text.len() {
            index += 1;
            if self.text.is_char_boundary(index) {
                break;
            }
        }
        self.cursor = index;
    }

    fn move_vertical(&mut self, down: bool) {
        let (_, start) = self.line_of(self.cursor);
        let column = self.cursor - start;
        if down {
            let Some(offset) = self.text[self.cursor..].find('\n') else {
                return;
            };
            let next_start = self.cursor + offset + 1;
            let next_end = self.text[next_start..]
                .find('\n')
                .map(|index| next_start + index)
                .unwrap_or(self.text.len());
            self.cursor = nearest_boundary(&self.text, (next_start + column).min(next_end));
        } else if start > 0 {
            let previous_end = start - 1;
            let previous_start = self.text[..previous_end]
                .rfind('\n')
                .map(|index| index + 1)
                .unwrap_or(0);
            self.cursor = nearest_boundary(&self.text, (previous_start + column).min(previous_end));
        }
    }

    fn words(&self) -> usize {
        self.text.split_whitespace().count()
    }
}

fn nearest_boundary(text: &str, mut index: usize) -> usize {
    while index > 0 && !text.is_char_boundary(index) {
        index -= 1;
    }
    index
}

struct NotesApp {
    document: Document,
    mode: Mode,
    focus: FocusHandle,
    status: String,
    files: Vec<PathBuf>,
    focused: bool,
}

impl NotesApp {
    fn new(path: Option<PathBuf>, cx: &mut Context<Self>) -> Self {
        let document = match &path {
            Some(path) => Document::open(path),
            None => Document::welcome(),
        };
        let mode = match &path {
            Some(path) if is_image(path) => Mode::Image,
            _ => Mode::Preview,
        };
        Self {
            document,
            mode,
            focus: cx.focus_handle(),
            status: String::new(),
            files: scan_files(path.as_deref()),
            focused: false,
        }
    }

    fn set_file(&mut self, path: PathBuf) {
        self.document = Document::open(&path);
        self.mode = if is_image(&path) { Mode::Image } else { Mode::Preview };
        self.files = scan_files(Some(&path));
        self.status = format!("Opened {}", display_name(&path));
    }

    fn save(&mut self) {
        match self.document.save() {
            Ok(()) => self.status = "Saved".into(),
            Err(error) => self.status = format!("Cannot save: {error}"),
        }
    }

    fn key(&mut self, event: &KeyDownEvent, cx: &mut Context<Self>) {
        let key = event.keystroke.key.as_str();
        let control = event.keystroke.modifiers.control;
        if control {
            match key {
                "s" => self.save(),
                "e" => {
                    self.mode = match self.mode {
                        Mode::Preview => Mode::Text,
                        Mode::Text => Mode::Preview,
                        Mode::Image => Mode::Preview,
                    }
                }
                "q" => cx.quit(),
                _ => {}
            }
            cx.notify();
            return;
        }
        if self.mode != Mode::Text {
            if key == "escape" {
                cx.quit();
            }
            return;
        }
        match key {
            "backspace" => self.document.backspace(),
            "delete" => self.document.delete(),
            "left" => self.document.move_left(),
            "right" => self.document.move_right(),
            "up" => self.document.move_vertical(false),
            "down" => self.document.move_vertical(true),
            "enter" | "return" => self.document.insert("\n"),
            "space" => self.document.insert(" "),
            "tab" => self.document.insert("    "),
            _ => {
                if let Some(text) = &event.keystroke.key_char {
                    self.document.insert(text);
                }
            }
        }
        cx.notify();
    }
}

fn is_image(path: &Path) -> bool {
    matches!(
        path.extension().and_then(|value| value.to_str()).map(|value| value.to_ascii_lowercase()).as_deref(),
        Some("png" | "jpg" | "jpeg" | "webp" | "gif" | "bmp" | "svg" | "avif" | "heic" | "tiff")
    )
}

fn display_name(path: &Path) -> String {
    path.file_name().and_then(|value| value.to_str()).unwrap_or("Untitled").to_string()
}

fn scan_files(active: Option<&Path>) -> Vec<PathBuf> {
    let mut roots = Vec::new();
    if let Some(parent) = active.and_then(|path| path.parent()) {
        roots.push(parent.to_path_buf());
    }
    if let Some(home) = std::env::var_os("HOME") {
        roots.push(PathBuf::from(home).join("Documents"));
    }
    let mut files = Vec::new();
    for root in roots {
        let Ok(entries) = fs::read_dir(&root) else {
            continue;
        };
        for entry in entries.flatten() {
            let path = entry.path();
            if !path.is_file() {
                continue;
            }
            let name = display_name(&path).to_ascii_lowercase();
            let wanted = is_image(&path) || name.ends_with(".md") || name.ends_with(".txt") || name.ends_with(".markdown");
            if wanted && !files.contains(&path) {
                files.push(path);
            }
            if files.len() >= 24 {
                return files;
            }
        }
    }
    files
}

impl Render for NotesApp {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if !self.focused {
            self.focused = true;
            cx.defer_in(window, |this, window, _| window.focus(&this.focus));
        }
        let title = self
            .document
            .path
            .as_ref()
            .map(|path| display_name(path))
            .unwrap_or_else(|| "nexiloop Notes".into());
        let dirty = if self.document.dirty { " —" } else { "" };

        let sidebar = div()
            .id("sidebar")
            .w(px(196.))
            .h_full()
            .bg(rgb(SIDEBAR))
            .border_r_1()
            .border_color(rgb(0x262628))
            .flex()
            .flex_col()
            .py_2()
            .overflow_y_scroll()
            .children(self.files.iter().enumerate().map(|(index, path)| {
                let path = path.clone();
                let opened = path.clone();
                let active = self.document.path.as_deref() == Some(path.as_path());
                div()
                    .id(("file", index))
                    .px_3()
                    .py_1()
                    .text_sm()
                    .text_color(if active { rgb(ACCENT) } else { rgb(INK) })
                    .on_mouse_down(
                        MouseButton::Left,
                        cx.listener(move |this, _, _, cx| {
                            this.set_file(opened.clone());
                            cx.notify();
                        }),
                    )
                    .child(display_name(&path))
            }));

        let body: gpui::AnyElement = match self.mode {
            Mode::Image => {
                let path = self.document.path.clone().unwrap_or_default();
                div()
                    .size_full()
                    .p_4()
                    .child(gpui::img(path).object_fit(ObjectFit::Contain).max_w_full().max_h_full())
                    .into_any_element()
            }
            Mode::Preview => div()
                .id("preview")
                .size_full()
                .overflow_y_scroll()
                .px_8()
                .py_6()
                .flex()
                .flex_col()
                .gap_2()
                .children(markdown_lines(&self.document))
                .into_any_element(),
            Mode::Text => div()
                .id("source")
                .size_full()
                .overflow_y_scroll()
                .px_6()
                .py_4()
                .flex()
                .flex_col()
                .children(source_lines(&self.document))
                .into_any_element(),
        };

        let status = if self.status.is_empty() {
            format!(
                "{} · {} words · {} bytes · {}",
                match self.mode {
                    Mode::Preview => "Preview",
                    Mode::Text => "Source",
                    Mode::Image => "Image",
                },
                self.document.words(),
                self.document.text.len(),
                self.document.path.as_ref().map(|path| path.display().to_string()).unwrap_or_default()
            )
        } else {
            self.status.clone()
        };

        div()
            .track_focus(&self.focus)
            .on_mouse_down(
                MouseButton::Left,
                cx.listener(|this, _, window, _| window.focus(&this.focus)),
            )
            .on_key_down(cx.listener(|this, event: &KeyDownEvent, _, cx| this.key(event, cx)))
            .size_full()
            .bg(rgb(BG))
            .text_color(rgb(INK))
            .flex()
            .flex_col()
            .child(
                div()
                    .h(px(44.))
                    .w_full()
                    .px_4()
                    .flex()
                    .items_center()
                    .justify_between()
                    .border_b_1()
                    .border_color(rgb(0x262628))
                    .child(
                        div()
                            .flex()
                            .items_center()
                            .gap_2()
                            .child(div().text_sm().font_weight(FontWeight::BOLD).child(title))
                            .child(div().text_sm().text_color(rgb(MUTED)).child(dirty)),
                    )
                    .child(
                        div()
                            .flex()
                            .items_center()
                            .gap_2()
                            .children([Mode::Preview, Mode::Text, Mode::Image].into_iter().enumerate().map(
                                |(index, mode)| {
                                    let label = match mode {
                                        Mode::Preview => "Preview",
                                        Mode::Text => "Source",
                                        Mode::Image => "Image",
                                    };
                                    div()
                                        .id(("mode", index))
                                        .px_3()
                                        .py_1()
                                        .rounded_md()
                                        .text_xs()
                                        .bg(if self.mode == mode { rgb(0x2A2A2D) } else { rgb(0x1B1B1D) })
                                        .text_color(if self.mode == mode { rgb(ACCENT) } else { rgb(MUTED) })
                                        .on_mouse_down(
                                            MouseButton::Left,
                                            cx.listener(move |this, _, _, cx| {
                                                this.mode = mode;
                                                cx.notify();
                                            }),
                                        )
                                        .child(label)
                                },
                            )),
                    ),
            )
            .child(
                div()
                    .flex_1()
                    .min_h_0()
                    .w_full()
                    .flex()
                    .child(sidebar)
                    .child(div().flex_1().min_w_0().h_full().child(body)),
            )
            .child(
                div()
                    .h(px(24.))
                    .w_full()
                    .px_4()
                    .flex()
                    .items_center()
                    .bg(rgb(PANEL))
                    .text_xs()
                    .text_color(rgb(MUTED))
                    .child(status),
            )
    }
}

fn markdown_lines(document: &Document) -> Vec<gpui::AnyElement> {
    let mut elements = Vec::new();
    let mut in_code = false;
    for line in document.text.lines() {
        if line.trim_start().starts_with("```") {
            in_code = !in_code;
            elements.push(
                div()
                    .text_xs()
                    .text_color(rgb(MUTED))
                    .child(if in_code { "code" } else { " " })
                    .into_any_element(),
            );
            continue;
        }
        if in_code {
            elements.push(
                div()
                    .w_full()
                    .rounded_md()
                    .bg(rgb(0x0B3535))
                    .px_3()
                    .py_1()
                    .text_sm()
                    .child(line.to_string())
                    .into_any_element(),
            );
            continue;
        }
        let element = if let Some(rest) = line.strip_prefix("### ") {
            div().text_lg().font_weight(FontWeight::BOLD).child(rest.to_string())
        } else if let Some(rest) = line.strip_prefix("## ") {
            div().text_xl().font_weight(FontWeight::BOLD).child(rest.to_string())
        } else if let Some(rest) = line.strip_prefix("# ") {
            div().text_2xl().font_weight(FontWeight::BOLD).child(rest.to_string())
        } else if let Some(rest) = line.strip_prefix("> ") {
            div()
                .border_l_2()
                .border_color(rgb(ACCENT))
                .pl_3()
                .text_sm()
                .text_color(rgb(MUTED))
                .child(rest.to_string())
        } else if let Some(rest) = line.strip_prefix("- ") {
            div().flex().gap_2().text_sm().child(div().text_color(rgb(ACCENT)).child("•")).child(rest.to_string())
        } else if let Some((alt, target)) = image_reference(line) {
            let path = resolve_image(document, target);
            div()
                .flex()
                .flex_col()
                .gap_1()
                .child(div().text_xs().text_color(rgb(MUTED)).child(alt.to_string()))
                .child(gpui::img(path).object_fit(ObjectFit::Contain).max_w_full().max_h(px(420.)))
        } else {
            div().text_sm().child(strip_emphasis(line))
        };
        elements.push(element.into_any_element());
    }
    elements
}

fn source_lines(document: &Document) -> Vec<gpui::AnyElement> {
    let (cursor_line, line_start) = document.line_of(document.cursor);
    let mut elements = Vec::new();
    let mut offset = 0usize;
    for (index, line) in document.text.split('\n').enumerate() {
        let start = offset;
        offset += line.len() + 1;
        let mut row = div().flex().items_center().h(px(19.)).text_sm();
        if index == cursor_line {
            let column = document.cursor.saturating_sub(line_start).min(line.len());
            let before = &line[..nearest_boundary(line, column)];
            let after = &line[nearest_boundary(line, column)..];
            row = row
                .child(div().text_color(rgb(INK)).child(before.to_string()))
                .child(div().w(px(2.)).h(px(16.)).bg(rgb(ACCENT)))
                .child(div().text_color(rgb(INK)).child(after.to_string()));
        } else {
            row = row.child(div().text_color(rgb(INK)).child(line.to_string()));
        }
        let _ = start;
        elements.push(row.into_any_element());
    }
    elements
}

fn strip_emphasis(line: &str) -> String {
    line.replace("**", "").replace("__", "").replace('`', "")
}

fn image_reference(line: &str) -> Option<(&str, &str)> {
    let start = line.find("![")?;
    let middle = line[start..].find("](")? + start;
    let end = line[middle + 2..].find(')')? + middle + 2;
    Some((&line[start + 2..middle], &line[middle + 2..end]))
}

fn resolve_image(document: &Document, target: &str) -> PathBuf {
    let path = Path::new(target);
    if path.is_absolute() {
        return path.to_path_buf();
    }
    match document.path.as_ref().and_then(|path| path.parent()) {
        Some(parent) => parent.join(path),
        None => path.to_path_buf(),
    }
}

fn main() {
    let path = std::env::args().nth(1).map(PathBuf::from);
    Application::new().run(move |cx: &mut App| {
        let bounds = Bounds::centered(None, gpui::size(px(960.), px(640.)), cx);
        cx.open_window(
            WindowOptions {
                window_bounds: Some(WindowBounds::Windowed(bounds)),
                titlebar: None,
                ..Default::default()
            },
            |_window, cx| cx.new(|cx| NotesApp::new(path.clone(), cx)),
        )
        .expect("window");
        cx.activate(true);
    });
}
