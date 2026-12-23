// nexiloop: desktop widgets (glass cards on the right of the desktop), dimmed while a window is open.

#ifndef CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_WIDGETS_H_
#define CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_WIDGETS_H_

#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/timer.h"
#include "render/glass.h"
#include "shell/shell.h"

namespace cutefish::ui {
class Menu;
}

namespace cutefish::shell {

class ShellWindow;
class DesktopWidgetsView;

struct WeatherReport
{
    std::string place;
    double temperature = 0;  // °C
    double high = 0, low = 0;
    int code = -1;           // WMO weather code
    std::time_t updated = 0;
};

// The report nexiloop-weather writes to ~/.cache/nexiloop/weather.json (Open-Meteo's answer
// plus "place" and "updated"); nullopt when missing or unreadable.
std::optional<WeatherReport> parseWeather(const std::string &json);
// "Clear", "Partly cloudy", "Rain"... for a WMO code.
std::string weatherSummary(int code);

// What the Now Playing card shows; an empty title is "Not playing".
struct DesktopMedia
{
    std::string title, artist;
    bool playing = false;
};

// What the Hi-Fi card shows, from the status file the browser keeps in the runtime directory.
struct DesktopHifi
{
    bool running = false;
    long long pid = 0;
    int tabs = 0, sleeping = 0, agents = 0, memory = 0, pending = 0;
    std::string title;
};
// nullopt when the text is not Hi-Fi's status.
std::optional<DesktopHifi> parseHifiStatus(const std::string &json);
// "5 tabs · 4 asleep · 300 MB".
std::string hifiSummary(const DesktopHifi &hifi);
// The pictures directly in a folder, sorted by name, at most `limit`.
std::vector<std::string> desktopPhotos(const std::string &dir, size_t limit = 500);

// Desktop/Widgets: the known ids in the order given, without repeats. Unset is calendar and weather.
std::vector<std::string> desktopWidgetList(const std::string &setting);
// A card's height at medium size; 0 for an unknown id.
int desktopWidgetHeight(const std::string &id);
// Desktop/WidgetSize: small 0.85, medium 1, large 1.2.
double desktopWidgetScale(const std::string &size);
// Keep the calendar readable while a window is open; dim other cards more strongly.
double desktopWidgetFade(const std::string &id, bool dimmed);
// The cards in columns filled top to bottom, the first column at x = 0 and the next ones to its
// left (negative x); a column starts when the next card would pass `available`.
std::vector<base::Rect> layoutDesktopWidgets(const std::vector<std::string> &ids, double scale, int available);
// The card under a point, or the nearest one; -1 with no cards.
int desktopWidgetAt(const std::vector<base::Rect> &cards, double x, double y);
// `ids` with the card at `from` moved to position `to`.
std::vector<std::string> moveDesktopWidget(std::vector<std::string> ids, int from, int to);
// The idle and total jiffies of /proc/stat's first line; {0, 0} when unreadable.
std::pair<unsigned long long, unsigned long long> parseCpuTimes(const std::string &stat);

class DesktopWidgets : public Component
{
public:
    static constexpr int kWidth = 300;
    static constexpr int kGap = 14;

    struct Data
    {
        std::optional<WeatherReport> weather;
        int battery = -1; // percent, -1 without a battery
        bool charging = false;
        double cpu = 0, memUsed = 0, memTotal = 0; // 0..1, bytes
        double diskUsed = 0, diskTotal = 0;        // bytes, of the home folder's disk
        std::string photo;                         // path; empty without pictures
        DesktopHifi hifi;
        std::vector<std::string> zones;
        std::vector<std::pair<std::string, bool>> reminders;
        std::vector<std::string> note;
        DesktopMedia media;
    };

    explicit DesktopWidgets(Shell *shell);
    ~DesktopWidgets() override;

    bool isDimmed() const { return m_dimmed; }
    const std::optional<WeatherReport> &weather() const { return m_data.weather; }
    const Data &data() const { return m_data; }
    const std::vector<std::string> &ids() const { return m_ids; }
    const std::vector<base::Rect> &cards() const { return m_cards; }
    double scale() const { return m_scale; }
    // Reorders the cards and saves the order (dragging a card onto another).
    void move(int from, int to);
    // The menu of a card: remove it, change the size, or open Settings.
    void showMenu(int card, double x, double y);
    // Saves a Desktop & Dock setting and applies it at once.
    void save(const std::string &key, const std::string &value);
    void setMediaSource(std::function<DesktopMedia()> source) { m_media = std::move(source); }
    // Seconds since the epoch; for tests.
    void setClockForTesting(std::time_t now);
    std::time_t now() const;

private:
    void update();
    void place();
    void refresh();
    std::string shown(const std::string &id) const;
    void repaintChanged();
    void tick();
    bool shows(const char *id) const;

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    DesktopWidgetsView *m_view = nullptr;
    std::unique_ptr<ui::Menu> m_menu;
    base::Timer m_tick;
    bool m_dimmed = false;
    long long m_revision = -1;
    int m_ticks = 0;
    std::vector<std::string> m_shown;
    double m_scale = 1;
    std::vector<std::string> m_ids;
    // The order just dragged into, until the setting catches up.
    std::vector<std::string> m_dragged;
    // The size just picked from a card's menu, until the setting catches up.
    std::string m_picked;
    std::vector<base::Rect> m_cards;
    std::vector<render::BackdropItem> m_blur;
    Data m_data;
    unsigned long long m_cpuIdle = 0, m_cpuTotal = 0;
    std::function<DesktopMedia()> m_media;
    std::vector<std::string> m_photos;
    std::optional<std::time_t> m_fixedClock;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
