#!/usr/bin/env python3
"""Apply Dove's icon library to nexiloopOS.

Dove (github.com/PupppyLoverr/Dove, Apache-2.0) draws its interface with the
K22 icon pack v5 (apps/dove/assets/icons) and its file types with Symbols by
Miguel Solorio (MIT, apps/dove/assets/file-icons). Copies of both live beside
this script (k22/, symbols/). This script writes them into:

  * the notch:      os/nexiloop/island/assets/icons/k22/<solar-name>.svg
                    (island_kit falls back to the Solar file for names not here)
  * the toolkit:    os/cutefish/toolkit/data/icons (chevrons, search, window glyphs...)
  * the top bar and Control Centre: os/cutefish/compositor/data/shell/...
  * Settings' sidebar glyphs
  * the Cutefish freedesktop theme: */symbolic (K22) and mimetypes/scalable
    (a page card with the Symbols glyph); anything unmapped keeps its old icon,
    then hicolor/breeze via Inherits.

Run from the repo root: python3 os/nexiloop/dove-icons/apply.py
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "../../.."))
K22 = os.path.join(HERE, "k22")
SYM = os.path.join(HERE, "symbols")

def k22_body(name):
    src = open(os.path.join(K22, name + ".svg")).read()
    m = re.search(r"<svg([^>]*)>(.*)</svg>", src, re.S)
    attrs, body = m.group(1), m.group(2)
    keep = []
    for a in ("fill", "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin"):
        v = re.search(r'\s%s="([^"]*)"' % a, attrs)
        if v:
            keep.append('%s="%s"' % (a, v.group(1)))
    vb = re.search(r'viewBox="([^"]*)"', attrs).group(1)
    return vb, " ".join(keep), body

def k22_svg(name, color="currentColor", size=None, scheme=False):
    vb, gattrs, body = k22_body(name)
    w = h = size or vb.split()[2]
    if scheme:
        # freedesktop symbolic: recoloured through the ColorScheme-Text class
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%s" height="%s" viewBox="%s">'
                '<style id="current-color-scheme" type="text/css">.ColorScheme-Text{color:#363636;}</style>'
                '<g class="ColorScheme-Text" %s>%s</g></svg>\n' % (w, h, vb, gattrs, body))
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="%s" height="%s" viewBox="%s" color="%s">'
            '<g %s>%s</g></svg>\n' % (w, h, vb, color, gattrs, body))

def orig_info(path):
    """(width, colour) of the file being replaced, so tinting and sizes stay as they were."""
    s = open(path).read()
    w = re.search(r'<svg[^>]*\swidth="([0-9.]+)', s)
    c = re.findall(r'#[0-9a-fA-F]{6}\b|#[0-9a-fA-F]{3}\b', s)
    col = c[0] if c else "#000000"
    if "currentColor" in s and not c:
        col = "currentColor"
    return (w.group(1) if w else None), col

def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(data)

# ---- the notch (Solar name -> K22) ------------------------------------------------------------
ISLAND = {
    "add-circle-linear": "add-circle", "add-folder-linear": "folder-add", "add-square-linear": "plus",
    "alarm-linear": "alarm", "alt-arrow-down-linear": "alt-arrow-down", "alt-arrow-left-linear": "alt-arrow-left",
    "alt-arrow-right-linear": "alt-arrow-right", "archive-minimalistic-linear": "archive-minimalistic",
    "bell-linear": "bell", "calendar-add-linear": "calendar", "calendar-bold": "calendar", "calendar-linear": "calendar",
    "chart-2-linear": "chart", "chat-round-line-bold": "chat-round-line", "chat-round-line-linear": "chat-round-line",
    "clipboard-text-bold": "clipboard-list", "clipboard-text-linear": "clipboard-list",
    "clock-circle-linear": "clock-circle", "close-circle-linear": "close-circle", "close-square-linear": "close",
    "cloud-bold": "cloud", "cpu-bold": "model", "cpu-linear": "model", "danger-triangle-bold": "danger-triangle",
    "display-linear": "monitor", "document-linear": "document", "eraser-bold": "eraser", "eraser-linear": "eraser",
    "eye-closed-linear": "eye-closed", "eye-linear": "eye", "file-text-linear": "note-text", "folder-linear": "folder",
    "folder-with-files-linear": "folder-with-files", "gallery-linear": "gallery", "graph-up-linear": "chart",
    "home-2-bold": "home", "home-2-linear": "home", "inbox-archive-bold": "tray", "inbox-archive-linear": "tray",
    "keyboard-linear": "keyboard", "laptop-minimalistic-linear": "laptop", "layers-linear": "layers",
    "list-linear": "list", "magic-stick-3-bold": "magic-stick-3", "magic-stick-3-linear": "magic-stick-3",
    "magnifer-linear": "magnifer", "maximize-square-minimalistic-linear": "window-maximize",
    "minimize-square-minimalistic-linear": "window-minimize", "menu-dots-bold": "more-horizontal",
    "menu-dots-linear": "more-horizontal", "microphone-2-bold": "microphone-2", "microphone-2-linear": "microphone-2",
    "moon-bold": "moon", "moon-sleep-linear": "moon", "music-note-2-bold": "music-note", "music-note-2-linear": "music-note",
    "notes-bold": "note-text", "notes-linear": "note-text", "pause-bold": "media-pause", "pin-bold": "pin",
    "pin-linear": "pin", "play-bold": "media-play", "play-circle-bold": "action-play",
    "playlist-minimalistic-linear": "list", "programming-linear": "code", "repeat-linear": "repeat-play",
    "restart-linear": "restart", "rewind-back-bold": "media-previous", "rewind-forward-bold": "media-next",
    "scanner-linear": "screen-capture", "settings-linear": "settings", "shuffle-linear": "media-shuffle",
    "smartphone-linear": "smartphone", "sort-vertical-linear": "sort-vertical", "ssd-round-linear": "hard-drive",
    "star-bold": "star-bold", "star-linear": "star", "stopwatch-bold": "timer", "stopwatch-linear": "timer",
    "sun-2-bold": "sun", "sun-bold": "sun", "sun-linear": "sun", "tag-bold": "tag", "tag-linear": "tag",
    "text-selection-linear": "text-cursor", "trash-bin-minimalistic-bold": "trash-bin-minimalistic",
    "trash-bin-minimalistic-linear": "trash-bin-minimalistic", "volume-loud-bold": "volume-loud",
    "volume-loud-linear": "volume-loud", "widget-4-bold": "widget", "widget-4-linear": "widget",
    "widget-add-linear": "widget-add", "window-frame-linear": "window-restore",
}

# ---- toolkit / shell / settings glyphs (file stem -> K22) --------------------------------------
TOOLKIT = {
    "angle-right": "alt-arrow-right", "audio-volume-high": "volume-loud", "check": "check",
    "chevron-down": "alt-arrow-down", "chevron-down-small": "alt-arrow-down", "chevron-left": "alt-arrow-left",
    "chevron-left-small": "alt-arrow-left", "chevron-right": "alt-arrow-right", "chevron-right-small": "alt-arrow-right",
    "chevron-up": "alt-arrow-up", "chevron-up-small": "alt-arrow-up", "clear": "close-circle", "close": "close",
    "download": "download", "folder": "folder", "grid": "widget", "image": "gallery", "info": "info-circle",
    "list": "list", "refresh": "refresh", "search": "magnifer", "sidebar": "sidebar", "stop": "stop",
    "window-add": "plus", "window-menu": "menu",
}
SHELL = {  # compositor/data/shell and its menubar/controlcenter light+dark copies
    "microphone": "microphone", "microphone-muted": "microphone-off", "brightness": "sun", "dark-mode": "moon",
    "do-not-disturb": "moon", "control": "tuning", "audio-volume-high-symbolic": "volume-loud",
    "media-playback-pause-symbolic": "media-pause", "media-playback-start-symbolic": "media-play",
    "media-skip-backward-symbolic": "media-previous", "media-skip-forward-symbolic": "media-next",
    "stage-manager": "layout-three-pane",
}
SETTINGS = {
    "about": "info-circle", "accounts": "user", "appearance": "customize", "datetime": "clock-circle",
    "defaultapps": "widget", "display": "monitor", "general": "settings", "globe": "globe", "globe-grid": "global",
    "icontheme": "widget-add", "keyboard": "keyboard", "menubar": "menu", "notifications": "bell", "power": "bolt",
    "proxy": "shield-check", "softwareupdate": "download", "sound": "volume-loud", "touchscreen": "smartphone",
    "wallpaper": "gallery", "network": "link",
}

# ---- freedesktop symbolic names (dir, name) -> K22 --------------------------------------------
SYMBOLIC = {
    "actions": {
        "alarm": "alarm", "call-start": "phone", "contact-new": "user", "document-edit": "pen",
        "document-open-recent": "clock-circle", "edit-delete": "trash-bin-minimalistic", "edit-find": "magnifer",
        "edit-flag": "tag", "go-down": "arrow-down", "go-next": "alt-arrow-right", "go-previous": "alt-arrow-left",
        "go-up": "arrow-up", "insert-text": "text-cursor", "list-add": "plus", "list-remove": "window-minimize",
        "mail-message-new": "pen-new-square", "media-playback-pause": "media-pause",
        "media-playback-start": "media-play", "media-playback-stop": "stop", "media-seek-backward": "media-previous",
        "media-seek-forward": "media-next", "media-skip-backward": "media-previous", "media-skip-forward": "media-next",
        "object-rotate-left": "undo", "object-select": "check", "pan-end": "alt-arrow-right",
        "pan-start": "alt-arrow-left", "pane-hide": "sidebar", "process-stop": "close-circle", "tag": "tag",
        "view-grid": "widget", "view-list": "list", "view-list-bullet": "list", "view-more": "more-horizontal",
        "view-refresh": "refresh", "view-fullscreen": "expand-arrows", "view-restore": "collapse-arrows",
        "view-reveal": "eye", "window-close": "close", "window-maximize": "window-maximize",
        "window-minimize": "window-minimize", "window-restore": "window-restore",
        # new names, not in the old theme
        "edit-copy": "copy", "edit-paste": "clipboard", "edit-undo": "undo", "edit-clear": "eraser",
        "document-save": "floppy-disk", "document-new": "document-add", "document-open": "folder",
        "document-send": "send", "open-menu": "menu", "view-more-horizontal": "more-horizontal",
        "system-search": "magnifer", "go-home": "home", "go-down-search": "alt-arrow-down",
        "list-drag-handle": "drag-handle", "view-sort-ascending": "sort", "view-sort-descending": "sort-vertical",
        "find-location": "compass", "mark-location": "pin", "media-playlist-shuffle": "media-shuffle",
        "media-playlist-repeat": "repeat-play", "mail-attachment": "paperclip", "insert-link": "link",
        "folder-new": "folder-add", "bookmark-new": "star", "send-to": "upload", "emblem-system": "settings",
    },
    "places": {
        "document-open-recent": "clock-circle", "folder-download": "download", "folder-new": "folder-add",
        "folder": "folder", "user-bookmarks": "star", "user-home": "home", "user-trash": "trash-bin-minimalistic",
        "folder-documents": "document", "folder-pictures": "gallery", "folder-music": "music-note",
        "folder-videos": "media-play", "user-desktop": "monitor", "network-server": "server",
        "folder-remote": "cloud", "network-workgroup": "global", "folder-publicshare": "users-group",
        "folder-templates": "file-tree", "starred": "star-bold",
    },
    "status": {
        "alarm": "alarm", "audio-volume-high": "volume-loud", "dialog-information": "info-circle",
        "dialog-error": "close-circle", "dialog-warning": "danger-triangle", "avatar-default": "user",
        "audio-input-microphone-muted": "microphone-off", "network-wireless-offline": "wifi-off",
        "weather-clear": "sun", "weather-clear-night": "moon", "weather-overcast": "cloud",
        "changes-allow": "eye", "changes-prevent": "eye-closed", "mail-unread": "bell",
    },
    "devices": {
        "computer": "laptop", "phone": "smartphone", "drive-harddisk": "hard-drive", "video-display": "monitor",
        "input-keyboard": "keyboard", "audio-input-microphone": "microphone", "network-server": "server",
    },
    "apps": {
        "utilities-terminal": "terminal", "preferences-system": "settings", "system-file-manager": "folder",
        "web-browser": "globe", "accessories-text-editor": "note-text", "utilities-system-monitor": "chart",
    },
}

# ---- mimetypes -> Symbols glyph on a page card -----------------------------------------------
MIME = {
    "text-plain": "text", "text-x-generic": "text", "text-markdown": "markdown", "text-x-markdown": "markdown",
    "application-json": "brackets-yellow", "text-x-python": "python", "text-x-python3": "python", "text-x-rust": "rust", "text-rust": "rust", "text-x-csv": "csv", "application-csv": "csv",
    "application-javascript": "js", "text-javascript": "js", "application-x-javascript": "js",
    "text-x-typescript": "ts", "application-typescript": "ts", "text-html": "code-orange", "text-css": "code-blue",
    "application-x-shellscript": "shell", "text-x-script": "shell", "text-x-csrc": "c", "text-x-c": "c",
    "text-x-c++src": "cplus", "text-x-chdr": "h", "application-pdf": "pdf", "image-x-generic": "image",
    "image-png": "image", "image-jpeg": "image", "image-gif": "image", "image-webp": "image",
    "image-svg+xml": "svg", "audio-x-generic": "audio", "audio-mpeg": "audio", "audio-flac": "audio",
    "audio-x-wav": "audio", "video-x-generic": "video", "video-mp4": "video", "video-x-matroska": "video",
    "video-webm": "video", "application-zip": "compressed", "application-x-compressed-tar": "compressed",
    "application-x-tar": "compressed", "application-x-7z-compressed": "compressed",
    "application-x-xz-compressed-tar": "compressed", "package-x-generic": "compressed",
    "font-x-generic": "font", "application-x-font-ttf": "font", "font-ttf": "font", "font-otf": "font",
    "application-x-executable": "exe", "application-x-sharedlib": "gear", "text-csv": "csv",
    "application-xml": "xml", "text-xml": "xml", "application-x-yaml": "yaml", "text-x-yaml": "yaml",
    "application-sql": "database", "application-x-sqlite3": "database", "text-x-go": "go",
    "text-x-java": "java", "application-x-ipynb+json": "notebook", "text-x-ruby": "ruby",
    "application-x-php": "php", "text-x-lua": "lua", "text-x-swift": "swift", "text-x-kotlin": "kotlin",
    "text-x-tex": "tex", "text-x-patch": "git", "application-x-desktop": "gear", "text-x-makefile": "gear",
    "application-x-ruby": "ruby", "application-octet-stream": "document", "application-x-generic": "document",
    "x-office-document": "document", "application-x-docker": "docker",
}

def card(glyph):
    s = open(os.path.join(SYM, glyph + ".svg")).read()
    m = re.search(r"<svg([^>]*)>(.*)</svg>", s, re.S)
    vb = [float(x) for x in re.search(r'viewBox="([^"]*)"', m.group(1)).group(1).split()]
    body = re.sub(r'id="([^"]+)"', lambda g: 'id="g-%s"' % g.group(1), m.group(2))
    body = re.sub(r'url\(#([^)]+)\)', lambda g: 'url(#g-%s)' % g.group(1), body)
    body = re.sub(r'href="#([^"]+)"', lambda g: 'href="#g-%s"' % g.group(1), body)
    gs = 26.0 / max(vb[2], vb[3])
    tx = 32 - (vb[0] + vb[2] / 2) * gs
    ty = 34 - (vb[1] + vb[3] / 2) * gs
    root_fill = re.search(r'\sfill="([^"]*)"', m.group(1))
    gfill = ' fill="%s"' % root_fill.group(1) if root_fill else ""
    return ('<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="64" height="64" viewBox="0 0 64 64">'
            '<defs><linearGradient id="page" x1="0" y1="0" x2="0" y2="1">'
            '<stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#f1f3f6"/></linearGradient></defs>'
            '<rect x="11" y="5.5" width="42" height="54" rx="9" fill="#000" fill-opacity=".08" transform="translate(0 1.2)"/>'
            '<rect x="11" y="5" width="42" height="54" rx="9" fill="url(#page)" stroke="#d9dde3" stroke-width="1"/>'
            '<g transform="translate(%.3f %.3f) scale(%.4f)"%s>%s</g></svg>\n' % (tx, ty, gs, gfill, body))

def main():
    n = 0
    isl = os.path.join(ROOT, "os/nexiloop/island/assets/icons/k22")
    for solar, k in ISLAND.items():
        write(os.path.join(isl, solar + ".svg"), k22_svg(k, color="#ffffff"))
        n += 1
    for base, table in (("os/cutefish/toolkit/data/icons", TOOLKIT),
                        ("os/cutefish/settings/src/images/sidebar/dark", SETTINGS)):
        for stem, k in table.items():
            p = os.path.join(ROOT, base, stem + ".svg")
            if os.path.exists(p):
                w, col = orig_info(p)
                write(p, k22_svg(k, color=col, size=w)); n += 1
    for base in ("os/cutefish/compositor/data/shell", "os/cutefish/compositor/data/shell/menubar/light",
                 "os/cutefish/compositor/data/shell/menubar/dark", "os/cutefish/compositor/data/shell/controlcenter/light",
                 "os/cutefish/compositor/data/shell/controlcenter/dark"):
        for stem, k in SHELL.items():
            p = os.path.join(ROOT, base, stem + ".svg")
            if os.path.exists(p):
                w, col = orig_info(p)
                write(p, k22_svg(k, color=col, size=w)); n += 1
    theme = os.path.join(ROOT, "os/cutefish/icons/src")
    for d, table in SYMBOLIC.items():
        for name, k in table.items():
            write(os.path.join(theme, d, "symbolic", name + "-symbolic.svg"), k22_svg(k, size=16, scheme=True)); n += 1
    for mime, glyph in MIME.items():
        write(os.path.join(theme, "mimetypes/scalable", mime + ".svg"), card(glyph)); n += 1
    print(n, "icons written")

if __name__ == "__main__":
    main()
