#include "panel.h"

#include <algorithm>

#include "ui/event.h"
#include "ui/painter.h"

namespace hifi {
using namespace cutefish;

namespace {
constexpr double kTop = 44;
constexpr double kPad = 14;

bool inside(const ui::RectF& r, ui::PointF p)
{
    return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
}
} // namespace

Panel::Panel()
    : m_input(addChild<ui::TextField>())
{
    setName("hifi-panel");
    setTracksHover(true);
    setClipsChildren(true);
    m_input->setVisible(false);
    m_input->onAccepted = [this] {
        const std::string text = m_input->text();
        if (text.empty())
            return;
        m_input->setText({});
        if (onInput)
            onInput(text);
    };
}

void Panel::setLook(const Palette& palette, const Metrics& metrics, bool grain)
{
    m_grain = grain;
    m_palette = palette;
    m_metrics = metrics;
    requestPaint();
}

void Panel::setTitle(std::string title)
{
    m_title = std::move(title);
    requestPaint();
}

void Panel::setRows(std::vector<PanelRow> rows, bool keepScroll)
{
    m_rows = std::move(rows);
    if (!keepScroll)
        m_scroll = 0;
    requestPaint();
}

void Panel::scrollToEnd()
{
    m_toEnd = true;
    requestPaint();
}

void Panel::setInput(const std::string& placeholder)
{
    m_hasInput = !placeholder.empty();
    m_input->setVisible(m_hasInput);
    m_input->setPlaceholder(placeholder);
    requestLayout();
}

double Panel::bodyBottom() const
{
    return localRect().height - (m_hasInput ? 52 : 0);
}

void Panel::layout()
{
    const ui::RectF r = localRect();
    m_input->setGeometry({kPad - 4, r.height - 44, r.width - 2 * (kPad - 4), 32});
}

double Panel::rowHeight(const PanelRow& row, double width) const
{
    const double f = m_metrics.font, s = m_metrics.small;
    switch (row.kind) {
    case PanelRow::Kind::Heading:
        return 34;
    case PanelRow::Kind::Text:
        return (row.title.empty() ? 0 : 18) + paragraphHeight(row.body, width, f) + 10;
    case PanelRow::Kind::Item:
        return row.sub.empty() ? 34 : 46;
    case PanelRow::Kind::Toggle:
        return (row.sub.empty() ? 30 : 30 + paragraphHeight(row.sub, width - 56, s)) + 8;
    case PanelRow::Kind::Choice:
        return row.title.empty() ? 40 : 62;
    case PanelRow::Kind::Button:
        return 42;
    case PanelRow::Kind::Approval:
        return 20 + 22 + paragraphHeight(row.body, width - 24, f) + 6 +
               (row.sub.empty() ? 0 : paragraphHeight(row.sub, width - 44, s) + 22) + 46 + 10;
    }
    return 0;
}

void Panel::paint(ui::Painter& p)
{
    const ui::RectF r = localRect();
    const Palette& c = m_palette;
    const double f = m_metrics.font, s = m_metrics.small;
    p.fillRect(r, c.sidebar);
    if (m_grain)
        drawGrain(p, r, c.dark);
    m_hits.clear();
    drawText(p, m_title, {kPad, 0, r.width - 60, kTop}, f + 1.5, c.text, true);
    const ui::RectF close {r.width - 38, 8, 28, 28};
    if (inside(close, m_hover))
        p.fillRoundedRect(close, 8, c.cardHover);
    drawText(p, "\xC3\x97", close, f + 4, c.dim, false, Align::Center);

    const double width = r.width - 2 * kPad;
    const double bottom = bodyBottom();
    double total = 0;
    for (const PanelRow& row : m_rows)
        total += rowHeight(row, width);
    m_content = total;
    const double room = std::max(0.0, total - (bottom - kTop));
    if (m_toEnd)
        m_scroll = room;
    m_toEnd = false;
    m_scroll = std::clamp(m_scroll, 0.0, room);

    p.save();
    p.clip({0, kTop, r.width, bottom - kTop});
    double y = kTop - m_scroll;
    for (const PanelRow& row : m_rows) {
        const double h = rowHeight(row, width);
        if (y + h < kTop || y > bottom) {
            y += h;
            continue;
        }
        const ui::RectF box {kPad, y, width, h};
        switch (row.kind) {
        case PanelRow::Kind::Heading:
            drawText(p, row.title, {kPad, y + 8, width, 24}, s, c.dim, true);
            break;
        case PanelRow::Kind::Text: {
            double ty = y;
            if (!row.title.empty()) {
                drawText(p, row.title, {kPad, ty, width, 18}, s, row.danger ? c.danger : c.accent, true);
                ty += 18;
            }
            drawParagraph(p, row.body, {kPad, ty, width, h}, f, row.dim ? c.dim : c.text);
            break;
        }
        case PanelRow::Kind::Item: {
            const ui::RectF plate {kPad - 6, y + 1, width + 12, h - 2};
            const bool hover = inside(plate, m_hover);
            if (hover)
                p.fillRoundedRect(plate, 9, c.cardHover.withAlpha(0.7));
            double right = 0;
            if (!row.value.empty()) {
                const double w = textWidth(row.value, s, true) + 18;
                const ui::RectF pill {kPad + width - w, y + (h - 24) / 2, w, 24};
                p.fillRoundedRect(pill, 12, inside(pill, m_hover) ? c.accent : c.card);
                drawText(p, row.value, pill, s, inside(pill, m_hover) ? c.onAccent : c.accent, true, Align::Center);
                m_hits.push_back({pill, row.id, "value"});
                right = w + 8;
            }
            if (row.sub.empty()) {
                drawText(p, row.title, {kPad, y, width - right, h}, f, row.dim ? c.dim : c.text);
            } else {
                drawText(p, row.title, {kPad, y + 5, width - right, 20}, f, row.dim ? c.dim : c.text);
                drawText(p, row.sub, {kPad, y + 24, width - right, 16}, s, c.dim);
            }
            m_hits.push_back({plate, row.id, ""});
            break;
        }
        case PanelRow::Kind::Toggle: {
            drawText(p, row.title, {kPad, y + 4, width - 56, 22}, f, c.text, false);
            if (!row.sub.empty())
                drawParagraph(p, row.sub, {kPad, y + 28, width - 56, h}, s, c.dim);
            const ui::RectF track {kPad + width - 42, y + 4, 42, 24};
            p.fillRoundedRect(track, 12, row.on ? c.accent : (c.dark ? ui::Color::rgb(0x44474F) : ui::Color::rgb(0xC9CCD4)));
            p.fillEllipse({row.on ? track.x + 20 : track.x + 2, track.y + 2, 20, 20}, ui::Color::rgb(0xFFFFFF));
            m_hits.push_back({{kPad - 6, y, width + 12, h}, row.id, ""});
            break;
        }
        case PanelRow::Kind::Choice: {
            if (!row.title.empty())
                drawText(p, row.title, {kPad, y + 2, width, 22}, f, c.text);
            const ui::RectF track {kPad, y + (row.title.empty() ? 4 : 26), width, 28};
            p.fillRoundedRect(track, 9, c.dark ? ui::Color::rgb(0x121317) : ui::Color::rgb(0xE2E4EA));
            const double w = track.width / std::max<size_t>(1, row.options.size());
            for (size_t i = 0; i < row.options.size(); ++i) {
                const ui::RectF seg {track.x + w * i + 2, track.y + 2, w - 4, 24};
                if (int(i) == row.selected)
                    p.fillRoundedRect(seg, 7, c.card);
                drawText(p, row.options[i], seg, s, int(i) == row.selected ? c.text : c.dim, int(i) == row.selected,
                         Align::Center);
                m_hits.push_back({seg, row.id, std::to_string(i)});
            }
            break;
        }
        case PanelRow::Kind::Button: {
            const ui::RectF plate {kPad, y + 4, width, 32};
            const bool hover = inside(plate, m_hover);
            const ui::Color fill = row.danger ? c.danger : c.accent;
            p.fillRoundedRect(plate, 10, hover ? fill : fill.withAlpha(c.dark ? 0.22 : 0.14));
            drawText(p, row.title, plate, f, hover ? c.onAccent : fill, true, Align::Center);
            m_hits.push_back({plate, row.id, ""});
            break;
        }
        case PanelRow::Kind::Approval: {
            const ui::RectF card {kPad - 4, y + 4, width + 8, h - 10};
            p.fillRoundedRect(card, 14, c.card);
            p.strokeRoundedRect(card, 14, c.warn, 2);
            double ty = card.y + 12;
            drawText(p, "NEEDS YOUR APPROVAL", {card.x + 14, ty, width - 20, 16}, s - 0.5, c.warn, true);
            ty += 20;
            drawText(p, row.title, {card.x + 14, ty, width - 20, 22}, f + 1, c.text, true);
            ty += 24;
            ty += drawParagraph(p, row.body, {card.x + 14, ty, width - 24, h}, f, c.dim) + 6;
            if (!row.sub.empty()) {
                const double sh = paragraphHeight(row.sub, width - 44, s);
                p.fillRoundedRect({card.x + 12, ty, width - 16, sh + 14}, 8,
                                  c.dark ? ui::Color::rgb(0x1A1B20) : ui::Color::rgb(0xF1F2F5));
                drawParagraph(p, row.sub, {card.x + 22, ty + 7, width - 44, sh}, s, c.text);
                ty += sh + 22;
            }
            const double bw = (width - 16 - 8) / 2;
            const ui::RectF deny {card.x + 12, ty, bw, 34}, approve {card.x + 12 + bw + 8, ty, bw, 34};
            p.fillRoundedRect(deny, 10, inside(deny, m_hover) ? c.cardHover : c.line);
            drawText(p, "Deny", deny, f, c.text, true, Align::Center);
            p.fillRoundedRect(approve, 10, inside(approve, m_hover) ? c.accent.lighter(1.1) : c.accent);
            drawText(p, "Approve", approve, f, c.onAccent, true, Align::Center);
            m_hits.push_back({deny, row.id, "deny"});
            m_hits.push_back({approve, row.id, "approve"});
            break;
        }
        }
        y += h;
    }
    p.restore();
    if (m_hasInput)
        p.fillRect({0, bottom, r.width, 1}, c.line);
}

void Panel::pointerRelease(const ui::PointerEvent& event)
{
    if (event.button != ui::MouseButton::Left)
        return;
    const ui::RectF close {localRect().width - 38, 8, 28, 28};
    if (inside(close, event.position)) {
        if (onClose)
            onClose();
        return;
    }
    if (event.position.y < kTop || event.position.y > bodyBottom())
        return;
    // Controls inside a row come before the row itself.
    const Hit* found = nullptr;
    for (const Hit& h : m_hits)
        if (inside(h.rect, event.position) && (!found || !h.part.empty()))
            found = &h;
    if (found && onRow) {
        const std::string id = found->id, part = found->part;
        onRow(id, part);
    }
}

void Panel::hoverMove(const ui::PointerEvent& event)
{
    m_hover = event.position;
    requestPaint();
}

void Panel::pointerLeave()
{
    m_hover = {-1, -1};
    requestPaint();
}

bool Panel::scroll(const ui::ScrollEvent& event)
{
    m_scroll = std::max(0.0, m_scroll + event.deltaY);
    requestPaint();
    return true;
}

} // namespace hifi
