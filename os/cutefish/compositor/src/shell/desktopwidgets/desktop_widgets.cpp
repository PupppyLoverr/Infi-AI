// nexiloop: desktop widgets (glass cards on the right of the desktop), dimmed while a window is open.

#include "shell/desktopwidgets/desktop_widgets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include <sys/statvfs.h>

#include "base/json.h"

#include "core/main_loop.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "base/i18n.h"
#include "shell/common/app_launcher.h"
#include "shell/shell_data.h"
#include "ui/embedded_window.h"
#include "ui/menu.h"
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

namespace {
struct Kind {
    const char *id;
    int height;
};
const Kind kKinds[] = {{"calendar", 236}, {"weather", 128}, {"battery", 96},    {"system", 166},
                       {"worldclock", 132}, {"reminders", 150}, {"notes", 150}, {"media", 96},
                       {"photos", 200},     {"hifi", 112}};
const ui::Color kGreen = ui::Color::rgb(0x30D158);
const ui::Color kBlue = ui::Color::rgb(0x0A84FF);
const ui::Color kOrange = ui::Color::rgb(0xFF9F0A);

std::string homeDir()
{
    const char *home = getenv("HOME");
    return home ? home : "";
}

std::string slurp(const std::string &path, size_t limit = 64 << 10)
{
    std::ifstream file(path);
    if (!file)
        return {};
    std::string text(limit, '\0');
    file.read(text.data(), std::streamsize(limit));
    text.resize(size_t(file.gcount()));
    return text;
}

std::string cityOf(const std::string &zone)
{
    std::string name = zone.substr(zone.rfind('/') + 1);
    std::replace(name.begin(), name.end(), '_', ' ');
    return name;
}

// "14:05" there, and "+9 h" against this computer; empty when the zone is unknown.
std::pair<std::string, std::string> timeIn(const std::string &zone, std::time_t at)
{
    try {
        using namespace std::chrono;
        const auto now = system_clock::from_time_t(at);
        const auto there = locate_zone(zone)->get_info(now).offset;
        const auto here = current_zone()->get_info(now).offset;
        const auto local = floor<minutes>(now + there);
        const hh_mm_ss hms {local - floor<days>(local)};
        const double hours = duration<double, std::ratio<3600>>(there - here).count();
        char offset[24];
        if (std::abs(hours) < 0.01)
            snprintf(offset, sizeof offset, "Same time");
        else
            snprintf(offset, sizeof offset, std::fmod(std::abs(hours), 1.0) < 0.01 ? "%+.0f h" : "%+.1f h", hours);
        return {two(int(hms.hours().count())) + ":" + two(int(hms.minutes().count())), offset};
    } catch (...) {
        return {};
    }
}
} // namespace

std::vector<std::string> desktopWidgetList(const std::string &setting)
{
    std::vector<std::string> ids;
    std::stringstream in(setting);
    std::string id;
    while (std::getline(in, id, ',')) {
        id.erase(std::remove(id.begin(), id.end(), ' '), id.end());
        if (desktopWidgetHeight(id) > 0 && std::find(ids.begin(), ids.end(), id) == ids.end())
            ids.push_back(id);
    }
    return ids;
}

std::optional<DesktopHifi> parseHifiStatus(const std::string &json)
{
    const auto v = base::json::Value::parse(json);
    if (!v || !v->isObject() || (*v)["pid"].toInt() <= 0)
        return std::nullopt;
    DesktopHifi h;
    h.running = true;
    h.pid = (*v)["pid"].toInt();
    h.tabs = int((*v)["tabs"].toInt());
    h.sleeping = int((*v)["sleeping"].toInt());
    h.agents = int((*v)["agents"].toInt());
    h.memory = int((*v)["memory_mb"].toInt());
    h.title = (*v)["title"].toString();
    if ((*v)["pending"].isArray())
        h.pending = int((*v)["pending"].toArray().size());
    return h;
}

std::string hifiSummary(const DesktopHifi &h)
{
    std::string line = std::to_string(h.tabs) + (h.tabs == 1 ? " tab" : " tabs");
    if (h.sleeping > 0)
        line += " · " + std::to_string(h.sleeping) + " asleep";
    if (h.memory > 0)
        line += " · " + std::to_string(h.memory) + " MB";
    return line;
}

std::vector<std::string> desktopPhotos(const std::string &dir, size_t limit)
{
    static const char *const kTypes[] = {".jpg", ".jpeg", ".png", ".webp", ".heic", ".avif", ".bmp", ".gif"};
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec))
            continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (std::find_if(std::begin(kTypes), std::end(kTypes), [&ext](const char *t) { return ext == t; }) != std::end(kTypes))
            files.push_back(entry.path().string());
    }
    std::sort(files.begin(), files.end());
    if (files.size() > limit)
        files.resize(limit);
    return files;
}

int desktopWidgetHeight(const std::string &id)
{
    for (const Kind &kind : kKinds)
        if (id == kind.id)
            return kind.height;
    return 0;
}

double desktopWidgetScale(const std::string &size)
{
    return size == "small" ? 0.85 : size == "large" ? 1.2 : 1.0;
}

double desktopWidgetFade(const std::string &id, bool dimmed)
{
    if (!dimmed)
        return 1.0;
    return id == "calendar" ? 0.66 : 0.35;
}

std::vector<base::Rect> layoutDesktopWidgets(const std::vector<std::string> &ids, double scale, int available)
{
    std::vector<base::Rect> cards;
    const int width = int(std::lround(DesktopWidgets::kWidth * scale));
    const int gap = int(std::lround(DesktopWidgets::kGap * scale));
    int x = 0, y = 0;
    for (const std::string &id : ids) {
        const int height = int(std::lround(desktopWidgetHeight(id) * scale));
        if (y > 0 && y + height > available) {
            x -= width + gap;
            y = 0;
        }
        cards.push_back(base::Rect(x, y, width, height));
        y += height + gap;
    }
    return cards;
}

int desktopWidgetAt(const std::vector<base::Rect> &cards, double x, double y)
{
    int best = -1;
    double nearest = 0;
    for (size_t i = 0; i < cards.size(); ++i) {
        const base::Rect &c = cards[i];
        const double dx = std::max({c.x() - x, 0.0, x - (c.x() + c.width())});
        const double dy = std::max({c.y() - y, 0.0, y - (c.y() + c.height())});
        const double distance = dx * dx + dy * dy;
        if (best < 0 || distance < nearest) {
            best = int(i);
            nearest = distance;
        }
    }
    return best;
}

std::vector<std::string> moveDesktopWidget(std::vector<std::string> ids, int from, int to)
{
    const int count = int(ids.size());
    if (from < 0 || to < 0 || from >= count || to >= count || from == to)
        return ids;
    std::string id = std::move(ids[from]);
    ids.erase(ids.begin() + from);
    ids.insert(ids.begin() + to, std::move(id));
    return ids;
}

std::pair<unsigned long long, unsigned long long> parseCpuTimes(const std::string &stat)
{
    std::istringstream in(stat);
    std::string label;
    in >> label;
    if (label != "cpu")
        return {0, 0};
    unsigned long long value = 0, total = 0, idle = 0;
    for (int field = 0; field < 8 && in >> value; ++field) {
        total += value;
        if (field == 3 || field == 4)
            idle += value;
    }
    return {idle, total};
}

// The local calendar day, so the calendar card repaints at local midnight.
static int localOffsetDay(std::time_t now)
{
    std::tm t {};
    localtime_r(&now, &t);
    return t.tm_yday;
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
        const bool dimmed = m_widgets->isDimmed();
        m_k = m_widgets->scale();
        const auto &ids = m_widgets->ids();
        const auto &cards = m_widgets->cards();
        for (size_t i = 0; i < ids.size() && i < cards.size(); ++i) {
            const ui::RectF r {double(cards[i].x()), double(cards[i].y()), double(cards[i].width()),
                               double(cards[i].height())};
            m_at = r;
            // A dark veil over the blurred wallpaper keeps white text readable on any picture.
            const std::string &id = ids[i];
            m_fade = desktopWidgetFade(id, dimmed);
            const double tint = id == "calendar" ? 0.84 : 0.46;
            p.fillRoundedRect(r, 22 * m_k, kCard.withAlpha(tint * m_fade));
            p.strokeRoundedRect(r, 22 * m_k, kWhite.withAlpha(0.14 * m_fade));
            if (m_dragging && int(i) == m_target && m_target != m_pressed)
                p.strokeRoundedRect(r, 22 * m_k, kBlue, 2);
            if (m_dragging && int(i) == m_pressed)
                m_fade *= 0.45;
            if (id == "calendar")
                calendar(p);
            else if (id == "weather")
                weather(p);
            else if (id == "battery")
                battery(p);
            else if (id == "system")
                system(p);
            else if (id == "worldclock")
                worldClock(p);
            else if (id == "reminders")
                reminders(p);
            else if (id == "notes")
                notes(p);
            else if (id == "media")
                media(p);
            else if (id == "photos")
                photos(p);
            else if (id == "hifi")
                hifi(p);
        }
    }

    // Dragging a card onto another moves it there.
    bool acceptsPointer() const override { return true; }

    void pointerPress(const ui::PointerEvent &e) override
    {
        m_dragging = false;
        m_pressed = -1;
        const auto &cards = m_widgets->cards();
        int card = -1;
        for (size_t i = 0; i < cards.size(); ++i)
            if (cards[i].contains(base::Point(int(e.position.x), int(e.position.y))))
                card = int(i);
        if (e.button == ui::MouseButton::Right && card >= 0)
            return m_widgets->showMenu(card, e.position.x, e.position.y);
        if (e.button != ui::MouseButton::Left)
            return;
        m_pressed = card;
        m_from = e.position;
    }

    void pointerMove(const ui::PointerEvent &e) override
    {
        if (m_pressed < 0)
            return;
        if (!m_dragging && std::hypot(e.position.x - m_from.x, e.position.y - m_from.y) < 8)
            return;
        const int target = desktopWidgetAt(m_widgets->cards(), e.position.x, e.position.y);
        if (m_dragging && target == m_target)
            return;
        m_dragging = true;
        m_target = target;
        requestPaint();
    }

    void pointerRelease(const ui::PointerEvent &) override
    {
        const bool moved = m_dragging && m_target != m_pressed;
        const int from = m_pressed, to = m_target;
        m_dragging = false;
        m_pressed = -1;
        if (moved)
            m_widgets->move(from, to);
        else
            requestPaint();
    }

    void pointerLeave() override
    {
        if (!m_dragging)
            m_pressed = -1;
    }

private:
    // Card-local coordinates at medium size.
    ui::RectF box(double x, double y, double w, double h) const
    {
        return {m_at.x + x * m_k, m_at.y + y * m_k, w * m_k, h * m_k};
    }
    void text(ui::Painter &p, const std::string &s, double x, double y, double w, double size, bool bold,
              double alpha = 1, Align align = Align::Left, ui::Color color = kWhite)
    {
        TextDrawer::draw(p, s, box(x, y, w, size * 2), size * m_k, bold, color.withAlpha(alpha * m_fade), align);
    }
    void title(ui::Painter &p, const std::string &s, ui::Color color = kWhite)
    {
        text(p, s, 18, 14, 264, 10.5, true, color == kWhite ? 0.7 : 1, Align::Left, color);
    }
    void bar(ui::Painter &p, double x, double y, double w, double fraction, ui::Color color)
    {
        p.fillRoundedRect(box(x, y, w, 6), 3 * m_k, kWhite.withAlpha(0.16 * m_fade));
        const double filled = std::clamp(fraction, 0.0, 1.0) * w;
        if (filled > 1)
            p.fillRoundedRect(box(x, y, std::max(filled, 6.0), 6), 3 * m_k, color.withAlpha(m_fade));
    }

    void calendar(ui::Painter &p)
    {
        const std::time_t now = m_widgets->now();
        tm t {};
        localtime_r(&now, &t);
        char month[64];
        strftime(month, sizeof month, "%B", &t);
        title(p, month);
        text(p, std::to_string(t.tm_year + 1900), 202, 14, 80, 11, true, 0.85, Align::Right);
        tm first = t;
        first.tm_mday = 1;
        mktime(&first);
        tm last = t;
        last.tm_mon += 1;
        last.tm_mday = 0;
        mktime(&last);
        const char *names[] = {"S", "M", "T", "W", "T", "F", "S"};
        const double cw = (DesktopWidgets::kWidth - 36) / 7.0, ch = 26, x0 = 18, y0 = 44;
        for (int d = 0; d < 7; ++d)
            text(p, names[d], x0 + d * cw, y0, cw, 8, true, 0.85, Align::Center);
        for (int day = 1; day <= last.tm_mday; ++day) {
            const int index = first.tm_wday + day - 1;
            const double x = x0 + (index % 7) * cw, y = y0 + 20 + (index / 7) * ch;
            if (day == t.tm_mday)
                p.fillEllipse(box(x + (cw - 24) / 2, y + 1, 24, 24), kRed.withAlpha(m_fade));
            text(p, std::to_string(day), x, y + 4, cw, 9.5, day == t.tm_mday, 1, Align::Center);
        }
    }

    void weather(ui::Painter &p)
    {
        const auto &report = m_widgets->data().weather;
        p.fillRoundedRect(m_at, 22 * m_k, ui::Color::rgb(0x1E4E8C).withAlpha(0.42 * m_fade));
        if (!report) {
            title(p, "Weather");
            text(p, "No forecast yet", 18, 44, 264, 13, true);
            text(p, "It appears when you are online", 18, 72, 264, 9, false, 0.88);
            return;
        }
        title(p, report->place.empty() ? "Weather" : report->place);
        text(p, std::to_string(int(std::lround(report->temperature))) + "°", 18, 34, 140, 30, false);
        text(p, weatherSummary(report->code), 150, 46, 132, 10, true, 1, Align::Right);
        text(p,
             "H:" + std::to_string(int(std::lround(report->high))) + "°  L:" +
                     std::to_string(int(std::lround(report->low))) + "°",
             150, 66, 132, 9.5, false, 0.8, Align::Right);
        tm u {};
        localtime_r(&report->updated, &u);
        const bool stale = report->updated > 0 && m_widgets->now() - report->updated > 3 * 3600;
        text(p,
             report->updated > 0 ? std::string(stale ? "Out of date · " : "Updated ") + two(u.tm_hour) + ":" +
                                           two(u.tm_min) + " · Open-Meteo"
                                 : "Open-Meteo",
             18, 98, 264, 8, false, 0.88);
    }

    void battery(ui::Painter &p)
    {
        const auto &d = m_widgets->data();
        title(p, "Battery");
        if (d.battery < 0) {
            text(p, "No battery", 18, 38, 264, 15, true);
            text(p, "On mains power", 18, 66, 264, 9, false, 0.8);
            return;
        }
        text(p, std::to_string(d.battery) + "%", 18, 32, 120, 22, true);
        text(p, d.charging ? "Charging" : "On battery", 150, 44, 132, 10, false, 0.8, Align::Right);
        bar(p, 18, 76, 264, d.battery / 100.0, d.charging ? kGreen : d.battery <= 20 ? kRed : kGreen);
    }

    void system(ui::Painter &p)
    {
        const auto &d = m_widgets->data();
        title(p, "System");
        char line[48];
        snprintf(line, sizeof line, "%.0f%%", d.cpu * 100);
        text(p, "CPU", 18, 40, 80, 10, true);
        text(p, line, 202, 40, 80, 10, false, 0.85, Align::Right);
        bar(p, 18, 62, 264, d.cpu, kBlue);
        const double gib = 1024.0 * 1024 * 1024;
        snprintf(line, sizeof line, "%.1f of %.1f GB", d.memUsed / gib, d.memTotal / gib);
        text(p, "Memory", 18, 80, 80, 10, true);
        text(p, line, 122, 80, 160, 10, false, 0.85, Align::Right);
        bar(p, 18, 102, 264, d.memTotal > 0 ? d.memUsed / d.memTotal : 0, kOrange);
        snprintf(line, sizeof line, "%.0f GB free of %.0f GB", (d.diskTotal - d.diskUsed) / gib, d.diskTotal / gib);
        text(p, "Disk", 18, 118, 80, 10, true);
        text(p, line, 102, 118, 180, 10, false, 0.85, Align::Right);
        bar(p, 18, 140, 264, d.diskTotal > 0 ? d.diskUsed / d.diskTotal : 0, kGreen);
    }

    void photos(ui::Painter &p)
    {
        const std::string &path = m_widgets->data().photo;
        const ui::RasterImage *image = path.empty() ? nullptr : island::picture(path, 512);
        if (!image) {
            title(p, "Photos");
            text(p, path.empty() ? "Pictures you keep in Pictures show here" : "Loading…", 18, 90, 264, 10, false, 0.8,
                 Align::Center);
            return;
        }
        p.save();
        p.multiplyOpacity(m_fade);
        p.clipRoundedRect(m_at, 22 * m_k);
        island::drawCover(p, *image, m_at);
        p.restore();
    }

    void hifi(ui::Painter &p)
    {
        const DesktopHifi &h = m_widgets->data().hifi;
        title(p, "Hi-Fi", ui::Color::rgb(0x5E5CE6));
        if (!h.running) {
            text(p, "Not open", 18, 42, 264, 13, true, 0.8);
            text(p, "Open Hi-Fi to see its tabs and agents", 18, 72, 264, 9.5, false, 0.7);
            return;
        }
        text(p, h.title.empty() ? "New Tab" : h.title, 18, 38, 264, 12.5, true);
        text(p, hifiSummary(h), 18, 62, 264, 9.5, false, 0.8);
        if (h.pending > 0)
            text(p, std::to_string(h.pending) + (h.pending == 1 ? " action needs" : " actions need") + " your approval", 18,
                 84, 264, 9.5, true, 1, Align::Left, kOrange);
        else if (h.agents > 0)
            text(p, std::to_string(h.agents) + (h.agents == 1 ? " agent working" : " agents working"), 18, 84, 264, 9.5,
                 false, 0.8, Align::Left, kGreen);
    }

    void worldClock(ui::Painter &p)
    {
        title(p, "World Clock");
        const auto &zones = m_widgets->data().zones;
        if (zones.empty())
            text(p, "Add cities in the notch's World Clock", 18, 50, 264, 10, false, 0.8);
        for (size_t i = 0; i < zones.size() && i < 3; ++i) {
            const auto [clock, offset] = timeIn(zones[i], m_widgets->now());
            const double y = 40 + double(i) * 28;
            text(p, cityOf(zones[i]), 18, y, 130, 11, true);
            text(p, clock.empty() ? "Unknown zone" : offset, 110, y + 1, 90, 9, false, 0.6, Align::Right);
            text(p, clock, 202, y - 2, 80, 13, false, 1, Align::Right);
        }
    }

    void reminders(ui::Painter &p)
    {
        title(p, "Reminders", kOrange);
        const auto &items = m_widgets->data().reminders;
        size_t open = 0;
        for (const auto &item : items)
            open += item.second ? 0 : 1;
        text(p, std::to_string(open), 202, 12, 80, 13, true, 1, Align::Right);
        if (items.empty())
            text(p, "Nothing to do. Add one from the notch.", 18, 50, 264, 10, false, 0.8);
        for (size_t i = 0; i < items.size() && i < 4; ++i) {
            const double y = 42 + double(i) * 26;
            const ui::RectF dot = box(18, y + 3, 14, 14);
            if (items[i].second)
                p.fillEllipse(dot, kOrange.withAlpha(m_fade));
            else
                p.fillEllipse(dot, kWhite.withAlpha(0.22 * m_fade));
            text(p, items[i].first, 42, y, 240, 10.5, false, items[i].second ? 0.5 : 1);
        }
    }

    void notes(ui::Painter &p)
    {
        title(p, "Notes", ui::Color::rgb(0xFFD60A));
        const auto &lines = m_widgets->data().note;
        if (lines.empty())
            text(p, "Quick Note is empty", 18, 50, 264, 10, false, 0.8);
        for (size_t i = 0; i < lines.size() && i < 5; ++i)
            text(p, lines[i], 18, 40 + double(i) * 21, 264, 10, i == 0, i == 0 ? 1 : 0.85);
    }

    void media(ui::Painter &p)
    {
        const DesktopMedia &m = m_widgets->data().media;
        title(p, "Now Playing", ui::Color::rgb(0xFF375F));
        if (m.title.empty()) {
            text(p, "Not playing", 18, 42, 264, 13, true, 0.8);
            return;
        }
        text(p, m.title, 18, 38, 220, 12.5, true);
        text(p, m.artist.empty() ? (m.playing ? "Playing" : "Paused") : m.artist, 18, 62, 220, 9.5, false, 0.8);
        text(p, m.playing ? "Playing" : "Paused", 202, 14, 80, 9, false, 0.7, Align::Right);
    }

    DesktopWidgets *m_widgets;
    ui::RectF m_at;
    double m_k = 1, m_fade = 1;
    int m_pressed = -1, m_target = -1;
    bool m_dragging = false;
    ui::PointF m_from;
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
    // Every 5 s: the setting, and the CPU and player cards while they show undimmed. Everything
    // else (the day, the weather file, the lists) is read once a minute.
    m_tick.setInterval(std::chrono::seconds(5));
    m_tick.onTimeout = [this] { tick(); };
    m_subscriptions.push_back(island::picturesLoaded().connect([this] {
        if (shows("photos"))
            m_view->requestPaint();
    }));
    m_tick.start();
    place();
    refresh();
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

bool DesktopWidgets::shows(const char *id) const
{
    return std::find(m_ids.begin(), m_ids.end(), id) != m_ids.end();
}

void DesktopWidgets::place()
{
    const auto &outputs = m_shell->outputs();
    if (outputs.empty())
        return;
    auto &config = nexiloop::Config::instance();
    m_revision = config.revision();
    m_ids = desktopWidgetList(config.value("Desktop/Widgets", "calendar,weather"));
    if (!m_dragged.empty()) {
        // Settings takes a moment to pass a dragged order on; until then the drag stands.
        auto was = m_ids, now = m_dragged;
        std::sort(was.begin(), was.end());
        std::sort(now.begin(), now.end());
        if (m_ids == m_dragged || was != now)
            m_dragged.clear();
        else
            m_ids = m_dragged;
    }
    std::string size = config.value("Desktop/WidgetSize", "medium");
    if (size == m_picked)
        m_picked.clear();
    else if (!m_picked.empty())
        size = m_picked;
    m_scale = desktopWidgetScale(size);
    const base::Rect area = m_shell->workArea(outputs.front());
    m_cards = layoutDesktopWidgets(m_ids, m_scale, area.height() - 48);
    m_shown.clear();
    int left = 0, bottom = 1;
    for (const base::Rect &card : m_cards) {
        left = std::min(left, card.x());
        bottom = std::max(bottom, card.y() + card.height());
    }
    const int width = int(std::lround(kWidth * m_scale));
    for (base::Rect &card : m_cards)
        card = base::Rect(card.x() - left, card.y(), card.width(), card.height());
    m_window->setOutput(outputs.front().name);
    m_window->setGeometry(base::Rect(area.x() + area.width() - width - 28 + left, area.y() + 24, width - left, bottom));
    update();
}

void DesktopWidgets::move(int from, int to)
{
    const auto ids = moveDesktopWidget(m_ids, from, to);
    if (ids == m_ids)
        return;
    std::string list;
    for (const std::string &id : ids)
        list += (list.empty() ? "" : ",") + id;
    m_dragged = ids;
    save("DesktopWidgets", list);
}

void DesktopWidgets::save(const std::string &key, const std::string &value)
{
    nexiloop::writeCupertino("dock.conf", key, value);
    m_blur.clear();
    place();
}

void DesktopWidgets::showMenu(int card, double x, double y)
{
    if (card < 0 || card >= int(m_ids.size()))
        return;
    auto *window = m_window->window();
    if (!window)
        return;
    if (m_menu)
        m_menu->close();
    m_menu = std::make_unique<ui::Menu>();
    m_menu->addItem(i18n::tr("Remove Widget"), [this, card] {
        // The rest keep their order; Settings then shows this one switched off.
        std::string list;
        for (int i = 0; i < int(m_ids.size()); ++i)
            if (i != card)
                list += (list.empty() ? "" : ",") + m_ids[i];
        m_dragged.clear();
        save("DesktopWidgets", list);
    });
    m_menu->addSeparator();
    const std::string size = m_scale < 1 ? "small" : m_scale > 1 ? "large" : "medium";
    const std::pair<const char *, std::string> sizes[] = {
        {"small", i18n::tr("Small")}, {"medium", i18n::tr("Medium")}, {"large", i18n::tr("Large")}};
    for (const auto &[id, name] : sizes) {
        const size_t item = m_menu->addItem(name, [this, id = std::string(id)] {
            m_picked = id;
            save("DesktopWidgetSize", id);
        });
        m_menu->setItemChecked(item, size == id);
    }
    m_menu->addSeparator();
    m_menu->addItem(i18n::tr("Edit Widgets…"), [] {
        ApplicationLauncher::startDetached("cupertino-settings", {"--pane", "desktop-dock"});
    });
    m_menu->setContinuousCorners(true);
    const ui::SizeF wanted = m_menu->implicitSize(window);
    const base::Rect g = m_window->geometry();
    const base::Rect area = m_shell->workArea(m_shell->outputs().front());
    // The menu may leave the column of cards, but not the screen.
    m_menu->setAvailableGeometry(ui::RectF {double(area.x() - g.x()), double(area.y() - g.y()),
                                            double(area.width()), double(area.height())});
    m_menu->popupAt(window, {std::round(x - wanted.width), std::round(y)});
}

void DesktopWidgets::tick()
{
    ++m_ticks;
    if (nexiloop::Config::instance().revision() != m_revision) {
        // The glass is made again as well: the material or its strength may be what changed.
        m_blur.clear();
        place();
        refresh();
        return;
    }
    const bool live = !m_dimmed && (shows("system") || shows("media") || shows("hifi"));
    if (live || m_ticks % 12 == 0) {
        refresh();
        repaintChanged();
    }
}

// What a card shows, as text: a card is repainted only when this changes.
std::string DesktopWidgets::shown(const std::string &id) const
{
    const std::time_t now = m_fixedClock.value_or(std::time(nullptr));
    std::string text;
    const auto add = [&text](const std::string &part) { text += part + '\x1f'; };
    if (id == "calendar") {
        add(std::to_string(now / 86400) + std::to_string(localOffsetDay(now)));
    } else if (id == "weather") {
        if (m_data.weather)
            add(std::to_string(m_data.weather->updated));
    } else if (id == "battery") {
        add(std::to_string(m_data.battery) + (m_data.charging ? "+" : ""));
    } else if (id == "system") {
        add(std::to_string(std::lround(m_data.cpu * 100)));
        add(std::to_string(std::lround(m_data.memUsed / 107374182.4)));
        add(std::to_string(std::lround(m_data.diskUsed / 1073741824.0)));
    } else if (id == "worldclock") {
        add(std::to_string(now / 60));
        for (const std::string &zone : m_data.zones)
            add(zone);
    } else if (id == "reminders") {
        for (const auto &[item, done] : m_data.reminders)
            add(item + (done ? "1" : "0"));
    } else if (id == "notes") {
        for (const std::string &line : m_data.note)
            add(line);
    } else if (id == "media") {
        add(m_data.media.title);
        add(m_data.media.artist);
        add(m_data.media.playing ? "1" : "0");
    } else if (id == "photos") {
        add(m_data.photo);
    } else if (id == "hifi") {
        add(m_data.hifi.title);
        add(m_data.hifi.running ? hifiSummary(m_data.hifi) : "");
        add(std::to_string(m_data.hifi.pending) + "/" + std::to_string(m_data.hifi.agents));
    }
    return text;
}

void DesktopWidgets::repaintChanged()
{
    if (m_shown.size() != m_ids.size()) {
        m_shown.assign(m_ids.size(), {});
        for (size_t i = 0; i < m_ids.size(); ++i)
            m_shown[i] = shown(m_ids[i]);
        m_view->requestPaint();
        return;
    }
    for (size_t i = 0; i < m_ids.size() && i < m_cards.size(); ++i) {
        std::string now = shown(m_ids[i]);
        if (now == m_shown[i])
            continue;
        m_shown[i] = std::move(now);
        const base::Rect &card = m_cards[i];
        m_view->requestPaint(ui::RectF {double(card.x()), double(card.y()), double(card.width()), double(card.height())});
    }
}

void DesktopWidgets::refresh()
{
    if (shows("weather")) {
        const char *cache = getenv("XDG_CACHE_HOME");
        const std::string text = slurp(cache && *cache ? std::string(cache) + "/nexiloop/weather.json"
                                                       : homeDir() + "/.cache/nexiloop/weather.json");
        m_data.weather = text.empty() ? std::nullopt : parseWeather(text);
    }
    if (shows("battery")) {
        m_data.battery = -1;
        m_data.charging = false;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator("/sys/class/power_supply", ec)) {
            const std::string dir = entry.path().string();
            if (slurp(dir + "/type", 32).rfind("Battery", 0) != 0 || slurp(dir + "/scope", 32).rfind("Device", 0) == 0)
                continue;
            m_data.battery = std::clamp(atoi(slurp(dir + "/capacity", 16).c_str()), 0, 100);
            m_data.charging = slurp(dir + "/status", 32).rfind("Charging", 0) == 0;
            break;
        }
    }
    if (shows("system")) {
        const auto [idle, total] = parseCpuTimes(slurp("/proc/stat", 512));
        if (m_cpuTotal > 0 && total > m_cpuTotal)
            m_data.cpu = 1.0 - double(idle - m_cpuIdle) / double(total - m_cpuTotal);
        m_cpuIdle = idle;
        m_cpuTotal = total;
        const std::string info = slurp("/proc/meminfo", 4096);
        const auto kib = [&info](const char *key) {
            const size_t at = info.find(key);
            return at == std::string::npos ? 0.0 : std::strtod(info.c_str() + at + strlen(key), nullptr) * 1024;
        };
        m_data.memTotal = kib("MemTotal:");
        m_data.memUsed = m_data.memTotal - kib("MemAvailable:");
        struct statvfs disk {};
        if (m_ticks % 12 == 0 && statvfs(homeDir().c_str(), &disk) == 0) {
            m_data.diskTotal = double(disk.f_blocks) * double(disk.f_frsize);
            m_data.diskUsed = m_data.diskTotal - double(disk.f_bavail) * double(disk.f_frsize);
        }
    }
    if (shows("worldclock"))
        m_data.zones = [] {
            std::vector<std::string> zones;
            std::stringstream in(nexiloop::Config::instance().value("Island/WorldClocks",
                                                                    "America/New_York,Europe/London,Asia/Tokyo"));
            std::string zone;
            while (std::getline(in, zone, ','))
                if (!zone.empty())
                    zones.push_back(zone);
            return zones;
        }();
    if (shows("reminders")) {
        m_data.reminders.clear();
        const auto list = base::json::Value::parse(slurp(homeDir() + "/.local/share/nexiloop/reminders.json"));
        if (list && list->isArray())
            for (const base::json::Value &item : list->toArray())
                if (item.isObject() && item["text"].isString())
                    m_data.reminders.emplace_back(item["text"].toString(), item["done"].toBool());
    }
    if (shows("notes")) {
        m_data.note.clear();
        std::stringstream in(slurp(homeDir() + "/Notes/Quick Note.md", 4096));
        std::string line;
        while (m_data.note.size() < 5 && std::getline(in, line))
            if (line.find_first_not_of(" \t\r#") != std::string::npos)
                m_data.note.push_back(line.substr(line.find_first_not_of(" \t#")));
    }
    if (shows("media"))
        m_data.media = m_media ? m_media() : DesktopMedia {};
    if (shows("photos")) {
        // The folder is listed once a minute; the picture changes every five.
        if (m_ticks % 12 == 0 || m_photos.empty())
            m_photos = desktopPhotos(homeDir() + "/Pictures");
        m_data.photo = m_photos.empty() ? std::string() : m_photos[size_t(now() / 300) % m_photos.size()];
    }
    if (shows("hifi")) {
        const char *runtime = getenv("XDG_RUNTIME_DIR");
        auto status = parseHifiStatus(slurp(std::string(runtime && *runtime ? runtime : "/tmp") + "/hifi-status.json"));
        // The file outlives a Hi-Fi that was killed: it counts only while that process is there.
        std::error_code ec;
        if (status && !std::filesystem::exists("/proc/" + std::to_string(status->pid), ec))
            status.reset();
        m_data.hifi = status.value_or(DesktopHifi {});
    }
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
    // The wallpaper behind each card is blurred; the cards share one blur.
    std::vector<render::BackdropItem> items;
    for (const base::Rect &card : m_cards) {
        render::BackdropItem item;
        item.rect = {double(card.x()), double(card.y()), double(card.width()), double(card.height())};
        item.radius = 22 * m_scale;
        item.opacity = m_dimmed ? 0.35f : 1.0f;
        items.push_back(item);
    }
    if (items != m_blur) {
        m_blur = items;
        m_window->setBackgroundBlurItems(items, shellPopupGlass(0.08, 0.08, 0.10, 0.30));
    }
    m_view->requestPaint();
}

} // namespace cutefish::shell
