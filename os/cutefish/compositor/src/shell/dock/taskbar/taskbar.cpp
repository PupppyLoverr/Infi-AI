// nexiloop (W01-W03): the Taskbar Dock layout. See taskbar.h.

#include "shell/dock/taskbar/taskbar.h"

#include <cstdlib>
#include <cctype>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <thread>

#include "core/main_loop.h"
#include "render/glass.h"
#include "shell/common/file_theme_icon.h"
#include "shell/common/app_launcher.h"
#include "shell/dock/dock.h"
#include "shell/dock/dock_model.h"
#include "shell/island/island_kit.h"
#include "shell/menubar/mpris.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/event.h"
#include "ui/bubble_shape.h"
#include "ui/embedded_window.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/view.h"

namespace cutefish::shell {

namespace isl = island;
using ui::Color;
using ui::PointF;
using ui::RectF;

namespace {

constexpr double kBarHeight = 52;
constexpr double kMargin = 8;
constexpr double kRadius = 12;
constexpr double kButton = 40;
constexpr double kIcon = 28;
constexpr double kGap = 8;
// The Windows 11 layout.
constexpr double kWinHeight = 48;
constexpr double kWinButton = 40;
constexpr double kWinIcon = 24;
constexpr double kShowDesktop = 8;

std::string home()
{
    const char *h = getenv("HOME");
    return h ? h : "/";
}

std::string cacheDir()
{
    const char *x = getenv("XDG_CACHE_HOME");
    return (x && *x ? std::string(x) : home() + "/.cache") + "/nexiloop";
}

long long mtimeOf(const std::string &path)
{
    struct stat st {};
    return ::stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime : -1;
}

std::string readFile(const std::string &path)
{
    std::ifstream in(path);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

std::vector<std::string> splitList(const std::string &v)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : v + ",") {
        if (c == ',') {
            while (!cur.empty() && cur.front() == ' ')
                cur.erase(cur.begin());
            while (!cur.empty() && cur.back() == ' ')
                cur.pop_back();
            if (!cur.empty())
                out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

bool dark()
{
    return ui::Theme::current().darkMode;
}

Color fg(double a = 1)
{
    return (dark() ? Color::rgb(0xF5F5F7) : Color::rgb(0x1D1D1F)).withAlpha(a);
}

Color fill()
{
    return dark() ? Color::rgb(0x202124).withAlpha(0.78) : Color::rgb(0xF3F3F5).withAlpha(0.80);
}

// Wi-Fi when a wireless interface is up, wired when another is, none when offline.
std::string networkGlyph()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    bool wired = false;
    for (const auto &e : fs::directory_iterator("/sys/class/net", ec)) {
        const std::string name = e.path().filename().string();
        if (name == "lo")
            continue;
        const std::string state = readFile(e.path().string() + "/operstate");
        if (state.rfind("up", 0) != 0)
            continue;
        if (fs::exists(e.path() / "wireless", ec))
            return "wifi";
        wired = true;
    }
    return wired ? "wired" : "";
}

// The first battery's charge, or < 0 without one.
int batteryPercent()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto &e : fs::directory_iterator("/sys/class/power_supply", ec)) {
        if (readFile(e.path().string() + "/type").rfind("Battery", 0) != 0)
            continue;
        try {
            return std::stoi(readFile(e.path().string() + "/capacity"));
        } catch (...) {
            return -1;
        }
    }
    return -1;
}

} // namespace

StockQuote parseStooq(const std::string &csv)
{
    // Symbol,Date,Time,Open,High,Low,Close,Volume
    StockQuote q;
    std::istringstream in(csv);
    std::string header, row;
    if (!std::getline(in, header) || !std::getline(in, row))
        return q;
    std::vector<std::string> f;
    std::string cell;
    std::istringstream r(row);
    while (std::getline(r, cell, ','))
        f.push_back(cell);
    if (f.size() < 7)
        return q;
    try {
        q.symbol = f[0];
        if (const size_t dot = q.symbol.find('.'); dot != std::string::npos)
            q.symbol = q.symbol.substr(0, dot);
        std::transform(q.symbol.begin(), q.symbol.end(), q.symbol.begin(), ::toupper);
        q.open = std::stod(f[3]);
        q.close = std::stod(f[6]);
        q.present = q.open > 0 && q.close > 0;
    } catch (...) {
        q.present = false;
    }
    return q;
}

// ---- The view -----------------------------------------------------------------

class TaskbarView : public ui::View
{
public:
    explicit TaskbarView(Taskbar *bar)
        : m_bar(bar)
    {
    }

    void sync()
    {
        DockModel &model = m_bar->dock().applications();
        std::vector<const DockItem *> shown;
        for (const auto &item : model.items()) {
            if (item->id == DockModel::kLaunchpadId || item->missing || item->uninstalled)
                continue;
            if (item->isPinned || item->running || !item->windows.empty())
                shown.push_back(item.get());
        }
        m_apps.clear();
        for (const DockItem *item : shown)
            m_apps.push_back({item->id, item->iconName, item->visibleName, item->running || !item->windows.empty(),
                              item->isActive});
        while (m_icons.size() < m_apps.size())
            m_icons.push_back(addChild<FileThemeIcon>(std::string(), kIcon));
        while (m_icons.size() > m_apps.size()) {
            takeChild(m_icons.back());
            m_icons.pop_back();
        }
        for (size_t i = 0; i < m_apps.size(); ++i)
            m_icons[i]->setIconName(m_apps[i].icon);
        requestLayout();
        requestPaint();
    }

    void layout() override
    {
        if (m_bar->windowsStyle())
            layoutWindows();
        else
            layoutUnified();
    }

    void layoutUnified()
    {
        const double w = geometry().width;
        const double top = kMargin / 2;
        // Centre: Start, Task View, Search, divider, apps.
        const double apps = double(m_apps.size()) * (kButton + 4);
        const double centreWidth = 3 * (kButton + 4) + 13 + apps + 12;
        const double x0 = m_bar->leftAligned() ? kMargin : std::round((w - centreWidth) / 2);
        m_centre = {x0, top, centreWidth, kBarHeight};
        double x = x0 + 6;
        for (RectF &r : m_system) {
            r = {x, top + (kBarHeight - kButton) / 2, kButton, kButton};
            x += kButton + 4;
        }
        m_divider = {x + 4, top + 14, 1, kBarHeight - 28};
        x += 13;
        m_appRects.clear();
        for (size_t i = 0; i < m_apps.size(); ++i) {
            const RectF r {x, top + (kBarHeight - kButton) / 2, kButton, kButton};
            m_appRects.push_back(r);
            m_icons[i]->setGeometry({r.x + (kButton - kIcon) / 2, r.y + (kButton - kIcon) / 2 - 2, kIcon, kIcon});
            x += kButton + 4;
        }
        // Left: the widget strip (with a centred bar; a left bar leaves no room for it).
        m_widgetRects.clear();
        if (!m_bar->leftAligned()) {
            double wx = kMargin;
            for (const std::string &w : m_bar->widgets()) {
                // Dynamic sections: a section with nothing to say gives its room back.
                if (w == "media") {
                    MprisPlayer *pl = m_bar->sources().player ? m_bar->sources().player() : nullptr;
                    if (!pl || pl->title().empty())
                        continue;
                }
                if (w == "stocks" && !m_bar->stock().present)
                    continue;
                const double width = w == "media" ? 220 : w == "stocks" ? 132 : 128;
                if (wx + width > m_centre.x - kGap)
                    break;
                m_widgetRects.push_back({w, {wx, top, width, kBarHeight}});
                wx += width + kGap;
            }
        }
        // Right: the tray (Control Centre) and clock (Notification Centre) capsules.
        double rx = w - kMargin;
        m_clock = {};
        m_tray = {};
        m_showDesktop = {};
        if (m_bar->showsClock()) {
            m_clock = {rx - 112, top, 112, kBarHeight};
            rx = m_clock.x - kGap;
        }
        if (m_bar->showsTray()) {
            const double tw = std::max(112.0, 24 + 30 * double(trayGlyphs().size()));
            m_tray = {rx - tw, top, tw, kBarHeight};
        }
        std::vector<RectF> shapes {m_centre};
        for (const auto &[_, r] : m_widgetRects)
            shapes.push_back(r);
        if (m_tray.width > 0)
            shapes.push_back(m_tray);
        if (m_clock.width > 0)
            shapes.push_back(m_clock);
        m_bar->setShapes(shapes, kRadius);
    }

    // The Windows 11 taskbar: one full-width strip flush with the bottom edge.
    void layoutWindows()
    {
        const double w = geometry().width;
        const double h = kWinHeight;
        const double by = (h - kWinButton) / 2;
        const size_t count = 2 + m_apps.size();
        const double group = double(count) * (kWinButton + 4) - 4;
        const double x0 = m_bar->leftAligned() ? 12 : std::round((w - group) / 2);
        double x = x0;
        // Start (the nL mark) and Search, then the apps; Task View stays on Win+Tab and the gesture.
        m_system[1] = {};
        for (int slot : {0, 2}) {
            m_system[slot] = {x, by, kWinButton, kWinButton};
            x += kWinButton + 4;
        }
        m_divider = {};
        m_appRects.clear();
        for (size_t i = 0; i < m_apps.size(); ++i) {
            const RectF r {x, by, kWinButton, kWinButton};
            m_appRects.push_back(r);
            m_icons[i]->setGeometry({r.x + (kWinButton - kWinIcon) / 2, r.y + (kWinButton - kWinIcon) / 2 - 1, kWinIcon,
                                     kWinIcon});
            x += kWinButton + 4;
        }
        m_centre = {x0, 0, group, h};
        // Right: tray, clock and date, then the Show Desktop sliver at the very edge.
        m_showDesktop = {w - kShowDesktop, 0, kShowDesktop, h};
        double rx = m_showDesktop.x - 6;
        m_clock = {};
        m_tray = {};
        if (m_bar->showsClock()) {
            m_clock = {rx - 96, by, 96, kWinButton};
            rx = m_clock.x - 2;
        }
        if (m_bar->showsTray()) {
            // The input language ("ENG"), the tray glyphs and the battery's charge in figures.
            const double tw = 16 + 40 + 26 * double(trayGlyphs().size()) + (batteryPercent() >= 0 ? 34 : 0);
            m_tray = {rx - tw, by, tw, kWinButton};
        }
        // Left: the weather, as Windows 11 puts it.
        m_widgetRects.clear();
        if (!m_bar->leftAligned()) {
            const std::vector<std::string> widgets = m_bar->widgets();
            if (std::find(widgets.begin(), widgets.end(), "weather") != widgets.end() && 12 + 150 < x0 - 12)
                m_widgetRects.push_back({"weather", {12, by, 150, kWinButton}});
        }
        m_bar->setShapes({RectF {0, 0, w, h}}, 0);
    }

    void paint(ui::Painter &p) override
    {
        if (m_bar->windowsStyle())
            paintWindows(p);
        else
            paintUnified(p);
    }

    void paintUnified(ui::Painter &p)
    {
        auto capsule = [&](const RectF &r) {
            p.fillPath(isl::squircle(r, kRadius), fill());
            p.strokePath(isl::squircle(r.adjusted(0.5, 0.5, -0.5, -0.5), kRadius - 0.5), fg(dark() ? 0.10 : 0.12), 1);
        };
        // The bar.
        capsule(m_centre);
        static const char *glyphs[3] = {"widget-4-bold", "layers-linear", "magnifer-linear"};
        for (int i = 0; i < 3; ++i) {
            if (m_hover == 100 + i)
                p.fillPath(isl::squircle(m_system[i], 8), fg(0.08));
            const RectF g = m_system[i].adjusted(10, 10, -10, -10);
            isl::icon(p, glyphs[i], g, i == 0 ? Color::rgb(0x0A84FF) : fg(0.9));
        }
        p.fillRect(m_divider, fg(0.18));
        for (size_t i = 0; i < m_apps.size() && i < m_appRects.size(); ++i) {
            const RectF r = m_appRects[i];
            if (m_hover == int(i) || m_apps[i].active)
                p.fillPath(isl::squircle(r, 8), fg(m_apps[i].active ? 0.10 : 0.07));
            if (m_apps[i].running) {
                const double iw = m_apps[i].active ? 16 : 6;
                p.fillPath(isl::squircle({r.x + (r.width - iw) / 2, r.bottom() - 4, iw, 3}, 1.5),
                           m_apps[i].active ? Color::rgb(0x0A84FF) : fg(0.55));
            }
        }
        for (const auto &[kind, r] : m_widgetRects) {
            capsule(r);
            if (kind == "weather")
                paintWeather(p, r);
            else if (kind == "stocks")
                paintStock(p, r);
            else if (kind == "media")
                paintMedia(p, r);
        }
        if (m_tray.width > 0) {
            capsule(m_tray);
            if (m_hover == kHoverTray)
                p.fillPath(isl::squircle(m_tray.adjusted(3, 3, -3, -3), kRadius - 3), fg(0.07));
            paintTray(p, m_tray, 20, 30);
        }
        if (m_clock.width > 0) {
            capsule(m_clock);
            if (m_hover == kHoverClock)
                p.fillPath(isl::squircle(m_clock.adjusted(3, 3, -3, -3), kRadius - 3), fg(0.07));
            paintClock(p, m_clock);
        }
    }

    void paintWindows(ui::Painter &p)
    {
        const RectF bar {0, 0, geometry().width, kWinHeight};
        // Mica-like tint over the live glass: translucent, never opaque.
        p.fillRect(bar, dark() ? Color::rgb(0x1C1C1E).withAlpha(0.62) : Color::rgb(0xF3F3F5).withAlpha(0.55));
        p.fillRect({0, 0, bar.width, 1}, dark() ? Color::rgb(0xFFFFFF).withAlpha(0.10) : Color::rgb(0x000000).withAlpha(0.08));
        auto hoverPlate = [&](const RectF &r, bool on, double alpha = 0.08) {
            if (on)
                p.fillPath(isl::squircle(r, 6), fg(alpha));
        };
        static const char *glyphs[3] = {"widget-4-bold", "layers-linear", "magnifer-linear"};
        for (int i = 0; i < 3; ++i) {
            if (m_system[i].width <= 0)
                continue;
            hoverPlate(m_system[i], m_hover == 100 + i);
            if (i == 0) {
                // Start: the nL mark (os/nexiloop/branding/logo/nl-logo.svg, x 32..128, y 37..113 of 160).
                static constexpr int kMark[][4] = {{32, 70, 14, 43}, {72, 70, 13, 43}, {45, 59, 27, 5}, {39, 64, 40, 5},
                                                   {34, 69, 50, 1},  {88, 37, 14, 65}, {95, 102, 33, 6}, {101, 108, 27, 5}};
                const RectF g = m_system[0].adjusted(9, 9, -9, -9);
                const double unit = g.width / 96.0;
                const double ox = g.x - 32 * unit;
                const double oy = g.y + (g.height - 76 * unit) / 2 - 37 * unit;
                for (const auto &r : kMark)
                    p.fillRect({ox + r[0] * unit, oy + r[1] * unit, r[2] * unit, std::max(1.0, r[3] * unit)}, fg(0.95));
                continue;
            }
            const RectF g = m_system[i].adjusted(9, 9, -9, -9);
            isl::icon(p, glyphs[i], g, fg(0.88));
        }
        for (size_t i = 0; i < m_apps.size() && i < m_appRects.size(); ++i) {
            const RectF r = m_appRects[i];
            hoverPlate(r, m_hover == int(i) || m_apps[i].active, m_apps[i].active ? 0.09 : 0.06);
            if (m_apps[i].running) {
                // The Windows 11 underline: a short grey dash, a longer accent one for the active app.
                const double iw = m_apps[i].active ? 16 : 6;
                p.fillPath(isl::squircle({r.x + (r.width - iw) / 2, r.bottom() - 3, iw, 3}, 1.5),
                           m_apps[i].active ? Color::rgb(0x0A84FF) : fg(0.5));
            }
        }
        for (const auto &[kind, r] : m_widgetRects) {
            hoverPlate(r, m_hover == kHoverWidget);
            if (kind == "weather")
                paintWeather(p, r.adjusted(0, -6, 0, 6));
        }
        if (m_tray.width > 0) {
            hoverPlate(m_tray, m_hover == kHoverTray);
            paintWindowsTray(p, m_tray);
        }
        if (m_clock.width > 0) {
            hoverPlate(m_clock, m_hover == kHoverClock);
            const std::time_t now = std::time(nullptr);
            std::tm tm {};
            localtime_r(&now, &tm);
            char t[16], d[32];
            strftime(t, sizeof t, "%I:%M %p", &tm);
            if (t[0] == '0')
                std::memmove(t, t + 1, std::strlen(t));
            strftime(d, sizeof d, "%d/%m/%Y", &tm);
            const int n = m_bar->sources().notifications ? m_bar->sources().notifications() : 0;
            const double textRight = n > 0 ? 26 : 8;
            isl::text(p, t, {m_clock.x + 4, m_clock.y + 3, m_clock.width - 4 - textRight, 17}, 12, 500, fg(),
                      isl::Align::Right, true);
            isl::text(p, d, {m_clock.x + 4, m_clock.y + 21, m_clock.width - 4 - textRight, 16}, 11, 500, fg(0.8),
                      isl::Align::Right);
            if (n > 0) {
                const std::string label = n > 9 ? "9+" : std::to_string(n);
                const RectF b {m_clock.right() - 22, m_clock.y + (m_clock.height - 16) / 2, 16, 16};
                p.fillPath(isl::squircle(b, 8), Color::rgb(0x0A84FF));
                isl::text(p, label, b.adjusted(0, 2, 0, 0), 9.5, 700, Color::rgb(0xFFFFFF), isl::Align::Center);
            }
        }
        // Show Desktop: a sliver with a hairline in front, as on Windows 11.
        p.fillRect({m_showDesktop.x, 12, 1, kWinHeight - 24}, fg(0.25));
        if (m_hover == kHoverShowDesktop)
            p.fillRect(m_showDesktop.adjusted(1, 0, 0, 0), fg(0.10));
    }

    // Without this the toolkit never routes the pointer here: Start, Task View, Search, the apps
    // and the media buttons would draw but not respond.
    bool acceptsPointer() const override { return true; }

    int hitTest(const PointF &pt) const
    {
        for (size_t i = 0; i < m_appRects.size(); ++i)
            if (m_appRects[i].contains(pt))
                return int(i);
        for (int i = 0; i < 3; ++i)
            if (m_system[i].contains(pt))
                return 100 + i;
        if (m_tray.contains(pt))
            return kHoverTray;
        if (m_clock.contains(pt))
            return kHoverClock;
        if (m_showDesktop.contains(pt))
            return kHoverShowDesktop;
        for (const auto &[kind, r] : m_widgetRects)
            if (r.contains(pt))
                return kHoverWidget;
        return -1;
    }

    void pointerMove(const ui::PointerEvent &e) override
    {
        const int hover = hitTest(e.position);
        if (hover != m_hover) {
            m_hover = hover;
            requestPaint();
        }
    }

    void pointerLeave() override
    {
        m_hover = -1;
        requestPaint();
    }

    void pointerPress(const ui::PointerEvent &e) override
    {
        const TaskbarSources &s = m_bar->sources();
        const PointF pt = e.position;
        if (e.button == ui::MouseButton::Right) {
            for (size_t i = 0; i < m_appRects.size() && i < m_apps.size(); ++i)
                if (m_appRects[i].contains(pt))
                    return appMenu(m_apps[i].id, m_appRects[i]);
            return;
        }
        if (e.button == ui::MouseButton::Middle) {
            for (size_t i = 0; i < m_appRects.size() && i < m_apps.size(); ++i)
                if (m_appRects[i].contains(pt))
                    return void(m_bar->dock().applications().openNewInstance(m_apps[i].id));
            return;
        }
        if (m_system[0].contains(pt) && s.launchpad)
            return s.launchpad();
        if (m_system[1].contains(pt) && s.overview)
            return s.overview();
        if (m_system[2].contains(pt) && s.spotlight)
            return s.spotlight();
        for (size_t i = 0; i < m_appRects.size() && i < m_apps.size(); ++i)
            if (m_appRects[i].contains(pt))
                return m_bar->dock().applications().clicked(m_apps[i].id);
        for (const auto &[kind, r] : m_widgetRects) {
            if (kind == "media" && r.contains(pt) && s.player) {
                if (MprisPlayer *pl = s.player()) {
                    if (m_playButton.contains(pt))
                        pl->playPause();
                    else if (m_nextButton.contains(pt))
                        pl->next();
                    else
                        pl->raise();
                    requestPaint();
                }
                return;
            }
        }
        if (m_tray.contains(pt) && s.controlCentre)
            return s.controlCentre(m_tray);
        if (m_showDesktop.contains(pt) && s.showDesktop)
            return s.showDesktop();
        if (m_clock.contains(pt) && s.notificationCentre)
            s.notificationCentre();
    }

private:
    static constexpr int kHoverTray = 200;
    static constexpr int kHoverClock = 201;
    static constexpr int kHoverShowDesktop = 202;
    static constexpr int kHoverWidget = 203;

    // The app's menu, as the macOS Dock's: its windows, Keep in/Remove from Taskbar, New Window,
    // Show in Files and Quit.
    void appMenu(const std::string &id, const RectF &anchor)
    {
        DockModel &model = m_bar->dock().applications();
        const int row = model.indexOf(id);
        if (row < 0)
            return;
        const DockItem &item = model.at(row);
        auto menu = std::make_unique<ui::Menu>();
        const auto windows = model.windows(id);
        for (const DockModel::WindowInfo &window : windows) {
            const size_t index = menu->addItem(window.title.empty() ? item.visibleName : window.title,
                                               [&model, wid = window.id] { model.activateWindow(wid); });
            menu->setItemChecked(index, window.active);
            menu->setItemMaximumWidth(index, 320);
        }
        if (!windows.empty())
            menu->addSeparator();
        const char *where = m_bar->windowsStyle() ? "Taskbar" : "Dock";
        if (item.pinnable() || (item.missing && item.isPinned)) {
            const bool pinned = item.isPinned;
            menu->addItem(pinned ? std::string("Unpin from ") + where : std::string("Pin to ") + where,
                          [&model, id, pinned] { pinned ? model.unPin(id) : model.pin(id); });
        }
        if (!item.running)
            menu->addItem("Open", [&model, id] { model.openNewInstance(id); });
        else if (!item.desktopPath.empty())
            menu->addItem("New Window", [&model, id] { model.openNewInstance(id); });
        if (const std::string folder = model.revealPath(id); !folder.empty())
            menu->addItem("Show in Files", [folder] { ApplicationLauncher::openInFileManager(folder); });
        if (item.running) {
            menu->addSeparator();
            menu->addItem(windows.size() > 1 ? "Close All Windows" : "Quit", [&model, id] { model.quit(id); });
        }
        m_bar->popupMenu(std::move(menu), anchor);
    }

    std::vector<std::string> trayGlyphs() const
    {
        std::vector<std::string> glyphs;
        const std::string net = networkGlyph();
        if (net == "wifi")
            glyphs.push_back("wi-fi-router-minimalistic-linear");
        else if (net == "wired")
            glyphs.push_back("display-linear");
        else
            glyphs.push_back("wi-fi-router-minimalistic-linear");
        const double vol = m_bar->sources().volume ? m_bar->sources().volume() : -1;
        glyphs.push_back(vol == 0 ? "volume-cross-linear" : "volume-loud-linear");
        const int battery = batteryPercent();
        if (battery >= 0)
            glyphs.push_back(battery >= 95 ? "battery-full-linear" : "battery-charge-linear");
        return glyphs;
    }

    struct App {
        std::string id, icon, name;
        bool running = false, active = false;
    };

    void paintWeather(ui::Painter &p, const RectF &r)
    {
        const isl::Weather w = m_bar->sources().weather ? m_bar->sources().weather() : isl::Weather {};
        if (!w.present) {
            isl::icon(p, "cloud-sun-linear", {r.x + 12, r.y + 14, 24, 24}, fg(0.5));
            isl::text(p, "No weather", {r.x + 42, r.y + 17, r.width - 50, 18}, 12, 500, fg(0.55));
            return;
        }
        isl::icon(p, isl::weatherIcon(w.code, w.day), {r.x + 10, r.y + 12, 28, 28}, fg(0.95));
        char t[16];
        snprintf(t, sizeof t, "%.0f°", w.temperature);
        isl::text(p, t, {r.x + 44, r.y + 8, r.width - 50, 20}, 15, 600, fg());
        isl::text(p, isl::weatherCondition(w.code), {r.x + 44, r.y + 27, r.width - 50, 16}, 11, 500, fg(0.6));
    }

    void paintStock(ui::Painter &p, const RectF &r)
    {
        const StockQuote q = m_bar->stock();
        const std::vector<std::string> wanted = splitList(nexiloop::Config::instance().value("Dock/TaskbarStocks", "MSFT"));
        const std::string sym = q.present ? q.symbol : (wanted.empty() ? "MSFT" : wanted.front());
        isl::text(p, sym, {r.x + 12, r.y + 8, r.width - 20, 18}, 13, 700, fg());
        if (!q.present) {
            isl::text(p, "No quote yet", {r.x + 12, r.y + 27, r.width - 20, 16}, 11, 500, fg(0.55));
            return;
        }
        const double change = (q.close - q.open) / q.open * 100;
        const bool up = change >= 0;
        char t[48];
        snprintf(t, sizeof t, "%s %.2f%%", up ? "\u25B2" : "\u25BC", std::fabs(change));
        isl::text(p, t, {r.x + 12, r.y + 27, r.width - 20, 16}, 11.5, 600,
                  up ? Color::rgb(0x30D158) : Color::rgb(0xFF453A));
        char c[24];
        snprintf(c, sizeof c, "%.2f", q.close);
        isl::text(p, c, {r.x + 12, r.y + 8, r.width - 22, 18}, 12, 500, fg(0.7), isl::Align::Right, true);
    }

    void paintMedia(ui::Painter &p, const RectF &r)
    {
        MprisPlayer *pl = m_bar->sources().player ? m_bar->sources().player() : nullptr;
        const RectF art {r.x + 8, r.y + 8, 36, 36};
        m_playButton = {r.right() - 64, r.y + 12, 28, 28};
        m_nextButton = {r.right() - 34, r.y + 12, 28, 28};
        if (!pl || pl->title().empty()) {
            p.fillPath(isl::squircle(art, 8), fg(0.08));
            isl::icon(p, "music-note-2-linear", art.adjusted(9, 9, -9, -9), fg(0.5));
            isl::text(p, "Not playing", {art.right() + 10, r.y + 17, r.width - 60, 18}, 12, 500, fg(0.55));
            m_playButton = m_nextButton = {};
            return;
        }
        std::string artPath;
        const std::string url = pl->artUrl();
        if (url.rfind("file://", 0) == 0)
            artPath = url.substr(7);
        else if (!url.empty() && url[0] == '/')
            artPath = url;
        if (const ui::RasterImage *img = artPath.empty() ? nullptr : isl::picture(artPath, 96)) {
            p.save();
            p.clipRoundedRect(art, 8);
            isl::drawCover(p, *img, art);
            p.restore();
        } else {
            p.fillPath(isl::squircle(art, 8), fg(0.08));
            isl::icon(p, "music-note-2-linear", art.adjusted(9, 9, -9, -9), fg(0.6));
        }
        const double tw = m_playButton.x - art.right() - 14;
        isl::text(p, pl->title(), {art.right() + 10, r.y + 9, tw, 18}, 12.5, 600, fg());
        isl::text(p, pl->artist(), {art.right() + 10, r.y + 27, tw, 16}, 11, 500, fg(0.6));
        const bool playing = pl->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
        isl::icon(p, playing ? "pause-bold" : "play-bold", m_playButton.adjusted(5, 5, -5, -5), fg());
        isl::icon(p, "rewind-forward-bold", m_nextButton.adjusted(6, 6, -6, -6), fg(0.85));
    }

    // The Windows 11 layout's tray: "ENG", network, volume, battery and its charge.
    void paintWindowsTray(ui::Painter &p, const RectF &r)
    {
        std::string lang = "ENG";
        if (const char *env = std::getenv("LANG"); env && std::strlen(env) >= 2 && std::strncmp(env, "en", 2) != 0
            && std::strncmp(env, "C", 1) != 0) {
            lang = {char(std::toupper(env[0])), char(std::toupper(env[1]))};
        }
        double x = r.x + 8;
        isl::text(p, lang, {x, r.y + (r.height - 16) / 2, 36, 16}, 11.5, 500, fg(0.9), isl::Align::Center);
        x += 40;
        const std::vector<std::string> glyphs = trayGlyphs();
        for (const std::string &g : glyphs) {
            isl::icon(p, g, {x + 4, r.y + (r.height - 18) / 2, 18, 18}, fg(0.9));
            x += 26;
        }
        const int battery = batteryPercent();
        if (battery >= 0)
            isl::text(p, std::to_string(battery) + "%", {x, r.y + (r.height - 16) / 2, 34, 16}, 11.5, 500, fg(0.9));
    }

    void paintTray(ui::Painter &p, const RectF &r, double size, double step)
    {
        const std::vector<std::string> glyphs = trayGlyphs();
        double x = r.x + (r.width - step * double(glyphs.size())) / 2 + (step - size) / 2;
        for (const std::string &g : glyphs) {
            isl::icon(p, g, {x, r.y + (r.height - size) / 2, size, size}, fg(0.9));
            x += step;
        }
    }

    void paintClock(ui::Painter &p, const RectF &r)
    {
        const std::time_t now = std::time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        char t[16], d[32];
        strftime(t, sizeof t, "%H:%M", &tm);
        strftime(d, sizeof d, "%a %e %b", &tm);
        isl::text(p, t, {r.x + 12, r.y + 8, r.width - 24, 20}, 14, 600, fg(), isl::Align::Center, true);
        isl::text(p, d, {r.x + 12, r.y + 28, r.width - 24, 16}, 11, 500, fg(0.6), isl::Align::Center);
        const int n = m_bar->sources().notifications ? m_bar->sources().notifications() : 0;
        if (n > 0) {
            const std::string label = n > 9 ? "9+" : std::to_string(n);
            const RectF b {r.right() - 22, r.y + 5, 16, 16};
            p.fillPath(isl::squircle(b, 8), Color::rgb(0x0A84FF));
            isl::text(p, label, b.adjusted(0, 2, 0, 0), 9.5, 700, Color::rgb(0xFFFFFF), isl::Align::Center);
        }
    }

    Taskbar *m_bar;
    std::vector<App> m_apps;
    std::vector<FileThemeIcon *> m_icons;
    RectF m_centre, m_divider, m_tray, m_clock, m_showDesktop, m_playButton, m_nextButton;
    RectF m_system[3];
    std::vector<RectF> m_appRects;
    std::vector<std::pair<std::string, RectF>> m_widgetRects;
    int m_hover = -1;
};

// ---- The component -------------------------------------------------------------

Taskbar::Taskbar(Shell *shell, Dock *dock, TaskbarSources sources)
    : m_shell(shell)
    , m_dock(dock)
    , m_sources(std::move(sources))
    , m_tick(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Dock);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<TaskbarView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    DockModel &model = m_dock->applications();
    auto sync = [this] { m_view->sync(); };
    m_subscriptions.push_back(model.sectionsChanged.connect(sync));
    m_subscriptions.push_back(model.loaded.connect(sync));
    m_subscriptions.push_back(model.rowsInserted.connect([sync](int, int) { sync(); }));
    m_subscriptions.push_back(model.rowsRemoved.connect([sync](int, int) { sync(); }));
    m_subscriptions.push_back(model.dataChanged.connect([sync](int, int) { sync(); }));
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { place(); }));
    // The now-playing art decodes off the loop.
    m_subscriptions.push_back(isl::picturesLoaded().connect([this] {
        if (m_active)
            m_view->requestPaint();
    }));
    m_tick.setInterval(std::chrono::seconds(2));
    m_tick.onTimeout = [this] { tick(); };
    m_tick.start();
    m_view->sync();
}

void Taskbar::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    if (active) {
        m_shapes.clear();
        m_view->sync();
        place();
        m_window->show();
        fetchStock();
    } else {
        m_window->clearExclusiveZone();
        m_window->hide();
    }
    if (activeChanged)
        activeChanged(active);
}

Taskbar::~Taskbar()
{
    *m_alive = false;
}

Taskbar::Layout Taskbar::layout()
{
    const std::string v = nexiloop::Config::instance().value("Dock/Layout", "macos");
    if (v == "windows" || v == "windows11")
        return Layout::Windows;
    if (v == "unified" || v == "taskbar" || v == "dockonly")
        return Layout::Unified;
    return Layout::MacOS;
}

const char *Taskbar::layoutName(Layout layout)
{
    return layout == Layout::Windows ? "windows" : layout == Layout::Unified ? "unified" : "macos";
}

bool Taskbar::writeLayout(const std::string &name)
{
    if (name != "macos" && name != "windows" && name != "unified" && name != "taskbar")
        return false;
    const std::string path = nexiloop::Config::path();
    std::vector<std::string> lines;
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
    }
    // Replace Layout= in [Dock], or add it (and the section) at the end.
    std::string section;
    bool done = false;
    int dockEnd = -1;
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string t = lines[i];
        t.erase(0, t.find_first_not_of(" \t"));
        if (!t.empty() && t.front() == '[') {
            section = t.substr(1, t.find(']') == std::string::npos ? std::string::npos : t.find(']') - 1);
            continue;
        }
        if (section == "Dock") {
            dockEnd = int(i);
            if (t.rfind("Layout", 0) == 0 && t.find('=') != std::string::npos
                && t.substr(0, t.find('=')).find_first_not_of("Layout \t") == std::string::npos) {
                lines[i] = "Layout=" + name;
                done = true;
            }
        }
    }
    if (!done) {
        int header = -1;
        section.clear();
        for (size_t i = 0; i < lines.size(); ++i)
            if (lines[i] == "[Dock]")
                header = int(i);
        if (header >= 0)
            lines.insert(lines.begin() + std::max(header, dockEnd) + 1, "Layout=" + name);
        else {
            lines.push_back("[Dock]");
            lines.push_back("Layout=" + name);
        }
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    {
        std::ofstream out(path + ".part");
        for (const std::string &l : lines)
            out << l << "\n";
        if (!out)
            return false;
    }
    std::filesystem::rename(path + ".part", path, ec);
    return !ec;
}

bool Taskbar::wanted()
{
    return layout() != Layout::MacOS;
}

std::vector<std::string> Taskbar::widgets() const
{
    return splitList(nexiloop::Config::instance().value("Dock/TaskbarWidgets", "weather,stocks,media"));
}

bool Taskbar::showsTray() const
{
    return nexiloop::Config::instance().flag("Dock/TaskbarTray", true);
}

bool Taskbar::showsClock() const
{
    return nexiloop::Config::instance().flag("Dock/TaskbarClock", true);
}

bool Taskbar::leftAligned() const
{
    return nexiloop::Config::instance().value("Dock/TaskbarAlign", "center") == "left";
}

void Taskbar::place()
{
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? output->bounds : base::Rect(0, 0, 1920, 1080);
    const int height = windowsStyle() ? int(kWinHeight) : int(kBarHeight + kMargin + kMargin / 2);
    m_window->setGeometry(base::Rect(area.x(), area.y() + area.height() - height, area.width(), height));
    m_window->setExclusiveZone(wm::ScreenEdge::Bottom, height);
    m_view->requestLayout();
}

void Taskbar::popupMenu(std::unique_ptr<ui::Menu> menu, const RectF &anchor)
{
    if (m_menu)
        m_menu->close();
    m_menu = std::move(menu);
    ui::Window *window = m_window->window();
    if (!window)
        return;
    const PointF target {anchor.x + anchor.width / 2, anchor.y};
    m_menu->setArrow(ui::BubbleShape::Edge::Bottom, target);
    m_menu->setContinuousCorners(true);
    const ui::SizeF size = m_menu->implicitSize(window);
    const base::Rect g = m_window->geometry();
    // Above the bar; the menu may reach up over the whole screen.
    m_menu->setAvailableGeometry(RectF {0, -double(g.y()), double(g.width()), double(g.y()) + anchor.y});
    const double x = std::clamp(target.x - size.width / 2, 8.0, std::max(8.0, double(g.width()) - size.width - 8));
    m_menu->popupAt(window, {std::round(x), std::round(anchor.y - size.height - 6)});
}

void Taskbar::setShapes(std::vector<RectF> rects, double radius)
{
    // The glass tint follows the appearance, so a switch re-applies it even with the same shapes.
    if (rects == m_shapes && dark() == m_glassDark)
        return;
    m_shapes = rects;
    m_glassDark = dark();
    std::vector<base::Rect> input;
    std::vector<render::BackdropItem> items;
    for (const RectF &r : rects) {
        input.push_back(base::Rect(int(std::floor(r.x)), int(std::floor(r.y)), int(std::ceil(r.width)),
                                   int(std::ceil(r.height))));
        render::BackdropItem item;
        item.rect = base::RectF(r.x, r.y, r.width, r.height);
        item.radius = radius;
        items.push_back(item);
    }
    m_window->setInputRegion(base::Region::fromRects(input));
    const double tint = dark() ? 0.12 : 0.94;
    m_window->setBackgroundBlurItems(items, nexiloop::applyMaterial(popupGlass(tint, tint, tint, 0.5), "Taskbar"));
}

void Taskbar::tick()
{
    const Layout wantedLayout = layout();
    const bool changedLayout = wantedLayout != m_layout;
    m_layout = wantedLayout;
    if (changedLayout && m_active && wantedLayout != Layout::MacOS) {
        // windows <-> unified: a new height and shapes.
        m_shapes.clear();
        place();
    }
    setActive(wantedLayout != Layout::MacOS);
    if (changedLayout && layoutChanged)
        layoutChanged(wantedLayout);
    if (!m_active)
        return;
    if (whileActive)
        whileActive();
    // The clock, media and tray read their sources each paint; a layout picks up Settings changes.
    m_view->requestLayout();
    m_view->requestPaint();
    const long long now = std::time(nullptr);
    if (now - m_stockFetchedAt >= 15 * 60)
        fetchStock();
}

StockQuote Taskbar::stock() const
{
    const std::vector<std::string> wanted = splitList(nexiloop::Config::instance().value("Dock/TaskbarStocks", "MSFT"));
    if (wanted.empty())
        return {};
    std::string sym = wanted.front();
    std::transform(sym.begin(), sym.end(), sym.begin(), ::tolower);
    const std::string path = cacheDir() + "/stock-" + sym + ".csv";
    if (mtimeOf(path) < 0)
        return {};
    return parseStooq(readFile(path));
}

void Taskbar::fetchStock()
{
    m_stockFetchedAt = std::time(nullptr);
    const std::vector<std::string> wanted = splitList(nexiloop::Config::instance().value("Dock/TaskbarStocks", "MSFT"));
    if (wanted.empty() || std::find(widgets().begin(), widgets().end(), "stocks") == widgets().end())
        return;
    std::string sym = wanted.front();
    std::transform(sym.begin(), sym.end(), sym.begin(), ::tolower);
    if (sym.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != std::string::npos)
        return;
    const std::string dir = cacheDir();
    // Off the loop: curl writes the CSV beside the weather; the tile reads it at the next paint.
    std::thread([dir, sym] {
        std::filesystem::create_directories(dir);
        const std::string out = dir + "/stock-" + sym + ".csv";
        const std::string cmd = "curl -fsSL --max-time 15 'https://stooq.com/q/l/?s=" + sym +
                ".us&f=sd2t2ohlcv&h&e=csv' -o '" + out + ".part' && mv '" + out + ".part' '" + out + "'";
        if (std::system(cmd.c_str()) != 0)
            std::filesystem::remove(out + ".part");
    }).detach();
}

} // namespace cutefish::shell
