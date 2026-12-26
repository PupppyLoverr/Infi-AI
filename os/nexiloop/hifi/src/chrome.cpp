#include "chrome.h"

#include <algorithm>

#include <cmath>
#include <string>
#include <vector>

#include "ui/glyph_run.h"
#include "ui/image.h"
#include "ui/path.h"
#include "ui/text_layout.h"
#include "ui/theme.h"

namespace hifi {
using namespace cutefish;

Palette paletteFor(const Settings& s)
{
    Palette p;
    p.dark = s.theme == "dark" || (s.theme == "auto" && ui::Theme::current().darkMode);
    if (p.dark) {
        p.window = ui::Color::rgb(0x1B1B1E);
        p.sidebar = ui::Color::rgb(0x1B1B1E);
        p.card = ui::Color::rgb(0x2C2C31);
        p.cardHover = ui::Color::rgb(0x29292E);
        p.line = ui::Color {255, 255, 255, 22};
        p.text = ui::Color::rgb(0xF2F3F5);
        p.dim = ui::Color::rgb(0x9A9DA8);
    } else {
        p.window = ui::Color::rgb(0xF2F2F4);
        p.sidebar = ui::Color::rgb(0xF2F2F4);
        p.card = ui::Color::rgb(0xFFFFFF);
        p.cardHover = ui::Color::rgb(0xE8E8EC);
        p.line = ui::Color {0, 0, 0, 20};
        p.text = ui::Color::rgb(0x1D1D20);
        p.dim = ui::Color::rgb(0x77777F);
    }
    p.accent = spaceColor(s.accent);
    p.onAccent = ui::Color::rgb(0xFFFFFF);
    p.danger = ui::Color::rgb(0xFF453A);
    p.good = ui::Color::rgb(0x30D158);
    p.warn = ui::Color::rgb(0xFF9F0A);
    return p;
}

Metrics metricsFor(const Settings& s)
{
    Metrics m;
    if (s.density == "compact") {
        m.row = 28;
        m.gap = 2;
        m.font = 9.5;
        m.small = 8;
    } else if (s.density == "comfortable") {
        m.row = 40;
        m.gap = 6;
        m.font = 10.5;
        m.small = 9;
    }
    m.sidebar = s.sidebar == "compact" ? 56 : 252;
    return m;
}

ui::Color spaceColor(const std::string& name)
{
    if (name == "purple") return ui::Color::rgb(0x8E5CF7);
    if (name == "pink") return ui::Color::rgb(0xF0508C);
    if (name == "orange") return ui::Color::rgb(0xFF8A1F);
    if (name == "green") return ui::Color::rgb(0x2BB673);
    if (name == "teal") return ui::Color::rgb(0x19B5B0);
    if (name == "graphite") return ui::Color::rgb(0x6E7480);
    return ui::Color::rgb(0x2F7BF6);
}

namespace {
ui::TextLayout make(const std::string& text, double points, bool bold, double scale)
{
    return ui::TextLayout(text, ui::FontSpec {ui::Theme::current().fontFamily, points, bold}, scale);
}

// Lays the text out in lines `width` wide; returns the height.
double layOut(ui::TextLayout& layout, double width, int maxLines)
{
    layout.setWrap(ui::TextLayout::Wrap::WordOrAnywhere);
    layout.beginLayout();
    double y = 0;
    for (int i = 0; i < maxLines; ++i) {
        const int line = layout.createLine(width, {0, y});
        if (line < 0)
            break;
        const auto& l = layout.lineAt(line);
        y += l.ascent + l.descent + 2;
    }
    layout.endLayout();
    return y;
}
} // namespace

double textWidth(const std::string& text, double points, bool bold)
{
    ui::TextLayout layout = make(text, points, bold, 1);
    layout.beginLayout();
    layout.createLine(1e6, {0, 0});
    layout.endLayout();
    return layout.lineCount() ? layout.lineAt(0).naturalTextWidth : 0;
}

double drawText(ui::Painter& painter, const std::string& text, const ui::RectF& rect, double points, ui::Color color,
                bool bold, Align align)
{
    if (text.empty() || rect.width <= 0)
        return 0;
    std::string shown = text;
    for (char& c : shown)
        if (c == '\n' || c == '\t')
            c = ' ';
    ui::TextLayout layout = make(shown, points, bold, painter.scale());
    layout.setDefaultColor(color);
    layout.beginLayout();
    layout.createLine(1e6, {0, 0});
    layout.endLayout();
    double width = layout.lineAt(0).naturalTextWidth;
    if (width > rect.width) {
        // Cut at the last character that leaves room for the ellipsis.
        size_t cut = layout.xToCursor(0, std::max(0.0, rect.width - points * 1.4));
        while (cut > 0 && (static_cast<unsigned char>(shown[cut]) & 0xC0) == 0x80)
            --cut;
        shown = shown.substr(0, cut) + "\xE2\x80\xA6";
        layout.setText(shown);
        layout.beginLayout();
        layout.createLine(1e6, {0, 0});
        layout.endLayout();
        width = layout.lineAt(0).naturalTextWidth;
    }
    const auto& line = layout.lineAt(0);
    const double height = line.ascent + line.descent;
    const double x = align == Align::Left ? rect.x
                   : align == Align::Center ? rect.x + (rect.width - width) / 2 : rect.x + rect.width - width;
    layout.draw(painter, {x, rect.y + (rect.height - height) / 2});
    return width;
}

// A paragraph is laid out one written line at a time: the text layout wraps, but does not
// break at a newline itself.
static std::vector<std::string> writtenLines(const std::string& text)
{
    std::vector<std::string> lines;
    size_t from = 0;
    while (from <= text.size()) {
        const size_t end = text.find('\n', from);
        lines.push_back(text.substr(from, end == std::string::npos ? std::string::npos : end - from));
        if (end == std::string::npos)
            break;
        from = end + 1;
    }
    return lines;
}

double paragraphHeight(const std::string& text, double width, double points, bool bold, int maxLines)
{
    if (text.empty() || width <= 0)
        return 0;
    double height = 0;
    for (const std::string& line : writtenLines(text)) {
        if (line.empty()) {
            height += points * 0.8;
            continue;
        }
        ui::TextLayout layout = make(line, points, bold, 1);
        height += layOut(layout, width, maxLines);
    }
    return height;
}

double drawParagraph(ui::Painter& painter, const std::string& text, const ui::RectF& rect, double points,
                     ui::Color color, bool bold, int maxLines)
{
    if (text.empty() || rect.width <= 0)
        return 0;
    double height = 0;
    for (const std::string& line : writtenLines(text)) {
        if (line.empty()) {
            height += points * 0.8;
            continue;
        }
        ui::TextLayout layout = make(line, points, bold, painter.scale());
        layout.setDefaultColor(color);
        const double h = layOut(layout, rect.width, maxLines);
        layout.draw(painter, {rect.x, rect.y + height});
        height += h;
    }
    return height;
}

void drawIcon(ui::Painter& p, const std::string& name, const ui::RectF& r, ui::Color color)
{
    const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
    const double u = std::min(r.width, r.height) / 2;  // half the box
    const double w = std::max(1.2, u / 6.5);
    ui::Path path;
    if (name == "sparkle") {
        // A four-pointed star with a small one beside it.
        const auto star = [&path](double x, double y, double s) {
            path.moveTo(x, y - s);
            path.quadTo(x, y, x + s, y);
            path.quadTo(x, y, x, y + s);
            path.quadTo(x, y, x - s, y);
            path.quadTo(x, y, x, y - s);
            path.close();
        };
        star(cx - u * 0.15, cy + u * 0.1, u * 0.8);
        star(cx + u * 0.62, cy - u * 0.62, u * 0.36);
        p.fillPath(path, color);
        return;
    }
    if (name == "star" || name == "star-filled") {
        for (int i = 0; i < 10; ++i) {
            const double a = -M_PI / 2 + i * M_PI / 5;
            const double rad = (i % 2 ? 0.42 : 0.95) * u;
            const ui::PointF pt {cx + std::cos(a) * rad, cy + std::sin(a) * rad};
            i ? path.lineTo(pt) : path.moveTo(pt);
        }
        path.close();
        if (name == "star-filled")
            p.fillPath(path, color);
        p.strokePath(path, color, w);
        return;
    }
    if (name == "clock") {
        path.arcTo({cx - u * 0.9, cy - u * 0.9, u * 1.8, u * 1.8}, 0, 360);
        path.moveTo(cx, cy - u * 0.5);
        path.lineTo(cx, cy);
        path.lineTo(cx + u * 0.38, cy + u * 0.22);
    } else if (name == "gear") {
        path.arcTo({cx - u * 0.34, cy - u * 0.34, u * 0.68, u * 0.68}, 0, 360);
        for (int i = 0; i < 8; ++i) {
            const double a = i * M_PI / 4;
            path.moveTo(cx + std::cos(a) * u * 0.62, cy + std::sin(a) * u * 0.62);
            path.lineTo(cx + std::cos(a) * u * 0.92, cy + std::sin(a) * u * 0.92);
        }
    } else if (name == "bookmarks") {
        path.moveTo(cx - u * 0.55, cy - u * 0.85);
        path.lineTo(cx + u * 0.55, cy - u * 0.85);
        path.lineTo(cx + u * 0.55, cy + u * 0.85);
        path.lineTo(cx, cy + u * 0.35);
        path.lineTo(cx - u * 0.55, cy + u * 0.85);
        path.close();
    } else if (name == "back" || name == "forward") {
        const double d = name == "back" ? 1 : -1;
        path.moveTo(cx + d * u * 0.3, cy - u * 0.6);
        path.lineTo(cx - d * u * 0.3, cy);
        path.lineTo(cx + d * u * 0.3, cy + u * 0.6);
    } else if (name == "reload") {
        path.arcTo({cx - u * 0.75, cy - u * 0.75, u * 1.5, u * 1.5}, 40, 280);
        path.moveTo(cx + u * 0.82, cy - u * 0.8);
        path.lineTo(cx + u * 0.62, cy - u * 0.38);
        path.lineTo(cx + u * 0.2, cy - u * 0.55);
    } else if (name == "globe") {
        path.arcTo({cx - u * 0.9, cy - u * 0.9, u * 1.8, u * 1.8}, 0, 360);
        path.arcTo({cx - u * 0.4, cy - u * 0.9, u * 0.8, u * 1.8}, 0, 360);
        path.moveTo(cx - u * 0.9, cy);
        path.lineTo(cx + u * 0.9, cy);
    } else if (name == "close") {
        path.moveTo(cx - u * 0.55, cy - u * 0.55);
        path.lineTo(cx + u * 0.55, cy + u * 0.55);
        path.moveTo(cx + u * 0.55, cy - u * 0.55);
        path.lineTo(cx - u * 0.55, cy + u * 0.55);
    } else if (name == "chevron") {
        path.moveTo(cx - u * 0.5, cy - u * 0.25);
        path.lineTo(cx, cy + u * 0.3);
        path.lineTo(cx + u * 0.5, cy - u * 0.25);
    } else if (name == "moon") {
        path.arcTo({cx - u * 0.85, cy - u * 0.85, u * 1.7, u * 1.7}, 60, 240);
        path.quadTo(cx + u * 0.05, cy, cx + u * 0.425, cy - u * 0.736);
        path.close();
    } else if (name == "plus") {
        path.moveTo(cx - u * 0.7, cy);
        path.lineTo(cx + u * 0.7, cy);
        path.moveTo(cx, cy - u * 0.7);
        path.lineTo(cx, cy + u * 0.7);
    } else if (name == "shield") {
        path.moveTo(cx, cy - u * 0.9);
        path.lineTo(cx + u * 0.7, cy - u * 0.55);
        path.quadTo(cx + u * 0.75, cy + u * 0.5, cx, cy + u * 0.92);
        path.quadTo(cx - u * 0.75, cy + u * 0.5, cx - u * 0.7, cy - u * 0.55);
        path.close();
    } else {
        return;
    }
    p.strokePath(path, color, w);
}

void drawGrain(ui::Painter& p, const ui::RectF& r, bool dark)
{
    static ui::Image tiles[2];
    ui::Image& tile = tiles[dark ? 1 : 0];
    if (tile.isNull()) {
        tile = ui::Image(96, 96);
        uint32_t seed = 0x9E3779B9u;
        for (int i = 0; i < 96 * 96; ++i) {
            seed = seed * 1664525u + 1013904223u;
            // Premultiplied: white specks on dark, black on light, at a few percent.
            const uint32_t a = (seed >> 24) % 18;
            const uint32_t v = dark ? a : 0;
            tile.bits()[i] = (a << 24) | (v << 16) | (v << 8) | v;
        }
    }
    p.save();
    p.clip(r);
    for (double y = r.y; y < r.y + r.height; y += 96)
        for (double x = r.x; x < r.x + r.width; x += 96)
            p.drawImage(tile, {x, y, 96, 96});
    p.restore();
}

} // namespace hifi
