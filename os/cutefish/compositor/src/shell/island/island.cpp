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
#include "shell/island/island_desks.h"
#include "shell/island/island_kit.h"
#include "shell/island/island_pages.h"
#include "shell/menubar/mpris.h"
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
constexpr double kPillGap = 8, kPillHeight = 32, kTab = 34;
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
    return tok::white.withAlpha(a);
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
        return "music-note-2-bold";
    if (id == "recording")
        return "videocamera-record-bold";
    if (id == "timer")
        return "stopwatch-bold";
    if (id == "agent")
        return "magic-stick-3-bold";
    if (id == "event")
        return "calendar-linear";
    if (id == "charging")
        return "battery-charge-linear";
    if (id == "call")
        return "smartphone-linear";
    if (id == "reply")
        return "chat-round-line-bold";
    return "bell-linear";
}

int activityRank(const std::string &id)
{
    static const std::vector<std::string> order = {"call", "recording", "timer", "music", "agent", "event", "reply", "charging"};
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
        setTracksHover(true);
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
        m_island->hoverChanged(false);
        updateHover({-1e6, -1e6});
    }

    // With setTracksHover (the constructor): where the pointer is, for the hover states. Peek and
    // collapse still follow pointerEnter/pointerLeave of the input region, as before.
    void hoverMove(const ui::PointerEvent &event) override { updateHover(event.position); }

    // Hover states: the tab, the close circle or the page's target under the pointer. Repaints
    // only when that target changes (G4: moving within one target paints nothing).
    void updateHover(PointF pt)
    {
        Island &is = *m_island;
        is.m_hoverPoint = is.m_body.contains(pt) ? local(pt) : PointF {-1e6, -1e6};
        int tab = -1;
        for (size_t i = 0; i < m_tabs.size(); ++i)
            if (m_tabs[i].first.contains(pt))
                tab = int(i);
        if (tab < 0 && m_close.contains(pt))
            tab = 1000;
        int target = -1;
        if (is.m_state == Island::State::Expanded)
            if (Page *page = is.page(is.m_view))
                target = page->hoverTarget(is.m_hoverPoint, is);
        if (tab != m_hoverTab || target != m_hoverTarget) {
            m_hoverTab = tab;
            m_hoverTarget = target;
            is.refresh();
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
                is.expand("home");
                is.setEditing(true);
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
        case Island::State::Desks:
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
        const double lin = std::clamp((progress - 0.4) / 0.6, 0.0, 1.0);
        const double fade = lin * lin * (3 - 2 * lin); // smoothstep: no visible start or end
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
        case Island::State::Desks:
            paintDesks(p, b);
            break;
        case Island::State::Expanded:
            if (Page *page = is.page(is.m_view)) {
                island::TimingScope t("page");
                p.save();
                p.clipRoundedRect(b, cornerRadius(), ui::Corners::Continuous);
                page->paint(p, b, is);
                p.restore();
            }
            break;
        }
        p.restore();
        if (is.m_state == Island::State::Expanded && progress > 0.3) {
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
        const std::string corners = island::theme().corners;
        switch (is.m_state) {
        case Island::State::Idle:
            return is.idleShape() == "hardware" ? 10 : b.height / 2;
        case Island::State::Compact:
        case Island::State::Hud:
            return b.height / 2;
        case Island::State::Peek:
            return corners == "sharp" ? 10 : corners == "soft" ? 16 : 20;
        default:
            if (corners == "sharp")
                return std::min(b.height / 2, 12.0);
            if (corners == "soft")
                return std::min(b.height / 2, 20.0);
            return std::min(b.height / 2, b.width > 500 ? 32.0 : 26.0);
        }
    }

    // The pill and toast rects as drawn, for the input region and glass.
    RectF pillRect() const { return m_pill; }
    RectF closeRect() const { return m_close; }
    RectF toastRect() const { return m_toast; }

    std::string m_replyText;

private:
    PointF local(PointF pt) const { return {pt.x - m_island->m_body.x, pt.y - m_island->m_body.y}; }

    void sendReply()
    {
        Island &is = *m_island;
        if (m_replyText.empty())
            return;
        is.reply(m_replyText);
        m_replyText.clear();
    }

    Color bodyColor() const
    {
        const std::string mat = m_island->material();
        const Color tint = island::theme().tint;
        if (mat == "glass") {
            // Stronger glass shows more of what is behind it.
            const double strength = m_island->glassStrength();
            return m_island->lightTone() ? tok::white.withAlpha(0.10 + 0.14 * strength)
                                         : tint.withAlpha(0.52 - 0.40 * strength);
        }
        if (mat == "acrylic")
            return tint.withAlpha(0.72);
        if (mat == "frosted")
            return Color::rgb(0xE6EFFA).withAlpha(0.06 + 0.24 * m_island->frostStrength());
        return tint;
    }

    void paintBody(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        const Color fill = bodyColor();
        const double r = cornerRadius();
        if (is.flush()) {
            const double ears = std::min(10.0, b.height / 3);
            p.fillPath(earedBody(b, r, ears), fill);
        } else if (is.m_state == Island::State::Idle && is.idleShape() == "dot") {
            p.fillEllipse(b, fill);
        } else {
            if (is.m_state != Island::State::Idle && is.material() == "black")
                p.drawShadow(b, r, 14, tok::black.withAlpha(0.35), {0, 4});
            if (const auto th = island::theme(); th.glow && is.m_state != Island::State::Idle && is.m_state != Island::State::Compact)
                p.drawShadow(b, r, 18, th.accent.withAlpha(0.55), {0, 2});
            p.fillPath(squircle(b, r), fill);
        }
        if (is.material() != "black")
            p.strokePath(squircle(b.adjusted(0.5, 0.5, -0.5, -0.5), r),
                         is.material() == "frosted" ? tok::white.withAlpha(0.15 + 0.45 * is.frostStrength())
                         : is.material() == "glass" ? tok::white.withAlpha(0.10 + 0.30 * is.glassStrength()) : tok::rim, 1);
        else if (is.m_state != Island::State::Idle && !is.flush())
            // A hairline so black stays defined over dark wallpapers and windows.
            p.strokePath(squircle(b.adjusted(0.5, 0.5, -0.5, -0.5), r), ui::Color {255, 255, 255, 14}, 1);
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
            paintEqualiser(p, {trail.x + 2, trail.y + 2, 20, trail.height - 4}, true, island::musicAccent(is));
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
            // At a glance on the right: the weather (icon and temperature), then the battery under
            // it on a laptop; with no forecast the battery takes the middle row.
            int pct = 0;
            bool charging = false;
            const bool battery = readBattery(pct, charging);
            const Weather w = is.services().weather();
            double rowY = b.y + 20;
            if (w.present) {
                char t[16];
                snprintf(t, sizeof t, "%.0f°", w.temperature);
                const double tw = textWidth(t, 15, 700, true);
                const double wy = battery ? b.y + 11 : b.y + 19;
                text(p, t, {b.right() - 14 - tw, wy, tw + 1, 20}, 15, 700, tok::text, Align::Right, true);
                icon(p, weatherIcon(w.code, w.day), {b.right() - 14 - tw - 24, wy + 1, 18, 18}, tok::text);
                rowY = b.y + 33;
            }
            if (battery) {
                const double s = w.present ? 14 : 18, fsz = w.present ? 11 : 12;
                const Color c = charging ? tok::green : pct <= 20 ? tok::red : w.present ? sec(0.65) : tok::text;
                const double tw = textWidth(std::to_string(pct) + "%", fsz, 700, true);
                text(p, std::to_string(pct) + "%", {b.right() - 14 - tw, rowY, tw + 1, s}, fsz, 700, c, Align::Right, true);
                icon(p, charging ? "battery-charge-linear" : "battery-full-linear", {b.right() - 14 - tw - s - 4, rowY, s, s}, c);
            }
            return;
        }
        const auto &a = ranked.front();
        const Color c = Color::rgb(a.color);
        if (a.id == "music") {
            paintArt(p, {b.x + 10, b.y + 10, 38, 38}, 9, is);
            text(p, a.label, {b.x + 58, b.y + 11, b.width - 100, 18}, 13.5, 700, tok::text);
            text(p, a.detail, {b.x + 58, b.y + 29, b.width - 100, 16}, 12, 500, sec());
            paintEqualiser(p, {b.right() - 34, b.y + 23, 20, 12}, true, island::musicAccent(is));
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
        if (kind == "desk") {
            // nexiloop desktops: which desktop this is, and a dot for each (this one a pill).
            IslandDesks *d = is.desks();
            const int n = d ? std::max(1, d->count()) : 1;
            const int active = d ? std::clamp(d->activeIndex(), 0, n - 1) : 0;
            icon(p, "widget-4-bold", {b.x + 12, b.y + (b.height - 16) / 2, 16, 16}, tok::text);
            const double dots = (n - 1) * 12.0 + 18;
            text(p, d ? d->activeName() : std::string("Desktop 1"),
                 {b.x + 36, b.y, b.width - 36 - dots - 24, b.height}, 13, 700, tok::text);
            double x = b.right() - 14 - dots;
            const double cy = b.y + b.height / 2;
            for (int i = 0; i < n; ++i) {
                if (i == active) {
                    p.fillRoundedRect({x, cy - 3, 18, 6}, 3, tok::white);
                    x += 18 + 6;
                } else {
                    p.fillEllipse({x, cy - 3, 6, 6}, tok::white.withAlpha(0.38));
                    x += 12;
                }
            }
            return;
        }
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
        const std::string glyph = kind == "brightness" ? "sun-bold" : kind == "microphone" ? "microphone-2-bold"
                                  : is.m_hudLevel <= 0                                       ? "volume-cross-linear"
                                                                                             : "volume-loud-bold";
        icon(p, glyph, {b.x + 12, b.y + (b.height - 16) / 2, 16, 16}, tok::text);
        const RectF track {b.x + 38, b.y + b.height / 2 - 3, b.width - 92, 6};
        p.fillRoundedRect(track, 3, tok::white.withAlpha(0.2));
        const double shown = std::clamp(is.hudShownLevel(), 0.0, 1.0);
        p.fillRoundedRect({track.x, track.y, std::max(6.0, track.width * shown), 6}, 3, tok::white);
        char pct[8];
        snprintf(pct, sizeof pct, "%d", int(std::lround(shown * 100)));
        text(p, pct, {b.right() - 46, b.y, 34, b.height}, 12, 700, tok::text, Align::Right, true);
    }

    // ---- nexiloop desktops: the shelf a dragged window drops on. Each desktop is a little map
    // of its windows (app icon on each) over the wallpaper; the one under the pointer lifts on a
    // spring with a blue ring; "+" makes a new desktop for the window.
    void paintDesks(ui::Painter &p, const RectF &b)
    {
        Island &is = *m_island;
        IslandDesks *d = is.desks();
        if (!d)
            return;
        const auto now = std::chrono::steady_clock::now();
        const bool still = reduceMotion();
        text(p, d->hovered() == int(d->chips().size()) ? "New desktop" : "Move to a desktop",
             {b.x + IslandDesks::kPad, b.y + 12, b.width - 2 * IslandDesks::kPad, 16}, 12, 600, sec(0.62),
             Align::Center);
        const ui::RasterImage *wall = d->wallpaper().empty() ? nullptr : picture(d->wallpaper(), 320);
        const auto &chips = d->chips();
        const int n = int(chips.size());
        const double grow = still ? 1 : std::clamp(spring(seconds(now - d->hoveredAt()), 0.26, 0.7), 0.0, 1.25);
        const auto scaledAbout = [](const RectF &r, double k) {
            const double w = r.width * k, h = r.height * k;
            return RectF {r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h};
        };
        for (int i = 0; i <= n; ++i) {
            if (i == n && !d->canAdd())
                break;
            const bool hov = d->hovered() == i;
            // A staggered entrance: each chip rises 30 ms after the one before.
            const double inT = std::max(0.0, seconds(now - d->openedAt()) - 0.05 - i * 0.03);
            const double in = still ? 1 : std::clamp(spring(inT, 0.3, 0.8), 0.0, 1.1);
            const RectF slot = d->chipRect(i, b);
            const RectF r = scaledAbout(slot, (0.88 + 0.12 * in) * (hov ? 1 + 0.07 * grow : 1.0));
            p.save();
            p.multiplyOpacity(std::clamp(in, 0.0, 1.0));
            if (i == n) {
                p.fillPath(squircle(r, 10), hov ? tok::selectBlue.withAlpha(0.28) : tok::white.withAlpha(0.06));
                dashedRoundedRect(p, r.adjusted(0.5, 0.5, -0.5, -0.5), 10,
                                  hov ? tok::selectBlue : tok::white.withAlpha(0.35));
                const double s = std::min(24.0, r.height * 0.42);
                icon(p, "add-square-linear", {r.x + (r.width - s) / 2, r.y + (r.height - s) / 2, s, s},
                     hov ? tok::white : tok::text.withAlpha(0.8));
                text(p, "New", {slot.x - 8, slot.bottom() + 6, slot.width + 16, 16}, 11.5, 600,
                     hov ? tok::text : sec(0.75), Align::Center);
                p.restore();
                continue;
            }
            const IslandDesks::Chip &chip = chips[i];
            p.drawShadow(r, 10, 10, tok::black.withAlpha(hov ? 0.45 : 0.28), {0, hov ? 5.0 : 3.0});
            p.save();
            p.clipRoundedRect(r, 10, ui::Corners::Continuous);
            if (wall)
                drawCover(p, *wall, r);
            else
                p.fillRect(r, Color::rgb(0x2B8ADA));
            p.fillRect(r, tok::black.withAlpha(hov ? 0.05 : 0.16));
            // A hairline top bar, as the desktop has.
            p.fillRect({r.x, r.y, r.width, std::max(2.0, r.height * 0.045)}, tok::white.withAlpha(0.22));
            for (const IslandDesks::Mini &m : chip.windows) {
                RectF w {r.x + m.rect.x * r.width, r.y + m.rect.y * r.height, m.rect.width * r.width,
                         m.rect.height * r.height};
                {
                    const RectF in = r.adjusted(1, 1, -1, -1);
                    const double x0 = std::max(w.x, in.x), y0 = std::max(w.y, in.y);
                    const double x1 = std::min(w.right(), in.right()), y1 = std::min(w.bottom(), in.bottom());
                    w = {x0, y0, x1 - x0, y1 - y0};
                }
                if (w.width < 3 || w.height < 3)
                    continue;
                const double rad = std::min(3.5, std::min(w.width, w.height) / 4);
                p.fillPath(squircle(w, rad), tok::white.withAlpha(m.active ? 0.9 : 0.72));
                p.strokePath(squircle(w.adjusted(0.5, 0.5, -0.5, -0.5), rad), tok::black.withAlpha(0.18), 1);
                const double s = std::min({20.0, w.width * 0.55, w.height * 0.55});
                if (s >= 8 && !m.icon.empty()) {
                    if (const ui::RasterImage *img = picture(m.icon, 64))
                        p.drawImage(img->skImage(), RectF {w.x + (w.width - s) / 2, w.y + (w.height - s) / 2, s, s});
                }
            }
            p.restore();
            if (hov)
                p.strokePath(squircle(r.adjusted(-1.5, -1.5, 1.5, 1.5), 11.5), tok::selectBlue, 2.5);
            else
                p.strokePath(squircle(r.adjusted(0.5, 0.5, -0.5, -0.5), 10),
                             tok::white.withAlpha(chip.active ? 0.6 : 0.16), chip.active ? 1.5 : 1);
            const std::string label = chip.active ? chip.name + " \xC2\xB7 here" : chip.name;
            text(p, label, {slot.x - 8, slot.bottom() + 6, slot.width + 16, 16}, 11.5, chip.active || hov ? 700 : 600,
                 hov ? tok::text : sec(chip.active ? 0.9 : 0.72), Align::Center);
            p.restore();
        }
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

    // ---- The tab pill (ref-03): home, tray (+ count), widgets, then the open widget.
    void paintPill(ui::Painter &p, const RectF &b, double alpha)
    {
        Island &is = *m_island;
        struct Tab {
            std::string view, glyph;
            int badge = 0;
        };
        std::vector<Tab> tabs = {{"home", "home-2"}, {"shelf", "inbox-archive"}, {"widgets", "widget-4"}};
        const int shelfCount = int(is.services().shelf().size());
        tabs[1].badge = shelfCount;
        Page *page = is.page(is.m_view);
        const std::string widget = page ? page->widgetIcon() : std::string();
        const bool widgetPage = is.m_view != "home" && is.m_view != "shelf" && is.m_view != "widgets";
        if (widgetPage)
            tabs.push_back({is.m_view, widget.empty() ? "music-note-2" : widget.substr(0, widget.rfind('-'))});
        double width = 10 + kTab * tabs.size() + (shelfCount > 0 ? 16 : 0) + (widgetPage ? 9 : 0);
        const double gapClose = widgetPage ? 8 + kPillHeight : 0;
        const double x0 = b.x + b.width / 2 - (width + gapClose) / 2;
        m_pill = {x0, b.bottom() + kPillGap, width, kPillHeight};
        p.save();
        p.multiplyOpacity(alpha);
        p.fillRoundedRect(m_pill, kPillHeight / 2, bodyColor());
        if (is.material() != "black")
            p.strokeRoundedRect(m_pill, kPillHeight / 2, tok::rim);
        double x = m_pill.x + 5;
        for (size_t i = 0; i < tabs.size(); ++i) {
            if (widgetPage && i == 3) {
                p.fillRect({x + 4, m_pill.y + 9, 1, 14}, tok::white.withAlpha(0.2));
                x += 9;
            }
            const auto &t = tabs[i];
            const double w = kTab + (t.badge > 0 ? 16 : 0);
            const RectF slot {x, m_pill.y + 2, w, kPillHeight - 4};
            const bool active = is.m_view == t.view;
            if (active) {
                const auto th = island::theme();
                p.fillRoundedRect(slot.adjusted(1, 1, -1, -1), (slot.height - 2) / 2,
                                  th.accented ? th.accent.withAlpha(0.45) : tok::controlActive);
            } else if (m_hoverTab == int(m_tabs.size())) {
                p.fillRoundedRect(slot.adjusted(1, 1, -1, -1), (slot.height - 2) / 2, tok::white.withAlpha(0.10));
            }
            const std::string glyph = t.glyph + (active ? "-bold" : "-linear");
            const std::string path = iconPath(glyph);
            icon(p, fs::exists(path) ? glyph : t.glyph + "-linear", {slot.x + (kTab - 16) / 2, slot.y + 6, 16, 16},
                 active ? tok::white : sec(0.75));
            if (t.badge > 0) {
                const RectF bd {slot.x + kTab - 6, slot.y + 7, 18, 14};
                p.fillRoundedRect(bd, 7, tok::selectBlue);
                text(p, std::to_string(std::min(t.badge, 99)), bd, 9.5, 800, tok::white, Align::Center, true);
            }
            m_tabs.emplace_back(slot, t.view);
            x += w;
        }
        if (widgetPage) {
            m_close = {m_pill.right() + 8, m_pill.y, kPillHeight, kPillHeight};
            p.fillEllipse(m_close, bodyColor());
            if (m_hoverTab == 1000)
                p.fillEllipse(m_close.adjusted(2, 2, -2, -2), tok::white.withAlpha(0.12));
            icon(p, "close-circle-linear", m_close.adjusted(8, 8, -8, -8), m_hoverTab == 1000 ? tok::white : sec(0.8));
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
    int m_hoverTab = -1, m_hoverTarget = -1;
    PointF m_pressAt;
    bool m_dragOut = false;
    bool m_dropOpened = false;
};

// ---------------------------------------------------------------------------

const std::vector<std::string> &Island::viewNames()
{
    static const std::vector<std::string> names = {"home",    "media",   "calendar", "weather", "pomodoro", "shelf",
                                                   "clipboard", "notes", "lyrics",   "system",  "storage",  "audio",
                                                   "ai",      "intelligence", "capture", "remover", "face", "tools", "widgets",
                                                   "battery", "network", "timer", "worldclock", "reminders", "downloads",
                                                   "controls", "markets", "calculator", "hifi"};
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
    if (m_shell->windowManager())
        m_desks = std::make_unique<IslandDesks>(this, m_shell);
    if (nexiloop::Config::instance().flag("Island/Enabled", true))
        apply();
}

Island::~Island()
{
    m_desks.reset();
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
    case State::Desks:
        return "desks";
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
    return nexiloop::Config::instance().value("Island/IdleShape", "squircle");
}

std::string Island::material() const
{
    const std::string m = nexiloop::Config::instance().value("Island/Material", "black");
    return m == "glass" || m == "acrylic" || m == "frosted" ? m : "black";
}

static double strengthOf(const char *key)
{
    return std::clamp(nexiloop::Config::instance().number(key, 60), 0.0, 100.0) / 100.0;
}

double Island::glassStrength() const
{
    return strengthOf("Island/GlassStrength");
}

double Island::frostStrength() const
{
    return strengthOf("Island/FrostStrength");
}

bool Island::lightTone() const
{
    return nexiloop::Config::instance().value("Island/GlassTone", "dark") == "light";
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

RectF Island::targetBody() const
{
    const double cx = kWindowWidth / 2;
    auto centred = [cx](double w, double h, double y) { return RectF {cx - w / 2, y, w, h}; };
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
            return centred(std::clamp(w, 60.0, 400.0), std::clamp(h, 16.0, 48.0), 0);
        }
        const std::string size = island::theme().idleSize;
        if (size == "small")
            return centred(28, 10, 10);
        if (size == "large")
            return centred(52, 14, 10);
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
    case State::Desks: {
        const SizeF s = m_desks ? m_desks->size() : SizeF {300, 140};
        return centred(s.width, s.height, 6);
    }
    case State::Expanded: {
        Page *p = const_cast<Island *>(this)->page(m_view);
        const SizeF s = p ? p->size(*const_cast<Island *>(this)) : SizeF {600, 190};
        return centred(s.width, s.height, flush() ? 0 : 6);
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
    if (reduceMotion()) {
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
    // Ambient frames only for what moves: the equaliser, the recording pulse, the agent spinner,
    // a scrolling title, the reply caret. A timer ring, a countdown, a charging level or the idle
    // clock peek change at most once a second, and tick() repaints those (G4).
    if (m_state == State::Reply)
        return true;
    if (m_state == State::Compact || m_state == State::Peek) {
        const auto r = ranked();
        if (m_state == State::Peek && !r.empty())
            return true;
        for (const Activity &a : r)
            if (a.id == "music" || a.id == "recording" || a.id == "agent")
                return true;
    }
    if (m_state == State::Hud && m_hudFrom != m_hudLevel &&
        seconds(std::chrono::steady_clock::now() - m_hudAt) < 0.6)
        return true;
    // nexiloop desktops: the shelf's entrance and the hovered chip's spring.
    if (m_state == State::Desks && m_desks) {
        const auto now = std::chrono::steady_clock::now();
        if (seconds(now - m_desks->openedAt()) < 0.9 || seconds(now - m_desks->hoveredAt()) < 0.7)
            return true;
    }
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
    const double response = m_opening ? 0.40 : 0.30, damping = m_opening ? 0.86 : 1.0;
    const double v = spring(t, response, damping);
    m_body = lerp(m_from, m_to, v);
    // Whole pixels, kept centred on the target's centre: a fractional edge re-antialiases on every
    // frame and reads as jitter on the rim and the shadow.
    const double cx = m_to.x + m_to.width / 2;
    m_body.width = std::max(2.0, 2 * std::round(m_body.width / 2));
    m_body.height = std::max(1.0, std::round(m_body.height));
    m_body.x = std::round(cx) - m_body.width / 2;
    m_body.y = std::round(m_body.y);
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
        if (m_state == State::Expanded) {
            // The pill sits under the body; reserve its row across the window's middle.
            rects.push_back(snap({body.x + body.width / 2 - 140, body.bottom(), 280, kPillGap + kPillHeight}));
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
    const auto mat = material();
    if (mat == "black") {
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
    const double tint = lightTone() ? 0.92 : 0.06;
    render::GlassParams glass;
    const auto mix = [](double from, double to, double at) { return float(from + (to - from) * at); };
    if (mat == "frosted") {
        // Milky: the stronger, the blurrier and paler, with no lens.
        const double f = frostStrength();
        glass = popupGlass(0.25, 0.29, 0.36, 0.56);
        glass.blurSigma = mix(12, 46, f);
        glass.plainSigma = glass.blurSigma;
        glass.displacement = 0;
        glass.chroma = 0;
        glass.saturation = mix(0.7, 1.25, f);
        glass.specularIntensity = 0;
        glass.sheen = mix(0, 0.12, f);
        glass.rim = 0;
        glass.tintRed = mix(0.18, 0.64, f);
        glass.tintGreen = mix(0.21, 0.69, f);
        glass.tintBlue = mix(0.27, 0.78, f);
        glass.tintAlpha = mix(0.62, 0.40, f);
    } else {
        glass = nexiloop::applyMaterial(popupGlass(tint, tint, tint * 1.1, mat == "acrylic" ? 0.7 : 0.42), "Notch");
        if (mat == "glass") {
            // A lens: the stronger, the clearer the body and the harder it bends and catches light.
            const double g = glassStrength();
            glass.tintAlpha = lightTone() ? mix(0.30, 0.52, g) : mix(0.50, 0.10, g);
            glass.blurSigma = mix(7, 3, g);
            glass.displacement = mix(10, 48, g);
            glass.chroma = mix(0.01, 0.09, g);
            glass.bevel = mix(12, 22, g);
            glass.ior = mix(1.4, 1.9, g);
            glass.saturation = mix(1.1, 1.9, g);
            glass.specularIntensity = mix(0.15, 1.0, g);
            glass.sheen = mix(0.04, 0.3, g);
            glass.rim = mix(0.6, 1.6, g);
        }
    }
    if (rects == m_glassRects && glass == m_glassParams)
        return;
    m_glassRects = std::move(rects);
    m_glassParams = glass;
    m_window->setBackgroundBlurItems(items, glass);
}

void Island::setSuppressed(bool suppressed)
{
    if (suppressed == m_suppressed)
        return;
    m_suppressed = suppressed;
    apply();
}

void Island::apply()
{
    if (!nexiloop::Config::instance().flag("Island/Enabled", true) || m_locked || m_suppressed) {
        m_window->hide();
        m_shown = false;
        return;
    }
    // nexiloop desktops: an activity or HUD that comes while a window is held over the
    // notch waits until the shelf closes.
    if (m_desks && m_desks->isOpen() && m_state != State::Desks && m_state != State::Approval
        && m_state != State::Reply) {
        m_beforeDesks = m_state == State::Compact ? State::Compact : State::Idle;
        m_state = State::Desks;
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

bool Island::canShowDesks() const
{
    return m_shown && !m_locked && m_state != State::Approval && m_state != State::Reply
            && nexiloop::Config::instance().flag("Island/DesktopShelf", true);
}

void Island::showDesks(bool show)
{
    if (show) {
        if (m_state != State::Desks) {
            m_beforeDesks = m_state == State::Hud || m_state == State::Peek || m_state == State::Expanded
                    ? State::Idle
                    : m_state;
            releaseKeyboard();
        }
        m_state = State::Desks;
        apply();
        return;
    }
    if (m_state != State::Desks)
        return;
    m_state = m_beforeDesks;
    if (m_state == State::Idle && !ranked().empty())
        m_state = State::Compact;
    if (m_state == State::Compact && ranked().empty())
        m_state = State::Idle;
    apply();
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
    const auto revision = nexiloop::Config::instance().revision();
    if (revision != m_configRevision) {
        m_configRevision = revision;
        apply();
        if (m_shown)
            applyGlass();
    }
    ++m_ticks;
    Services &sv = *m_services;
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
    island::tickWidgets(*this);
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

double Island::hudShownLevel() const
{
    const double t = seconds(std::chrono::steady_clock::now() - m_hudAt);
    if (reduceMotion() || t > 0.6)
        return m_hudLevel;
    return m_hudFrom + (m_hudLevel - m_hudFrom) * std::clamp(spring(t, 0.22, 1.0), 0.0, 1.2);
}

void Island::hud(const std::string &kind, double level)
{
    if (m_state == State::Approval || m_state == State::Reply)
        return;
    if (m_state != State::Hud)
        m_before = m_state == State::Expanded || m_state == State::Peek ? State::Idle : m_state;
    const double to = std::clamp(level, 0.0, 1.0);
    // A new HUD opens at its level; a change while it shows glides there (key repeat, slider).
    m_hudFrom = m_state == State::Hud && m_hudKind == kind ? hudShownLevel() : to;
    m_hudAt = std::chrono::steady_clock::now();
    m_hudKind = kind;
    m_hudLevel = to;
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
