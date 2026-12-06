// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// nL Intelligence optional notch page: Apple Intelligence / Raycast / Zeron
// inspired UI built natively on island_kit.h Skia tokens. Zero dependency when
// disabled; zero changes to any existing Grok notch page.

#include "shell/island/island_pages.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "base/json.h"
#include "shell/island/island.h"
#include "shell/island/island_kit.h"

namespace cutefish::shell::island {

using ui::Color;
using ui::PointF;
using ui::RectF;
using ui::SizeF;

namespace {

namespace json = base::json;

constexpr uint32_t kReturn = 0xff0d, kKpEnter = 0xff8d, kBackSpace = 0xff08, kEscape = 0xff1b;

double nowSec()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

Color sec(double a = 0.62)
{
    return tok::white.withAlpha(a);
}

class IntelligencePage : public Page
{
public:
    enum class View { Assistant, Picker, Canvas };

    IntelligencePage() { refreshHarnesses(); }

    SizeF size(Island &) override
    {
        if (m_view == View::Picker)
            return {492, m_pickerHeight};
        if (m_view == View::Canvas)
            return {488, 247};
        return {500, m_state == "completed" && m_provenance == "ai" ? 280.0 : 242.0};
    }

    std::string widgetIcon() const override { return "magic-stick-3-bold"; }
    bool wantsKeyboard(Island &) override { return m_view == View::Assistant; }
    bool animating(Island &) override
    {
        return m_loadingHarnesses || m_view == View::Canvas || m_state == "processing"
            || (m_view == View::Assistant && !reduceMotion());
    }

    std::vector<RectF> liveRects(Island &island) override
    {
        if (m_loadingHarnesses)
            return {};
        if (m_view == View::Assistant)
            return {{18, 46, size(island).width - 36, 60}};
        if (m_view == View::Canvas)
            return {{24, 68, size(island).width - 48, 152}};
        return {};
    }

    bool scroll(double dy, Island &island) override
    {
        if (m_view != View::Picker || dy == 0)
            return false;
        if (dy < 0)
            m_modelOffset = std::min(m_modelOffset + 1, m_maxModelOffset);
        else if (m_modelOffset > 0)
            --m_modelOffset;
        island.refresh();
        return true;
    }

    void open(const std::string &arg) override
    {
        if (arg == "picker")
            m_view = View::Picker;
        else if (arg == "canvas")
            m_view = View::Canvas;
        else
            m_view = View::Assistant;
        refreshHarnesses();
    }

    void paint(ui::Painter &p, const RectF &body, Island &island) override
    {
        m_hits.clear();
        if (m_harnesses.empty() && !m_discoveryAttempted)
            refreshHarnesses();
        p.save();
        p.translate({body.x, body.y});
        const SizeF s {body.width, body.height};

        if (m_view == View::Picker)
            drawPicker(p, s, island);
        else if (m_view == View::Canvas)
            drawCanvas(p, s, island);
        else
            drawAssistant(p, s, island);
        p.restore();
    }

    bool press(PointF pt, Island &island) override
    {
        for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it) {
            if (it->first.contains(pt)) {
                it->second();
                island.refresh();
                return true;
            }
        }
        return false;
    }

    bool key(uint32_t sym, const std::string &utf8, Island &island) override
    {
        if (m_view != View::Assistant)
            return false;
        if (sym == kEscape) {
            runAsync(daemon("Cancel"));
            m_state = "cancelled";
            m_statusLine = "Cancelled · Ready";
            island.refresh();
            return true;
        }
        if (sym == kBackSpace) {
            if (!m_prompt.empty()) {
                size_t end = m_prompt.size() - 1;
                while (end > 0 && (static_cast<unsigned char>(m_prompt[end]) & 0xC0) == 0x80)
                    --end;
                m_prompt.erase(end);
            }
            island.refresh();
            return true;
        }
        if (sym == kReturn || sym == kKpEnter) {
            if (!m_prompt.empty())
                submitPrompt(m_prompt, island);
            return true;
        }
        if (!utf8.empty() && static_cast<unsigned char>(utf8[0]) >= 0x20 && m_prompt.size() < 160) {
            m_prompt += utf8;
            island.refresh();
            return true;
        }
        return false;
    }

private:
    void hit(const RectF &r, std::function<void()> fn) { m_hits.emplace_back(r, std::move(fn)); }

    void circleBtn(ui::Painter &p, const RectF &r, const std::string &ico, Color bg, Color fg, std::function<void()> fn)
    {
        p.fillEllipse(r, bg);
        const double pad = (r.width - 15) / 2;
        icon(p, ico, {r.x + pad, r.y + pad, 15, 15}, fg);
        hit(r, std::move(fn));
    }

    void pillBtn(ui::Painter &p, const RectF &r, const std::string &label, Color bg, Color fg,
                 std::function<void()> fn, double fontSize = 11.5, int weight = 600)
    {
        p.fillRoundedRect(r, r.height / 2, bg);
        text(p, label, {r.x + 8, r.y + (r.height - fontSize - 3) / 2, r.width - 16, fontSize + 4},
             fontSize, weight, fg, Align::Center);
        hit(r, std::move(fn));
    }

    void refreshHarnesses()
    {
        if (m_loadingHarnesses)
            return;
        m_discoveryAttempted = true;
        m_loadingHarnesses = true;
        const auto update = [this](int code, const std::string &out, bool bus) {
            m_loadingHarnesses = false;
            const auto report = bus ? busReply(out) : json::Value::parse(out);
            if (code == 0 && report) {
                m_harnesses = (*report)["harnesses"].toArray();
                const auto &active = (*report)["active"];
                m_activeHarness = active["harness_id"].toString();
                m_activeModel = active["model_id"].toString();
                m_context = active["context_window"].toInt();
                m_effort = active["effort"].toString();
                if (m_provider.empty())
                    m_provider = m_activeHarness;
            }
        };
        runAsync(daemon("DiscoverHarnesses"), [update](int code, const std::string &out) {
            if (code == 0)
                update(code, out, true);
            else
                runAsync({"nl-intel", "harnesses"}, [update](int rc, const std::string &fallback) {
                    update(rc, fallback, false);
                });
        });
    }

    void submitPrompt(const std::string &q, Island &island)
    {
        if (m_state == "processing")
            return;
        m_state = "processing";
        m_statusLine = "Thinking locally…";
        island.refresh();
        const auto finish = [this, q, &island](int code, const std::string &out, bool bus) {
            if (m_state == "cancelled")
                return;
            const auto reply = bus ? busReply(out) : json::Value::parse(out);
            if (code == 0 && reply && (*reply)["canvas"].isObject()) {
                m_state = "completed";
                m_canvasTitle = (*reply)["canvas"]["title"].toString();
                m_canvasPrompt = q;
                m_provenance = (*reply)["provenance"].toString();
                m_statusLine = "Opened " + m_canvasTitle;
                m_view = View::Canvas;
            } else if (code == 0 && reply && (*reply)["ok"].toBool()) {
                m_state = "completed";
                m_provenance = "ai";
                m_statusLine = (*reply)["text"].toString();
            } else {
                m_state = "failed";
                m_statusLine = reply ? (*reply)["error"].toString() : "Intelligence is unavailable.";
            }
            island.refresh();
        };
        auto cmd = daemon("Ask");
        cmd.insert(cmd.end(), {"s", q});
        runAsync(cmd, [q, finish](int code, const std::string &out) {
            if (code == 0)
                finish(code, out, true);
            else
                runAsync({"nl-intel", "ask", q}, [finish](int rc, const std::string &fallback) {
                    finish(rc, fallback, false);
                });
        });
    }

    void drawAssistant(ui::Painter &p, SizeF s, Island &island)
    {
        text(p, "nL Intelligence", {24, 15, 230, 22}, 17, 700, tok::text);
        const RectF picker {s.width - 163, 14, 139, 25};
        p.fillRoundedRect(picker, 12.5, tok::pillTrack);
        text(p, m_activeHarness == "instant-local" || m_activeModel.empty() ? "Instant" : m_activeModel,
             {picker.x + 12, picker.y + 4, picker.width - 32, 17}, 11.5, 600, tok::text);
        icon(p, "alt-arrow-down-linear", {picker.right() - 19, picker.y + 7, 11, 11}, sec());
        hit(picker, [this] {
            m_view = View::Picker;
            refreshHarnesses();
        });

        const RectF input {24, 52, s.width - 48, 48};
        const double phase = reduceMotion() ? 0 : std::sin(nowSec() * 1.1);
        const double strength = m_state == "processing" ? .95 : .74;
        const auto spectrum = [&](double alpha) -> ui::LinearGradient {
            return {{input.x - 18 + phase * 18, input.y},
                    {input.right() + 18 + phase * 18, input.bottom()},
                    {{0, tok::indigo.withAlpha(alpha)}, {.35, tok::purple.withAlpha(alpha)},
                     {.68, Color::rgb(0xF377B1).withAlpha(alpha)}, {1, tok::orange.withAlpha(alpha)}}};
        };
        for (int i = 5; i > 0; --i)
            p.fillRoundedRect({input.x - i, input.y - i, input.width + 2*i, input.height + 2*i},
                              15 + i, spectrum(.044));
        p.fillRoundedRect(input, 15, spectrum(strength));
        p.fillRoundedRect({input.x + 1, input.y + 1, input.width - 2, input.height - 2}, 14,
                          Color::rgb(0x151318));

        if (m_state == "processing")
            spinner(p, {input.x + 21, input.y + 24}, 7, std::fmod(nowSec(), 1.0), tok::purple);
        else
            icon(p, "magic-stick-3-bold", {input.x + 13, input.y + 16, 16, 16}, tok::purple);
        text(p, m_prompt.empty() ? "Ask, adjust, or open a Canvas…" : m_prompt,
             {input.x + 37, input.y + 14, input.width - 120, 20}, 13.5, 500,
             m_prompt.empty() ? sec(.66) : tok::text);
        circleBtn(p, {input.right() - 75, input.y + 8, 32, 32}, "microphone-2-bold",
                  m_state == "listening" ? tok::amber.withAlpha(.25) : Color::rgb(0x231F27),
                  m_state == "listening" ? tok::amber : sec(), [this, &island] {
                      voice(island);
                  });
        circleBtn(p, {input.right() - 39, input.y + 8, 32, 32}, "plain-bold",
                  Color::rgb(0xEEE9FC), Color::rgb(0x252039), [this, &island] {
                      if (!m_prompt.empty())
                          submitPrompt(m_prompt, island);
                  });

        struct Suggestion { const char *title, *detail, *glyph, *query; Color color; };
        const Suggestion suggestions[] = {
            {"System cockpit", "CPU, memory, load", "cpu-bold", "system diagnostics", tok::green},
            {"Appearance tuner", "Theme, glass, volume", "settings-linear", "appearance tuner", tok::indigo},
            {"Git workspace", "Changes and branches", "layers-linear", "git diff", tok::purple},
            {"Storage lens", "Space and mounts", "ssd-round-linear", "storage", tok::teal},
        };
        text(p, "QUICK CANVASES", {24, 114, 175, 16}, 10, 700, sec(.61));
        const double width = (s.width - 60) / 2;
        for (int i = 0; i < 4; ++i) {
            const auto &item = suggestions[i];
            const RectF row {24 + (i % 2) * (width + 12), 135.0 + (i / 2) * 37, width, 34};
            p.fillRoundedRect({row.x, row.y + 2, 30, 30}, 9, item.color.withAlpha(.15));
            icon(p, item.glyph, {row.x + 7, row.y + 9, 16, 16}, item.color);
            text(p, item.title, {row.x + 40, row.y + 1, row.width - 40, 17}, 12.5, 650, tok::text);
            text(p, item.detail, {row.x + 40, row.y + 17, row.width - 40, 14}, 11, 500, sec(.68));
            hit(row, [this, q = std::string(item.query), &island] { submitPrompt(q, island); });
        }
        if (m_state == "completed" && m_provenance == "ai") {
            const auto lines = wrap(m_statusLine, s.width - 80, 12, 500, 3);
            for (size_t i = 0; i < lines.size(); ++i)
                text(p, lines[i], {24, 210 + 17.0 * i, s.width - 80, 17}, 12, 500, tok::text);
        } else
            text(p, m_statusLine, {24, s.height - 28, s.width - 80, 16}, 11, 540, sec(.74));
        circleBtn(p, {s.width - 52, s.height - 35, 28, 28}, "window-frame-linear",
                  tok::pillTrack, sec(.84), [this] { openWorkspace(); });
    }

    void drawPicker(ui::Painter &p, SizeF s, Island &island)
    {
        circleBtn(p, {24, 15, 29, 29}, "alt-arrow-left-linear", tok::pillTrack, tok::text,
                  [this] { m_view = View::Assistant; });
        text(p, "Model & provider", {63, 13, 235, 21}, 16, 700, tok::text);
        text(p, "On-device models and installed harnesses", {63, 34, 275, 15}, 10.5, 500, sec(.66));
        pillBtn(p, {s.width - 80, 16, 56, 26}, "Done", tok::control, tok::text,
                [this] { m_view = View::Assistant; });

        std::vector<const json::Value *> providers;
        for (const auto &h : m_harnesses)
            if (h["available"].toBool() && !h["models"].toArray().empty())
                providers.push_back(&h);
        const auto current = std::find_if(providers.begin(), providers.end(), [this](const auto *h) {
            return (*h)["id"].toString() == m_provider;
        });
        const auto *provider = current != providers.end() ? *current : providers.empty() ? nullptr : providers.front();
        const double area = s.width - 48;
        double x = 24, y = 62;
        for (const auto *h : providers) {
            const auto id = (*h)["id"].toString();
            const auto label = id == "instant-local" ? std::string("Instant")
                : id == "local-gguf" ? std::string("On-device") : (*h)["name"].toString();
            const double w = std::clamp(textWidth(label, 11, 650) + 23, 58.0, 128.0);
            if (x + w > s.width - 24) {
                x = 24;
                y += 28;
            }
            pillBtn(p, {x, y, w, 24}, label, h == provider ? Color::rgb(0x2D2641) : tok::pillTrack,
                    h == provider ? Color::rgb(0xDFCDFF) : sec(.72), [this, id] {
                        m_provider = id;
                        m_modelOffset = 0;
                    }, 11);
            x += w + 6;
        }
        y += 34;
        text(p, "AVAILABLE MODELS", {24, y, 210, 15}, 10, 710, sec(.65));
        y += 18;
        if (!provider) {
            m_pickerHeight = 168;
            text(p, m_loadingHarnesses ? "Finding providers…" : "No available providers found.",
                 {24, y + 8, area, 18}, 12, 500, sec(.72));
            return;
        }

        const std::string id = (*provider)["id"].toString();
        const auto &models = (*provider)["models"].toArray();
        const auto chosen = std::find_if(models.begin(), models.end(), [this](const auto &m) {
            return m["id"].toString() == m_activeModel;
        });
        const auto &model = chosen == models.end() ? models.front() : *chosen;
        const size_t visible = std::min(size_t(2), models.size());
        m_pickerHeight = y + visible * 47 + 82;
        m_maxModelOffset = models.size() > visible ? models.size() - visible : 0;
        const size_t offset = std::min(m_modelOffset, m_maxModelOffset);
        if (models.size() > visible)
            text(p, std::to_string(offset + 1) + "–" + std::to_string(std::min(offset + visible, models.size()))
                 + " of " + std::to_string(models.size()) + "  ·  Scroll",
                 {s.width - 145, y - 18, 121, 15}, 10, 500, sec(.64), Align::Right);
        for (size_t i = offset; i < std::min(offset + visible, models.size()); ++i) {
            const auto &item = models[i];
            const auto mid = item["id"].toString();
            const bool selected = id == m_activeHarness && mid == m_activeModel;
            const RectF row {24, y, area, 43};
            if (selected)
                p.fillRoundedRect(row, 10, Color::rgb(0x201A2C));
            icon(p, "layers-linear", {row.x + 11, row.y + 13, 16, 16},
                 selected ? Color::rgb(0xCCADFF) : sec(.57));
            text(p, item["name"].toString(), {row.x + 37, row.y + 4, row.width - 73, 18}, 12.5, 680, tok::text);
            const auto disk = item["file_size_mb"].toInt();
            const auto ram = item["est_ram_mb"].toInt();
            std::string meta = id == "instant-local" ? "No weights · Offline canvases"
                : disk > 0 ? std::to_string(disk) + " MB disk · " + std::to_string(ram) + " MB est. RAM"
                : (*provider)["name"].toString();
            meta += "  ·  " + ctxLabel(item["default_context"].toInt()) + " context";
            text(p, meta, {row.x + 37, row.y + 22, row.width - 73, 15}, 10.5, 510, sec(.70));
            if (selected)
                icon(p, "check-circle-bold", {row.right() - 25, row.y + 13, 16, 16}, Color::rgb(0xC4A5FD));
            hit(row, [this, id, mid, ctx = item["default_context"].toInt(), effort = item["default_effort"].toString(), &island] {
                selectModel(id, mid, ctx, effort, island);
            });
            y += 47;
        }
        p.fillRect({24, y + 3, area, 1}, sec(.10));
        y += 13;
        const auto tuning = [&](const char *label, const char *options, bool context) {
            text(p, label, {24, y + 3, 100, 18}, 11.5, 610, sec(.75));
            const auto &values = model[options].toArray();
            if (values.empty())
                return;
            const double seg = (area - 105) / values.size();
            p.fillRoundedRect({129, y, area - 105, 25}, 8, tok::pillTrack);
            const auto mid = model["id"].toString();
            for (size_t i = 0; i < values.size(); ++i) {
                const int ctx = context ? values[i].toInt() : (mid == m_activeModel ? m_context : model["default_context"].toInt());
                const auto eff = context ? (mid == m_activeModel ? m_effort : model["default_effort"].toString()) : values[i].toString();
                auto labelText = context ? ctxLabel(ctx) : eff;
                if (!context && !labelText.empty())
                    labelText[0] = std::toupper(static_cast<unsigned char>(labelText[0]));
                const bool active = id == m_activeHarness && mid == m_activeModel
                    && (context ? ctx == m_context : eff == m_effort);
                pillBtn(p, {130 + seg * i, y + 1, seg - 2, 23}, labelText,
                        active && values.size() > 1 ? Color::rgb(0x423556) : tok::pillTrack,
                        active ? tok::text : sec(.73),
                        [this, id, mid, ctx, eff, &island] { selectModel(id, mid, ctx, eff, island); }, 11);
            }
            y += 29;
        };
        tuning("Context", "context_options", true);
        tuning("Effort", "effort_options", false);
    }

    void drawCanvas(ui::Painter &p, SizeF s, Island &island)
    {
        Services &sv = island.services();
        if (nowSec() - m_lastStats > 1) {
            sv.sampleStats();
            m_darkMode = readFile(home() + "/.config/cupertino/appearance.conf", 4096).find("theme=dark") != std::string::npos;
            m_lastStats = nowSec();
        }
        const double volume = island.sources().volume ? island.sources().volume() : -1;
        if (volume >= 0)
            m_volume = std::clamp(volume * 100, 0.0, 100.0);
        circleBtn(p, {24, 15, 29, 29}, "alt-arrow-left-linear", tok::pillTrack, tok::text,
                  [this] { m_view = View::Assistant; });
        text(p, m_canvasTitle, {63, 13, s.width - 232, 22}, 16, 700, tok::text);
        p.fillEllipse({64, 38, 5, 5}, m_provenance == "live" ? tok::green : tok::purple);
        text(p, m_provenance == "live" ? "Live Canvas" : "Generated Canvas",
             {75, 33, 160, 15}, 11, 510, sec(.67));
        pillBtn(p, {s.width - 156, 16, 132, 27}, "Open workspace ↗", tok::control, tok::text,
                [this] { openWorkspace(); }, 11.5, 650);

        const double col = (s.width - 48) / 3;
        struct Metric { const char *label; double value; Color color; };
        const Metric metrics[] = {
            {"CPU", std::clamp(sv.stats.cpu, 0.0, 1.0), tok::green},
            {"Memory", std::clamp(sv.stats.mem, 0.0, 1.0), tok::indigo},
            {"Volume", m_volume / 100.0, tok::amber},
        };
        for (int i = 0; i < 3; ++i) {
            const PointF c {24 + col * (i + .5), 102};
            if (i)
                p.fillRect({24 + col * i, 74, 1, 69}, tok::white.withAlpha(.07));
            ringArc(p, c, 28, 10, metrics[i].value, metrics[i].color.withAlpha(.16), tok::white.withAlpha(0));
            ringArc(p, c, 28, 4.5, metrics[i].value, metrics[i].color, tok::white.withAlpha(.11));
            char buf[16];
            std::snprintf(buf, sizeof buf, "%.0f%%", metrics[i].value * 100);
            text(p, buf, {c.x - 29, c.y - 11, 58, 22}, 16, 730, tok::text, Align::Center, true);
            text(p, metrics[i].label, {c.x - 49, 140, 98, 18}, 11.5, 620, sec(.75), Align::Center);
        }

        const double y = s.height - 60;
        p.fillRect({24, y - 12, s.width - 48, 1}, tok::white.withAlpha(.09));
        const double w = (s.width - 64) / 3;
        const RectF dark {24, y, w, 32};
        p.fillRoundedRect(dark, 16, m_darkMode ? Color::rgb(0x292338) : tok::pillTrack);
        text(p, "Dark mode", {dark.x + 12, dark.y + 7, dark.width - 52, 18}, 11, 620, tok::text);
        p.fillRoundedRect({dark.right() - 36, dark.y + 9, 24, 14}, 7,
                          m_darkMode ? Color::rgb(0x966CE7) : tok::controlActive);
        p.fillEllipse({dark.right() - (m_darkMode ? 23 : 34), dark.y + 11, 10, 10}, tok::text);
        hit(dark, [this] {
            m_darkMode = !m_darkMode;
            runAsync({"nl-intel", "action", "settings.set_dark_mode",
                      m_darkMode ? "{\"value\":true}" : "{\"value\":false}"});
        });
        pillBtn(p, {32 + w, y, w, 32}, "Volume  " + std::to_string(int(m_volume)) + "%",
                tok::pillTrack, tok::text, [this] {
                    m_volume = std::fmod(m_volume + 15.0, 105.0);
                    runAsync({"nl-intel", "action", "settings.set_volume",
                              "{\"value\":" + std::to_string(int(m_volume)) + "}"});
                });
        pillBtn(p, {40 + 2*w, y, w, 32}, "↶  Undo", tok::pillTrack, sec(.80),
                [] { runAsync({"nl-intel", "action", "undo.last"}); });
    }

    static std::string ctxLabel(int ctx)
    {
        return ctx > 0 ? std::to_string(ctx / 1024) + "K" : "Auto";
    }

    static std::vector<std::string> daemon(const std::string &method)
    {
        return {"busctl", "--user", "--json=short", "call", "org.nexiloop.Intelligence",
                "/Intelligence", "org.nexiloop.Intelligence", method};
    }

    static std::optional<json::Value> busReply(const std::string &out)
    {
        const auto wrapper = json::Value::parse(out);
        return wrapper ? json::Value::parse((*wrapper)["data"][size_t(0)].toString()) : std::nullopt;
    }

    void selectModel(const std::string &id, const std::string &model, int ctx, const std::string &effort, Island &island)
    {
        auto cmd = daemon("SelectModel");
        cmd.insert(cmd.end(), {"ssus", id, model, std::to_string(ctx), effort});
        runAsync(cmd, [this, id, model, ctx, effort, &island](int code, const std::string &out) {
            const auto reply = busReply(out);
            if (code == 0 && reply && (*reply)["ok"].toBool()) {
                m_activeHarness = id;
                m_activeModel = model;
                m_context = ctx;
                m_effort = effort;
                m_statusLine.clear();
            } else {
                m_statusLine = "Can’t change models while Intelligence is offline.";
            }
            island.refresh();
        });
    }

    void openWorkspace()
    {
        runAsync({"nl-canvas", "--prompt", m_canvasPrompt});
    }

    void voice(Island &island)
    {
        const bool recording = m_state == "listening";
        runAsync(daemon(recording ? "VoiceStopTranscribe" : "VoiceStartPtt"),
                 [this, recording, &island](int code, std::string out) {
            const auto reply = busReply(out);
            if (code != 0 || !reply || !(*reply)["ok"].toBool()) {
                m_state = "idle";
                m_statusLine = "Voice unavailable · check your local voice pack";
            } else if (recording) {
                m_state = "idle";
                const auto transcript = (*reply)["text"].toString();
                m_prompt += transcript;
                m_statusLine = transcript.empty() ? "No speech transcribed" : "Transcript ready";
            } else {
                m_state = "listening";
                m_statusLine = "Listening · tap the microphone to stop";
            }
            island.refresh();
        });
    }
    View m_view = View::Assistant;
    std::string m_state = "idle";
    std::string m_prompt;
    std::string m_statusLine = "Ready";
    std::string m_provenance = "live";
    std::string m_activeHarness, m_activeModel, m_provider, m_effort;
    int m_context = 0;
    json::Value::Array m_harnesses;
    size_t m_modelOffset = 0, m_maxModelOffset = 0;
    double m_pickerHeight = 254;
    std::string m_canvasTitle = "System Diagnostics";
    std::string m_canvasPrompt = "system diagnostics";
    bool m_darkMode = false;
    double m_volume = 65.0;
    double m_lastStats = 0;
    bool m_loadingHarnesses = false;
    bool m_discoveryAttempted = false;
    std::vector<std::pair<RectF, std::function<void()>>> m_hits;
};

} // namespace

std::unique_ptr<Page> makeIntelligencePage()
{
    return std::make_unique<IntelligencePage>();
}

} // namespace cutefish::shell::island
