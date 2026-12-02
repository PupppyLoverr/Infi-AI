// nexiloop: desktop widgets (calendar, weather), dimmed while a window is open.

#ifndef CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_WIDGETS_H_
#define CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_WIDGETS_H_

#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"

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

class DesktopWidgets : public Component
{
public:
    static constexpr int kWidth = 300;
    static constexpr int kCalendarHeight = 236;
    static constexpr int kWeatherHeight = 128;
    static constexpr int kGap = 14;

    explicit DesktopWidgets(Shell *shell);
    ~DesktopWidgets() override;

    bool isDimmed() const { return m_dimmed; }
    const std::optional<WeatherReport> &weather() const { return m_weather; }
    // Seconds since the epoch; for tests.
    void setClockForTesting(std::time_t now);
    std::time_t now() const;

private:
    void update();
    void place();
    void readWeather();

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    DesktopWidgetsView *m_view = nullptr;
    base::Timer m_tick;
    bool m_dimmed = false;
    std::optional<WeatherReport> m_weather;
    std::optional<std::time_t> m_fixedClock;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
