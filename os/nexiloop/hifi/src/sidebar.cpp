#include "sidebar.h"

#include <algorithm>

#include "ui/event.h"
#include "ui/painter.h"

namespace hifi {
using namespace cutefish;

Sidebar::Sidebar()
{
    setName("hifi-sidebar");
    setTracksHover(true);
    setClipsChildren(true);
}

void Sidebar::setLook(const Palette& palette, const Metrics& metrics, bool compact, bool grain)
{
    m_grain = grain;
    m_palette = palette;
    m_metrics = metrics;
    m_compact = compact;
    requestPaint();
}

void Sidebar::setSpaces(std::vector<SidebarSpace> spaces, int current)
{
    if (m_space == current && m_spaces == spaces)
        return;
    m_spaces = std::move(spaces);
    m_space = current;
    requestPaint();
}

void Sidebar::setTabs(std::vector<SidebarTab> tabs, int current)
{
    if (m_tab == current && m_tabs == tabs)
        return;
    m_tabs = std::move(tabs);
    m_tab = current;
    requestPaint();
}

void Sidebar::setFooter(std::string text)
{
    if (m_footer == text)
        return;
    m_footer = std::move(text);
    requestPaint();
}

namespace {
bool inside(const ui::RectF& r, ui::PointF p)
{
    return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
}

std::string initial(const std::string& text)
{
    if (text.empty())
        return "?";
    size_t n = 1;
    while (n < text.size() && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80)
        ++n;
    std::string out = text.substr(0, n);
    if (out.size() == 1)
        out[0] = char(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

// A colour for a site, steady for its host.
ui::Color hostColor(const std::string& host)
{
    static const uint32_t colors[] = {0x2F7BF6, 0x8E5CF7, 0xF0508C, 0xFF8A1F, 0x2BB673, 0x19B5B0, 0xE5484D, 0x6E7480};
    uint32_t h = 2166136261u;
    for (unsigned char c : host)
        h = (h ^ c) * 16777619u;
    return ui::Color::rgb(colors[h % 8]);
}
} // namespace

void Sidebar::setAgent(bool available, bool open, bool waiting)
{
    if (m_agent == available && m_agentOpen == open && m_agentWaiting == waiting)
        return;
    m_agent = available;
    m_agentOpen = open;
    m_agentWaiting = waiting;
    requestPaint();
}

ui::RectF Sidebar::fieldRect() const
{
    if (m_compact)
        return {};
    const double pad = 8;
    return {pad, m_agent ? 36.0 : 2.0, localRect().width - 2 * pad, 32};
}

void Sidebar::paint(ui::Painter& p)
{
    const ui::RectF r = localRect();
    const Palette& c = m_palette;
    p.fillRect(r, c.sidebar);
    if (m_grain)
        drawGrain(p, r, c.dark);
    m_hits.clear();
    const double pad = 8;
    const double inner = r.width - 2 * pad;
    const ui::Color well = c.text.withAlpha(c.dark ? 0.07 : 0.045);
    const ui::Color shade = ui::Color {0, 0, 0, uint8_t(c.dark ? 70 : 26)};
    double y = 2;

    if (!m_compact) {
        // Browse | Agent.
        if (m_agent) {
            const ui::RectF track {pad, y, inner, 28};
            p.fillRoundedRect(track, 9, well);
            const double half = (inner - 4) / 2;
            for (int i = 0; i < 2; ++i) {
                const ui::RectF seg {track.x + 2 + i * half, track.y + 2, half, 24};
                const bool on = (i == 1) == m_agentOpen;
                if (on) {
                    p.drawShadow(seg, 7, 2.5, shade, {0, 1});
                    p.fillRoundedRect(seg, 7, c.card);
                } else if (inside(seg, m_hover)) {
                    p.fillRoundedRect(seg, 7, well);
                }
                const std::string label = i ? "Agent" : "Browse";
                const double tw = textWidth(label, m_metrics.small + 0.5, on);
                const double x0 = seg.x + (seg.width - tw - 18) / 2;
                drawIcon(p, i ? "sparkle" : "globe", {x0, seg.y + 6, 12, 12}, on ? c.text : c.dim);
                drawText(p, label, {x0 + 18, seg.y, tw + 4, seg.height}, m_metrics.small + 0.5, on ? c.text : c.dim, on);
                if (i && m_agentWaiting)
                    p.fillEllipse({x0 + 24 + tw, seg.y + 5, 6, 6}, c.warn);
                m_hits.push_back({i ? Hit::Agent : Hit::Browse, -1, seg});
            }
            y += 34;
        }
        // The address field's well; the field itself is the window's.
        p.fillRoundedRect({pad, y, inner, 32}, 9, well);
        y += 40;

        // The Space in front, and a new tab.
        const SidebarSpace* space = m_space >= 0 && m_space < int(m_spaces.size()) ? &m_spaces[size_t(m_space)] : nullptr;
        const std::string name = space ? space->name : "Space";
        const double nw = std::min(inner - 60, textWidth(name, m_metrics.small + 0.5, true));
        const ui::RectF title {pad, y, nw + 42, 26};
        if (inside(title, m_hover))
            p.fillRoundedRect(title, 7, well);
        p.fillEllipse({pad + 8, y + 9, 8, 8}, spaceColor(space ? space->color : std::string()));
        drawText(p, name, {pad + 22, y, nw + 2, 26}, m_metrics.small + 0.5, c.dim, true);
        drawIcon(p, "chevron", {pad + 26 + nw, y + 8, 10, 10}, c.dim);
        m_hits.push_back({Hit::NextSpace, -1, title});
        const ui::RectF plus {r.width - pad - 26, y, 26, 26};
        if (inside(plus, m_hover))
            p.fillRoundedRect(plus, 7, well);
        drawIcon(p, "plus", {plus.x + 7, plus.y + 7, 12, 12}, c.text.withAlpha(0.8));
        m_hits.push_back({Hit::NewTab, -1, plus});
        y += 32;
    } else {
        y = 4;
    }

    // The footer: the Spaces as dots, wrapping upward; the memory line above them.
    const double dot = 24;
    const double dotsWidth = m_compact ? inner : inner - kFooterButtons;
    const int perLine = std::max(1, int((dotsWidth + 4) / (dot + 4)));
    const int lines = int((m_spaces.size() + 1 + size_t(perLine) - 1) / size_t(perLine));
    const double footer = 10 + lines * (dot + 4) + (m_compact || m_footer.empty() ? 0 : 18) + 4;
    const double top = y, bottom = r.height - footer;
    m_top = top;
    m_bottom = bottom;

    // What scrolls: pinned tiles, then rows.
    p.save();
    p.clip({0, top, r.width, bottom - top});
    y -= m_scroll;
    const double tile = m_compact ? inner : 40;
    const int perRow = std::max(1, int((inner + 6) / (tile + 6)));
    int col = 0;
    bool anyPinned = false;
    for (size_t i = 0; i < m_tabs.size(); ++i) {
        const SidebarTab& t = m_tabs[i];
        if (!t.pinned)
            continue;
        anyPinned = true;
        const ui::RectF box {pad + col * (tile + 6), y, tile, 40};
        const bool current = int(i) == m_tab;
        if (current)
            p.drawShadow(box, 10, 2.5, shade, {0, 1});
        p.fillRoundedRect(box, 10, current ? c.card : (inside(box, m_hover) ? c.cardHover : well));
        const ui::RectF badge {box.x + (box.width - 20) / 2, box.y + 10, 20, 20};
        p.fillRoundedRect(badge, 6, hostColor(t.host).withAlpha(t.sleeping ? 0.45 : 1));
        drawText(p, initial(t.host.empty() ? t.title : t.host), badge, m_metrics.small, ui::Color::rgb(0xFFFFFF), true,
                 Align::Center);
        m_hits.push_back({Hit::Tab, int(i), box});
        if (++col == perRow) {
            col = 0;
            y += 46;
        }
    }
    if (anyPinned) {
        if (col)
            y += 46;
        y += 4;
    }
    const double row = m_metrics.row - 4;
    for (size_t i = 0; i < m_tabs.size(); ++i) {
        const SidebarTab& t = m_tabs[i];
        if (t.pinned)
            continue;
        const ui::RectF box {pad, y, inner, row};
        const bool current = int(i) == m_tab;
        const bool hover = inside(box, m_hover);
        if (current) {
            p.drawShadow(box, 8, 2.5, shade, {0, 1});
            p.fillRoundedRect(box, 8, c.card);
        } else if (hover) {
            p.fillRoundedRect(box, 8, well);
        }
        const double b = 16;
        const ui::RectF badge {m_compact ? box.x + (box.width - b) / 2 : box.x + 9, box.y + (row - b) / 2, b, b};
        if (t.host.empty()) {
            drawIcon(p, "globe", {badge.x + 1, badge.y + 1, b - 2, b - 2}, c.dim);
        } else {
            p.fillRoundedRect(badge, 4.5, hostColor(t.host).withAlpha(t.sleeping ? 0.45 : 1));
            drawText(p, initial(t.host), badge, m_metrics.small - 1, ui::Color::rgb(0xFFFFFF), true, Align::Center);
        }
        if (!m_compact) {
            const double right = hover || t.sleeping || t.loading ? 28 : 8;
            drawText(p, t.title.empty() ? "New Tab" : t.title,
                     {badge.x + b + 9, box.y, box.width - b - 18 - right, row}, m_metrics.font,
                     t.sleeping ? c.dim : c.text, current);
            const ui::RectF close {box.x + box.width - 25, box.y + (row - 20) / 2, 20, 20};
            if (hover) {
                if (inside(close, m_hover))
                    p.fillRoundedRect(close, 6, well);
                drawIcon(p, "close", {close.x + 5, close.y + 5, 10, 10}, c.dim);
                m_hits.push_back({Hit::CloseTab, int(i), close});
            } else if (t.sleeping) {
                drawIcon(p, "moon", {close.x + 4, close.y + 4, 12, 12}, c.dim.withAlpha(0.8));
            } else if (t.loading) {
                p.fillEllipse({close.x + 7, close.y + 7, 6, 6}, c.accent);
            }
        }
        m_hits.push_back({Hit::Tab, int(i), box});
        y += row + m_metrics.gap;
    }
    if (m_compact) {
        const ui::RectF add {pad, y, inner, row};
        if (inside(add, m_hover))
            p.fillRoundedRect(add, 8, well);
        drawIcon(p, "plus", {add.x + (add.width - 12) / 2, add.y + (row - 12) / 2, 12, 12}, c.dim);
        m_hits.push_back({Hit::NewTab, -1, add});
        y += row;
    }
    m_content = y + m_scroll - top;
    p.restore();
    // Hits outside the scrolled window do not count.
    for (Hit& h : m_hits)
        if ((h.kind == Hit::Tab || h.kind == Hit::CloseTab || (m_compact && h.kind == Hit::NewTab)) &&
            (h.rect.y + h.rect.height <= top || h.rect.y >= bottom))
            h.kind = Hit::None;

    double fy = bottom + 6;
    if (!m_compact && !m_footer.empty()) {
        drawText(p, m_footer, {pad + 4, fy, inner - 8, 16}, m_metrics.small - 0.5, c.dim);
        fy += 18;
    }
    for (size_t i = 0; i <= m_spaces.size(); ++i) {
        const bool add = i == m_spaces.size();
        const ui::RectF box {pad + double(i % size_t(perLine)) * (dot + 4), fy + double(i / size_t(perLine)) * (dot + 4), dot, dot};
        const bool hover = inside(box, m_hover);
        if (add) {
            if (hover)
                p.fillEllipse(box, well);
            drawIcon(p, "plus", {box.x + 7, box.y + 7, 10, 10}, c.dim);
            m_hits.push_back({Hit::NewSpace, -1, box});
            continue;
        }
        const SidebarSpace& s = m_spaces[i];
        const bool current = int(i) == m_space;
        const ui::Color tint = spaceColor(s.color);
        p.fillEllipse(box, current ? tint : (hover ? tint.withAlpha(0.28) : tint.withAlpha(0.16)));
        if (s.agent)
            drawIcon(p, "sparkle", {box.x + 6, box.y + 6, 12, 12}, current ? c.onAccent : tint);
        else
            drawText(p, initial(s.name), box, m_metrics.small, current ? c.onAccent : tint, true, Align::Center);
        if (s.waiting || s.busy)
            p.fillEllipse({box.x + dot - 8, box.y - 1, 8, 8}, s.waiting ? c.warn : c.good);
        m_hits.push_back({Hit::Space, int(i), box});
    }
}

Sidebar::Hit Sidebar::hitAt(ui::PointF point) const
{
    // Close buttons are pushed before their row: first match wins.
    for (const Hit& h : m_hits)
        if (h.kind != Hit::None && inside(h.rect, point))
            return h;
    return {};
}

void Sidebar::pointerRelease(const ui::PointerEvent& event)
{
    const Hit h = hitAt(event.position);
    const bool right = event.button == ui::MouseButton::Right;
    const bool middle = event.button == ui::MouseButton::Middle;
    switch (h.kind) {
    case Hit::Space:
        if (right ? bool(onSpaceMenu) : bool(onSpace))
            (right ? onSpaceMenu : onSpace)(h.index);
        break;
    case Hit::NewSpace:
        if (onNewSpace)
            onNewSpace();
        break;
    case Hit::Tab:
        if (right && onPinTab)
            onPinTab(h.index);
        else if (middle && onCloseTab)
            onCloseTab(h.index);
        else if (!right && onTab)
            onTab(h.index);
        break;
    case Hit::CloseTab:
        if (onCloseTab)
            onCloseTab(h.index);
        break;
    case Hit::NewTab:
        if (onNewTab)
            onNewTab();
        break;
    case Hit::NextSpace:
        if (right ? bool(onSpaceMenu) : bool(onSpace))
            (right ? onSpaceMenu : onSpace)(right ? m_space : (m_space + 1) % std::max(1, int(m_spaces.size())));
        break;
    case Hit::Browse:
    case Hit::Agent:
        if (onAgent)
            onAgent(h.kind == Hit::Agent);
        break;
    case Hit::None:
        break;
    }
}

void Sidebar::hoverMove(const ui::PointerEvent& event)
{
    m_hover = event.position;
    requestPaint();
}

void Sidebar::pointerLeave()
{
    m_hover = {-1, -1};
    requestPaint();
}

bool Sidebar::scroll(const ui::ScrollEvent& event)
{
    const double room = std::max(0.0, m_content - (m_bottom - m_top));
    m_scroll = std::clamp(m_scroll + event.deltaY, 0.0, room);
    requestPaint();
    return true;
}

} // namespace hifi
