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
const WARN: u32 = 0xF5C46B;
const ERR_BG: u32 = 0x2A181A;
const ERR_FG: u32 = 0xFF7A6B;
const NL_BADGE: u32 = 0x2B3550;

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

    fn find_next(&mut self, query: &str) -> bool {
        if query.is_empty() {
            return false;
        }
        let start = nearest_boundary(&self.text, self.cursor);
        let found = self.text[start..]
            .find(query)
            .map(|o| start + o)
            .or_else(|| self.text.find(query));
        if let Some(pos) = found {
            self.cursor = pos + query.len();
            true
        } else {
            false
        }
    }

    fn replace_all(&mut self, query: &str, replacement: &str) -> usize {
        if query.is_empty() {
            return 0;
        }
        let count = self.text.matches(query).count();
        if count > 0 {
            self.text = self.text.replace(query, replacement);
            self.cursor = self.cursor.min(self.text.len());
            self.dirty = true;
        }
        count
    }
}

fn nearest_boundary(text: &str, mut index: usize) -> usize {
    while index > 0 && !text.is_char_boundary(index) {
        index -= 1;
    }
    index
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum BarMode {
    None,
    Find,
    Replace,
    OpenPath,
    SaveAsPath,
}

struct NotesApp {
    document: Document,
    mode: Mode,
    focus: FocusHandle,
    status: String,
    files: Vec<PathBuf>,
    focused: bool,
    confirm_quit: bool,
    confirm_discard: bool,
    bar: BarMode,
    find_query: String,
    replace_query: String,
    path_input: String,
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
            confirm_quit: false,
            confirm_discard: false,
            bar: BarMode::None,
            find_query: String::new(),
            replace_query: String::new(),
            path_input: String::new(),
        }
    }

    fn default_save_path(&self) -> PathBuf {
        if let Some(p) = &self.document.path {
            return p.clone();
        }
        let docs = std::env::var_os("HOME")
            .map(|h| PathBuf::from(h).join("Documents"))
            .unwrap_or_else(|| PathBuf::from("/tmp"));
        docs.join("note.md")
    }

    fn new_note(&mut self) {
        if self.document.dirty && !self.confirm_discard {
            self.confirm_discard = true;
            self.status = "Unsaved changes — press Ctrl+S to save or Ctrl+N again to discard".into();
            return;
        }
        self.confirm_discard = false;
        self.confirm_quit = false;
        self.document = Document {
            path: None,
            text: "# New Note\n\n".into(),
            cursor: 12,
            dirty: false,
        };
        self.mode = Mode::Text;
        self.status = "New untitled note".into();
    }

    fn open_path_prompt(&mut self) {
        self.bar = BarMode::OpenPath;
        self.path_input = self
            .document
            .path
            .as_ref()
            .and_then(|p| p.parent())
            .map(|p| p.display().to_string())
            .unwrap_or_else(|| {
                std::env::var_os("HOME")
                    .map(|h| PathBuf::from(h).join("Documents").display().to_string())
                    .unwrap_or_default()
            });
    }

    fn save_as_prompt(&mut self) {
        self.bar = BarMode::SaveAsPath;
        self.path_input = self.default_save_path().display().to_string();
    }

    fn set_file(&mut self, path: PathBuf) {
        self.document = Document::open(&path);
        self.mode = if is_image(&path) { Mode::Image } else { Mode::Preview };
        self.files = scan_files(Some(&path));
        self.confirm_quit = false;
        self.confirm_discard = false;
        self.bar = BarMode::None;
        self.status = format!("Opened {}", display_name(&path));
    }

    fn save(&mut self) {
        if self.document.path.is_none() {
            self.save_as_prompt();
            return;
        }
        match self.document.save() {
            Ok(()) => {
                self.confirm_quit = false;
                self.confirm_discard = false;
                self.status = "Saved".into();
            }
            Err(error) => self.status = format!("Cannot save: {error}"),
        }
    }

    fn key(&mut self, event: &KeyDownEvent, cx: &mut Context<Self>) {
        let key = event.keystroke.key.as_str();
        let control = event.keystroke.modifiers.control;
        let shift = event.keystroke.modifiers.shift;
        if control {
            match key {
                "n" => self.new_note(),
                "o" => self.open_path_prompt(),
                "f" => {
                    self.bar = if self.bar == BarMode::Find { BarMode::None } else { BarMode::Find };
                }
                "h" => self.bar = BarMode::Replace,
                "s" if shift => self.save_as_prompt(),
                "s" => self.save(),
                "e" => {
                    self.mode = match self.mode {
                        Mode::Preview => Mode::Text,
                        Mode::Text => Mode::Preview,
                        Mode::Image => Mode::Preview,
                    }
                }
                "q" => {
                    if self.document.dirty && !self.confirm_quit {
                        self.confirm_quit = true;
                        self.status = "Unsaved changes — press Ctrl+S to save or Ctrl+Q again to quit".into();
                    } else {
                        cx.quit();
                    }
                }
                "enter" | "return" if self.bar == BarMode::Find || self.bar == BarMode::Replace => {
                    let count = self.document.replace_all(&self.find_query.clone(), &self.replace_query.clone());
                    self.status = format!("Replaced {count} match(es)");
                }
                _ => {}
            }
            cx.notify();
            return;
        }

        if self.bar != BarMode::None {
            match key {
                "escape" => self.bar = BarMode::None,
                "tab" if self.bar == BarMode::Find => self.bar = BarMode::Replace,
                "tab" if self.bar == BarMode::Replace => self.bar = BarMode::Find,
                "backspace" => {
                    let buf = match self.bar {
                        BarMode::Find => &mut self.find_query,
                        BarMode::Replace => &mut self.replace_query,
                        BarMode::OpenPath | BarMode::SaveAsPath => &mut self.path_input,
                        BarMode::None => unreachable!(),
                    };
                    buf.pop();
                }
                "enter" | "return" => match self.bar {
                    BarMode::Find | BarMode::Replace => {
                        let q = self.find_query.clone();
                        if !self.document.find_next(&q) {
                            self.status = format!("No match for \"{q}\"");
                        } else {
                            self.mode = Mode::Text;
                            self.status = format!("Found \"{q}\"");
                        }
                    }
                    BarMode::OpenPath => {
                        let p = PathBuf::from(self.path_input.trim());
                        if p.is_file() {
                            self.set_file(p);
                        } else {
                            self.status = format!("File not found: {}", p.display());
                        }
                    }
                    BarMode::SaveAsPath => {
                        let p = PathBuf::from(self.path_input.trim());
                        if !self.path_input.trim().is_empty() {
                            if let Some(parent) = p.parent() {
                                let _ = fs::create_dir_all(parent);
                            }
                            self.document.path = Some(p.clone());
                            self.save();
                            self.files = scan_files(Some(&p));
                            self.bar = BarMode::None;
                        }
                    }
                    BarMode::None => {}
                },
                "space" => match self.bar {
                    BarMode::Find => self.find_query.push(' '),
                    BarMode::Replace => self.replace_query.push(' '),
                    BarMode::OpenPath | BarMode::SaveAsPath => self.path_input.push(' '),
                    BarMode::None => {}
                },
                _ => {
                    if let Some(text) = &event.keystroke.key_char {
                        match self.bar {
                            BarMode::Find => self.find_query.push_str(text),
                            BarMode::Replace => self.replace_query.push_str(text),
                            BarMode::OpenPath | BarMode::SaveAsPath => self.path_input.push_str(text),
                            BarMode::None => {}
                        }
                    }
                }
            }
            cx.notify();
            return;
        }

        if self.mode != Mode::Text {
            if key == "escape" {
                if self.document.dirty && !self.confirm_quit {
                    self.confirm_quit = true;
                    self.status = "Unsaved changes — press Ctrl+S to save or Esc again to quit".into();
                } else {
                    cx.quit();
                }
            }
            cx.notify();
            return;
        }
        self.confirm_quit = false;
        self.confirm_discard = false;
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
        let dirty = if self.document.dirty { " ● Unsaved" } else { "" };

        let action_bar = match self.bar {
            BarMode::None => None,
            BarMode::Find | BarMode::Replace => Some(
                div()
                    .h(px(36.))
                    .w_full()
                    .px_4()
                    .flex()
                    .items_center()
                    .gap_2()
                    .bg(rgb(PANEL))
                    .border_b_1()
                    .border_color(rgb(0x262628))
                    .child(div().text_xs().text_color(rgb(MUTED)).child("Find:"))
                    .child(
                        div()
                            .px_2()
                            .py_1()
                            .rounded_md()
                            .bg(rgb(BG))
                            .text_xs()
                            .text_color(rgb(INK))
                            .child(if self.find_query.is_empty() { "type query…".to_string() } else { self.find_query.clone() }),
                    )
                    .child(div().text_xs().text_color(rgb(MUTED)).child("Replace:"))
                    .child(
                        div()
                            .px_2()
                            .py_1()
                            .rounded_md()
                            .bg(rgb(BG))
                            .text_xs()
                            .text_color(rgb(INK))
                            .child(if self.replace_query.is_empty() { "replacement…".to_string() } else { self.replace_query.clone() }),
                    )
                    .child(
                        div()
                            .id("replace-all")
                            .px_2()
                            .py_1()
                            .rounded_md()
                            .bg(rgb(0x2A2A2D))
                            .text_xs()
                            .text_color(rgb(ACCENT))
                            .on_mouse_down(
                                MouseButton::Left,
                                cx.listener(|this, _, _, cx| {
                                    let q = this.find_query.clone();
                                    let r = this.replace_query.clone();
                                    let n = this.document.replace_all(&q, &r);
                                    this.status = format!("Replaced {n} match(es)");
                                    cx.notify();
                                }),
                            )
                            .child("Replace All"),
                    ),
            ),
            BarMode::OpenPath | BarMode::SaveAsPath => {
                let heading = if self.bar == BarMode::OpenPath { "Open Path:" } else { "Save As:" };
                Some(
                    div()
                        .h(px(36.))
                        .w_full()
                        .px_4()
                        .flex()
                        .items_center()
                        .gap_2()
                        .bg(rgb(PANEL))
                        .border_b_1()
                        .border_color(rgb(0x262628))
                        .child(div().text_xs().text_color(rgb(ACCENT)).child(heading))
                        .child(
                            div()
                                .flex_1()
                                .px_2()
                                .py_1()
                                .rounded_md()
                                .bg(rgb(BG))
                                .text_xs()
                                .text_color(rgb(INK))
                                .child(self.path_input.clone()),
                        ),
                )
            }
        };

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
                if path.exists() {
                    div()
                        .size_full()
                        .p_4()
                        .child(gpui::img(path).object_fit(ObjectFit::Contain).max_w_full().max_h_full())
                        .into_any_element()
                } else {
                    div()
                        .m_4()
                        .p_4()
                        .rounded_md()
                        .bg(rgb(ERR_BG))
                        .border_1()
                        .border_color(rgb(ERR_FG))
                        .text_sm()
                        .text_color(rgb(ERR_FG))
                        .child(format!("Image not found: {}", path.display()))
                        .into_any_element()
                }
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
                            .child(
                                div()
                                    .w(px(22.))
                                    .h(px(22.))
                                    .rounded_md()
                                    .bg(rgb(NL_BADGE))
                                    .flex()
                                    .items_center()
                                    .justify_center()
                                    .text_xs()
                                    .font_weight(FontWeight::BOLD)
                                    .text_color(rgb(0xFFFFFF))
                                    .child("nL"),
                            )
                            .child(div().text_sm().font_weight(FontWeight::BOLD).child(title))
                            .child(div().text_xs().text_color(rgb(WARN)).child(dirty)),
                    )
                    .child(
                        div()
                            .flex()
                            .items_center()
                            .gap_2()
                            .child(
                                div()
                                    .id("btn-new")
                                    .px_2()
                                    .py_1()
                                    .rounded_md()
                                    .bg(rgb(0x1B1B1D))
                                    .text_xs()
                                    .text_color(rgb(MUTED))
                                    .on_mouse_down(MouseButton::Left, cx.listener(|this, _, _, cx| {
                                        this.new_note();
                                        cx.notify();
                                    }))
                                    .child("New"),
                            )
                            .child(
                                div()
                                    .id("btn-open")
                                    .px_2()
                                    .py_1()
                                    .rounded_md()
                                    .bg(rgb(0x1B1B1D))
                                    .text_xs()
                                    .text_color(rgb(MUTED))
                                    .on_mouse_down(MouseButton::Left, cx.listener(|this, _, _, cx| {
                                        this.open_path_prompt();
                                        cx.notify();
                                    }))
                                    .child("Open"),
                            )
                            .child(
                                div()
                                    .id("btn-save-as")
                                    .px_2()
                                    .py_1()
                                    .rounded_md()
                                    .bg(rgb(0x1B1B1D))
                                    .text_xs()
                                    .text_color(rgb(MUTED))
                                    .on_mouse_down(MouseButton::Left, cx.listener(|this, _, _, cx| {
                                        this.save_as_prompt();
                                        cx.notify();
                                    }))
                                    .child("Save As"),
                            )
                            .child(
                                div()
                                    .id("btn-find")
                                    .px_2()
                                    .py_1()
                                    .rounded_md()
                                    .bg(rgb(0x1B1B1D))
                                    .text_xs()
                                    .text_color(rgb(MUTED))
                                    .on_mouse_down(MouseButton::Left, cx.listener(|this, _, _, cx| {
                                        this.bar = if this.bar == BarMode::Find { BarMode::None } else { BarMode::Find };
                                        cx.notify();
                                    }))
                                    .child("Find"),
                            )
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
            .children(action_bar)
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
            if path.exists() {
                div()
                    .flex()
                    .flex_col()
                    .gap_1()
                    .child(div().text_xs().text_color(rgb(MUTED)).child(alt.to_string()))
                    .child(gpui::img(path).object_fit(ObjectFit::Contain).max_w_full().max_h(px(420.)))
            } else {
                div()
                    .rounded_md()
                    .bg(rgb(ERR_BG))
                    .border_1()
                    .border_color(rgb(ERR_FG))
                    .px_3()
                    .py_2()
                    .text_xs()
                    .text_color(rgb(ERR_FG))
                    .child(format!("Missing image ({alt}): {}", path.display()))
            }
        } else {
            div().text_sm().child(strip_emphasis(line))
        };
        elements.push(element.into_any_element());
    }
    elements
}

fn source_lines(document: &Document) -> Vec<gpui::AnyElement> {
    let (cursor_line, line_start) = document.line_of(document.cursor);
    let lines: Vec<&str> = document.text.split('\n').collect();
    let total = lines.len();
    let (win_start, win_end) = if total > 240 {
        let s = cursor_line.saturating_sub(100);
        let e = (s + 220).min(total);
        (s, e)
    } else {
        (0, total)
    };
    let mut elements = Vec::new();
    if win_start > 0 {
        elements.push(
            div()
                .text_xs()
                .text_color(rgb(MUTED))
                .child(format!("… {win_start} lines above …"))
                .into_any_element(),
        );
    }
    for (index, line) in lines.iter().enumerate().take(win_end).skip(win_start) {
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
            row = row.child(div().text_color(rgb(INK)).child((*line).to_string()));
        }
        elements.push(row.into_any_element());
    }
    if win_end < total {
        elements.push(
            div()
                .text_xs()
                .text_color(rgb(MUTED))
                .child(format!("… {} lines below …", total - win_end))
                .into_any_element(),
        );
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn document_edit_find_replace_and_save() {
        let dir = std::env::temp_dir().join(format!("nx-notes-test-{}", std::process::id()));
        let _ = fs::remove_dir_all(&dir);
        fs::create_dir_all(&dir).unwrap();
        let file = dir.join("note.md");
        let mut doc = Document::welcome();
        doc.path = Some(file.clone());
        assert!(!doc.dirty);
        doc.insert("\nHello Cutefish\nHello Cutefish\n");
        assert!(doc.dirty);
        let hits = doc.replace_all("Cutefish", "nexiloopOS");
        assert_eq!(hits, 2);
        assert!(doc.find_next("nexiloopOS"));
        doc.save().unwrap();
        assert!(!doc.dirty);
        let reloaded = Document::open(&file);
        assert!(reloaded.text.contains("Hello nexiloopOS"));
        let _ = fs::remove_dir_all(&dir);
    }

    #[test]
    fn resolves_relative_and_missing_images() {
        let doc = Document {
            path: Some(PathBuf::from("/tmp/notes-dir/readme.md")),
            text: "![Shot](pic.png)".into(),
            cursor: 0,
            dirty: false,
        };
        let (alt, tgt) = image_reference(&doc.text).unwrap();
        assert_eq!(alt, "Shot");
        assert_eq!(resolve_image(&doc, tgt), PathBuf::from("/tmp/notes-dir/pic.png"));
    }
}
