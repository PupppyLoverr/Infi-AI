// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// nL Intelligence in the notch: a prompt, the answer as it streams, and nl.canvas.v1 canvases
// drawn natively (compact in the notch, a wide sheet for larger ones). Every canvas carries a
// LIVE or AI badge. The model picker follows the harness-first layout: harness pills, a hand-off
// banner when the next message goes to another harness, models with a quant badge and size,
// context pills bounded by RAM with an estimate, and effort pills (Off to Max).
//
// The page only talks to nl-intelligenced (org.nexiloop.Intelligence): canvases arrive checked
// by its validator, and a control here sends Act(canvas, node, value); the daemon's broker
// decides what may run. Nothing on this page runs a command itself. While nL Intelligence is
// off the page is not in the catalogue and no call reaches the bus.

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <set>

#include "base/dbus.h"
#include "base/json.h"
#include "shell/island/island.h"
#include "shell/island/island_kit.h"
#include "shell/island/island_pages.h"
#include "ui/keys.h"

namespace cutefish::shell::island {

using base::json::Value;
using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

namespace {

constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;
constexpr const char *kService = "org.nexiloop.Intelligence";
constexpr Color kViolet = Color::rgb(0xB48CFF);

Color dim(double a = 0.62)
{
    return tok::text.withAlpha(a);
}

void pill(ui::Painter &p, const RectF &r, Color bg)
{
    p.fillRoundedRect(r, r.height / 2, bg);
}

void popUtf8(std::string &s)
{
    while (!s.empty()) {
        const unsigned char c = s.back();
        s.pop_back();
        if ((c & 0xC0) != 0x80)
            break;
    }
}

std::string configPath()
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    return (xdg && *xdg ? std::string(xdg) : home() + "/.config") + "/nexiloop/intelligence.conf";
}

std::string humanBytes(double b)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int i = 0;
    while (b >= 1000 && i < 4) {
        b /= 1000;
        ++i;
    }
    char buf[32];
    snprintf(buf, sizeof buf, i == 0 ? "%.0f %s" : (b >= 100 ? "%.0f %s" : "%.1f %s"), b, units[i]);
    return buf;
}

std::string contextLabel(int64_t ctx)
{
    if (ctx >= 1024 * 1024)
        return std::to_string(ctx / (1024 * 1024)) + "M";
    if (ctx >= 1024)
        return std::to_string(ctx / 1024) + "K";
    return std::to_string(ctx);
}

Color toneColor(const std::string &tone, Color fallback = tok::text)
{
    if (tone == "success")
        return tok::green;
    if (tone == "warning")
        return tok::amber;
    if (tone == "danger")
        return tok::red;
    if (tone == "accent")
        return kViolet;
    if (tone == "secondary")
        return dim();
    if (tone == "primary")
        return tok::selectBlue;
    return fallback;
}

std::string numberText(const Value &v)
{
    if (v.isString())
        return v.toString();
    if (!v.isNumber())
        return {};
    const double d = v.toDouble();
    char buf[48];
    if (std::fabs(d - std::round(d)) < 1e-9 && std::fabs(d) < 1e15)
        snprintf(buf, sizeof buf, "%lld", (long long)std::llround(d));
    else
        snprintf(buf, sizeof buf, "%.2f", d);
    return buf;
}

} // namespace

bool intelligenceEnabled()
{
    // Cheap enough to call while painting: one stat, and a read only when the file changed.
    static long long stamp = -2;
    static bool enabled = false;
    struct stat st {};
    const std::string path = configPath();
    const long long now = stat(path.c_str(), &st) == 0 ? (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec : -1;
    if (now != stamp) {
        stamp = now;
        enabled = false;
        const std::string text = now < 0 ? std::string() : readFile(path, 64 * 1024);
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos)
                end = text.size();
            std::string line = text.substr(pos, end - pos);
            line.erase(std::remove_if(line.begin(), line.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r'; }),
                       line.end());
            if (line == "enabled=true" || line == "enabled=1")
                enabled = true;
            pos = end + 1;
        }
    }
    return enabled;
}

namespace {

class IntelligencePage : public Page
{
public:
    SizeF size(Island &island) override
    {
        connect(island);
        const bool wide = m_canvas.isObject() && m_canvas["layout"].toString() == "wide" && !m_picker;
        const double w = wide ? 720 : 500;
        double h = 150;
        if (!intelligenceEnabled())
            h = 132;
        else if (m_picker)
            h = 330;
        else if (m_canvas.isObject())
            h = wide ? 440 : 400;
        else if (!m_answer.empty() || m_busy)
            h = 250;
        return {w, h};
    }

    void paint(ui::Painter &p, const RectF &body, Island &island) override
    {
        m_island = &island;
        m_measurePainter = &p;
        m_hits.clear();
        m_size = {body.width, body.height};
        p.save();
        p.translate({body.x, body.y});
        p.clip({0, 0, body.width, body.height});
        if (!intelligenceEnabled())
            drawOff(p);
        else
            draw(p, island);
        p.restore();
    }

    bool press(PointF pt, Island &island) override
    {
        for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it) {
            if (it->first.contains(pt)) {
                auto fn = it->second;
                fn(pt);
                island.refresh();
                return true;
            }
        }
        if (m_typing) {
            m_typing = false;
            island.refresh();
            return true;
        }
        return false;
    }

    bool scroll(double dy, Island &island) override
    {
        if (!m_canvas.isObject() && m_answer.empty())
            return false;
        m_scroll = std::clamp(m_scroll + dy * 28, 0.0, std::max(0.0, m_contentHeight - m_viewHeight));
        island.refresh();
        return true;
    }

    bool wantsKeyboard(Island &) override { return m_typing || !m_fieldNode.empty(); }
    bool animating(Island &) override { return m_busy || m_listening || m_typing || !m_fieldNode.empty(); }

    bool key(uint32_t key, const std::string &t, Island &island) override
    {
        std::string &buf = m_fieldNode.empty() ? m_prompt : m_fieldText;
        if (key == kEscape) {
            m_typing = false;
            m_fieldNode.clear();
        } else if (key == kBackSpace) {
            popUtf8(buf);
        } else if (key == kReturn || key == kKpEnter) {
            if (!m_fieldNode.empty()) {
                act(m_canvas["id"].toString(), m_fieldNode, Value(m_fieldText).serialize());
                m_fieldNode.clear();
            } else {
                ask(m_prompt);
            }
        } else if (!t.empty() && static_cast<unsigned char>(t[0]) >= 0x20) {
            if (buf.size() < 4000)
                buf += t;
        } else {
            return false;
        }
        island.refresh();
        return true;
    }

    void open(const std::string &arg) override
    {
        // expand("intelligence:<utility>") opens a utility canvas straight away.
        if (!arg.empty() && m_island)
            utility(arg);
    }

    std::string widgetIcon() const override { return "magic-stick-3-linear"; }

    // Files dropped on the page (from Files or the Shelf) become context canvases.
    bool accepts(const std::vector<std::string> &mimeTypes) override
    {
        return intelligenceEnabled() &&
               std::find(mimeTypes.begin(), mimeTypes.end(), "text/uri-list") != mimeTypes.end();
    }
    void dropped(const std::vector<std::string> &paths, PointF, Island &island) override
    {
        connect(island);
        if (paths.empty())
            return;
        m_status = "Reading " + paths.front().substr(paths.front().rfind('/') + 1) + "…";
        call("Drop", [this](const base::dbus::Reply &r) { takeCanvasReply(r); }, paths.front());
    }

private:
    using Hit = std::function<void(PointF)>;
    void hit(const RectF &r, Hit fn) { m_hits.emplace_back(r, std::move(fn)); }
    void hit(const RectF &r, std::function<void()> fn)
    {
        m_hits.emplace_back(r, [fn = std::move(fn)](PointF) { fn(); });
    }

    // ---- bus ----------------------------------------------------------------------------------

    template <typename... Args>
    void call(const std::string &method, std::function<void(const base::dbus::Reply &)> done, const Args &...args)
    {
        if (!m_proxy)
            return;
        m_pending.push_back(m_proxy->callAsync(method, std::move(done), args...));
        while (m_pending.size() > 24)
            m_pending.pop_front();
    }

    void connect(Island &island)
    {
        m_island = &island;
        if (m_proxy || !intelligenceEnabled())
            return;
        base::dbus::Connection *bus = island.bus();
        if (!bus)
            return;
        m_proxy = std::make_unique<base::dbus::Proxy>(bus, kService, "/Intelligence", kService);
        m_signals.push_back(m_proxy->onSignal("Delta", [this](const base::dbus::Message &m) {
            uint32_t task = 0;
            std::string text;
            if (m.read(task, text) && task == m_task) {
                m_answer += text;
                refresh();
            }
        }));
        m_signals.push_back(m_proxy->onSignal("CanvasReady", [this](const base::dbus::Message &m) {
            uint32_t task = 0;
            std::string json;
            if (!m.read(task, json))
                return;
            auto v = Value::parse(json);
            if (!v || !v->isObject())
                return;
            // A refreshed live canvas replaces the one with its id; a task's canvas is new.
            if (task == 0 && m_canvas.isObject() && (*v)["id"].toString() != m_canvas["id"].toString())
                return;
            if (task != 0 && task != m_task)
                return;
            setCanvas(*v, task != 0);
            refresh();
        }));
        m_signals.push_back(m_proxy->onSignal("Finished", [this](const base::dbus::Message &m) {
            uint32_t task = 0;
            std::string status, text;
            if (!m.read(task, status, text) || task != m_task)
                return;
            m_busy = false;
            if (status == "done")
                m_answer = text;
            else if (status == "error")
                m_answer = text, m_error = true;
            refreshStatus();
            refresh();
        }));
        m_signals.push_back(m_proxy->onSignal("ActionFinished", [this](const base::dbus::Message &m) {
            uint32_t id = 0;
            std::string json;
            if (!m.read(id, json))
                return;
            auto v = Value::parse(json);
            if (!v)
                return;
            if ((*v)["ok"].toBool()) {
                m_status = (*v)["summary"].toString();
                if ((*v)["undo"].isObject())
                    m_undoLabel = (*v)["undo"]["label"].toString();
            } else {
                m_status = (*v)["error"].toString("That didn't work");
            }
            refresh();
        }));
        m_signals.push_back(m_proxy->onSignal("Transcript", [this](const base::dbus::Message &m) {
            std::string text;
            if (m.read(text) && !text.empty()) {
                m_prompt = text;
                ask(m_prompt);
            }
            m_listening = false;
            refresh();
        }));
        m_signals.push_back(m_proxy->onSignal("Changed", [this](const base::dbus::Message &) { refreshStatus(); }));
        refreshStatus();
        refreshHarnesses(false);
    }

    void refresh()
    {
        if (m_island)
            m_island->refresh();
    }

    void refreshStatus()
    {
        call("Status", [this](const base::dbus::Reply &r) {
            std::string json;
            if (r.read(json)) {
                if (auto v = Value::parse(json))
                    m_statusInfo = *v;
            } else {
                m_statusInfo = Value();
                m_offline = true;
            }
            refresh();
        });
    }

    void refreshHarnesses(bool force)
    {
        call("Harnesses", [this](const base::dbus::Reply &r) {
            std::string json;
            if (r.read(json))
                if (auto v = Value::parse(json))
                    m_harnesses = *v;
            refresh();
        }, force);
    }

    void takeCanvasReply(const base::dbus::Reply &r)
    {
        std::string json;
        if (!r.read(json))
            return;
        auto v = Value::parse(json);
        if (!v)
            return;
        if ((*v)["error"].isString()) {
            m_status = (*v)["error"].toString();
        } else {
            setCanvas(*v, true);
            m_status.clear();
        }
        refresh();
    }

    void setCanvas(const Value &v, bool fresh)
    {
        m_canvas = v;
        m_picker = false;
        if (fresh) {
            m_scroll = 0;
            m_local.clear();
            m_undoLabel.clear();
        }
    }

    void ask(const std::string &prompt)
    {
        if (prompt.find_first_not_of(" \t\n") == std::string::npos || !m_proxy)
            return;
        m_answer.clear();
        m_error = false;
        m_busy = true;
        m_typing = false;
        m_canvas = Value();
        m_scroll = 0;
        m_asked = prompt;
        m_prompt.clear();
        call("Ask", [this](const base::dbus::Reply &r) {
            uint32_t id = 0;
            if (r.read(id)) {
                m_task = id;
            } else {
                m_busy = false;
                m_error = true;
                m_answer = r.isError() ? r.error().message : "nL Intelligence isn't running";
            }
            refresh();
        }, prompt);
    }

    void utility(const std::string &name)
    {
        m_status.clear();
        m_answer.clear();
        m_asked.clear();
        call("Utility", [this](const base::dbus::Reply &r) { takeCanvasReply(r); }, name, std::string());
    }

    void act(const std::string &canvas, const std::string &node, const std::string &value)
    {
        m_status = "…";
        call("Act", [this](const base::dbus::Reply &r) {
            uint32_t id = 0;
            if (!r.read(id))
                m_status = r.isError() ? r.error().message : "That didn't work";
            refresh();
        }, canvas, node, value);
    }

    void select(const std::string &harness, const std::string &model, const std::string &effort, uint64_t context)
    {
        call("Select", [this](const base::dbus::Reply &r) {
            std::string json;
            if (r.read(json))
                if (auto v = Value::parse(json))
                    m_statusInfo = *v;
            refresh();
        }, harness, model, effort, context);
    }

    // ---- painting ----------------------------------------------------------------------------

    void drawOff(ui::Painter &p)
    {
        icon(p, "magic-stick-3-linear", {18, 18, 20, 20}, kViolet);
        text(p, "nL Intelligence is off", {46, 18, 300, 20}, 15, 700, tok::text);
        text(p, "Turn it on in Settings › nL Intelligence. Off, it uses no memory.", {18, 52, m_size.width - 36, 18}, 12.5, 500,
             dim());
        const RectF open {18, 86, 150, 28};
        pill(p, open, kViolet.withAlpha(0.22));
        text(p, "Open Settings", open, 12.5, 700, kViolet, Align::Center);
        hit(open, [] { runAsync({"cupertino-settings", "intelligence"}); });
    }

    void draw(ui::Painter &p, Island &island)
    {
        const double W = m_size.width;
        // Header: name, the harness pill (opens the picker), provenance, actions.
        icon(p, "magic-stick-3-bold", {16, 14, 18, 18}, kViolet);
        text(p, "nL Intelligence", {40, 14, 160, 18}, 14, 700, tok::text);
        const std::string hname = m_statusInfo["harness_name"].toString(m_offline ? "Not running" : "No model");
        const std::string model = m_statusInfo["model"].toString();
        std::string chip = hname + (model.empty() || model == "default" ? "" : " · " + model);
        const double cw = std::min(220.0, textWidth(chip, 12, 600) + 34);
        const RectF hp {170, 10, cw, 26};
        pill(p, hp, m_picker ? kViolet.withAlpha(0.25) : tok::control);
        text(p, chip, hp.adjusted(12, 0, -22, 0), 12, 600, m_picker ? kViolet : tok::text);
        icon(p, m_picker ? "close-circle-linear" : "settings-linear", {hp.right() - 20, hp.y + 6, 14, 14}, dim(0.8));
        hit(hp, [this] {
            m_picker = !m_picker;
            if (m_picker)
                refreshHarnesses(true);
        });
        double rx = W - 16;
        if (m_canvas.isObject() && !m_picker) {
            const bool live = m_canvas["provenance"].toString() == "live";
            const std::string b = live ? "LIVE" : "AI";
            const double bw = textWidth(b, 10.5, 800) + 16;
            const RectF br {rx - bw, 14, bw, 18};
            pill(p, br, (live ? tok::green : kViolet).withAlpha(0.2));
            text(p, b, br, 10.5, 800, live ? tok::green : kViolet, Align::Center);
            rx = br.x - 8;
        }
        const RectF newChat {rx - 26, 10, 26, 26};
        p.fillEllipse(newChat, tok::control);
        icon(p, "add-circle-linear", newChat.adjusted(5, 5, -5, -5), tok::text);
        hit(newChat, [this] {
            m_canvas = Value();
            m_answer.clear();
            m_asked.clear();
            m_status.clear();
            m_busy = false;
            call("NewConversation", [](const base::dbus::Reply &) {});
            refreshStatus();
        });

        double y = 44;
        // The hand-off banner: the next message goes to a different harness than the last answer.
        const Value &handoff = m_statusInfo["handoff"];
        if (handoff.isObject() && !m_picker) {
            const RectF band {16, y, W - 32, 26};
            p.fillRoundedRect(band, 9, kViolet.withAlpha(0.14));
            icon(p, "restart-linear", {band.x + 9, band.y + 6, 14, 14}, kViolet);
            text(p, "Your next message continues this task with " + handoff["to_name"].toString(),
                 band.adjusted(30, 0, -8, 0), 12, 600, kViolet);
            y += 32;
        }

        const double fieldH = 34;
        const RectF area {16, y, W - 32, m_size.height - y - fieldH - 22};
        if (m_picker)
            drawPicker(p, {16, y, W - 32, m_size.height - y - 12});
        else {
            drawBody(p, area, island);
            drawField(p, {16, m_size.height - fieldH - 12, W - 32, fieldH});
        }
    }

    void drawBody(ui::Painter &p, const RectF &area, Island &)
    {
        if (!m_canvas.isObject() && m_answer.empty() && !m_busy) {
            // Nothing yet: the utilities that need no model.
            text(p, m_status.empty() ? "Ask anything, or open a live tool:" : m_status, {area.x, area.y + 2, area.width, 16}, 12, 600,
                 dim());
            double x = area.x;
            const double yy = area.y + 26;
            for (size_t i = 0; i < m_statusInfo["utilities"].size(); ++i) {
                const Value &u = m_statusInfo["utilities"][i];
                const std::string name = u["name"].toString();
                const double w = textWidth(name, 12, 600) + 22;
                if (x + w > area.right())
                    break;
                const RectF r {x, yy, w, 26};
                pill(p, r, tok::control);
                text(p, name, r, 12, 600, tok::text, Align::Center);
                const std::string id = u["id"].toString();
                hit(r, [this, id] { utility(id); });
                x += w + 6;
            }
            return;
        }
        double top = area.y;
        if (!m_asked.empty()) {
            text(p, m_asked, {area.x, top, area.width, 16}, 12, 600, dim(0.5));
            top += 20;
        }
        if (m_busy && m_answer.empty() && !m_canvas.isObject()) {
            spinner(p, {area.x + 9, top + 10}, 7, std::fmod(nowPhase(), 1.0), kViolet);
            text(p, "Thinking…", {area.x + 24, top + 2, 200, 16}, 12.5, 600, dim());
            return;
        }
        // The prose answer, then the canvas.
        const RectF view {area.x, top, area.width, area.bottom() - top - (m_canvas.isObject() ? 28 : 0)};
        m_viewHeight = view.height;
        p.save();
        p.clip(view);
        double cy = view.y - m_scroll;
        if (!m_answer.empty()) {
            const size_t maxLines = m_canvas.isObject() ? 3 : 200;
            for (const auto &line : wrap(m_answer, view.width, 13, 500, maxLines)) {
                text(p, line, {view.x, cy, view.width, 18}, 13, 500, m_error ? tok::coral : tok::text);
                cy += 18;
            }
            cy += 6;
        }
        if (m_canvas.isObject()) {
            const std::string title = m_canvas["title"].toString();
            text(p, title, {view.x, cy, view.width, 18}, 14, 700, tok::text);
            cy += 18;
            if (!m_canvas["subtitle"].toString().empty()) {
                text(p, m_canvas["subtitle"].toString(), {view.x, cy, view.width, 15}, 11.5, 500, dim(0.55));
                cy += 16;
            }
            cy += 6;
            cy += node(p, m_canvas["root"], {view.x, cy, view.width, 0}, false);
        }
        m_contentHeight = cy + m_scroll - view.y;
        p.restore();
        if (m_contentHeight > view.height + 1) {
            const double frac = view.height / m_contentHeight;
            const double th = std::max(18.0, view.height * frac);
            const double ty = view.y + (view.height - th) * (m_scroll / std::max(1.0, m_contentHeight - view.height));
            p.fillRoundedRect({view.right() - 3, ty, 3, th}, 1.5, tok::white.withAlpha(0.25));
        }
        if (m_canvas.isObject())
            drawCanvasBar(p, {area.x, area.bottom() - 24, area.width, 24});
    }

    // Save, Pin as App, Export, Undo Task, and what the last action did.
    void drawCanvasBar(ui::Painter &p, const RectF &r)
    {
        const std::string id = m_canvas["id"].toString();
        double x = r.x;
        auto button = [&](const std::string &label, std::function<void()> fn, Color c = tok::text) {
            const double w = textWidth(label, 11.5, 650) + 18;
            const RectF b {x, r.y + 1, w, 22};
            pill(p, b, tok::control);
            text(p, label, b, 11.5, 650, c, Align::Center);
            hit(b, std::move(fn));
            x += w + 6;
        };
        button("Save", [this, id] {
            call("SaveCanvas", [this](const base::dbus::Reply &rep) {
                std::string j;
                if (rep.read(j))
                    if (auto v = Value::parse(j))
                        m_status = (*v)["error"].isString() ? (*v)["error"].toString()
                                                            : "Saved as version " + numberText((*v)["version"]);
                refresh();
            }, id, std::string());
        });
        button("Pin as App", [this, id] {
            call("PinCanvas", [this](const base::dbus::Reply &rep) {
                std::string j;
                if (rep.read(j))
                    if (auto v = Value::parse(j))
                        m_status = (*v)["error"].isString() ? (*v)["error"].toString() : "Pinned to the launcher";
                refresh();
            }, id, true);
        });
        button("Export", [this, id] {
            call("ExportCanvas", [this](const base::dbus::Reply &rep) {
                std::string j;
                if (rep.read(j))
                    if (auto v = Value::parse(j))
                        m_status = (*v)["error"].isString() ? (*v)["error"].toString()
                                                            : "Exported to " + (*v)["path"].toString().substr((*v)["path"].toString().rfind('/') + 1);
                refresh();
            }, id);
        });
        if (!m_undoLabel.empty()) {
            button("Undo Task", [this, id] {
                call("Undo", [this](const base::dbus::Reply &rep) {
                    std::string j;
                    if (rep.read(j))
                        if (auto v = Value::parse(j))
                            m_status = (*v)["ok"].toBool() ? "Undone" : (*v)["error"].toString("Some changes couldn't be undone");
                    m_undoLabel.clear();
                    refresh();
                }, int64_t(0), id);
            }, tok::amber);
        }
        if (!m_status.empty())
            text(p, m_status, {x + 4, r.y + 4, r.right() - x - 4, 16}, 11.5, 600, dim(0.7), Align::Right);
    }

    void drawField(ui::Painter &p, const RectF &f)
    {
        const bool voice = m_statusInfo["voice"].toBool();
        const RectF field {f.x, f.y, f.width - 40 - (voice ? 40 : 0), f.height};
        p.fillRoundedRect(field, f.height / 2, m_typing ? tok::controlActive : tok::control);
        const bool empty = m_prompt.empty();
        const double tw = text(p, empty ? (m_typing ? "" : "Ask nL Intelligence…") : m_prompt, field.adjusted(14, 0, -14, 0), 13,
                               500, empty ? dim(0.45) : tok::text);
        if (m_typing && std::fmod(nowPhase() * 2, 1.0) < 0.6)
            p.fillRect({field.x + 14 + (empty ? 0 : std::min(tw, field.width - 28)) + 1, field.y + 9, 1.5, 16}, kViolet);
        hit(field, [this] {
            m_typing = true;
            m_fieldNode.clear();
        });
        double x = field.right() + 6;
        if (voice) {
            const RectF mic {x, f.y + 1, 32, 32};
            p.fillEllipse(mic, m_listening ? tok::red : tok::control);
            icon(p, "microphone-2-bold", mic.adjusted(8, 8, -8, -8), tok::white);
            hit(mic, [this] {
                if (m_listening) {
                    call("StopListening", [](const base::dbus::Reply &) {});
                } else {
                    m_listening = true;
                    call("Listen", [this](const base::dbus::Reply &r) {
                        if (r.isError()) {
                            m_listening = false;
                            m_status = r.error().message;
                        }
                        refresh();
                    });
                }
            });
            x += 40;
        }
        const RectF send {x, f.y + 1, 32, 32};
        if (m_busy) {
            p.fillEllipse(send, tok::control);
            p.fillRoundedRect(send.adjusted(11, 11, -11, -11), 2, tok::white);
            hit(send, [this] {
                call("Cancel", [](const base::dbus::Reply &) {});
                m_busy = false;
            });
        } else {
            p.fillEllipse(send, empty ? tok::control : kViolet);
            icon(p, "plain-bold", send.adjusted(8, 8, -8, -8), tok::white);
            hit(send, [this] { ask(m_prompt); });
        }
    }

    // ---- the model picker ---------------------------------------------------------------------

    void drawPicker(ui::Painter &p, const RectF &r)
    {
        const std::string cur = m_statusInfo["harness"].toString();
        const std::string curModel = m_statusInfo["model"].toString();
        const std::string effort = m_statusInfo["effort"].toString("off");
        const int64_t ctx = m_statusInfo["context"].toInt(4096);
        const double budget = m_statusInfo["ram_budget"].toDouble();
        double y = r.y;
        // Harnesses: local first, then agent CLIs; ones not installed are dimmed.
        text(p, "HARNESS", {r.x, y, 120, 14}, 10.5, 800, dim(0.45));
        y += 18;
        double x = r.x;
        const Value *harness = nullptr;
        for (size_t i = 0; i < m_harnesses.size(); ++i) {
            const Value &h = m_harnesses[i];
            const std::string id = h["id"].toString(), name = h["name"].toString();
            const bool on = id == cur, avail = h["available"].toBool();
            if (on)
                harness = &h;
            const double w = textWidth(name, 12, 650) + (h["kind"].toString() == "local" ? 34 : 22);
            if (x + w > r.right()) {
                x = r.x;
                y += 30;
            }
            const RectF b {x, y, w, 26};
            pill(p, b, on ? kViolet.withAlpha(0.28) : tok::control.withAlpha(avail ? 1.0 : 0.5));
            if (h["kind"].toString() == "local")
                p.fillEllipse({b.x + 10, b.y + 10, 6, 6}, avail ? tok::green : dim(0.3));
            text(p, name, b.adjusted(h["kind"].toString() == "local" ? 22 : 11, 0, -11, 0), 12, 650,
                 on ? kViolet : (avail ? tok::text : dim(0.4)));
            if (avail) {
                const std::string first = h["models"].size() ? h["models"][size_t(0)]["id"].toString() : std::string();
                hit(b, [this, id, first] { select(id, first, "", 0); });
            }
            x += w + 6;
        }
        y += 34;
        if (harness && !(*harness)["detail"].toString().empty()) {
            text(p, (*harness)["detail"].toString(), {r.x, y, r.width, 14}, 11, 500, dim(0.5));
            y += 18;
        }
        // Models of the harness, with the quantisation and size.
        text(p, "MODEL", {r.x, y, 120, 14}, 10.5, 800, dim(0.45));
        y += 18;
        x = r.x;
        const Value *model = nullptr;
        if (harness) {
            for (size_t i = 0; i < (*harness)["models"].size() && i < 8; ++i) {
                const Value &m = (*harness)["models"][i];
                const std::string id = m["id"].toString();
                const bool on = id == curModel;
                if (on)
                    model = &m;
                std::string label = m["name"].toString(id);
                const std::string quant = m["quant"].toString();
                const double qw = quant.empty() ? 0 : textWidth(quant, 9.5, 800) + 10;
                const double w = std::min(textWidth(label, 12, 600) + 22 + (qw ? qw + 6 : 0), r.width);
                if (x + w > r.right()) {
                    x = r.x;
                    y += 30;
                }
                const RectF b {x, y, w, 26};
                pill(p, b, on ? kViolet.withAlpha(0.28) : tok::control);
                text(p, label, b.adjusted(11, 0, -(qw ? qw + 10 : 11), 0), 12, 600, on ? kViolet : tok::text);
                if (qw) {
                    const RectF qb {b.right() - qw - 6, b.y + 6, qw, 14};
                    p.fillRoundedRect(qb, 4, tok::white.withAlpha(0.12));
                    text(p, quant, qb, 9.5, 800, dim(0.85), Align::Center);
                }
                const std::string hid = (*harness)["id"].toString();
                hit(b, [this, hid, id] { select(hid, id, "", 0); });
                x += w + 6;
            }
        }
        y += 34;
        // Context windows: only those that fit in RAM for a local model, each with its estimate.
        if (harness && (*harness)["context_control"].toBool() && model) {
            text(p, "CONTEXT", {r.x, y, 120, 14}, 10.5, 800, dim(0.45));
            y += 18;
            x = r.x;
            double estimate = 0;
            const Value &ctxs = (*model)["contexts"];
            for (size_t i = 0; i < ctxs.size(); ++i) {
                const int64_t c = ctxs[i].toInt();
                const double ram = (*model)["ram"][i].toDouble();
                const bool fits = budget <= 0 || ram <= budget;
                const bool on = c == ctx;
                if (on)
                    estimate = ram;
                const std::string label = contextLabel(c);
                const double w = textWidth(label, 12, 650) + 22;
                if (x + w > r.right())
                    break;
                const RectF b {x, y, w, 26};
                pill(p, b, on ? kViolet.withAlpha(0.28) : tok::control.withAlpha(fits ? 1.0 : 0.4));
                text(p, label, b, 12, 650, on ? kViolet : (fits ? tok::text : dim(0.35)), Align::Center);
                if (fits)
                    hit(b, [this, c] { select("", "", "", uint64_t(c)); });
                x += w + 6;
            }
            y += 30;
            if (estimate > 0) {
                const std::string q = (*model)["quant"].toString();
                text(p, "About " + humanBytes(estimate) + " of RAM at " + contextLabel(ctx) + (q.empty() ? "" : " · " + q) +
                             (budget > 0 ? " · " + humanBytes(budget) + " free for models" : ""),
                     {r.x, y, r.width, 14}, 11, 600, dim(0.6));
                y += 20;
            }
        }
        // Effort.
        if (harness && (*harness)["efforts"].size() > 1) {
            text(p, "EFFORT", {r.x, y, 120, 14}, 10.5, 800, dim(0.45));
            y += 18;
            x = r.x;
            const Value &efforts = (*harness)["efforts"];
            for (size_t i = 0; i < efforts.size(); ++i) {
                const std::string e = efforts[i].toString();
                std::string label = e;
                if (!label.empty())
                    label[0] = char(toupper(label[0]));
                const double w = textWidth(label, 12, 650) + 22;
                const RectF b {x, y, w, 26};
                const bool on = e == effort;
                pill(p, b, on ? kViolet.withAlpha(0.28) : tok::control);
                text(p, label, b, 12, 650, on ? kViolet : tok::text, Align::Center);
                hit(b, [this, e] { select("", "", e, 0); });
                x += w + 6;
            }
        }
    }

    // ---- the canvas renderer -------------------------------------------------------------------

    // Draws the node into box (box.height is ignored: the node takes what it needs) and returns
    // the height used. measure=true only measures.
    double node(ui::Painter &p, const Value &n, const RectF &box, bool measure)
    {
        const std::string type = n["type"].toString();
        const std::string id = n["id"].toString();
        const double W = box.width;
        const double X = box.x, Y = box.y;
        auto children = [&](double gap, double x, double w, double y0) {
            double y = y0;
            const Value &ch = n["children"];
            for (size_t i = 0; i < ch.size(); ++i) {
                y += node(p, ch[i], {x, y, w, 0}, measure);
                if (i + 1 < ch.size())
                    y += gap;
            }
            return y - y0;
        };
        if (type == "stack") {
            const double gap = n["gap"].toDouble(8);
            if (n["direction"].toString() == "row") {
                const Value &ch = n["children"];
                const size_t k = std::max<size_t>(1, ch.size());
                const double w = (W - gap * double(k - 1)) / double(k);
                double h = 0;
                for (size_t i = 0; i < ch.size(); ++i)
                    h = std::max(h, node(p, ch[i], {X + double(i) * (w + gap), Y, w, 0}, measure));
                return h;
            }
            return children(gap, X, W, Y);
        }
        if (type == "grid" || type == "split") {
            const Value &ch = n["children"];
            const int cols = type == "split" ? 2 : int(std::clamp<int64_t>(n["columns"].toInt(2), 1, 6));
            const double gap = 8;
            double y = Y;
            for (size_t i = 0; i < ch.size(); i += size_t(cols)) {
                double rowH = 0;
                for (int c = 0; c < cols && i + size_t(c) < ch.size(); ++c) {
                    double x = X, w = (W - gap * (cols - 1)) / cols;
                    if (type == "split") {
                        const double ratio = n["ratio"].toDouble(0.5);
                        w = c == 0 ? (W - gap) * ratio : (W - gap) * (1 - ratio);
                        x = c == 0 ? X : X + (W - gap) * ratio + gap;
                    } else {
                        x = X + c * (w + gap);
                    }
                    rowH = std::max(rowH, node(p, ch[i + size_t(c)], {x, y, w, 0}, measure));
                }
                y += rowH + gap;
            }
            return std::max(0.0, y - Y - gap);
        }
        if (type == "card") {
            const double inner = (n["title"].isString() ? 22 : 0) + measureChildren(n, W - 24, 8);
            if (!measure) {
                p.fillRoundedRect({X, Y, W, inner + 20}, 12, tok::white.withAlpha(0.06));
                if (n["title"].isString())
                    text(p, n["title"].toString(), {X + 12, Y + 10, W - 24, 16}, 12.5, 700, tok::text);
                children(8, X + 12, W - 24, Y + 10 + (n["title"].isString() ? 22 : 0));
            }
            return inner + 20;
        }
        if (type == "tabs") {
            const Value &labels = n["labels"];
            size_t sel = size_t(localInt(id, n["selected"].toInt(0)));
            sel = std::min(sel, labels.size() ? labels.size() - 1 : 0);
            double x = X;
            for (size_t i = 0; i < labels.size(); ++i) {
                const std::string l = labels[i].toString();
                const double w = textWidth(l, 11.5, 650) + 18;
                if (x + w > X + W)
                    break;
                if (!measure) {
                    const RectF b {x, Y, w, 22};
                    pill(p, b, i == sel ? tok::white.withAlpha(0.9) : tok::control);
                    text(p, l, b, 11.5, 650, i == sel ? tok::black : tok::text, Align::Center);
                    hit(b, [this, id, i] { m_local[id] = double(i); });
                }
                x += w + 6;
            }
            const Value &ch = n["children"];
            return 30 + (sel < ch.size() ? node(p, ch[sel], {X, Y + 30, W, 0}, measure) : 0);
        }
        if (type == "accordion") {
            const bool open = localInt(id, n["open"].toBool() ? 1 : 0) != 0;
            if (!measure) {
                text(p, (open ? "▾  " : "▸  ") + n["title"].toString(), {X, Y, W, 20}, 12.5, 650, tok::text);
                hit(RectF {X, Y, W, 20}, [this, id, open] { m_local[id] = open ? 0 : 1; });
            }
            return 24 + (open ? children(6, X, W, Y + 24) : 0);
        }
        if (type == "heading") {
            const double size = n["level"].toInt(1) == 1 ? 16 : (n["level"].toInt(1) == 2 ? 14 : 13);
            if (!measure)
                text(p, n["text"].toString(), {X, Y, W, size + 4}, size, 750, tok::text);
            return size + 6;
        }
        if (type == "text") {
            const auto lines = wrap(n["text"].toString(), W, 12.5, 500, 40);
            if (!measure) {
                double y = Y;
                for (const auto &l : lines) {
                    text(p, l, {X, y, W, 17}, 12.5, 500, toneColor(n["tone"].toString()));
                    y += 17;
                }
            }
            return double(lines.size()) * 17;
        }
        if (type == "metric") {
            const double h = n["sparkline"].size() > 1 ? 66 : 50;
            if (!measure) {
                p.fillRoundedRect({X, Y, W, h}, 10, tok::white.withAlpha(0.06));
                text(p, n["label"].toString(), {X + 10, Y + 7, W - 20, 14}, 11, 600, dim(0.6));
                const std::string v = numberText(n["value"]);
                const double vw = text(p, v, {X + 10, Y + 22, W - 20, 22}, 19, 750, toneColor(n["tone"].toString()), Align::Left, true);
                if (n["unit"].isString())
                    text(p, n["unit"].toString(), {X + 14 + vw, Y + 28, 60, 14}, 11.5, 600, dim(0.6));
                if (n["delta"].isString())
                    text(p, n["delta"].toString(), {X + 10, Y + 26, W - 20, 14}, 11, 650, dim(0.7), Align::Right);
                if (n["sparkline"].size() > 1)
                    sparkline(p, n["sparkline"], {X + 10, Y + 48, W - 20, 12}, toneColor(n["tone"].toString(), kViolet));
            }
            return h;
        }
        if (type == "ring_gauge") {
            if (!measure) {
                const double v = std::clamp(n["value"].toDouble(), 0.0, 1.0);
                const PointF c {X + W / 2, Y + 34};
                ringArc(p, c, 28, 6, v, toneColor(n["tone"].toString(), tok::ring), tok::white.withAlpha(0.12));
                const std::string d = n["display"].toString(std::to_string(int(std::lround(v * 100))) + "%");
                text(p, d, {c.x - 26, c.y - 8, 52, 16}, 12, 750, tok::text, Align::Center, true);
                text(p, n["label"].toString(), {X, Y + 70, W, 14}, 11.5, 600, dim(0.7), Align::Center);
            }
            return 88;
        }
        if (type == "progress_bar") {
            if (!measure) {
                const double v = std::clamp(n["value"].toDouble(), 0.0, 1.0);
                text(p, n["label"].toString(), {X, Y, W - 50, 15}, 11.5, 600, dim(0.75));
                text(p, n["display"].toString(std::to_string(int(std::lround(v * 100))) + "%"), {X, Y, W, 15}, 11.5, 700,
                     tok::text, Align::Right, true);
                p.fillRoundedRect({X, Y + 20, W, 6}, 3, tok::white.withAlpha(0.12));
                p.fillRoundedRect({X, Y + 20, std::max(6.0, W * v), 6}, 3, toneColor(n["tone"].toString(), tok::selectBlue));
            }
            return 30;
        }
        if (type == "chart") {
            if (!measure)
                chart(p, n, {X, Y, W, 120});
            return 128;
        }
        if (type == "table") {
            const Value &cols = n["columns"], &rows = n["rows"];
            const size_t shown = std::min<size_t>(rows.size(), 12);
            const bool header = std::any_of(cols.toArray().begin(), cols.toArray().end(), [](const Value &c) { return !c.toString().empty(); });
            const double h = (header ? 20 : 0) + double(shown) * 19 + (rows.size() > shown ? 16 : 0);
            if (!measure) {
                const size_t k = std::max<size_t>(1, cols.size());
                const double cw = W / double(k);
                double y = Y;
                if (header) {
                    for (size_t c = 0; c < cols.size(); ++c)
                        text(p, cols[c].toString(), {X + double(c) * cw, y, cw - 6, 16}, 10.5, 800, dim(0.5));
                    y += 20;
                }
                for (size_t r = 0; r < shown; ++r) {
                    if (r % 2 == 0)
                        p.fillRoundedRect({X - 4, y - 1, W + 8, 19}, 5, tok::white.withAlpha(0.035));
                    for (size_t c = 0; c < cols.size(); ++c)
                        text(p, numberText(rows[r][c]), {X + double(c) * cw, y + 1, cw - 6, 16}, 12, c == 0 ? 600 : 500,
                             c == 0 ? tok::text : dim(0.8), c == 0 ? Align::Left : (k == 2 ? Align::Right : Align::Left), true);
                    y += 19;
                }
                if (rows.size() > shown)
                    text(p, std::to_string(rows.size() - shown) + " more rows", {X, y, W, 14}, 11, 600, dim(0.45));
            }
            return h;
        }
        if (type == "list") {
            const Value &items = n["items"];
            const size_t shown = std::min<size_t>(items.size(), 30);
            double y = Y;
            for (size_t i = 0; i < shown; ++i) {
                const Value &it = items[i];
                const bool sub = it["subtitle"].isString();
                const double h = sub ? 34 : 22;
                if (!measure) {
                    const double tw = it["trailing"].isString() ? textWidth(it["trailing"].toString(), 11.5, 600) + 10 : 0;
                    text(p, it["title"].toString(), {X, y + 2, W - tw, 17}, 12.5, 600, tok::text);
                    if (sub)
                        text(p, it["subtitle"].toString(), {X, y + 18, W - tw, 14}, 11, 500, dim(0.55));
                    if (tw)
                        text(p, it["trailing"].toString(), {X, y + 3, W, 16}, 11.5, 600, dim(0.7), Align::Right, true);
                }
                y += h;
            }
            return y - Y;
        }
        if (type == "badge") {
            if (!measure) {
                const std::string t = n["text"].toString();
                const RectF b {X, Y, textWidth(t, 11, 750) + 16, 20};
                const Color c = toneColor(n["tone"].toString(), kViolet);
                pill(p, b, c.withAlpha(0.2));
                text(p, t, b, 11, 750, c, Align::Center);
            }
            return 22;
        }
        if (type == "code_block") {
            std::vector<std::string> lines;
            const std::string code = n["code"].toString();
            size_t pos = 0;
            while (pos <= code.size() && lines.size() < 60) {
                size_t e = code.find('\n', pos);
                if (e == std::string::npos)
                    e = code.size();
                lines.push_back(code.substr(pos, e - pos));
                pos = e + 1;
            }
            const double h = double(lines.size()) * 16 + 14;
            if (!measure) {
                p.fillRoundedRect({X, Y, W, h}, 8, tok::black.withAlpha(0.35));
                double y = Y + 7;
                for (const auto &l : lines) {
                    text(p, l, {X + 10, y, W - 20, 16}, 11.5, 500, dim(0.85), Align::Left, true);
                    y += 16;
                }
            }
            return h;
        }
        if (type == "diff_view") {
            const Value &lines = n["lines"];
            const size_t shown = std::min<size_t>(lines.size(), 200);
            const double h = (n["file"].isString() ? 20 : 0) + double(shown) * 16 + 8;
            if (!measure) {
                double y = Y;
                if (n["file"].isString()) {
                    text(p, n["file"].toString(), {X, y, W, 16}, 11.5, 700, dim(0.8));
                    y += 20;
                }
                p.fillRoundedRect({X, y, W, double(shown) * 16 + 8}, 8, tok::black.withAlpha(0.3));
                y += 4;
                for (size_t i = 0; i < shown; ++i) {
                    const std::string kind = lines[i]["kind"].toString();
                    const Color bg = kind == "add" ? tok::green.withAlpha(0.16) : kind == "del" ? tok::red.withAlpha(0.16) : Color {};
                    if (kind == "add" || kind == "del")
                        p.fillRect({X, y, W, 16}, bg);
                    const std::string mark = kind == "add" ? "+ " : kind == "del" ? "− " : kind == "hunk" ? "" : "  ";
                    text(p, mark + lines[i]["text"].toString(), {X + 8, y, W - 16, 16}, 11.5, 500,
                         kind == "hunk" ? tok::teal : kind == "add" ? tok::green : kind == "del" ? tok::coral : dim(0.8), Align::Left,
                         true);
                    y += 16;
                }
            }
            return h;
        }
        if (type == "image_preview") {
            const double h = std::min(220.0, W * 0.6) + (n["caption"].isString() ? 18 : 0);
            if (!measure) {
                const RectF r {X, Y, W, h - (n["caption"].isString() ? 18 : 0)};
                if (const ui::RasterImage *img = picture(n["path"].toString(), 720)) {
                    p.save();
                    p.clip(r);
                    drawCover(p, *img, r);
                    p.restore();
                } else {
                    p.fillRoundedRect(r, 10, tok::white.withAlpha(0.06));
                }
                if (n["caption"].isString())
                    text(p, n["caption"].toString(), {X, r.bottom() + 3, W, 14}, 11, 600, dim(0.6));
            }
            return h;
        }
        // Controls: each sends Act(canvas, node, value) and the daemon's broker decides.
        const std::string cid = m_canvas["id"].toString();
        if (type == "button") {
            const std::string label = n["label"].toString();
            const std::string style = n["style"].toString("primary");
            const double w = std::min(W, textWidth(label, 12.5, 700) + 28);
            if (!measure) {
                const RectF b {X, Y, w, 28};
                const Color c = style == "destructive" ? tok::red : style == "secondary" ? tok::text : kViolet;
                pill(p, b, style == "secondary" ? tok::control : c.withAlpha(0.22));
                text(p, label, b, 12.5, 700, c, Align::Center);
                hit(b, [this, cid, id] { act(cid, id, ""); });
            }
            return 30;
        }
        if (type == "toggle" || type == "checkbox") {
            const bool on = localInt(id, n["value"].toBool() ? 1 : 0) != 0;
            if (!measure) {
                text(p, n["label"].toString(), {X, Y + 4, W - 60, 18}, 12.5, 600, tok::text);
                if (type == "toggle") {
                    const RectF sw {X + W - 42, Y + 2, 42, 24};
                    pill(p, sw, on ? tok::green : tok::controlActive);
                    p.fillEllipse({on ? sw.right() - 22 : sw.x + 2, sw.y + 2, 20, 20}, tok::white);
                } else {
                    const RectF bx {X + W - 22, Y + 4, 20, 20};
                    p.fillRoundedRect(bx, 6, on ? kViolet : tok::controlActive);
                    if (on)
                        text(p, "✓", bx, 13, 800, tok::white, Align::Center);
                }
                hit(RectF {X, Y, W, 28}, [this, cid, id, on] {
                    m_local[id] = on ? 0 : 1;
                    act(cid, id, on ? "false" : "true");
                });
            }
            return 30;
        }
        if (type == "slider") {
            const double lo = n["min"].toDouble(), hi = n["max"].toDouble(1);
            const double v = std::clamp(localDouble(id, n["value"].toDouble()), lo, hi);
            const double frac = hi > lo ? (v - lo) / (hi - lo) : 0;
            if (!measure) {
                std::string shown = n["unit"].toString() == "%" ? std::to_string(int(std::lround(frac * 100))) + "%" : numberText(Value(v));
                text(p, n["label"].toString(), {X, Y, W - 60, 16}, 12, 600, tok::text);
                text(p, shown, {X, Y, W, 16}, 12, 700, dim(0.8), Align::Right, true);
                const RectF track {X, Y + 24, W, 6};
                p.fillRoundedRect(track, 3, tok::white.withAlpha(0.14));
                p.fillRoundedRect({X, Y + 24, std::max(6.0, W * frac), 6}, 3, kViolet);
                p.fillEllipse({X + W * frac - 8, Y + 19, 16, 16}, tok::white);
                const double step = n["step"].toDouble(0);
                hit(RectF {X - 6, Y + 14, W + 12, 26}, [this, cid, id, X, W, lo, hi, step](PointF pt) {
                    double nv = lo + std::clamp((pt.x - X) / W, 0.0, 1.0) * (hi - lo);
                    if (step > 0)
                        nv = lo + std::round((nv - lo) / step) * step;
                    m_local[id] = nv;
                    act(cid, id, numberText(Value(nv)));
                });
            }
            return 42;
        }
        if (type == "stepper") {
            const double lo = n["min"].toDouble(), hi = n["max"].toDouble(1), step = n["step"].toDouble(1);
            const double v = std::clamp(localDouble(id, n["value"].toDouble()), lo, hi);
            if (!measure) {
                text(p, n["label"].toString(), {X, Y + 5, W - 120, 16}, 12.5, 600, tok::text);
                const RectF minus {X + W - 104, Y, 28, 26}, plus {X + W - 28, Y, 28, 26};
                pill(p, minus, tok::control);
                pill(p, plus, tok::control);
                text(p, "−", minus, 15, 700, tok::text, Align::Center);
                text(p, "+", plus, 15, 700, tok::text, Align::Center);
                text(p, numberText(Value(v)) + (n["unit"].isString() ? " " + n["unit"].toString() : ""), {X + W - 76, Y + 5, 48, 16}, 12,
                     700, tok::text, Align::Center, true);
                hit(minus, [this, cid, id, v, lo, step] {
                    const double nv = std::max(lo, v - step);
                    m_local[id] = nv;
                    act(cid, id, numberText(Value(nv)));
                });
                hit(plus, [this, cid, id, v, hi, step] {
                    const double nv = std::min(hi, v + step);
                    m_local[id] = nv;
                    act(cid, id, numberText(Value(nv)));
                });
            }
            return 30;
        }
        if (type == "segmented_control" || type == "select") {
            const Value &opts = n["options"];
            const size_t sel = size_t(localInt(id, n["selected"].toInt(0)));
            double y = Y;
            if (n["label"].isString()) {
                if (!measure)
                    text(p, n["label"].toString(), {X, y, W, 16}, 12, 600, tok::text);
                y += 20;
            }
            double x = X;
            double rowH = 26;
            for (size_t i = 0; i < opts.size(); ++i) {
                std::string l = opts[i].toString();
                const double w = textWidth(l, 11.5, 650) + 18;
                if (x + w > X + W) {
                    x = X;
                    y += 30;
                }
                if (!measure) {
                    const RectF b {x, y, w, 24};
                    pill(p, b, i == sel ? tok::white.withAlpha(0.9) : tok::control);
                    text(p, l, b, 11.5, 650, i == sel ? tok::black : tok::text, Align::Center);
                    hit(b, [this, cid, id, i] {
                        m_local[id] = double(i);
                        act(cid, id, std::to_string(i));
                    });
                }
                x += w + 6;
            }
            return y - Y + rowH;
        }
        if (type == "text_input" || type == "search_bar") {
            if (!measure) {
                const bool editing = m_fieldNode == id;
                const RectF f {X, Y, W, 30};
                pill(p, f, editing ? tok::controlActive : tok::control);
                const std::string v = editing ? m_fieldText : n["value"].toString();
                text(p, v.empty() ? n["placeholder"].toString("Type…") : v, f.adjusted(14, 0, -14, 0), 12.5, 500,
                     v.empty() ? dim(0.45) : tok::text);
                hit(f, [this, id, n] {
                    m_fieldNode = id;
                    m_fieldText = n["value"].toString();
                    m_typing = false;
                });
            }
            return 32;
        }
        if (type == "confirm_panel") {
            const double h = 74;
            if (!measure) {
                p.fillRoundedRect({X, Y, W, h}, 12, tok::amber.withAlpha(0.1));
                text(p, n["title"].toString(), {X + 12, Y + 10, W - 24, 17}, 13, 700, tok::text);
                text(p, n["detail"].toString(), {X + 12, Y + 28, W - 24, 15}, 11.5, 500, dim(0.65));
                const std::string label = n["confirm"].toString("Confirm");
                const RectF b {X + 12, Y + 46, textWidth(label, 12, 700) + 24, 22};
                pill(p, b, tok::amber.withAlpha(0.28));
                text(p, label, b, 12, 700, tok::amber, Align::Center);
                hit(b, [this, cid, id] { act(cid, id, ""); });
            }
            return h;
        }
        return 0;
    }

    double measureChildren(const Value &n, double w, double gap)
    {
        // Measuring draws nothing (measure=true), so the painter is never touched.
        double y = 0;
        const Value &ch = n["children"];
        for (size_t i = 0; i < ch.size(); ++i) {
            y += node(*m_measurePainter, ch[i], {0, 0, w, 0}, true);
            if (i + 1 < ch.size())
                y += gap;
        }
        return y;
    }

    void sparkline(ui::Painter &p, const Value &vals, const RectF &r, Color c)
    {
        double lo = 1e300, hi = -1e300;
        for (size_t i = 0; i < vals.size(); ++i) {
            lo = std::min(lo, vals[i].toDouble());
            hi = std::max(hi, vals[i].toDouble());
        }
        if (hi <= lo)
            hi = lo + 1;
        ui::Path path;
        for (size_t i = 0; i < vals.size(); ++i) {
            const PointF pt {r.x + r.width * double(i) / double(vals.size() - 1), r.bottom() - r.height * (vals[i].toDouble() - lo) / (hi - lo)};
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        p.strokePath(path, c, 1.6);
    }

    void chart(ui::Painter &p, const Value &n, const RectF &r)
    {
        static const Color palette[] = {kViolet, tok::tileBlue, tok::green, tok::amber, tok::coral, tok::teal, tok::purple, tok::red};
        const std::string kind = n["kind"].toString("bar");
        const Value &series = n["series"], &labels = n["labels"];
        p.fillRoundedRect(r, 10, tok::white.withAlpha(0.04));
        const RectF plot = r.adjusted(10, 10, -10, labels.size() ? -24 : -10);
        if (kind == "donut") {
            const Value &vals = series[size_t(0)]["values"];
            double total = 0;
            for (size_t i = 0; i < vals.size(); ++i)
                total += std::max(0.0, vals[i].toDouble());
            const PointF c {plot.x + plot.height / 2 + 4, plot.y + plot.height / 2 + 6};
            ringArc(p, c, plot.height / 2, 12, 0, tok::white, tok::white.withAlpha(0.08));
            // Cumulative arcs from the last slice back: each earlier, shorter arc covers the start
            // of the next, so every slice shows in its own colour.
            std::vector<double> cum;
            double run = 0;
            for (size_t i = 0; i < vals.size(); ++i)
                cum.push_back(run += total > 0 ? std::max(0.0, vals[i].toDouble()) / total : 0);
            for (size_t i = cum.size(); i-- > 0;)
                ringArc(p, c, plot.height / 2, 12, cum[i], palette[i % 8], Color {});
            double ly = plot.y;
            for (size_t i = 0; i < vals.size() && i < 6; ++i) {
                p.fillEllipse({c.x + plot.height / 2 + 20, ly + 5, 8, 8}, palette[i % 8]);
                text(p, labels[i].toString() + "  " + numberText(vals[i]), {c.x + plot.height / 2 + 34, ly, 200, 16}, 11.5, 600,
                     dim(0.8));
                ly += 18;
            }
            return;
        }
        double lo = 0, hi = 0;
        size_t count = 0;
        for (size_t s = 0; s < series.size(); ++s) {
            const Value &v = series[s]["values"];
            count = std::max(count, v.size());
            for (size_t i = 0; i < v.size(); ++i) {
                lo = std::min(lo, v[i].toDouble());
                hi = std::max(hi, v[i].toDouble());
            }
        }
        if (count == 0)
            return;
        if (hi <= lo)
            hi = lo + 1;
        auto yOf = [&](double v) { return plot.bottom() - plot.height * (v - lo) / (hi - lo); };
        text(p, numberText(Value(hi)), {plot.x, plot.y - 8, plot.width, 12}, 9.5, 600, dim(0.4), Align::Right, true);
        if (kind == "bar") {
            const double slot = plot.width / double(count);
            const double bw = std::max(2.0, slot * 0.7 / double(std::max<size_t>(1, series.size())));
            for (size_t s = 0; s < series.size(); ++s) {
                const Value &v = series[s]["values"];
                for (size_t i = 0; i < v.size(); ++i) {
                    const double x = plot.x + slot * double(i) + slot * 0.15 + bw * double(s);
                    const double top = yOf(std::max(0.0, v[i].toDouble())), base = yOf(std::min(0.0, v[i].toDouble()));
                    p.fillRoundedRect({x, top, bw, std::max(1.5, base - top)}, std::min(3.0, bw / 2), palette[s % 8]);
                }
            }
        } else {
            for (size_t s = 0; s < series.size(); ++s) {
                const Value &v = series[s]["values"];
                if (v.size() < 2)
                    continue;
                ui::Path line, area;
                for (size_t i = 0; i < v.size(); ++i) {
                    const PointF pt {plot.x + plot.width * double(i) / double(v.size() - 1), yOf(v[i].toDouble())};
                    if (i == 0) {
                        line.moveTo(pt);
                        area.moveTo({pt.x, plot.bottom()});
                    } else {
                        line.lineTo(pt);
                    }
                    area.lineTo(pt);
                }
                area.lineTo({plot.right(), plot.bottom()});
                area.close();
                if (kind == "area" || series.size() == 1)
                    p.fillPath(area, palette[s % 8].withAlpha(0.18));
                p.strokePath(line, palette[s % 8], 2);
            }
        }
        if (labels.size()) {
            const size_t every = std::max<size_t>(1, labels.size() / 6);
            for (size_t i = 0; i < labels.size(); i += every) {
                const double x = plot.x + (kind == "bar" ? plot.width / double(count) * (double(i) + 0.5)
                                                         : plot.width * double(i) / double(std::max<size_t>(1, labels.size() - 1)));
                text(p, labels[i].toString(), {x - 40, plot.bottom() + 6, 80, 14}, 10, 600, dim(0.5), Align::Center);
            }
        }
    }

    int64_t localInt(const std::string &id, int64_t fallback)
    {
        auto it = m_local.find(id);
        return it == m_local.end() ? fallback : int64_t(std::llround(it->second));
    }
    double localDouble(const std::string &id, double fallback)
    {
        auto it = m_local.find(id);
        return it == m_local.end() ? fallback : it->second;
    }

    static double nowPhase()
    {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }

    Island *m_island = nullptr;
    std::unique_ptr<base::dbus::Proxy> m_proxy;
    std::vector<base::dbus::Match> m_signals;
    std::deque<base::dbus::PendingCall> m_pending;
    std::vector<std::pair<RectF, Hit>> m_hits;
    SizeF m_size;
    // A painter is needed only for the signature while measuring: measure never draws.
    ui::Painter *m_measurePainter = nullptr;

    Value m_statusInfo, m_harnesses, m_canvas;
    std::map<std::string, double> m_local; // control values changed here, tab and accordion state
    std::string m_prompt, m_asked, m_answer, m_status, m_undoLabel;
    std::string m_fieldNode, m_fieldText;
    uint32_t m_task = 0;
    bool m_busy = false, m_error = false, m_typing = false, m_picker = false, m_listening = false, m_offline = false;
    double m_scroll = 0, m_contentHeight = 0, m_viewHeight = 0;
};

} // namespace

std::unique_ptr<Page> makeIntelligencePage()
{
    return std::make_unique<IntelligencePage>();
}

} // namespace cutefish::shell::island
