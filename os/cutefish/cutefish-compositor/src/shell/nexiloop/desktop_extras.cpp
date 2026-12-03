// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/nexiloop/desktop_extras.h"

#include <sys/statvfs.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/dbus.h"
#include "base/logging.h"
#include "base/paths.h"
#include "base/settings.h"
#include "core/main_loop.h"
#include "shell/common/app_launcher.h"
#include "shell/common/applications.h"
#include "shell/common/task_windows.h"
#include "shell/controlcenter/control_center.h"
#include "shell/menubar/menu_bar_window.h"
#include "shell/menubar/power_actions.h"
#include "shell/nexiloop/layouts.h"
#include "shell/nexiloop/look.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "wm/window.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace dbus = base::dbus;
namespace fs = std::filesystem;

static const base::LogCategory cfExtras("nexiloop.shell.extras");

namespace {

const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
const ui::Color kBlack = ui::Color::rgb(0x000000);
const ui::Color kAccent = ui::Color::rgb(0x0A84FF);
const ui::Color kGreen = ui::Color::rgb(0x30D158);
const ui::Color kOrange = ui::Color::rgb(0xFF9F0A);

std::string trim(const std::string &s)
{
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        --b;
    return s.substr(a, b - a);
}

std::string evalSimpleMath(const std::string &expr)
{
    std::istringstream iss(expr);
    double a = 0, b = 0;
    char op = 0;
    if (!(iss >> a >> op >> b))
        return {};
    double res = 0;
    switch (op) {
    case '+': res = a + b; break;
    case '-': res = a - b; break;
    case '*': res = a * b; break;
    case '/':
        if (std::abs(b) < 1e-12) return "NaN";
        res = a / b;
        break;
    default:
        return {};
    }
    if (std::abs(res - std::round(res)) < 1e-9)
        return std::to_string(long(std::llround(res)));
    std::ostringstream out;
    out << res;
    return out.str();
}

} // namespace

// 14 px rounded screen corners across the active output (click-through).
class DesktopExtras::CornersView final : public ui::View
{
protected:
    void paint(ui::Painter &painter) override
    {
        const ui::RectF r = localRect();
        const double cr = 14.0;
        if (r.width < cr * 2 || r.height < cr * 2)
            return;

        auto drawCorner = [&](double cx, double cy, double sx, double sy) {
            ui::Path p;
            p.moveTo(cx, cy);
            p.lineTo(cx + sx * cr, cy);
            p.quadTo(cx, cy, cx, cy + sy * cr);
            p.close();
            painter.fillPath(p, kBlack);
        };
        drawCorner(0, 0, 1, 1);
        drawCorner(r.width, 0, -1, 1);
        drawCorner(0, r.height, 1, -1);
        drawCorner(r.width, r.height, -1, -1);
    }
};

// Desktop Calendar + Weather glass widgets (dim automatically when app windows are open).
class DesktopExtras::WidgetsView final : public ui::View
{
public:
    WidgetsView()
    {
        const auto lbl = [this](double sz, int wt, double alpha) {
            auto *l = addChild<ui::Label>();
            l->setFontSize(sz);
            l->setWeight(wt);
            l->setColor(kWhite.withAlpha(alpha));
            l->setElide(ui::Label::Elide::Right);
            return l;
        };
        m_dayLabel = lbl(11, 700, 0.90);
        m_dayNum = lbl(34, 700, 0.96);
        m_event = lbl(11, 500, 0.72);
        m_event->setText("10:00  Build Check");

        m_weatherTitle = lbl(11, 700, 0.85);
        m_weatherTitle->setText("CUPERTINO");
        m_weatherTemp = lbl(28, 600, 0.96);
        m_weatherTemp->setText("19°  Clear");
        m_weatherDetail = lbl(11, 400, 0.68);
        m_weatherDetail->setText("H:22°  L:13°  Glass Active");
        refreshClock();
    }

    void refreshClock()
    {
        std::time_t now = std::time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        static const char *const kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                              "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
        static const char *const kDays[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        m_dayLabel->setText(std::string(kDays[tm.tm_wday]) + "  " + kMonths[tm.tm_mon]);
        m_dayLabel->setColor(ui::Color::rgb(0xFF453A));
        m_dayNum->setText(std::to_string(tm.tm_mday));
        requestPaint();
    }

protected:
    void layout() override
    {
        // Card 1: Calendar (0..158), Card 2: Weather (170..346).
        m_dayLabel->setGeometry({14, 14, 130, 14});
        m_dayNum->setGeometry({14, 30, 130, 38});
        m_event->setGeometry({14, 78, 130, 16});

        m_weatherTitle->setGeometry({184, 14, 148, 14});
        m_weatherTemp->setGeometry({184, 32, 148, 34});
        m_weatherDetail->setGeometry({184, 78, 148, 16});
    }

    void paint(ui::Painter &painter) override
    {
        const bool dark = ui::Theme::current().darkMode;
        const ui::Color bg = dark ? ui::Color{20, 24, 34, 128} : ui::Color{245, 248, 255, 165};
        const ui::Color rim = kWhite.withAlpha(dark ? 0.28 : 0.65);

        const ui::RectF c1 {0, 0, 158, 108};
        const ui::RectF c2 {170, 0, 176, 108};
        painter.fillRoundedRect(c1, 22, bg, ui::Corners::Continuous);
        painter.strokeRoundedRect(c1, 22, rim, 1, ui::Corners::Continuous);
        painter.fillRoundedRect(c2, 22, bg, ui::Corners::Continuous);
        painter.strokeRoundedRect(c2, 22, rim, 1, ui::Corners::Continuous);
    }

private:
    ui::Label *m_dayLabel = nullptr;
    ui::Label *m_dayNum = nullptr;
    ui::Label *m_event = nullptr;
    ui::Label *m_weatherTitle = nullptr;
    ui::Label *m_weatherTemp = nullptr;
    ui::Label *m_weatherDetail = nullptr;
};

// Left-edge Stage Manager strip showing inactive app stage thumbnails.
class DesktopExtras::StageView final : public ui::View
{
public:
    explicit StageView(DesktopExtras *owner)
        : m_owner(owner)
    {
        for (int i = 0; i < 4; ++i) {
            m_titles[i] = addChild<ui::Label>();
            m_titles[i]->setFontSize(11);
            m_titles[i]->setWeight(600);
            m_titles[i]->setColor(kWhite.withAlpha(0.92));
            m_titles[i]->setElide(ui::Label::Elide::Right);
            m_titles[i]->setVisible(false);

            m_apps[i] = addChild<ui::Label>();
            m_apps[i]->setFontSize(10);
            m_apps[i]->setWeight(500);
            m_apps[i]->setColor(kWhite.withAlpha(0.55));
            m_apps[i]->setElide(ui::Label::Elide::Right);
            m_apps[i]->setVisible(false);
        }
    }

    void setCards(std::vector<wm::StageCard> cards)
    {
        m_cards = std::move(cards);
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        for (size_t i = 0; i < m_cards.size() && i < 4; ++i) {
            if (m_slotRects[i].contains(event.position)) {
                if (wm::WindowManager *wm = m_owner->m_shell->windowManager()) {
                    for (wm::Window *w : wm->windows()) {
                        if (w->id() == m_cards[i].windowId) {
                            w->activate();
                            break;
                        }
                    }
                }
                return;
            }
        }
    }

protected:
    void layout() override
    {
        const size_t n = std::min<size_t>(4, m_cards.size());
        for (size_t i = 0; i < 4; ++i) {
            if (i >= n) {
                m_titles[i]->setVisible(false);
                m_apps[i]->setVisible(false);
                m_slotRects[i] = {};
                continue;
            }
            const double y = 12.0 + double(i) * 116.0;
            m_slotRects[i] = {8, y, 152, 102};
            m_apps[i]->setText(m_cards[i].appId.empty() ? "App" : m_cards[i].appId);
            m_titles[i]->setText(m_cards[i].title.empty() ? "Window" : m_cards[i].title);
            m_titles[i]->setGeometry({20, y + 60, 128, 16});
            m_apps[i]->setGeometry({20, y + 78, 128, 14});
            m_titles[i]->setVisible(true);
            m_apps[i]->setVisible(true);
        }
    }

    void paint(ui::Painter &painter) override
    {
        const size_t n = std::min<size_t>(4, m_cards.size());
        for (size_t i = 0; i < n; ++i) {
            const ui::RectF &r = m_slotRects[i];
            painter.save();
            painter.rotate(-2.5, {r.x + r.width / 2, r.y + r.height / 2});
            painter.fillRoundedRect(r, 16, ui::Color{24, 28, 38, 168}, ui::Corners::Continuous);
            painter.strokeRoundedRect(r, 16, kWhite.withAlpha(0.30), 1, ui::Corners::Continuous);
            painter.fillRoundedRect({r.x + 10, r.y + 10, r.width - 20, 42}, 8, kWhite.withAlpha(0.10));
            painter.fillEllipse({r.x + 16, r.y + 18, 8, 8}, ui::Color::rgb(0xFF5F56));
            painter.fillEllipse({r.x + 28, r.y + 18, 8, 8}, ui::Color::rgb(0xFFBD2E));
            painter.fillEllipse({r.x + 40, r.y + 18, 8, 8}, ui::Color::rgb(0x27C93F));
            painter.restore();
        }
    }

private:
    DesktopExtras *m_owner;
    std::vector<wm::StageCard> m_cards;
    ui::RectF m_slotRects[4] = {};
    ui::Label *m_titles[4] = {};
    ui::Label *m_apps[4] = {};
};

// Standalone Spotlight floating capsule with 6 filter chips + Ask handoff.
class DesktopExtras::SpotlightView final : public ui::View
{
public:
    static constexpr int kChips = 6;
    static constexpr int kMaxRows = 5;

    explicit SpotlightView(DesktopExtras *owner)
        : m_owner(owner)
    {
        m_field = addChild<ui::TextField>();
        m_field->setPlaceholder("Spotlight Search — apps, files, math, Ask AI...");
        m_field->setFontSize(16);
        m_field->onTextEdited = [this] { rebuildResults(); };
        m_field->onAccepted = [this] { activateRow(0); };

        static const char *const kChipNames[kChips] = {"All", "Apps", "Files", "Actions", "Math", "Ask AI"};
        for (int i = 0; i < kChips; ++i) {
            m_chips[i] = addChild<ui::Label>(kChipNames[i]);
            m_chips[i]->setFontSize(11);
            m_chips[i]->setWeight(600);
            m_chips[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }
        for (int i = 0; i < kMaxRows; ++i) {
            m_rowTitles[i] = addChild<ui::Label>();
            m_rowTitles[i]->setFontSize(13);
            m_rowTitles[i]->setWeight(600);
            m_rowTitles[i]->setColor(kWhite.withAlpha(0.96));
            m_rowTitles[i]->setElide(ui::Label::Elide::Right);

            m_rowSubs[i] = addChild<ui::Label>();
            m_rowSubs[i]->setFontSize(11);
            m_rowSubs[i]->setColor(kWhite.withAlpha(0.58));
            m_rowSubs[i]->setTextAlignment(ui::Label::TextAlignment::Right);
        }
        rebuildResults();
    }

    void setQuery(const std::string &q)
    {
        m_field->setText(q);
        m_field->setFocus();
        rebuildResults();
    }

    bool acceptsPointer() const override { return true; }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        for (int i = 0; i < kChips; ++i) {
            if (m_chipRects[i].contains(event.position)) {
                m_activeChip = static_cast<SpotlightChip>(i);
                rebuildResults();
                return;
            }
        }
        for (size_t i = 0; i < m_results.size() && i < kMaxRows; ++i) {
            if (m_rowRects[i].contains(event.position)) {
                activateRow(i);
                return;
            }
        }
    }

protected:
    void layout() override
    {
        const double w = geometry().width;
        m_field->setGeometry({20, 14, w - 40, 38});
        const double chipW = (w - 40 - 40) / double(kChips);
        for (int i = 0; i < kChips; ++i) {
            m_chipRects[i] = {20 + i * (chipW + 8), 62, chipW, 24};
            const bool active = int(m_activeChip) == i;
            m_chips[i]->setColor(active ? kWhite : kWhite.withAlpha(0.72));
            m_chips[i]->setGeometry({m_chipRects[i].x, m_chipRects[i].y + 4, chipW, 16});
        }
        for (int i = 0; i < kMaxRows; ++i) {
            const bool vis = i < int(m_results.size());
            m_rowRects[i] = {18.0, double(98 + i * 52), w - 36, 46.0};
            m_rowTitles[i]->setVisible(vis);
            m_rowSubs[i]->setVisible(vis);
            if (vis) {
                m_rowTitles[i]->setGeometry({34, m_rowRects[i].y + 13, w - 180, 20});
                m_rowSubs[i]->setGeometry({w - 150, m_rowRects[i].y + 14, 114, 18});
            }
        }
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF r = localRect();
        painter.fillRoundedRect(r, 24, ui::Color{20, 24, 34, 210}, ui::Corners::Continuous);
        painter.strokeRoundedRect(r, 24, kWhite.withAlpha(0.32), 1, ui::Corners::Continuous);
        painter.fillRoundedRect({16, 12, r.width - 32, 42}, 14, kWhite.withAlpha(0.08));
        for (int i = 0; i < kChips; ++i) {
            const bool active = int(m_activeChip) == i;
            painter.fillRoundedRect(m_chipRects[i], 12, active ? kAccent : kWhite.withAlpha(0.10));
        }
        for (size_t i = 0; i < m_results.size() && i < kMaxRows; ++i) {
            painter.fillRoundedRect(m_rowRects[i], 12,
                                    i == 0 ? kAccent.withAlpha(0.24) : kWhite.withAlpha(0.06));
        }
    }

private:
    struct Hit {
        std::string title;
        std::string kind;
        std::string cmd;
        std::vector<std::string> args;
    };

    void rebuildResults()
    {
        m_results.clear();
        std::string q = trim(m_field->text());
        std::string low = q;
        std::transform(low.begin(), low.end(), low.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });

        if (!q.empty() && (m_activeChip == SpotlightChip::All || m_activeChip == SpotlightChip::Math)) {
            if (const std::string ans = evalSimpleMath(q); !ans.empty())
                m_results.push_back({q + " = " + ans, "Math", "", {}});
        }

        if (m_activeChip == SpotlightChip::All || m_activeChip == SpotlightChip::Apps) {
            const auto &apps = m_owner->m_shell->applications().applications();
            for (const auto &entry : apps) {
                std::string nameLow = entry->name;
                std::transform(nameLow.begin(), nameLow.end(), nameLow.begin(),
                               [](unsigned char c) { return char(std::tolower(c)); });
                if (low.empty() || nameLow.find(low) != std::string::npos) {
                    m_results.push_back({entry->name, "App", entry->id, {}});
                    if (m_results.size() >= kMaxRows - 1)
                        break;
                }
            }
        }

        if (m_activeChip == SpotlightChip::All || m_activeChip == SpotlightChip::Actions) {
            struct Act { const char *t; const char *cmd; };
            static const Act kActs[] = {
                    {"Toggle Stage Manager", "stage"},
                    {"System Settings", "settings"},
                    {"Lock Screen", "lock"},
                    {"Snap Active Left Half", "snap:left"},
            };
            for (const auto &a : kActs) {
                std::string tLow = a.t;
                std::transform(tLow.begin(), tLow.end(), tLow.begin(),
                               [](unsigned char c) { return char(std::tolower(c)); });
                if (low.empty() || tLow.find(low) != std::string::npos)
                    m_results.push_back({a.t, "Action", a.cmd, {}});
            }
        }

        if (m_results.empty() || m_activeChip == SpotlightChip::AskAI || !q.empty()) {
            m_results.push_back({"Ask AI: " + (q.empty() ? std::string("Open Ask Browser") : q),
                                 "Ask AI", "nexiloop-ask",
                                 q.empty() ? std::vector<std::string>{} : std::vector<std::string>{"--ask", q}});
        }
        if (m_results.size() > kMaxRows)
            m_results.resize(kMaxRows);

        for (int i = 0; i < int(m_results.size()); ++i) {
            m_rowTitles[i]->setText(m_results[size_t(i)].title);
            m_rowSubs[i]->setText(m_results[size_t(i)].kind);
        }
        requestLayout();
        requestPaint();
    }

    void activateRow(size_t idx)
    {
        if (idx >= m_results.size())
            return;
        const Hit h = m_results[idx];
        m_owner->closeSpotlight();
        if (h.kind == "App") {
            if (auto entry = m_owner->m_shell->applications().byId(h.cmd))
                m_owner->m_shell->launcher().launch(*entry);
            return;
        }
        if (h.kind == "Ask AI") {
            ApplicationLauncher::startDetached("nexiloop-ask", h.args);
            return;
        }
        if (h.cmd == "stage")
            m_owner->setStageManagerEnabled(!m_owner->stageManagerEnabled());
        else if (h.cmd == "settings")
            m_owner->m_shell->openSettings();
        else if (h.cmd == "lock")
            m_owner->lockScreen();
        else if (h.cmd == "snap:left")
            m_owner->snapActive("left");
    }

    DesktopExtras *m_owner;
    ui::TextField *m_field = nullptr;
    ui::Label *m_chips[kChips] = {};
    ui::RectF m_chipRects[kChips] = {};
    SpotlightChip m_activeChip = SpotlightChip::All;
    std::vector<Hit> m_results;
    ui::RectF m_rowRects[kMaxRows] = {};
    ui::Label *m_rowTitles[kMaxRows] = {};
    ui::Label *m_rowSubs[kMaxRows] = {};
};

// Green maximize button Snap Flyout showing visual split presets.
class DesktopExtras::SnapFlyoutView final : public ui::View
{
public:
    explicit SnapFlyoutView(DesktopExtras *owner)
        : m_owner(owner)
    {
        static const char *const kNames[4] = {"Left / Right", "Two-Thirds", "Three Cols", "Quarters"};
        for (int i = 0; i < 4; ++i) {
            m_labels[i] = addChild<ui::Label>(kNames[i]);
            m_labels[i]->setFontSize(10);
            m_labels[i]->setWeight(600);
            m_labels[i]->setColor(kWhite.withAlpha(0.9));
            m_labels[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }
    }

    bool acceptsPointer() const override { return true; }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        static const char *const kLayouts[4] = {"left", "left-two-thirds", "middle-third", "top-left"};
        for (int i = 0; i < 4; ++i) {
            if (m_cards[i].contains(event.position)) {
                m_owner->snapActive(kLayouts[i]);
                m_owner->closeSnapFlyout();
                return;
            }
        }
        m_owner->closeSnapFlyout();
    }

protected:
    void layout() override
    {
        const double cw = (geometry().width - 36 - 24) / 4.0;
        for (int i = 0; i < 4; ++i) {
            m_cards[i] = {18 + i * (cw + 8), 14, cw, 58};
            m_labels[i]->setGeometry({m_cards[i].x, 78, cw, 16});
        }
    }

    void paint(ui::Painter &painter) override
    {
        painter.fillRoundedRect(localRect(), 20, ui::Color{20, 24, 34, 218}, ui::Corners::Continuous);
        painter.strokeRoundedRect(localRect(), 20, kWhite.withAlpha(0.32), 1, ui::Corners::Continuous);
        for (int i = 0; i < 4; ++i) {
            const ui::RectF &c = m_cards[i];
            painter.fillRoundedRect(c, 10, kWhite.withAlpha(0.10));
            if (i == 0) {
                painter.fillRoundedRect({c.x + 5, c.y + 5, c.width / 2 - 7, c.height - 10}, 4, kAccent.withAlpha(0.8));
                painter.fillRoundedRect({c.x + c.width / 2 + 2, c.y + 5, c.width / 2 - 7, c.height - 10}, 4, kWhite.withAlpha(0.2));
            } else if (i == 1) {
                painter.fillRoundedRect({c.x + 5, c.y + 5, c.width * 0.62 - 6, c.height - 10}, 4, kAccent.withAlpha(0.8));
                painter.fillRoundedRect({c.x + c.width * 0.62 + 3, c.y + 5, c.width * 0.38 - 8, c.height - 10}, 4, kWhite.withAlpha(0.2));
            } else if (i == 2) {
                const double sw = (c.width - 14) / 3.0;
                for (int k = 0; k < 3; ++k)
                    painter.fillRoundedRect({c.x + 5 + k * (sw + 2), c.y + 5, sw, c.height - 10}, 3,
                                            k == 1 ? kAccent.withAlpha(0.8) : kWhite.withAlpha(0.2));
            } else {
                const double qw = (c.width - 12) / 2.0, qh = (c.height - 12) / 2.0;
                painter.fillRoundedRect({c.x + 5, c.y + 5, qw, qh}, 3, kAccent.withAlpha(0.8));
                painter.fillRoundedRect({c.x + 7 + qw, c.y + 5, qw, qh}, 3, kWhite.withAlpha(0.2));
                painter.fillRoundedRect({c.x + 5, c.y + 7 + qh, qw, qh}, 3, kWhite.withAlpha(0.2));
                painter.fillRoundedRect({c.x + 7 + qw, c.y + 7 + qh, qw, qh}, 3, kWhite.withAlpha(0.2));
            }
        }
    }

private:
    DesktopExtras *m_owner;
    ui::RectF m_cards[4] = {};
    ui::Label *m_labels[4] = {};
};

DesktopExtras::DesktopExtras(Shell *shell, base::dbus::Connection *bus,
                             MenuBarWindow *menuBar, ControlCenter *controlCenter, PowerActions *power)
    : m_shell(shell)
    , m_bus(bus)
    , m_menuBar(menuBar)
    , m_controlCenter(controlCenter)
    , m_power(power)
{
    loadConfig();

    m_cornersWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_cornersWindow->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_cornersWindow->setContentView(std::make_unique<CornersView>());
    m_cornersWindow->setInputRegion(base::Region());

    m_widgetsWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Desktop);
    m_widgetsWindow->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto wv = std::make_unique<WidgetsView>();
    m_widgetsView = wv.get();
    m_widgetsWindow->setContentView(std::move(wv));
    m_widgetsWindow->setInputRegion(base::Region());

    m_stageWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_stageWindow->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto sv = std::make_unique<StageView>(this);
    m_stageView = sv.get();
    m_stageWindow->setContentView(std::move(sv));

    m_spotlightWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    auto spv = std::make_unique<SpotlightView>(this);
    m_spotlightView = spv.get();
    m_spotlightWindow->setContentView(std::move(spv));
    m_spotlightWindow->onCloseRequested = [this] { closeSpotlight(); };

    m_snapWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    auto snv = std::make_unique<SnapFlyoutView>(this);
    m_snapView = snv.get();
    m_snapWindow->setContentView(std::move(snv));
    m_snapWindow->onCloseRequested = [this] { closeSnapFlyout(); };

    if (wm::WindowManager *wm = m_shell->windowManager()) {
        m_subscriptions.push_back(wm->windowAdded.connect([this](wm::Window *) {
            refreshWidgetsDim();
            refreshStage();
        }));
        m_subscriptions.push_back(wm->windowRemoved.connect([this](wm::Window *) {
            refreshWidgetsDim();
            refreshStage();
        }));
        m_subscriptions.push_back(wm->activeWindowChanged.connect([this](wm::Window *) {
            refreshWidgetsDim();
            refreshStage();
        }));
    }
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { placeAll(); }));

    placeAll();
    refreshWidgetsDim();
    refreshStage();
}

DesktopExtras::~DesktopExtras()
{
    m_subscriptions.clear();
    if (m_service && m_bus)
        m_bus->releaseName("org.nexiloop.Shell");
    m_service.reset();
    m_snapWindow.reset();
    m_spotlightWindow.reset();
    m_stageWindow.reset();
    m_widgetsWindow.reset();
    m_cornersWindow.reset();
}

bool DesktopExtras::registerService()
{
    if (m_service)
        return true;
    if (!m_bus)
        return false;
    auto obj = std::make_unique<dbus::Object>(m_bus, "/Shell", "org.nexiloop.Shell");
    obj->addMethod("OpenControlCenter", [this](const std::string &detail) {
        if (!m_controlCenter || !m_menuBar)
            return;
        const base::Rect anchor(std::max(0, m_menuBar->window()->geometry().width() - 56), 0, 44, 32);
        ControlCenter::Panel panel = ControlCenter::Panel::ControlCenter;
        if (detail == "network" || detail == "wifi") panel = ControlCenter::Panel::Network;
        else if (detail == "bluetooth") panel = ControlCenter::Panel::Bluetooth;
        else if (detail == "volume" || detail == "sound") panel = ControlCenter::Panel::Volume;
        m_controlCenter->openPanel(panel, m_menuBar->window(), anchor);
    });
    obj->addMethod("CloseControlCenter", [this] {
        if (m_controlCenter)
            m_controlCenter->closePanels();
    });
    obj->addMethod("OpenSpotlight", [this](const std::string &query) { openSpotlight(query); });
    obj->addMethod("CloseSpotlight", [this] { closeSpotlight(); });
    obj->addMethod("SetStageManager", [this](bool enabled) { setStageManagerEnabled(enabled); });
    obj->addMethod("OpenSnapFlyout", [this] { openSnapFlyout(); });
    obj->addMethod("CloseSnapFlyout", [this] { closeSnapFlyout(); });
    obj->addMethod("SnapActive", [this](const std::string &layoutName) { snapActive(layoutName); });
    obj->addMethod("SetWidgetsVisible", [this](bool visible) { setWidgetsVisible(visible); });
    obj->addMethod("SetLockLayout", [this](const std::string &layoutName) { setLockLayout(layoutName); });
    obj->addMethod("LockScreen", [this] { lockScreen(); });

    if (!obj->publish() || !m_bus->requestName("org.nexiloop.Shell", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfExtras) << "Cannot own org.nexiloop.Shell";
        return false;
    }
    m_service = std::move(obj);
    return true;
}

void DesktopExtras::openSpotlight(const std::string &initialQuery)
{
    const Shell::Output *out = m_shell->output({});
    const base::Rect b = out ? out->bounds : base::Rect(0, 0, 1440, 960);
    m_spotlightView->setQuery(initialQuery);
    m_spotlightWindow->setGeometry(base::Rect(b.x() + (b.width() - 620) / 2, b.y() + 140, 620, 390));
    m_spotlightWindow->show();
    m_spotlightWindow->activate();
}

void DesktopExtras::closeSpotlight()
{
    if (m_spotlightWindow && m_spotlightWindow->isShown())
        m_spotlightWindow->hide();
}

void DesktopExtras::toggleSpotlight()
{
    if (m_spotlightWindow && m_spotlightWindow->isShown())
        closeSpotlight();
    else
        openSpotlight();
}

void DesktopExtras::setStageManagerEnabled(bool enabled)
{
    m_stage.setEnabled(enabled);
    saveStageConfig(enabled);
    refreshStage();
}

void DesktopExtras::openSnapFlyout()
{
    const Shell::Output *out = m_shell->output({});
    const base::Rect b = out ? out->bounds : base::Rect(0, 0, 1440, 960);
    m_snapWindow->setGeometry(base::Rect(b.x() + (b.width() - 360) / 2, b.y() + 64, 360, 106));
    m_snapWindow->show();
    m_snapWindow->activate();
}

void DesktopExtras::closeSnapFlyout()
{
    if (m_snapWindow && m_snapWindow->isShown())
        m_snapWindow->hide();
}

bool DesktopExtras::snapActive(const std::string &layoutName)
{
    wm::Window *win = layouts::activeWindow(m_shell->windowManager());
    if (!win)
        return false;
    const base::Rect b = win->bounds();
    const Shell::Output *out = m_shell->outputAt(b.topLeft() + base::Point(b.width() / 2, b.height() / 2));
    if (!out) out = m_shell->output({});
    if (!out) return false;

    layouts::Layout layout = layouts::Layout::LeftHalf;
    if (layoutName == "right") layout = layouts::Layout::RightHalf;
    else if (layoutName == "fill") layout = layouts::Layout::Fill;
    else if (layoutName == "centre") layout = layouts::Layout::Centre;
    else if (layoutName == "left-third") layout = layouts::Layout::LeftThird;
    else if (layoutName == "middle-third") layout = layouts::Layout::MiddleThird;
    else if (layoutName == "right-third") layout = layouts::Layout::RightThird;
    else if (layoutName == "left-two-thirds") layout = layouts::Layout::LeftTwoThirds;
    else if (layoutName == "right-two-thirds") layout = layouts::Layout::RightTwoThirds;
    else if (layoutName == "top-left") layout = layouts::Layout::TopLeft;
    else if (layoutName == "top-right") layout = layouts::Layout::TopRight;
    else if (layoutName == "bottom-left") layout = layouts::Layout::BottomLeft;
    else if (layoutName == "bottom-right") layout = layouts::Layout::BottomRight;
    layouts::apply(win, layout, m_shell->workArea(*out));
    return true;
}

void DesktopExtras::setWidgetsVisible(bool visible)
{
    m_widgetsVisible = visible;
    placeAll();
}

void DesktopExtras::setLockLayout(const std::string &layoutName)
{
    const std::string path = nexiloop::lookPath();
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    base::Settings settings(path);
    settings.setValue("Lock/Layout", layoutName);
}

void DesktopExtras::lockScreen()
{
    if (m_power)
        m_power->lockScreen();
}

void DesktopExtras::refreshStage()
{
    const Shell::Output *out = m_shell->output({});
    if (!out || !m_stage.enabled()) {
        if (m_stageWindow->isShown())
            m_stageWindow->hide();
        return;
    }
    for (const uint64_t wid : m_shell->taskWindows().windows()) {
        const TaskWindow *tw = m_shell->taskWindows().window(wid);
        if (tw && tw->isTaskListWindow() && !tw->minimized)
            m_stage.registerWindow(tw->id, tw->appId, tw->title);
    }
    if (const uint64_t active = m_shell->taskWindows().activeWindow())
        m_stage.activateWindow(active);

    const base::Rect wa = m_shell->workArea(*out);
    const std::vector<wm::StageCard> cards = m_stage.stripCards(wa);
    if (cards.empty()) {
        if (m_stageWindow->isShown())
            m_stageWindow->hide();
        return;
    }
    m_stageView->setCards(cards);
    const int stripH = std::min(wa.height() - 16, int(cards.size()) * 116 + 24);
    m_stageWindow->setGeometry(base::Rect(wa.x() + 6, wa.y() + (wa.height() - stripH) / 2, 168, stripH));
    if (!m_stageWindow->isShown())
        m_stageWindow->show();
}

void DesktopExtras::refreshWidgetsDim()
{
    bool hasNormalWindow = false;
    if (const wm::WindowManager *wm = m_shell->windowManager()) {
        for (const wm::Window *w : wm->windows()) {
            if (w->role() == wm::WindowRole::Normal && w->isVisible()) {
                hasNormalWindow = true;
                break;
            }
        }
    }
    m_widgetsDimmed = hasNormalWindow;
    if (m_widgetsView)
        m_widgetsView->setOpacity(hasNormalWindow ? 0.52 : 1.0);
}

void DesktopExtras::placeAll()
{
    const Shell::Output *out = m_shell->output({});
    if (!out)
        return;
    const base::Rect b = out->bounds;
    m_cornersWindow->setGeometry(b);
    m_cornersWindow->setInputRegion(base::Region());
    if (!m_cornersWindow->isShown())
        m_cornersWindow->show();

    if (m_widgetsVisible) {
        m_widgetsWindow->setGeometry(base::Rect(b.x() + 24, b.y() + 52, 348, 110));
        m_widgetsWindow->setInputRegion(base::Region());
        if (!m_widgetsWindow->isShown())
            m_widgetsWindow->show();
    } else if (m_widgetsWindow->isShown()) {
        m_widgetsWindow->hide();
    }
}

void DesktopExtras::loadConfig()
{
    base::Settings s(nexiloop::lookPath());
    const std::string stageVal = s.stringValue("WM/StageManager", "false");
    m_stage.setEnabled(stageVal == "1" || stageVal == "true");
}

void DesktopExtras::saveStageConfig(bool enabled) const
{
    std::error_code ec;
    const std::string path = nexiloop::lookPath();
    fs::create_directories(fs::path(path).parent_path(), ec);
    base::Settings s(path);
    s.setValue("WM/StageManager", enabled ? "true" : "false");
}

} // namespace cutefish::shell
