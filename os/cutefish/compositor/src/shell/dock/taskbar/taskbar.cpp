// nexiloop (W01-W03): the Taskbar Dock layout. See taskbar.h.

#include "shell/dock/taskbar/taskbar.h"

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
#include "shell/dock/dock.h"
#include "shell/dock/dock_model.h"
#include "shell/island/island_kit.h"
#include "shell/menubar/mpris.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/event.h"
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
                const double width = w == "media" ? 220 : w == "stocks" ? 132 : 128;
                if (wx + width > m_centre.x - kGap)
                    break;
                m_widgetRects.push_back({w, {wx, top, width, kBarHeight}});
                wx += width + kGap;
            }
        }
        // Right: the tray and clock capsules.
        double rx = w - kMargin;
        m_clock = {};
        m_tray = {};
        if (m_bar->showsClock()) {
            m_clock = {rx - 112, top, 112, kBarHeight};
            rx = m_clock.x - kGap;
        }
        if (m_bar->showsTray()) {
            m_tray = {rx - 112, top, 112, kBarHeight};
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

    void paint(ui::Painter &p) override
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
            paintTray(p, m_tray);
        }
        if (m_clock.width > 0) {
            capsule(m_clock);
            paintClock(p, m_clock);
        }
    }

    // Without this the toolkit never routes the pointer here: Start, Task View, Search, the apps
    // and the media buttons would draw but not respond.
    bool acceptsPointer() const override { return true; }

    void pointerMove(const ui::PointerEvent &e) override
    {
        int hover = -1;
        for (size_t i = 0; i < m_appRects.size(); ++i)
            if (m_appRects[i].contains(e.position))
                hover = int(i);
        for (int i = 0; i < 3; ++i)
            if (m_system[i].contains(e.position))
                hover = 100 + i;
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
        if (m_clock.contains(pt) && s.notificationCentre)
            s.notificationCentre();
    }

private:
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

    void paintTray(ui::Painter &p, const RectF &r)
    {
        std::vector<std::string> glyphs;
        const std::string net = networkGlyph();
        if (net == "wifi")
            glyphs.push_back("wi-fi-router-minimalistic-linear");
        else if (net == "wired")
            glyphs.push_back("display-linear");
        const double vol = m_bar->sources().volume ? m_bar->sources().volume() : -1;
        glyphs.push_back(vol == 0 ? "volume-cross-linear" : "volume-loud-linear");
        const int battery = batteryPercent();
        if (battery >= 0)
            glyphs.push_back(battery >= 95 ? "battery-full-linear" : "battery-charge-linear");
        const double step = 30;
        double x = r.x + (r.width - step * double(glyphs.size())) / 2 + 5;
        for (const std::string &g : glyphs) {
            isl::icon(p, g, {x, r.y + 16, 20, 20}, fg(0.9));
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
    RectF m_centre, m_divider, m_tray, m_clock, m_playButton, m_nextButton;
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

bool Taskbar::wanted()
{
    return nexiloop::Config::instance().value("Dock/Layout", "macos") == "taskbar";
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
    const int height = int(kBarHeight + kMargin + kMargin / 2);
    m_window->setGeometry(base::Rect(area.x(), area.y() + area.height() - height, area.width(), height));
    m_window->setExclusiveZone(wm::ScreenEdge::Bottom, height);
    m_view->requestLayout();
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
    setActive(wanted());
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
