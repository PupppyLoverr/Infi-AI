// nexiloop (W01-W03): the "Taskbar" Dock layout, a Windows 12 concept style floating bar.
//
// [Dock] Layout=taskbar (shell.conf, written by Settings > Desktop & Dock) picks it; the macOS
// Dock (DockWindow) is then suppressed and this draws instead, from the same DockModel: Start
// (Launchpad), Task View (Mission Control), Search (Spotlight), a divider, the pinned and running
// apps with indicators; a widget strip on the left (weather, stock, media) and the tray and clock
// capsules on the right. With Layout=macos (the default) nothing of this is created.

#ifndef CUTEFISH_SHELL_DOCK_TASKBAR_TASKBAR_H_
#define CUTEFISH_SHELL_DOCK_TASKBAR_TASKBAR_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/island/island_data.h"
#include "shell/shell.h"
#include "ui/geometry.h"

namespace cutefish::shell {

class Dock;
class MprisPlayer;
class ShellWindow;
class TaskbarView;

struct TaskbarSources {
    std::function<MprisPlayer *()> player;
    std::function<island::Weather()> weather;
    // Notifications in the centre's history (the clock capsule's badge).
    std::function<int()> notifications;
    // 0-1, or < 0 when unknown.
    std::function<double()> volume;
    std::function<void()> launchpad;
    std::function<void()> overview;
    std::function<void()> spotlight;
    std::function<void()> notificationCentre;
};

// One quote of the stock tile, from Stooq's CSV (no key): the change from the day's open.
struct StockQuote {
    bool present = false;
    std::string symbol;
    double open = 0, close = 0;
};
StockQuote parseStooq(const std::string &csv);

class Taskbar : public Component
{
public:
    Taskbar(Shell *shell, Dock *dock, TaskbarSources sources);
    ~Taskbar() override;

    // Whether shell.conf asks for the taskbar ([Dock] Layout=taskbar).
    static bool wanted();
    bool isActive() const { return m_active; }
    // Reads the layout now (also every 2 s).
    void poll() { tick(); }
    // Runs when the layout switches (Settings writes shell.conf; read every 2 s): the shell hides
    // the macOS Dock while the taskbar shows.
    std::function<void(bool active)> activeChanged;
    // Runs on every poll while the taskbar shows (the shell keeps the macOS Dock out of the way).
    std::function<void()> whileActive;

    ShellWindow *window() const { return m_window.get(); }
    Dock &dock() { return *m_dock; }
    const TaskbarSources &sources() const { return m_sources; }
    StockQuote stock() const;
    std::vector<std::string> widgets() const;
    bool showsTray() const;
    bool showsClock() const;
    bool leftAligned() const;
    // The bar's rectangles in window coordinates (for input and the glass).
    void setShapes(std::vector<ui::RectF> rects, double radius);

private:
    void place();
    void tick();
    void setActive(bool active);
    void fetchStock();

    Shell *m_shell;
    Dock *m_dock;
    TaskbarSources m_sources;
    std::unique_ptr<ShellWindow> m_window;
    TaskbarView *m_view = nullptr;
    base::Timer m_tick;
    std::vector<ui::RectF> m_shapes;
    bool m_glassDark = true;
    std::vector<base::Subscription> m_subscriptions;
    long long m_stockFetchedAt = 0;
    bool m_active = false;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_DOCK_TASKBAR_TASKBAR_H_
