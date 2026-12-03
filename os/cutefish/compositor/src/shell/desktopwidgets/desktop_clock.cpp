// nexiloop (W09): the desktop big clock. See desktop_clock.h.

#include "shell/desktopwidgets/desktop_clock.h"

#include <ctime>

#include "core/main_loop.h"
#include "shell/island/island_kit.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_window.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace {

class DesktopClockView : public ui::View
{
public:
    bool on = false;

    void paint(ui::Painter &p) override
    {
        namespace isl = island;
        if (!on)
            return;
        const std::time_t now = std::time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        char t[16], d[48];
        const bool h12 = nexiloop::Config::instance().value("Desktop/BigClockFormat", "24") == "12";
        strftime(t, sizeof t, h12 ? "%l:%M" : "%H:%M", &tm);
        strftime(d, sizeof d, "%A, %e %B", &tm);
        std::string time = t;
        while (!time.empty() && time.front() == ' ')
            time.erase(time.begin());
        // White over a soft shade in both appearances, as on the lock screen: the wallpaper, not the
        // appearance, decides what is under it, and the shade keeps it readable on a bright one.
        const ui::Color ink = ui::Color::rgb(0xFFFFFF);
        const ui::Color shade = ui::Color::rgb(0x000000).withAlpha(0.30);
        const ui::RectF timeBox {0, 0, geometry().width, 150};
        const ui::RectF dateBox {0, 150, geometry().width, 34};
        isl::text(p, time, timeBox.adjusted(0, 2, 0, 2), 128, 250, shade, isl::Align::Center, true);
        isl::text(p, time, timeBox, 128, 250, ink, isl::Align::Center, true);
        isl::text(p, d, dateBox.adjusted(0, 1, 0, 1), 22, 500, shade, isl::Align::Center);
        isl::text(p, d, dateBox, 22, 500, ink.withAlpha(0.85), isl::Align::Center);
    }
};

} // namespace

DesktopClock::DesktopClock(Shell *shell)
    : m_shell(shell)
    , m_tick(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setPanelBehavior(wm::PanelBehavior::WindowsCanCover);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<DesktopClockView>();
    m_view = view.get();
    m_window->setContentView(std::move(view));
    // Clicks reach the desktop under it.
    m_window->setInputRegion(base::Region());
    wm::WindowManager *manager = shell->windowManager();
    m_subscriptions.push_back(manager->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(manager->exclusiveZonesChanged.connect([this] { place(); }));
    // The minute and the setting: every 5 s is enough for both.
    m_tick.setInterval(std::chrono::seconds(5));
    m_tick.onTimeout = [this] { tick(); };
    m_tick.start();
    // Mapped once, at startup, before any app window: windows map above it and cover it, like the
    // desktop widgets. Turning the setting off draws nothing (and takes no input) instead of unmapping.
    place();
    m_window->show();
    tick();
}

DesktopClock::~DesktopClock() = default;

bool DesktopClock::wanted()
{
    return nexiloop::Config::instance().flag("Desktop/BigClock", false);
}

void DesktopClock::place()
{
    const auto &outputs = m_shell->outputs();
    if (outputs.empty())
        return;
    const base::Rect area = m_shell->workArea(outputs.front());
    m_window->setOutput(outputs.front().name);
    m_window->setGeometry(base::Rect(area.x() + (area.width() - kWidth) / 2, area.y() + 72, kWidth, kHeight));
}

void DesktopClock::tick()
{
    const bool want = wanted();
    if (want != m_shown) {
        m_shown = want;
        static_cast<DesktopClockView *>(m_view)->on = want;
        place();
        m_view->requestPaint();
        return;
    }
    if (m_shown)
        m_view->requestPaint();
}

} // namespace cutefish::shell
