// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch controller and its view (master plan §5-§7). One shell window
// holds the body, the tab pill under it and the toast; the body morphs on a
// spring between the shapes of §5.2 and the window's input region follows
// what is drawn.

#include "shell/island/island.h"

#include <malloc.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "base/dbus.h"
#include "base/json.h"
#include "base/logging.h"
#include "compositor/surface.h"
#include "core/main_loop.h"
#include "base/url.h"
#include "render/glass.h"
#include "shell/island/island_kit.h"
#include "shell/island/island_pages.h"
#include "shell/menubar/mpris.h"
#include "shell/island/island_theme.h"
#include "shell/nexiloop/liquid_glass.h"
#include "toolkit/toolkit_host.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/drag.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window.h"

namespace cutefish::shell {

namespace dbus = base::dbus;
namespace fs = std::filesystem;
using namespace island;
using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

static const base::LogCategory cfIsland("nexiloop.shell.island");

namespace {

constexpr double kWindowWidth = 800;
constexpr double kPillGap = 8, kPillHeight = 32, kTab = 36, kTabIcon = 20;
constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;

double seconds(std::chrono::steady_clock::duration d)
{
    return std::chrono::duration<double>(d).count();
}

double nowSeconds()
{
    return seconds(std::chrono::steady_clock::now().time_since_epoch());
}

std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}

Color sec(double a = 0.62)
{
    return tok::ink.withAlpha(a);
}

RectF lerp(const RectF &a, const RectF &b, double t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.width + (b.width - a.width) * t,
            a.height + (b.height - a.height) * t};
}

RectF unite(const RectF &a, const RectF &b)
{
    if (a.width <= 0 || a.height <= 0)
        return b;
    if (b.width <= 0 || b.height <= 0)
        return a;
    const double x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.right(), b.right()) - x, std::max(a.bottom(), b.bottom()) - y};
}

base::Rect snap(const RectF &r)
{
    const int x = int(std::floor(r.x)), y = int(std::floor(r.y));
    return base::Rect(x, y, int(std::ceil(r.right())) - x, int(std::ceil(r.bottom())) - y);
}

std::string activityIcon(const std::string &id)
{
    if (id == "music")
        return "music-note-2-linear";
    if (id == "recording")
        return "videocamera-record-linear";
    if (id == "timer")
        return "stopwatch-linear";
    if (id == "agent")
        return "magic-stick-3-linear";
    if (id == "event")
        return "calendar-linear";
    if (id == "charging")
        return "battery-charge-linear";
    if (id == "call")
        return "smartphone-linear";
    if (id == "clock")
        return "hourglass-linear";
    if (id == "alarm")
        return "alarm-linear";
    if (id == "reminder")
        return "checklist-minimalistic-linear";
    if (id == "download")
        return "download-minimalistic-linear";
    if (id == "web-agent")
        return "cursor-square-linear";
    if (id == "reply")
        return "chat-round-line-linear";
    return "bell-linear";
}

int activityRank(const std::string &id)
{
    static const std::vector<std::string> order = {"call",  "alarm",    "recording", "timer", "clock",   "web-agent",
                                                   "music", "agent",    "reminder",  "event", "download", "reply", "charging"};
    const auto it = std::find(order.begin(), order.end(), id);
    return it == order.end() ? int(order.size()) : int(it - order.begin());
}

// Battery of the machine: the first BAT* power supply.
bool readBattery(int &percent, bool &charging)
{
    std::error_code ec;
    for (const auto &e : fs::directory_iterator("/sys/class/power_supply", ec)) {
        const std::string name = e.path().filename().string();
        if (name.rfind("BAT", 0) != 0)
            continue;
        std::ifstream cap(e.path() / "capacity"), st(e.path() / "status");
        std::string status;
        if (!(cap >> percent))
            return false;
        st >> status;
        charging = status == "Charging" || status == "Full";
        return true;
    }
    return false;
}

} // namespace

// ---------------------------------------------------------------------------

class IslandView : public ui::View
{
public:
    explicit IslandView(Island *island)
        : m_island(island)
    {
    }

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    // The page is going away (Island::trim).
    void forgetPage(island::Page *page)
    {
        if (m_pressPage == page)
            m_pressPage = nullptr;
    }

    void pointerEnter() override { m_island->hoverChanged(true); }
    void pointerLeave() override
    {
        m_hoverTab.clear();
        m_island->hoverChanged(false);
    }

    void hoverMove(const ui::PointerEvent &event) override
    {
        const bool inside = m_island->m_body.contains(event.position) || m_pill.contains(event.position) ||
                            m_close.contains(event.position);
        if (inside != m_island->m_hovering)
            m_island->hoverChanged(inside);
        std::string tab;
        for (const auto &[r, view] : m_tabs)
            if (r.contains(event.position))
                tab = view;
        if (tab != m_hoverTab) {
            m_hoverTab = tab;
            m_island->refresh();
        }
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        const PointF pt = event.position;
        Island &is = *m_island;
        m_pressPage = nullptr;
        m_pressAt = pt;
        m_dragOut = false;
        if (event.button == ui::MouseButton::Right) {
            if (is.m_state == Island::State::Expanded) {
                if (Page *page = is.page(is.m_view); page && page->rightPress(local(pt), is))
                    is.refresh();
            } else {
                is.expand("widgets");
            }
            return;
        }
        // The pill and the close circle.
        if (is.m_state == Island::State::Expanded) {
            for (const auto &[r, view] : m_tabs) {
                if (r.contains(pt)) {
                    is.setEditing(false);
                    is.expand(view);
                    return;
                }
            }
            if (m_close.contains(pt)) {
                is.collapse();
                return;
            }
        }
        if (!is.m_body.contains(pt))
            return;
        switch (is.m_state) {
        case Island::State::Idle:
        case Island::State::Peek:
        case Island::State::Hud:
            is.expand(is.m_view.empty() ? "home" : is.m_view);
            return;
        case Island::State::Compact: {
            const auto ranked = is.ranked();
            if (!ranked.empty() && ranked.front().id == "music")
                is.expand("media");
            else if (!ranked.empty() && ranked.front().id == "timer")
                is.expand("pomodoro");
            else if (!ranked.empty() && (ranked.front().id == "clock" || ranked.front().id == "alarm"))
                is.expand("timers");
            else if (!ranked.empty() && ranked.front().id == "reminder")
                is.expand("reminders");
            else if (!ranked.empty() && ranked.front().id == "download")
                is.expand("downloads");
            else if (!ranked.empty() && ranked.front().id == "web-agent")
                is.expand("agents");
            else if (!ranked.empty() && ranked.front().id == "event")
                is.expand("calendar");
            else
                is.expand(is.m_view.empty() ? "home" : is.m_view);
            return;
        }
        case Island::State::Approval:
            if (m_allow.contains(pt))
                is.answerApproval(true);
            else if (m_deny.contains(pt))
                is.answerApproval(false);
            return;
        case Island::State::Reply:
            if (m_send.contains(pt))
                sendReply();
            else if (m_dismiss.contains(pt))
                is.collapse();
            return;
        case Island::State::Expanded:
            break;
        }
        if (Page *page = is.page(is.m_view)) {
            m_pressPage = page;
            if (page->press(local(pt), is)) {
                if (page->wantsKeyboard(is))
                    is.grabKeyboard();
                is.refresh();
                is.layout();
            }
        }
    }

    void pointerMove(const ui::PointerEvent &event) override
    {
        Island &is = *m_island;
        if (!m_pressPage)
            return;
        m_pressPage->move(local(event.position), is);
        const double dx = event.position.x - m_pressAt.x, dy = event.position.y - m_pressAt.y;
        if (!m_dragOut && dx * dx + dy * dy > 64) {
            ui::DragSource source;
            if (m_pressPage->dragStart(local(m_pressAt), is, source)) {
                m_dragOut = true;
                m_pressPage->release(local(event.position), is);
                m_pressPage = nullptr;
                startDrag(std::move(source));
            }
        }
    }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (m_pressPage)
            m_pressPage->release(local(event.position), *m_island);
        m_pressPage = nullptr;
        m_island->layout();
    }

    bool scroll(const ui::ScrollEvent &event) override
    {
        Island &is = *m_island;
        if (is.m_state != Island::State::Expanded)
            return false;
        if (Page *page = is.page(is.m_view); page && page->scroll(event.deltaY != 0 ? event.deltaY : event.deltaX, is)) {
            is.refresh();
            return true;
        }
        return false;
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        Island &is = *m_island;
        if (is.m_state == Island::State::Reply) {
            if (event.key == kEscape)
                is.collapse();
            else if (event.key == kReturn || event.key == kKpEnter)
                sendReply();
            else if (event.key == kBackSpace) {
                while (!m_replyText.empty()) {
                    const unsigned char c = m_replyText.back();
                    m_replyText.pop_back();
                    if ((c & 0xC0) != 0x80)
                        break;
                }
            } else if (!event.text.empty() && static_cast<unsigned char>(event.text[0]) >= 0x20)
                m_replyText += event.text;
            is.refresh();
            return true;
        }
        if (is.m_state == Island::State::Expanded) {
            if (Page *page = is.page(is.m_view); page && page->key(event.key, event.text, is)) {
                if (!page->wantsKeyboard(is))
                    is.releaseKeyboard();
                is.layout();
                return true;
            }
            if (event.key == kEscape) {
                if (is.m_editing)
                    is.setEditing(false);
                else
                    is.collapse();
                return true;
            }
        }
        return false;
    }

    // Files dropped on the notch go to the Shelf (or the open page that takes them).
    bool canDrop(const ui::DropOffer &offer) const override
    {
        const auto &m = offer.mimeTypes();
        return std::find(m.begin(), m.end(), "text/uri-list") != m.end();
    }
    void dragEnter(const ui::DragEvent &) override
    {
        Island &is = *m_island;
        if (is.m_state != Island::State::Expanded) {
            m_dropOpened = true;
            is.expand("shelf");
        }
    }
    uint32_t dragUpdate(const ui::DragEvent &) override { return ui::CopyAction; }
    void dragLeave() override {}
    uint32_t drop(const ui::DragEvent &event) override
    {
        Island *is = m_island;
        std::string view = is->m_view;
        Page *page = is->page(view);
        const PointF at = local(event.position);
        event.offer->read("text/uri-list", [is, view, at](std::string data) {
            std::vector<std::string> paths;
            size_t start = 0;
            while (start < data.size()) {
                size_t end = data.find('\n', start);
                if (end == std::string::npos)
                    end = data.size();
                std::string line = data.substr(start, end - start);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (!line.empty() && line[0] != '#')
                    if (auto file = base::url::toLocalFile(line))
                        paths.push_back(*file);
                start = end + 1;
            }
            if (paths.empty())
                return;
            Page *target = is->page(view);
            if (target && target->accepts({"text/uri-list"}))
                target->dropped(paths, at, *is);
            else if (Page *shelf = is->page("shelf"))
                shelf->dropped(paths, at, *is);
            is->refresh();
        });
        (void)page;
        return ui::CopyAction;
    }

    void paint(ui::Painter &p) override
    {
        // G3: NEXILOOP_ISLAND_TIMING=1 logs each paint's CPU time (the morph frames included).
        // (or the file ~/.cache/nexiloop/island-timing at start, for a session started by the display manager).
        const bool timing = island::timingEnabled();
        const auto started = std::chrono::steady_clock::now();
        paintIsland(p);
        if (timing) {
            const std::string notes = island::takeTimingNotes();
            fprintf(stderr, "island-timing state=%s anim=%.3f paint_ms=%.3f%s\n", m_island->stateName().c_str(),
                    m_island->m_anim,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count(),
                    notes.c_str());
        }
    }

    void paintIsland(ui::Painter &p)
    {
        Island &is = *m_island;
        const ThemeScope themed;
        if (is.advance() && !is.m_frame.isActive())
            is.m_frame.start();
        m_tabs.clear();
        m_pill = {};
        m_close = {};
        const RectF b = is.m_body;
        if (b.width <= 0)
            return;
        {
            island::TimingScope t("body");
            paintBody(p, b);
        }
        const double progress = is.m_anim;
        // Content fades in over the second half of the morph.
        const double fade = std::clamp((progress - 0.45) / 0.55, 0.0, 1.0);
        p.save();
        p.multiplyOpacity(fade);
        switch (is.m_state) {
        case Island::State::Idle:
            break;
        case Island::State::Compact:
            paintCompact(p, b);
            break;
        case Island::State::Peek:
            paintPeek(p, b);
            break;
        case Island::State::Hud:
            paintHud(p, b);
            break;
        case Island::State::Approval:
            paintApproval(p, b);
            break;
        case Island::State::Reply:
            paintReply(p, b);
            break;
        case Island::State::Expanded:
            if (Page *page = is.page(is.m_view)) {
                island::TimingScope t("page");
                p.save();
                p.clipRoundedRect(b, cornerRadius());
                const double k = is.pageScale();
                if (std::abs(k - 1) < 1e-3) {
                    page->paint(p, b, is);
                } else {
                    // The page lays out at 1x; a painter at k times the device scale draws it at
                    // the theme's size, its edges still on whole device pixels. The canvas keeps the
                    // clip set above.
                    ui::Painter scaled(p.canvas(), p.scale() * k);
                    scaled.translate({(p.offset().x + b.x) / k, (p.offset().y + b.y) / k});
                    scaled.multiplyOpacity(p.opacity());
                    page->paint(scaled, {0, 0, b.width / k, b.height / k}, is);
                }
                p.restore();
            }
            break;
        }
        p.restore();
        if (is.m_state == Island::State::Expanded && progress > 0.3 && theme().tabs) {
            island::TimingScope t("pill");
            paintPill(p, b, std::clamp((progress - 0.3) / 0.7, 0.0, 1.0));
        }
        if (is.toastVisible())
            paintToast(p);
    }

    double cornerRadius() const
    {
        const Island &is = *m_island;
        const RectF b = is.m_body;
        const Theme &t = theme();
        const double half = b.height / 2;
        switch (is.m_state) {
        case Island::State::Idle:
            return is.idleShape() == "hardware" ? 10 * t.roundness : half;
        case Island::State::Compact:
        case Island::State::Hud:
            return t.capsule ? half : std::max(6.0, half * t.roundness);
        case Island::State::Peek:
            return t.capsule ? half : 20 * t.roundness;
        default:
            return t.capsule ? std::min(half, 48.0) : std::min(half, (b.width > 500 ? 32.0 : 26.0) * t.roundness);
        }
    }

    // The pill and toast rects as drawn, for the input region and glass.
    RectF pillRect() const { return m_pill; }
    RectF closeRect() const { return m_close; }
    RectF toastRect() const { return m_toast; }

    std::string m_replyText;

private:
    // Page coordinates: from the body's corner, divided by the theme's size (pages lay out at 1x).
    PointF local(PointF pt) const
    {
        const double k = m_island->m_state == Island::State::Expanded ? m_island->pageScale() : 1.0;
        return {(pt.x - m_island->m_body.x) / k, (pt.y - m_island->m_body.y) / k};
    }

    void sendReply()
    {
        Island &is = *m_island;
        if (m_replyText.empty())
            return;
        is.reply(m_replyText);
        m_replyText.clear();
    }

    Color bodyColor() const { return theme().body; }

    void paintBody(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        Color fill = bodyColor();
        const double r = cornerRadius();
        if (is.m_state == Island::State::Idle && theme().idle == "hidden") {
            // Hidden until the pointer comes near: then a faint pill shows where it opens.
            if (!is.m_hovering)
                return;
            fill = fill.withAlpha(fill.a / 255.0 * 0.7);
        }
        if (is.flush()) {
            const double ears = std::min(10.0, b.height / 3);
            p.fillPath(earedBody(b, r, ears), fill);
        } else if (is.m_state == Island::State::Idle && is.idleShape() == "dot") {
            p.fillEllipse(b, fill);
        } else {
            if (is.m_state != Island::State::Idle && is.material() == "black")
                p.drawShadow(b, r, 14, tok::black.withAlpha(0.35), {0, 4});
            p.fillPath(squircle(b, r), fill);
        }
        if (is.material() != "black" || theme().light)
            p.strokePath(squircle(b.adjusted(0.5, 0.5, -0.5, -0.5), r), tok::rim, 1);
    }

    // ---- Compact and tri-island (ref-01, ref-19).
    void paintActivityGlyph(ui::Painter &p, const Island::Activity &a, const RectF &r)
    {
        Island &is = *m_island;
        if (a.id == "music") {
            paintArt(p, r, r.width * 0.25, is);
        } else if (a.id == "recording") {
            const double pulse = 0.55 + 0.45 * std::abs(std::sin(nowSeconds() * 3));
            const double s = r.width * 0.55;
            p.fillEllipse({r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s}, tok::red.withAlpha(pulse));
        } else if (a.progress >= 0) {
            ringArc(p, {r.x + r.width / 2, r.y + r.height / 2}, r.width / 2 - 2, 2.5, a.progress, Color::rgb(a.color),
                    Color::rgb(a.color).withAlpha(0.25));
        } else {
            icon(p, activityIcon(a.id), r, Color::rgb(a.color));
        }
    }

    void paintCompact(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        const auto ranked = is.ranked();
        if (ranked.empty())
            return;
        const auto layout = is.compactLayout();
        // Satellite circles.
        for (size_t i = 0; i < layout.circles.size(); ++i) {
            const RectF c = layout.circles[i];
            p.fillEllipse(c, bodyColor());
            const auto &a = ranked[i + 1];
            paintActivityGlyph(p, a, c.adjusted(6, 6, -6, -6));
        }
        const RectF pill = b;
        const auto &a = ranked.front();
        const RectF lead {pill.x + 5, pill.y + (pill.height - 20) / 2, 20, 20};
        paintActivityGlyph(p, a, lead);
        const RectF trail {pill.right() - 30, pill.y + 6, 24, pill.height - 12};
        if (a.id == "music") {
            paintEqualiser(p, {trail.x + 2, trail.y + 2, 20, trail.height - 4}, true, tok::coral);
        } else if (a.id == "agent") {
            spinner(p, {trail.x + 12, trail.y + trail.height / 2}, 6, std::fmod(nowSeconds(), 1.0), tok::coral);
            text(p, a.label, {lead.right() + 8, pill.y, pill.width - 70, pill.height}, 12.5, 600, tok::text);
        } else {
            const Color c = Color::rgb(a.color);
            text(p, a.label, {pill.x + 30, pill.y, pill.width - 40, pill.height}, 13, 700, c, Align::Right, true);
            if (layout.circles.empty() && a.id != "recording" && a.id != "timer")
                text(p, a.detail, {lead.right() + 8, pill.y, pill.width * 0.55, pill.height}, 12.5, 600, sec(0.75));
        }
    }

    // ---- Peek (ref-18).
    void paintPeek(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        const auto ranked = is.ranked();
        if (ranked.empty()) {
            time_t now = time(nullptr);
            std::tm tm {};
            localtime_r(&now, &tm);
            char date[48];
            strftime(date, sizeof date, "%a %e %b", &tm);
            text(p, two(tm.tm_hour) + ":" + two(tm.tm_min), {b.x + 16, b.y + 10, 80, 22}, 18, 700, tok::text, Align::Left,
                 true);
            text(p, date, {b.x + 16, b.y + 32, 120, 16}, 12, 600, sec(0.6));
            int pct = 0;
            bool charging = false;
            if (readBattery(pct, charging)) {
                icon(p, charging ? "battery-charge-linear" : "battery-full-linear", {b.right() - 64, b.y + 20, 18, 18},
                     charging ? tok::green : tok::text);
                text(p, std::to_string(pct) + "%", {b.right() - 44, b.y + 20, 32, 18}, 12, 700, tok::text, Align::Right,
                     true);
            }
            return;
        }
        const auto &a = ranked.front();
        const Color c = Color::rgb(a.color);
        if (a.id == "music") {
            paintArt(p, {b.x + 10, b.y + 10, 38, 38}, 9, is);
            text(p, a.label, {b.x + 58, b.y + 11, b.width - 100, 18}, 13.5, 700, tok::text);
            text(p, a.detail, {b.x + 58, b.y + 29, b.width - 100, 16}, 12, 500, sec());
            paintEqualiser(p, {b.right() - 34, b.y + 23, 20, 12}, true, tok::coral);
            return;
        }
        icon(p, activityIcon(a.id), {b.x + 14, b.y + 10, 18, 18}, c);
        text(p, a.id == "event" ? a.detail : a.label, {b.right() - 90, b.y + 10, 76, 18}, 13, 700, tok::coral,
             Align::Right, true);
        // The title scrolls when it is longer than the row (marquee).
        const std::string title = a.id == "event" ? a.label : a.detail;
        const RectF row {b.x + 14, b.y + 32, b.width - 28, 18};
        const double w = textWidth(title, 13, 700);
        p.save();
        p.clip(row);
        double offset = 0;
        if (w > row.width && !reduceMotion())
            offset = std::fmod(nowSeconds() * 30, w + 40);
        text(p, title, {row.x - offset, row.y, w + 2, row.height}, 13, 700, tok::text);
        if (offset > 0)
            text(p, title, {row.x - offset + w + 40, row.y, w + 2, row.height}, 13, 700, tok::text);
        p.restore();
    }

    // ---- HUDs (ref-04).
    void paintHud(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        const std::string kind = is.m_hudKind;
        if (kind == "airpods" || kind == "headset") {
            const auto &h = is.services().headset;
            icon(p, "headphones-round-sound-bold", {b.x + 18, b.y + 18, 28, 28}, tok::text);
            text(p, h.name.empty() ? is.m_hudDetail : h.name, {b.x + 54, b.y + 14, 120, 18}, 13, 700, tok::text);
            text(p, "Connected", {b.x + 54, b.y + 32, 120, 16}, 11.5, 500, sec(0.6));
            struct R {
                int v;
                const char *l;
            };
            std::vector<R> rings;
            if (h.pods.valid)
                rings = {{h.pods.left, "L"}, {h.pods.right, "R"}, {h.pods.box, "C"}};
            else if (h.single >= 0)
                rings = {{h.single, ""}};
            double x = b.right() - 18 - 34 * rings.size();
            for (const auto &r : rings) {
                const PointF c {x + 15, b.y + b.height / 2};
                const Color col = r.v >= 0 && r.v <= 20 ? tok::red : tok::ring;
                ringArc(p, c, 13, 3, r.v >= 0 ? r.v / 100.0 : 0, col, col.withAlpha(0.25));
                text(p, r.l, {c.x - 8, c.y - 7, 16, 14}, 10, 800, tok::text, Align::Center);
                x += 34;
            }
            return;
        }
        const std::string glyph = kind == "brightness"   ? "sun-bold"
                                  : kind == "keyboard"   ? "keyboard-linear"
                                  : kind == "microphone" ? "microphone-2-bold"
                                  : is.m_hudLevel <= 0   ? "volume-cross-linear"
                                                         : "volume-loud-bold";
        icon(p, glyph, {b.x + 12, b.y + (b.height - 16) / 2, 16, 16}, tok::text);
        const RectF track {b.x + 38, b.y + b.height / 2 - 3, b.width - 92, 6};
        p.fillRoundedRect(track, 3, tok::white.withAlpha(0.2));
        p.fillRoundedRect({track.x, track.y, std::max(6.0, track.width * is.m_hudLevel), 6}, 3, tok::white);
        char pct[8];
        snprintf(pct, sizeof pct, "%d", int(std::lround(is.m_hudLevel * 100)));
        text(p, pct, {b.right() - 46, b.y, 34, b.height}, 12, 700, tok::text, Align::Right, true);
    }

    // ---- Agent approval: Deny / Allow, answered by a click only.
    void paintApproval(ui::Painter &p, const RectF &b)
    {
        const Island::Approval *a = m_island->pendingApproval();
        if (!a)
            return;
        p.fillEllipse({b.x + 18, b.y + 18, 32, 32}, tok::coral.withAlpha(0.2));
        icon(p, "magic-stick-3-bold", {b.x + 25, b.y + 25, 18, 18}, tok::coral);
        text(p, a->agent.empty() ? "An agent" : a->agent, {b.x + 60, b.y + 16, b.width - 80, 16}, 12, 700, tok::coral);
        text(p, a->action, {b.x + 60, b.y + 33, b.width - 80, 20}, 15, 700, tok::text);
        text(p, a->detail, {b.x + 60, b.y + 54, b.width - 80, 16}, 12, 500, sec(0.6), Align::Left, true);
        const double w = (b.width - 48) / 2;
        m_deny = {b.x + 18, b.bottom() - 50, w, 36};
        m_allow = {m_deny.right() + 12, b.bottom() - 50, w, 36};
        p.fillRoundedRect(m_deny, 18, tok::control);
        text(p, "Deny", m_deny, 14, 700, tok::text, Align::Center);
        p.fillRoundedRect(m_allow, 18, tok::selectBlue);
        text(p, "Allow", m_allow, 14, 700, tok::white, Align::Center);
    }

    // ---- Inline reply.
    void paintReply(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        icon(p, "chat-round-line-bold", {b.x + 16, b.y + 14, 18, 18}, tok::green);
        text(p, is.m_replyApp, {b.x + 42, b.y + 14, b.width - 90, 18}, 12, 700, sec(0.7));
        text(p, is.m_replySummary, {b.x + 16, b.y + 34, b.width - 32, 18}, 13.5, 700, tok::text);
        m_dismiss = {b.right() - 36, b.y + 12, 22, 22};
        icon(p, "close-circle-linear", m_dismiss, sec(0.6));
        const RectF field {b.x + 14, b.bottom() - 42, b.width - 64, 30};
        p.fillRoundedRect(field, 15, tok::control);
        const bool empty = m_replyText.empty();
        const double tw = text(p, empty ? "Reply…" : m_replyText, field.adjusted(14, 0, -14, 0), 13, 500,
                               empty ? sec(0.4) : tok::text);
        if (std::fmod(nowSeconds(), 1.0) < 0.6)
            p.fillRect({field.x + 14 + (empty ? 0 : tw) + 1, field.y + 7, 1.5, 16}, tok::selectBlue);
        m_send = {field.right() + 8, field.y - 1, 32, 32};
        p.fillEllipse(m_send, empty ? tok::control : tok::selectBlue);
        icon(p, "plain-bold", m_send.adjusted(8, 8, -8, -8), tok::white);
    }

    // ---- The tab strip (ref-03): home, shelf (+ count), widgets, then the open widget. Icons only,
    // one linear style on a 20 px grid; the name shows under the strip on hover (or always, or never).
    void paintPill(ui::Painter &p, const RectF &b, double alpha)
    {
        Island &is = *m_island;
        const Theme &th = theme();
        struct Tab {
            std::string view, glyph, name;
            int badge = 0;
        };
        std::vector<Tab> tabs = {{"home", "home-2-linear", "Home"},
                                 {"shelf", "inbox-archive-linear", "Shelf"},
                                 {"widgets", "widget-4-linear", "Widgets"}};
        const int shelfCount = int(is.services().shelf().size());
        tabs[1].badge = shelfCount;
        Page *page = is.page(is.m_view);
        const std::string widget = page ? page->widgetIcon() : std::string();
        const bool widgetPage = is.m_view != "home" && is.m_view != "shelf" && is.m_view != "widgets";
        if (widgetPage) {
            std::string name = is.m_view;
            std::string glyph = widget.empty() ? "music-note-2-linear" : widget;
            for (const auto &c : catalog())
                if (c.page == is.m_view) {
                    name = c.name;
                    if (widget.empty())
                        glyph = c.icon;
                }
            // One style: a bold glyph name falls back to its linear twin.
            const auto dash = glyph.rfind('-');
            if (dash != std::string::npos && glyph.substr(dash) == "-bold" && fs::exists(iconPath(glyph.substr(0, dash) + "-linear")))
                glyph = glyph.substr(0, dash) + "-linear";
            if (!name.empty())
                name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
            tabs.push_back({is.m_view, glyph, name});
        }
        double width = 10 + kTab * tabs.size() + (shelfCount > 0 ? 16 : 0) + (widgetPage ? 9 : 0);
        const double gapClose = widgetPage ? 8 + kPillHeight : 0;
        const double x0 = b.x + b.width / 2 - (width + gapClose) / 2;
        m_pill = {x0, b.bottom() + kPillGap, width, kPillHeight};
        p.save();
        p.multiplyOpacity(alpha);
        p.fillRoundedRect(m_pill, kPillHeight / 2, bodyColor());
        if (is.material() != "black" || th.light)
            p.strokeRoundedRect(m_pill, kPillHeight / 2, tok::rim);
        double x = m_pill.x + 5;
        for (size_t i = 0; i < tabs.size(); ++i) {
            if (widgetPage && i == 3) {
                p.fillRect({x + 4, m_pill.y + 9, 1, 14}, tok::ink.withAlpha(0.2));
                x += 9;
            }
            const auto &t = tabs[i];
            const double w = kTab + (t.badge > 0 ? 16 : 0);
            const RectF slot {x, m_pill.y + 2, w, kPillHeight - 4};
            const bool active = is.m_view == t.view;
            const bool hovered = m_hoverTab == t.view;
            if (active)
                p.fillRoundedRect(slot.adjusted(1, 1, -1, -1), (slot.height - 2) / 2, th.accent.withAlpha(th.light ? 0.16 : 0.26));
            else if (hovered)
                p.fillRoundedRect(slot.adjusted(1, 1, -1, -1), (slot.height - 2) / 2, tok::ink.withAlpha(0.08));
            const std::string glyph = fs::exists(iconPath(t.glyph)) ? t.glyph : "widget-4-linear";
            icon(p, glyph, {slot.x + (kTab - kTabIcon) / 2, slot.y + (slot.height - kTabIcon) / 2, kTabIcon, kTabIcon},
                 active ? (th.light ? mix(th.accent, Color::rgb(0x000000), 0.25) : mix(th.accent, Color::rgb(0xFFFFFF), 0.45))
                        : sec(hovered ? 0.95 : 0.7));
            if (t.badge > 0) {
                const RectF bd {slot.x + kTab - 6, slot.y + 7, 18, 14};
                p.fillRoundedRect(bd, 7, tok::selectBlue);
                text(p, std::to_string(std::min(t.badge, 99)), bd, 9.5, 800, tok::white, Align::Center, true);
            }
            m_tabs.emplace_back(slot, t.view);
            // Names: under the hovered tab, or under every tab.
            if ((th.tabLabels == "hover" && hovered) || th.tabLabels == "always") {
                const double tw = textWidth(t.name, 11, 600) + 16;
                const RectF tip {slot.x + slot.width / 2 - tw / 2, m_pill.bottom() + 6, tw, 20};
                p.fillRoundedRect(tip, 10, th.light ? Color::rgb(0x1D1D1F).withAlpha(0.88) : Color {44, 44, 46, 235});
                text(p, t.name, tip, 11, 600, tok::white, Align::Center);
            }
            x += w;
        }
        if (widgetPage) {
            m_close = {m_pill.right() + 8, m_pill.y, kPillHeight, kPillHeight};
            p.fillEllipse(m_close, bodyColor());
            if (is.material() != "black" || th.light)
                p.strokeRoundedRect(m_close, kPillHeight / 2, tok::rim);
            icon(p, "close-circle-linear", m_close.adjusted(6, 6, -6, -6), sec(0.8));
        }
        p.restore();
    }

    // ---- Toast (ref-12): a capsule under the island.
    void paintToast(ui::Painter &p)
    {
        Island &is = *m_island;
        const double age = seconds(std::chrono::steady_clock::now() - is.toastAt);
        const double alpha = std::clamp(std::min(age / 0.2, (3.2 - age) / 0.3), 0.0, 1.0);
        const double tw = textWidth(is.toastTitle, 13, 700), dw = is.toastDetail.empty() ? 0 : textWidth(is.toastDetail, 13, 500) + 8;
        const double w = std::min(kWindowWidth - 40, 48 + tw + dw + 18);
        const double top = (m_pill.height > 0 ? m_pill.bottom() : is.m_body.bottom()) + 10;
        m_toast = {kWindowWidth / 2 - w / 2, top, w, 40};
        p.save();
        p.multiplyOpacity(alpha);
        p.drawShadow(m_toast, 20, 12, tok::black.withAlpha(0.3), {0, 3});
        p.fillRoundedRect(m_toast, 20, tok::toastBg);
        const bool bad = is.toastIcon == "danger-triangle-bold";
        icon(p, is.toastIcon.empty() ? "check-circle-bold" : is.toastIcon, {m_toast.x + 14, m_toast.y + 10, 20, 20},
             bad ? tok::amber : tok::green);
        text(p, is.toastTitle, {m_toast.x + 42, m_toast.y, tw + 2, 40}, 13, 700, tok::white);
        if (dw > 0)
            text(p, is.toastDetail, {m_toast.x + 42 + tw + 8, m_toast.y, w - 60 - tw, 40}, 13, 500, sec(0.7));
        p.restore();
    }

    Island *m_island;
    std::vector<std::pair<RectF, std::string>> m_tabs;
    RectF m_pill, m_close, m_toast, m_allow, m_deny, m_send, m_dismiss;
    Page *m_pressPage = nullptr;
    PointF m_pressAt;
    bool m_dragOut = false;
    bool m_dropOpened = false;
    std::string m_hoverTab;
};

// ---------------------------------------------------------------------------

const std::vector<std::string> &Island::viewNames()
{
    static const std::vector<std::string> names = {"home",    "media",   "calendar", "weather", "pomodoro", "shelf",
                                                   "clipboard", "notes", "lyrics",   "system",  "storage",  "audio",
                                                   "ai",      "capture", "remover",  "face",    "tools",    "widgets",
                                                   "intelligence", "battery", "network", "downloads", "timers",
                                                   "worldclock", "reminders", "calc", "camera", "translate",
                                                   "upnext", "agents"};
    return names;
}

static std::string canonicalView(const std::string &view)
{
    if (view == "music")
        return "media";
    if (view == "mixer")
        return "audio";
    if (view == "cleaner")
        return "storage";
    if (view == "dashboard" || view == "edit")
        return "home";
    return view;
}

Island::Island(Shell *shell, IslandSources sources)
    : m_shell(shell)
    , m_sources(std::move(sources))
    , m_hudTimer(core::mainLoop())
    , m_tick(core::mainLoop())
    , m_frame(core::mainLoop())
    , m_hoverTimer(core::mainLoop())
    , m_trimTimer(core::mainLoop())
{
    // G2: blocks of 512 KB and up (decoded pictures, raster and texture buffers) are mapped on
    // their own, so they go back to the system when freed instead of growing the heap (glibc
    // otherwise raises this threshold up to 32 MB after the first large free).
    mallopt(M_MMAP_THRESHOLD, 512 * 1024);
    m_services = std::make_unique<Services>(this);
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    // The shapes draw their own shadow; the window (mostly transparent) casts none.
    if (m_window->surface())
        m_window->surface()->setCastsShadow(false);
    auto view = std::make_unique<IslandView>(this);
    m_view_ = view.get();
    m_window->setContentView(std::move(view));

    m_hudTimer.setSingleShot(true);
    m_hudTimer.onTimeout = [this] {
        if (m_state == State::Hud) {
            m_state = m_before == State::Hud ? State::Idle : m_before;
            if (m_state == State::Idle && !ranked().empty())
                m_state = State::Compact;
            apply();
        }
    };
    m_hoverTimer.setSingleShot(true);
    m_hoverTimer.onTimeout = [this] {
        const std::string openOn = nexiloop::Config::instance().value("Island/OpenOn", "click");
        if (m_hoverWanted && m_hovering) {
            if (m_state == State::Idle || m_state == State::Compact) {
                if (openOn == "hover")
                    expand(m_view);
                else
                    peek(true);
            }
        } else if (!m_hoverWanted && !m_hovering) {
            if (m_state == State::Peek)
                peek(false);
            else if (m_state == State::Expanded && !m_editing && !m_keyboard &&
                     nexiloop::Config::instance().flag("Island/CloseOnLeave", true))
                collapse();
        }
    };
    // Ten seconds after the island closes, give back what the open pages held (G2).
    m_trimTimer.setSingleShot(true);
    m_trimTimer.onTimeout = [this] {
        if (m_state != State::Expanded && m_state != State::Reply && m_state != State::Approval)
            trim(true);
    };
    // A picture decoded off the loop landed: draw it (not while idle, which shows none).
    m_subscriptions.push_back(island::picturesLoaded().connect([this] {
        if (m_state != State::Idle)
            refresh();
    }));
    m_frame.setInterval(std::chrono::milliseconds(16));
    m_frame.onTimeout = [this] { frame(); };
    m_tick.setInterval(std::chrono::seconds(1));
    m_tick.onTimeout = [this] { tick(); };
    m_tick.start();
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { apply(); }));
    m_body = m_from = m_to = targetBody();
    if (nexiloop::Config::instance().flag("Island/Enabled", true))
        apply();
}

Island::~Island()
{
    m_subscriptions.clear();
    m_trimTimer.stop();
    m_frame.stop();
    m_tick.stop();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_window.reset();
    m_pages.clear();
    m_services.reset();
}

bool Island::registerService()
{
    if (m_service)
        return true;
    dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto object = std::make_unique<dbus::Object>(bus, "/Island", "org.nexiloop.Island");
    object->addMethod("idle", [this] { idle(); });
    object->addMethod("compact", [this] { compact(); });
    object->addMethod("collapse", [this] { collapse(); });
    object->addMethod("expand", [this](const std::string &view) { expand(view); }, dbus::ArgumentNames {{"view"}, {}});
    object->addMethod("openWidget", [this](const std::string &id) { expand(id); }, dbus::ArgumentNames {{"id"}, {}});
    object->addMethod("setEditing", [this](bool on) {
        if (on)
            expand("edit");
        else
            setEditing(false);
    }, dbus::ArgumentNames {{"editing"}, {}});
    object->addMethod("hud", [this](const std::string &kind, double level) { hud(kind, level); },
                      dbus::ArgumentNames {{"kind", "level"}, {}});
    object->addMethod("headset",
                      [this](const std::string &name, int32_t left, int32_t right, int32_t box) {
                          auto &h = m_services->headset;
                          h.name = name;
                          h.pods = {};
                          if (left >= 0 || right >= 0) {
                              h.pods.valid = true;
                              h.pods.left = left;
                              h.pods.right = right;
                              h.pods.box = box;
                              h.single = -1;
                          } else {
                              h.single = box;
                          }
                          hud("airpods", 0);
                      },
                      dbus::ArgumentNames {{"name", "left", "right", "box"}, {}});
    // Agents ask; only a click in the island answers (there is no answer method on the bus).
    object->addMethod("requestApproval",
                      [this](const std::string &agent, const std::string &action, const std::string &detail) {
                          return requestApproval(agent, action, detail);
                      },
                      dbus::ArgumentNames {{"agent", "action", "detail"}, {"id"}});
    object->addMethod("approvalAnswer", [this](uint32_t id) { return int32_t(approvalAnswer(id)); },
                      dbus::ArgumentNames {{"id"}, {"answer"}});
    object->addMethod("setActivity",
                      [this](const std::string &id, const std::string &label, const std::string &detail, uint32_t color) {
                          setActivity({id, label, detail, color});
                      },
                      dbus::ArgumentNames {{"id", "label", "detail", "color"}, {}});
    object->addMethod("setProgress",
                      [this](const std::string &id, double progress) {
                          for (auto &a : m_activities)
                              if (a.id == id)
                                  a.progress = progress;
                          refresh();
                      },
                      dbus::ArgumentNames {{"id", "progress"}, {}});
    object->addMethod("clearActivity", [this](const std::string &id) { clearActivity(id); },
                      dbus::ArgumentNames {{"id"}, {}});
    object->addMethod("toast", [this](const std::string &title, const std::string &detail) { toast(title, detail); },
                      dbus::ArgumentNames {{"title", "detail"}, {}});
    object->addMethod("shelfAdd",
                      [this](const std::string &path) {
                          std::error_code ec;
                          if (!fs::exists(path, ec))
                              return false;
                          m_services->shelfAdd({path});
                          refresh();
                          return true;
                      },
                      dbus::ArgumentNames {{"path"}, {"ok"}});
    object->addMethod("pomodoro",
                      [this](const std::string &command) {
                          auto &pm = m_services->pomodoro;
                          if (command == "start" && !pm.running)
                              m_services->startPomodoro();
                          else if (command == "stop" && pm.running)
                              m_services->stopPomodoro();
                          else if (command == "break")
                              pm.breakMode = true;
                          else if (command == "focus")
                              pm.breakMode = false;
                          refresh();
                          return std::string(pm.running ? "running " : "stopped ") + (pm.breakMode ? "break " : "focus ") +
                                 std::to_string(pm.running ? pm.remaining() : pm.length());
                      },
                      dbus::ArgumentNames {{"command"}, {"status"}});
    object->addMethod("lockMediaState", [this] {
        MprisPlayer *pl = player();
        if (!pl)
            return std::string("{}");
        base::json::Value v = base::json::Value::object();
        v.insert("title", pl->title());
        v.insert("artist", pl->artist());
        v.insert("playing", pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing);
        v.insert("art", m_services->artPath());
        v.insert("lyrics", int64_t(m_services->lyrics().size()));
        return v.serialize();
    });
    object->addMethod("state", [this] { return stateName(); });
    object->addMethod("geometry", [this] {
        char b[320];
        const RectF target = targetBody();
        snprintf(b, sizeof b,
                 "body=%.0f,%.0f %.0fx%.0f to=%.0f,%.0f %.0fx%.0f target=%.2f,%.2f %.2fx%.2f anim=%.4f frames=%d settle=%d "
                 "stale=%d toast=%d window=%d,%d %dx%d",
                 m_body.x, m_body.y, m_body.width, m_body.height, m_to.x, m_to.y, m_to.width, m_to.height, target.x, target.y,
                 target.width, target.height, m_anim, int(m_frame.isActive()), m_settle, int(m_windowStale),
                 int(toastVisible()), m_windowRect.x(), m_windowRect.y(), m_windowRect.width(), m_windowRect.height());
        return std::string(b);
    });
    object->addMethod("createdViews", [this] {
        std::string names;
        for (const auto &[name, page] : m_pages)
            names += (names.empty() ? "" : ",") + name;
        return names;
    });
    if (!object->publish() || !bus->requestName("org.nexiloop.Island", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(object);
    return true;
}

std::string Island::stateName() const
{
    switch (m_state) {
    case State::Idle:
        return "idle";
    case State::Compact:
        return m_activities.size() > 1 ? "compact:tri" : "compact";
    case State::Peek:
        return "peek";
    case State::Expanded:
        return "expanded:" + m_view + (m_editing ? ":edit" : "");
    case State::Hud:
        return "hud:" + m_hudKind;
    case State::Approval:
        return "approval";
    case State::Reply:
        return "reply";
    }
    return "idle";
}

Page *Island::page(const std::string &name)
{
    m_pageSeen[name] = std::chrono::steady_clock::now();
    auto it = m_pages.find(name);
    if (it != m_pages.end())
        return it->second.get();
    std::unique_ptr<Page> page = makePage(name);
    if (!page)
        return nullptr;
    CF_DEBUG(cfIsland) << "Created island view " << name;
    return m_pages.emplace(name, std::move(page)).first->second.get();
}

MprisPlayer *Island::player() const
{
    if (!m_sources.players)
        return nullptr;
    MprisManager *mgr = m_sources.players();
    MprisPlayer *pl = mgr ? mgr->current() : nullptr;
    if (!pl || !pl->isReady())
        return nullptr;
    if (pl->playbackStatus() == MprisPlayer::PlaybackStatus::Stopped && pl->title().empty())
        return nullptr;
    return pl;
}

std::vector<Island::Activity> Island::ranked() const
{
    std::vector<Activity> out = m_activities;
    std::stable_sort(out.begin(), out.end(),
                     [](const Activity &a, const Activity &b) { return activityRank(a.id) < activityRank(b.id); });
    if (out.size() > 3)
        out.resize(3);
    return out;
}

std::string Island::idleShape() const
{
    // The theme's names (pill, notch, dot, hidden) in the shapes' older names.
    const std::string &idle = theme().idle;
    return idle == "notch" ? "hardware" : idle == "dot" ? "dot" : idle == "hidden" ? "hidden" : "squircle";
}

std::string Island::material() const
{
    return theme().material;
}

bool Island::lightTone() const
{
    return theme().light;
}

bool Island::flush() const
{
    if (nexiloop::Config::instance().flag("Island/Flush", false))
        return m_state != State::Idle || idleShape() == "hardware";
    switch (m_state) {
    case State::Idle:
        return idleShape() == "hardware";
    case State::Hud:
        return m_hudKind == "airpods" || m_hudKind == "headset";
    case State::Expanded:
        return m_view == "ai" || m_view == "pomodoro";
    default:
        return false;
    }
}

bool Island::toastVisible() const
{
    return !toastTitle.empty() && seconds(std::chrono::steady_clock::now() - toastAt) < 3.2;
}

ui::SizeF Island::targetSize() const
{
    const RectF r = targetBody();
    return {r.width, r.height};
}

Island::CompactLayout Island::compactLayout() const
{
    CompactLayout l;
    const auto r = ranked();
    if (m_state != State::Compact || r.size() < 2)
        return l;
    const RectF b = m_body;
    const double d = b.height;
    if (r.size() == 2) {
        l.circles.push_back({b.right() + 8, b.y, d, d});
    } else {
        l.circles.push_back({b.x - 8 - d, b.y, d, d});
        l.circles.push_back({b.right() + 8, b.y, d, d});
    }
    return l;
}

double Island::pageScale() const
{
    Page *p = const_cast<Island *>(this)->page(m_view);
    const double width = p ? p->size(*const_cast<Island *>(this)).width : 600;
    return std::min(theme().scale, (kWindowWidth - 16) / std::max(1.0, width));
}

RectF Island::targetBody() const
{
    const double cx = kWindowWidth / 2;
    // Every shape at the theme's size (compact, regular, large); the hardware notch keeps its own.
    const double k = theme().scale;
    auto centred = [cx, k](double w, double h, double y) { return RectF {cx - w * k / 2, y, w * k, h * k}; };
    auto exact = [cx](double w, double h, double y) { return RectF {cx - w / 2, y, w, h}; };
    switch (m_state) {
    case State::Idle: {
        const std::string shape = idleShape();
        if (shape == "dot")
            return centred(10, 10, 11);
        if (shape == "hardware") {
            const auto parts = nexiloop::Config::instance().value("Island/NotchRect", "180,32");
            const auto comma = parts.find(',');
            double w = 180, h = 32;
            try {
                w = std::stod(parts.substr(0, comma));
                h = comma == std::string::npos ? 32 : std::stod(parts.substr(comma + 1));
            } catch (...) {
            }
            return exact(std::clamp(w, 60.0, 400.0), std::clamp(h, 16.0, 48.0), 0);
        }
        return centred(36, 12, 10);
    }
    case State::Compact:
        return ranked().size() > 1 ? centred(160, 28, 2) : centred(242, 28, 2);
    case State::Peek:
        return centred(236, 58, 2);
    case State::Hud:
        if (m_hudKind == "airpods" || m_hudKind == "headset")
            return centred(292, 64, 0);
        return centred(284, 28, 2);
    case State::Approval:
        return centred(440, 132, 6);
    case State::Reply:
        return centred(432, 104, 6);
    case State::Expanded: {
        Page *p = const_cast<Island *>(this)->page(m_view);
        const SizeF s = p ? p->size(*const_cast<Island *>(this)) : SizeF {600, 190};
        // Wider than the window allows at a large size: the page keeps the window's width.
        const double fit = pageScale();
        return RectF {cx - s.width * fit / 2, flush() ? 0.0 : 6.0, s.width * fit, s.height * fit};
    }
    }
    return centred(36, 12, 10);
}

void Island::startMorph()
{
    m_from = m_body;
    m_to = targetBody();
    m_opening = m_to.width * m_to.height >= m_from.width * m_from.height;
    m_morphAt = std::chrono::steady_clock::now();
    m_anim = 0;
    m_settle = 4;
    if (reduceMotion() || theme().speed <= 0) {
        m_body = m_to;
        m_anim = 1;
    }
    updateWindow();
    m_frame.stop();
    m_frame.setInterval(std::chrono::milliseconds(16));
    m_frame.start();
}

bool Island::needsFrames() const
{
    if (m_anim < 1 || toastVisible() || m_settle > 0 || m_windowStale)
        return true;
    if (m_state == State::Compact || m_state == State::Peek || m_state == State::Reply)
        return true;
    if (m_state == State::Expanded) {
        auto it = m_pages.find(m_view);
        if (it != m_pages.end() && it->second->animating(*const_cast<Island *>(this)))
            return true;
    }
    return false;
}

bool Island::advance()
{
    if (m_anim >= 1)
        return false;
    const double t = seconds(std::chrono::steady_clock::now() - m_morphAt);
    const double speed = std::max(0.2, theme().speed);
    const double response = (m_opening ? 0.38 : 0.30) * speed, damping = m_opening ? 0.80 : 1.0;
    const double v = spring(t, response, damping);
    m_body = lerp(m_from, m_to, v);
    m_body.width = std::max(1.0, m_body.width);
    m_body.height = std::max(1.0, m_body.height);
    m_anim = std::clamp(t / (response * 1.1), 0.0, 0.999);
    if (t > response * 2.4) {
        m_body = m_to;
        m_anim = 1;
        m_settle = 4;
        m_windowStale = true;
        return true; // finished
    }
    return false;
}

void Island::frame()
{
    if (m_anim < 1 && !advance())
        applyGlass();
    if (m_windowStale) {
        m_windowStale = false;
        updateWindow();
    } else if (m_state == State::Expanded) {
        // Pages whose size follows their data (drawers, mixer rows).
        const RectF target = targetBody();
        if (m_anim >= 1 && target != m_to) {
            startMorph();
            return;
        }
    }
    if (!paintLive())
        refresh();
    if (m_anim >= 1 && m_settle > 0)
        --m_settle;
    if (!needsFrames()) {
        m_frame.stop();
        return;
    }
    // 60 Hz while morphing, 30 Hz for ambient animation (a running timer keeps its period, so
    // re-arm it when the rate changes).
    const auto rate = std::chrono::milliseconds(m_anim < 1 ? 16 : 33);
    if (m_frame.interval() != rate) {
        m_frame.stop();
        m_frame.setInterval(rate);
        m_frame.start();
    }
}

bool Island::paintLive()
{
    // G3: an ambient frame (the equaliser, the scrubber, sung lyrics) repaints only the parts
    // the page says move; any change of state, size or data still repaints the whole window.
    if (!m_view_ || m_anim < 1 || m_settle > 0 || m_windowStale || m_state != State::Expanded || toastVisible())
        return false;
    auto it = m_pages.find(m_view);
    if (it == m_pages.end() || !it->second->animating(*this))
        return false;
    const std::vector<RectF> rects = it->second->liveRects(*this);
    if (rects.empty())
        return false;
    for (const RectF &r : rects)
        m_view_->requestPaint(RectF {m_body.x + r.x, m_body.y + r.y, r.width, r.height});
    return true;
}

void Island::updateWindow()
{
    if (!m_window)
        return;
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? output->bounds : base::Rect(0, 0, 1920, 1080);
    const RectF span = unite(m_from, m_to);
    const double height = std::ceil(std::max(span.bottom(), m_body.bottom()) + kPillGap + kPillHeight + 10 + 40 + 24);
    const base::Rect g(area.x() + (area.width() - int(kWindowWidth)) / 2, area.y(), int(kWindowWidth), int(height));
    if (g != m_windowRect) {
        m_windowRect = g;
        m_window->setGeometry(g);
    }
    // Input: the shapes drawn (the idle notch gets a menu-bar-high target).
    std::vector<base::Rect> rects;
    RectF body = m_anim < 1 ? unite(m_body, m_to) : m_body;
    if (m_state == State::Idle)
        body = unite(body, RectF {kWindowWidth / 2 - 90, 0, 180, 32});
    rects.push_back(snap(body));
    if (m_state == State::Compact)
        for (const RectF &c : compactLayout().circles)
            rects.push_back(snap(c));
    if (m_view_) {
        if (m_state == State::Expanded && theme().tabs) {
            // The pill sits under the body; reserve its row across the window's middle (and the
            // name shown under a hovered tab).
            rects.push_back(snap({body.x + body.width / 2 - 150, body.bottom(), 300, kPillGap + kPillHeight}));
        }
        if (toastVisible() && m_view_->toastRect().width > 0)
            rects.push_back(snap(m_view_->toastRect()));
    }
    m_window->setInputRegion(base::Region::fromRects(rects));
    applyGlass();
}

void Island::applyGlass()
{
    if (!m_window)
        return;
    if (material() == "black") {
        if (!m_glassRects.empty()) {
            m_glassRects.clear();
            m_window->setBackgroundBlur(base::Rect(), 0, render::GlassParams {});
        }
        return;
    }
    std::vector<RectF> rects = {m_body};
    std::vector<render::BackdropItem> items;
    render::BackdropItem body;
    body.rect = base::RectF(m_body.x, m_body.y, m_body.width, m_body.height);
    body.radius = m_view_ ? m_view_->cornerRadius() : m_body.height / 2;
    items.push_back(body);
    if (m_view_ && m_state == State::Expanded && m_view_->pillRect().width > 0) {
        const RectF p = m_view_->pillRect();
        rects.push_back(p);
        render::BackdropItem pill;
        pill.rect = base::RectF(p.x, p.y, p.width, p.height);
        pill.radius = p.height / 2;
        pill.circular = true;
        items.push_back(pill);
        if (m_view_->closeRect().width > 0) {
            const RectF c = m_view_->closeRect();
            rects.push_back(c);
            render::BackdropItem close;
            close.rect = base::RectF(c.x, c.y, c.width, c.height);
            close.radius = c.height / 2;
            close.circular = true;
            items.push_back(close);
        }
    }
    if (rects == m_glassRects)
        return;
    m_glassRects = rects;
    const double tint = lightTone() ? 0.92 : 0.06;
    m_window->setBackgroundBlurItems(
            items, nexiloop::applyMaterial(popupGlass(tint, tint, tint * 1.1, material() == "acrylic" ? 0.7 : 0.42), "Notch"));
}

void Island::apply()
{
    if (!nexiloop::Config::instance().flag("Island/Enabled", true) || m_locked) {
        m_window->hide();
        m_shown = false;
        return;
    }
    layout();
    if (!m_shown) {
        m_body = m_to;
        m_anim = 1;
        updateWindow();
        m_window->show();
        m_shown = true;
    }
    refresh();
}

void Island::layout()
{
    if (targetBody() != m_to || m_anim >= 1 && m_body != m_to)
        startMorph();
    else if (needsFrames() && !m_frame.isActive())
        m_frame.start();
}

base::dbus::Connection *Island::bus() const
{
    return m_shell ? m_shell->bus() : nullptr;
}

void Island::refresh()
{
    if (m_shown && !m_frame.isActive()) {
        // One more painted frame after any change (a resize can swallow a lone repaint).
        m_settle = std::max(m_settle, 2);
        m_frame.start();
    }
    if (m_view_)
        m_view_->requestPaint();
}

void Island::hoverChanged(bool inside)
{
    m_hovering = inside;
    m_hoverWanted = inside;
    if (inside) {
        if (m_state == State::Idle || m_state == State::Compact) {
            m_hoverTimer.setInterval(std::chrono::milliseconds(150));
            m_hoverTimer.start();
        } else {
            m_hoverTimer.stop();
        }
    } else if (m_state == State::Peek || m_state == State::Expanded) {
        m_hoverTimer.setInterval(std::chrono::milliseconds(m_state == State::Peek ? 120 : 600));
        m_hoverTimer.start();
    }
}

void Island::grabKeyboard()
{
    if (m_keyboard)
        return;
    m_keyboard = true;
    m_window->setFocusPolicy(wm::FocusPolicy::Normal);
    m_window->activate();
    if (m_view_)
        m_view_->setFocus();
}

void Island::releaseKeyboard()
{
    if (!m_keyboard)
        return;
    m_keyboard = false;
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
}

void Island::tick()
{
    ++m_ticks;
    Services &sv = *m_services;
    island::tickWidgets(*this);
    if (m_recording) {
        const auto s = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - m_recordingSince)
                               .count();
        setActivity({"recording", two(int(s / 60)) + ":" + two(int(s % 60)), "Screen recording", 0xF93E42});
    }
    // Music.
    if (MprisPlayer *pl = player(); pl && pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing) {
        pl->refresh();
        setActivity({"music", pl->title().empty() ? pl->identity() : pl->title(), pl->artist(), 0xFF6B5E});
    } else {
        clearActivity("music");
    }
    // Focus timer.
    sv.tickPomodoro();
    if (sv.pomodoro.running) {
        const int left = sv.pomodoro.remaining();
        Activity a {"timer", mmss(left), sv.pomodoro.breakMode ? "Break" : "Focus",
                    sv.pomodoro.breakMode ? 0x30D158u : 0xFF9F0Au};
        a.progress = sv.pomodoro.length() > 0 ? double(left) / sv.pomodoro.length() : 0;
        setActivity(a);
    } else {
        clearActivity("timer");
    }
    // The next event within ten minutes.
    if (nexiloop::Config::instance().flag("Island/EventCountdown", true)) {
        const time_t now = time(nullptr);
        const CalendarEvent *next = nullptr;
        auto events = sv.events(now - 60, now + 600);
        for (const auto &e : events)
            if (!e.allDay && e.start >= now && (!next || e.start < next->start))
                next = &e;
        if (next)
            setActivity({"event", next->title, mmss(next->start - now), 0xF93E42});
        else
            clearActivity("event");
    }
    // Charging.
    int pct = 0;
    bool charging = false;
    if (readBattery(pct, charging) && charging && pct < 100)
        setActivity({"charging", std::to_string(pct) + "%", "Charging", 0x30D158});
    else
        clearActivity("charging");
    if (m_ticks % 5 == 0)
        sv.scanTracked();
    if (m_ticks % 15 == 0 && m_state == State::Expanded && m_pages.size() > 1)
        trim(false);
    if (m_state == State::Idle && !ranked().empty()) {
        m_state = State::Compact;
        apply();
    } else if (m_state == State::Compact && ranked().empty()) {
        m_state = State::Idle;
        apply();
    } else if (m_state == State::Idle || m_state == State::Compact) {
        // G4: idle or compact, repaint only when what is drawn changed (an activity's text or ring,
        // or the minute), not once a second. Live animations (the equaliser) run on the frame timer.
        std::string sig = std::to_string(int(m_state)) + "|" + std::to_string(time(nullptr) / 60);
        for (const Activity &a : ranked())
            sig += "|" + a.id + "\x1f" + a.label + "\x1f" + a.detail + "\x1f" + std::to_string(int(a.progress * 200));
        if (sig != m_tickSignature) {
            m_tickSignature = std::move(sig);
            layout();
            refresh();
        }
    } else {
        m_tickSignature.clear();
        layout();
        refresh();
    }
}

void Island::idle()
{
    m_state = State::Idle;
    releaseKeyboard();
    apply();
}

void Island::compact()
{
    m_state = ranked().empty() ? State::Idle : State::Compact;
    releaseKeyboard();
    apply();
}

void Island::peek(bool hovering)
{
    if (m_state == State::Idle || m_state == State::Compact || m_state == State::Peek) {
        m_state = hovering ? State::Peek : (ranked().empty() ? State::Idle : State::Compact);
        apply();
    }
}

void Island::expand(const std::string &viewIn)
{
    if (pendingApproval())
        return; // Approvals first.
    const auto colon = viewIn.find(':');
    const std::string arg = colon == std::string::npos ? std::string() : viewIn.substr(colon + 1);
    const std::string view = canonicalView(viewIn.empty() ? "home" : viewIn.substr(0, colon));
    if (std::find(viewNames().begin(), viewNames().end(), view) == viewNames().end())
        return;
    if (view != m_view)
        m_editing = false;
    m_view = view;
    if (viewIn == "edit")
        m_editing = true;
    if (Page *p = page(m_view); p && colon != std::string::npos)
        p->open(arg);
    if (m_view == "audio" || (m_view == "media" && arg == "output"))
        m_services->refreshAudio();
    m_state = State::Expanded;
    if (Page *p = page(m_view); p && p->wantsKeyboard(*this))
        grabKeyboard();
    apply();
}

void Island::collapse()
{
    m_editing = false;
    m_state = ranked().empty() ? State::Idle : State::Compact;
    releaseKeyboard();
    apply();
    m_trimTimer.stop();
    m_trimTimer.setInterval(std::chrono::seconds(10));
    m_trimTimer.start();
}

void Island::trim(bool all)
{
    const auto now = std::chrono::steady_clock::now();
    int dropped = 0;
    for (auto it = m_pages.begin(); it != m_pages.end();) {
        const bool shown = m_state == State::Expanded && it->first == m_view;
        const auto seen = m_pageSeen.find(it->first);
        const bool stale = all || seen == m_pageSeen.end() || now - seen->second > std::chrono::seconds(60);
        // A page holding a draft (the keyboard's) stays.
        if (!shown && stale && !it->second->wantsKeyboard(*this)) {
            if (m_view_)
                m_view_->forgetPage(it->second.get());
            m_pageSeen.erase(it->first);
            it = m_pages.erase(it);
            ++dropped;
        } else {
            ++it;
        }
    }
    if (all) {
        island::releasePictures(island::PicturePool::Notch);
        island::releaseText();
        // What Skia keeps on the GPU for the pages (glyph atlas pages, uploaded pictures).
        toolkit::purgeGpuResources(true);
    }
    const struct mallinfo2 before = mallinfo2();
    if (all || dropped > 0)
        malloc_trim(0);
    CF_DEBUG(cfIsland) << "Trimmed " << dropped << " island views" << (all ? " and the caches" : "");
    if (island::timingEnabled()) {
        const struct mallinfo2 after = mallinfo2();
        fprintf(stderr,
                "island-trim all=%d gpu_full_free=%d pages_dropped=%d pages_left=%zu notch_pictures=%zu lock_pictures=%zu "
                "heap_kb=%zu->%zu in_use_kb=%zu->%zu free_kb=%zu->%zu mmapped_kb=%zu->%zu\n",
                int(all), int(toolkit::gpuFullFreeAvailable()), dropped, m_pages.size(), island::pictureBytes(island::PicturePool::Notch),
                island::pictureBytes(island::PicturePool::Lock), before.arena / 1024, after.arena / 1024,
                before.uordblks / 1024, after.uordblks / 1024, before.fordblks / 1024, after.fordblks / 1024,
                before.hblkhd / 1024, after.hblkhd / 1024);
    }
}

void Island::setEditing(bool editing)
{
    m_editing = editing;
    layout();
    refresh();
}

void Island::hud(const std::string &kind, double level)
{
    if (m_state == State::Approval || m_state == State::Reply)
        return;
    if (m_state != State::Hud)
        m_before = m_state == State::Expanded || m_state == State::Peek ? State::Idle : m_state;
    m_hudKind = kind;
    m_hudLevel = std::clamp(level, 0.0, 1.0);
    m_state = State::Hud;
    apply();
    m_hudTimer.setInterval(std::chrono::milliseconds(kind == "airpods" || kind == "headset" ? 3500 : 1600));
    m_hudTimer.start();
}

uint32_t Island::requestApproval(const std::string &agent, const std::string &action, const std::string &detail)
{
    Approval a;
    a.id = m_nextApproval++;
    a.agent = agent;
    a.action = action;
    a.detail = detail;
    m_approvals.push_back(a);
    m_state = State::Approval;
    m_editing = false;
    apply();
    return a.id;
}

const Island::Approval *Island::pendingApproval() const
{
    for (const Approval &a : m_approvals)
        if (a.answer < 0)
            return &a;
    return nullptr;
}

int Island::approvalAnswer(uint32_t id) const
{
    for (const Approval &a : m_approvals)
        if (a.id == id)
            return a.answer;
    return -2;
}

void Island::answerApproval(bool allow)
{
    for (Approval &a : m_approvals) {
        if (a.answer < 0) {
            a.answer = allow ? 1 : 0;
            break;
        }
    }
    if (!pendingApproval())
        collapse();
    else
        refresh();
}

void Island::setRecording(bool recording)
{
    if (recording == m_recording)
        return;
    m_recording = recording;
    if (recording) {
        m_recordingSince = std::chrono::steady_clock::now();
        setActivity({"recording", "00:00", "Screen recording", 0xF93E42});
    } else {
        clearActivity("recording");
    }
}

void Island::setActivity(const Activity &activity)
{
    // Control Center > Appearance > Agents > "Show agent activity in the notch".
    if (activity.id == "agent" && !nexiloop::Config::instance().flag("Agents/ShowActivity", true))
        return;
    auto it = std::find_if(m_activities.begin(), m_activities.end(), [&](const Activity &a) { return a.id == activity.id; });
    if (it != m_activities.end()) {
        const double progress = activity.progress >= 0 ? activity.progress : it->progress;
        *it = activity;
        it->progress = progress;
        refresh();
        return;
    }
    m_activities.push_back(activity);
    if (m_state == State::Idle) {
        m_state = State::Compact;
        apply();
    } else {
        layout();
        refresh();
    }
}

void Island::clearActivity(const std::string &id)
{
    const auto before = m_activities.size();
    std::erase_if(m_activities, [&](const Activity &a) { return a.id == id; });
    if (m_activities.size() == before)
        return;
    if (ranked().empty() && (m_state == State::Compact || m_state == State::Peek))
        m_state = State::Idle;
    apply();
}

void Island::startReply(const std::string &app, const std::string &summary, uint32_t notification)
{
    if (pendingApproval())
        return;
    m_replyApp = app;
    m_replySummary = summary;
    m_replyNotification = notification;
    if (m_view_)
        m_view_->m_replyText.clear();
    m_state = State::Reply;
    grabKeyboard();
    apply();
}

void Island::reply(const std::string &text)
{
    if (m_replyNotification && m_sources.replyTo)
        m_sources.replyTo(m_replyNotification, text);
    toast("Reply sent", m_replyApp, "chat-round-line-bold");
    m_replyNotification = 0;
    collapse();
}

void Island::toast(const std::string &title, const std::string &detail, const std::string &iconName)
{
    toastTitle = title;
    toastDetail = detail;
    toastIcon = iconName;
    toastAt = std::chrono::steady_clock::now();
    m_settle = 4;
    updateWindow();
    refresh();
    if (!m_frame.isActive())
        m_frame.start();
}

void Island::setLocked(bool locked)
{
    if (m_locked == locked)
        return;
    m_locked = locked;
    if (locked)
        collapse();
    apply();
}

} // namespace cutefish::shell
