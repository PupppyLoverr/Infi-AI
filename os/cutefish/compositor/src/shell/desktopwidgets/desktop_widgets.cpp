// nexiloop: desktop widgets (calendar, weather), dimmed while a window is open.

#include "shell/desktopwidgets/desktop_widgets.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "core/main_loop.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/shell_window.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

using nexiloop::Align;
using nexiloop::TextDrawer;

namespace {
const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
const ui::Color kRed = ui::Color::rgb(0xFF453A);
const ui::Color kCard = ui::Color::rgb(0x15161A);

// The number after "key": in the JSON text from `from` on; nullopt when absent.
std::optional<double> numberAfter(const std::string &json, const std::string &key, size_t from = 0)
{
    const size_t at = json.find("\"" + key + "\"", from);
    if (at == std::string::npos)
        return std::nullopt;
    size_t colon = json.find(':', at);
    if (colon == std::string::npos)
        return std::nullopt;
    ++colon;
    while (colon < json.size() && (json[colon] == ' ' || json[colon] == '['))
        ++colon;
    char *end = nullptr;
    const double value = std::strtod(json.c_str() + colon, &end);
    if (end == json.c_str() + colon)
        return std::nullopt;
    return value;
}

std::string stringAfter(const std::string &json, const std::string &key)
{
    const size_t at = json.find("\"" + key + "\"");
    if (at == std::string::npos)
        return {};
    const size_t open = json.find('"', json.find(':', at) + 1);
    const size_t close = open == std::string::npos ? open : json.find('"', open + 1);
    return close == std::string::npos ? std::string() : json.substr(open + 1, close - open - 1);
}

std::string two(int v)
{
    return (v < 10 ? "0" : "") + std::to_string(v);
}
} // namespace

std::optional<WeatherReport> parseWeather(const std::string &json)
{
    const size_t current = json.find("\"current\"");
    const size_t daily = json.find("\"daily\"");
    if (current == std::string::npos)
        return std::nullopt;
    WeatherReport report;
    const auto temperature = numberAfter(json, "temperature_2m", current);
    const auto code = numberAfter(json, "weather_code", current);
    if (!temperature)
        return std::nullopt;
    report.temperature = *temperature;
    report.code = code ? int(*code) : -1;
    if (daily != std::string::npos) {
        report.high = numberAfter(json, "temperature_2m_max", daily).value_or(report.temperature);
        report.low = numberAfter(json, "temperature_2m_min", daily).value_or(report.temperature);
    } else {
        report.high = report.low = report.temperature;
    }
    report.place = stringAfter(json, "place");
    report.updated = std::time_t(numberAfter(json, "updated").value_or(0));
    return report;
}

std::string weatherSummary(int code)
{
    if (code == 0)
        return "Clear";
    if (code <= 2)
        return "Partly cloudy";
    if (code == 3)
        return "Cloudy";
    if (code == 45 || code == 48)
        return "Fog";
    if (code >= 51 && code <= 57)
        return "Drizzle";
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82))
        return "Rain";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return "Snow";
    if (code >= 95)
        return "Thunderstorm";
    return "—";
}

class DesktopWidgetsView final : public ui::View
{
public:
    explicit DesktopWidgetsView(DesktopWidgets *widgets)
        : m_widgets(widgets)
    {
        setName("desktop-widgets");
    }

protected:
    void paint(ui::Painter &p) override
    {
        const double fade = m_widgets->isDimmed() ? 0.35 : 1.0;
        const std::time_t now = m_widgets->now();
        tm t {};
        localtime_r(&now, &t);
        // Calendar.
        const ui::RectF cal {0, 0, double(DesktopWidgets::kWidth), double(DesktopWidgets::kCalendarHeight)};
        p.fillRoundedRect(cal, 22, kCard.withAlpha(0.62 * fade));
        char title[64];
        strftime(title, sizeof title, "%B", &t);
        TextDrawer::draw(p, title, {cal.x + 18, cal.y + 14, 200, 20}, 11, true, kRed.withAlpha(fade));
        TextDrawer::draw(p, std::to_string(t.tm_year + 1900), {cal.x + cal.width - 98, cal.y + 14, 80, 20}, 11, true,
                         kWhite.withAlpha(0.55 * fade), Align::Right);
        tm first = t;
        first.tm_mday = 1;
        mktime(&first);
        tm last = t;
        last.tm_mon += 1;
        last.tm_mday = 0;
        mktime(&last);
        const int count = last.tm_mday;
        const char *names[] = {"S", "M", "T", "W", "T", "F", "S"};
        const double cw = (cal.width - 36) / 7, ch = 26, x0 = cal.x + 18, y0 = cal.y + 44;
        for (int d = 0; d < 7; ++d)
            TextDrawer::draw(p, names[d], {x0 + d * cw, y0, cw, 18}, 8, true, kWhite.withAlpha(0.45 * fade),
                             Align::Center);
        for (int day = 1; day <= count; ++day) {
            const int index = first.tm_wday + day - 1;
            const ui::RectF cell {x0 + (index % 7) * cw, y0 + 20 + (index / 7) * ch, cw, ch};
            if (day == t.tm_mday)
                p.fillEllipse({cell.x + (cw - 24) / 2, cell.y + 1, 24, 24}, kRed.withAlpha(fade));
            TextDrawer::draw(p, std::to_string(day), {cell.x, cell.y + 4, cw, 18}, 9.5, day == t.tm_mday,
                             kWhite.withAlpha(fade), Align::Center);
        }
        // Weather.
        const ui::RectF w {0, cal.height + DesktopWidgets::kGap, double(DesktopWidgets::kWidth),
                           double(DesktopWidgets::kWeatherHeight)};
        p.fillRoundedRect(w, 22, ui::Color::rgb(0x1E4E8C).withAlpha(0.66 * fade));
        const auto &report = m_widgets->weather();
        if (report) {
            TextDrawer::draw(p, report->place.empty() ? "Weather" : report->place, {w.x + 18, w.y + 14, 200, 18}, 10.5,
                             true, kWhite.withAlpha(fade));
            TextDrawer::draw(p, std::to_string(int(std::lround(report->temperature))) + "°",
                             {w.x + 18, w.y + 34, 140, 52}, 30, false, kWhite.withAlpha(fade));
            TextDrawer::draw(p, weatherSummary(report->code), {w.x + 150, w.y + 46, 132, 18}, 10, true,
                             kWhite.withAlpha(fade), Align::Right);
            TextDrawer::draw(p,
                             "H:" + std::to_string(int(std::lround(report->high))) + "°  L:" +
                                     std::to_string(int(std::lround(report->low))) + "°",
                             {w.x + 150, w.y + 66, 132, 18}, 9.5, false, kWhite.withAlpha(0.8 * fade), Align::Right);
            tm u {};
            localtime_r(&report->updated, &u);
            const bool stale = report->updated > 0 && now - report->updated > 3 * 3600;
            TextDrawer::draw(p,
                             report->updated > 0 ? std::string(stale ? "Out of date · " : "Updated ") +
                                                           two(u.tm_hour) + ":" + two(u.tm_min) + " · Open-Meteo"
                                                 : "Open-Meteo",
                             {w.x + 18, w.y + 98, 264, 16}, 8, false, kWhite.withAlpha(0.88 * fade));
        } else {
            TextDrawer::draw(p, "Weather", {w.x + 18, w.y + 14, 200, 18}, 10.5, true, kWhite.withAlpha(fade));
            TextDrawer::draw(p, "No forecast yet", {w.x + 18, w.y + 44, 264, 22}, 13, true, kWhite.withAlpha(fade));
            TextDrawer::draw(p, "nexiloop-weather fetches it when online", {w.x + 18, w.y + 72, 264, 18}, 9, false,
                             kWhite.withAlpha(0.88 * fade));
        }
    }

private:
    DesktopWidgets *m_widgets;
};

DesktopWidgets::DesktopWidgets(Shell *shell)
    : m_shell(shell)
    , m_tick(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setPanelBehavior(wm::PanelBehavior::WindowsCanCover);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<DesktopWidgetsView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    wm::WindowManager *manager = shell->windowManager();
    const auto changed = [this](wm::Window *) { update(); };
    m_subscriptions.push_back(manager->windowAdded.connect(changed));
    m_subscriptions.push_back(manager->windowRemoved.connect(changed));
    m_subscriptions.push_back(manager->activeWindowChanged.connect(changed));
    m_subscriptions.push_back(manager->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(manager->exclusiveZonesChanged.connect([this] { place(); }));
    // The day, the dim state after a minimize and the weather file: once a minute is plenty.
    m_tick.setInterval(std::chrono::seconds(60));
    m_tick.onTimeout = [this] {
        readWeather();
        update();
    };
    m_tick.start();
    readWeather();
    place();
    m_window->show();
    update();
}

DesktopWidgets::~DesktopWidgets() = default;

void DesktopWidgets::setClockForTesting(std::time_t now)
{
    m_fixedClock = now;
    m_view->requestPaint();
}

std::time_t DesktopWidgets::now() const
{
    return m_fixedClock.value_or(std::time(nullptr));
}

void DesktopWidgets::place()
{
    const auto &outputs = m_shell->outputs();
    if (outputs.empty())
        return;
    const base::Rect area = m_shell->workArea(outputs.front());
    m_window->setOutput(outputs.front().name);
    m_window->setGeometry(base::Rect(area.x() + area.width() - kWidth - 28, area.y() + 24, kWidth,
                                     kCalendarHeight + kGap + kWeatherHeight));
}

void DesktopWidgets::readWeather()
{
    const char *cache = getenv("XDG_CACHE_HOME");
    const char *home = getenv("HOME");
    const std::string path = cache && *cache ? std::string(cache) + "/nexiloop/weather.json"
                                             : std::string(home ? home : "") + "/.cache/nexiloop/weather.json";
    std::ifstream file(path);
    if (!file) {
        m_weather.reset();
        return;
    }
    std::stringstream text;
    text << file.rdbuf();
    m_weather = parseWeather(text.str());
}

void DesktopWidgets::update()
{
    bool open = false;
    for (wm::Window *window : m_shell->windowManager()->windows()) {
        if (!window->isShellWindow() && !window->isPopup() && window->isVisible() &&
            window->applicationId() != "cutefish-filemanager-desktop" && window->title() != "Desktop") {
            open = true;
            break;
        }
    }
    m_dimmed = open;
    m_view->requestPaint();
}

} // namespace cutefish::shell
