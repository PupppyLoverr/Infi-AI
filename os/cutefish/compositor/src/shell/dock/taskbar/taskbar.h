// nexiloop (W01-W03): the bar layouts that replace the macOS Dock.
//
// [Dock] Layout in ~/.config/nexiloop/shell.conf (Settings > Dock & Desktop > Desktop layout,
// applied live) picks one of three desktop layouts:
//   macos   (default) the floating macOS Dock and the top bar; nothing of this shows.
//   windows a Windows 11 style taskbar: full width, flush with the bottom edge, centred Start,
//           Search, Task View and apps with underline indicators, the tray (network, sound,
//           battery -> Control Centre), clock and date (-> Notification Centre) and Show Desktop
//           at the far right. Windows reserve its height; the top bar and the notch are hidden.
//   unified (also the old value "taskbar") the "Windows 12" layout: floating glass capsules with
//           Start, Task View, Search and the apps in the middle, widgets (weather, stocks, media)
//           on the left and tray + clock on the right; no top bar, everything lives in the bar.
//           Its sections are dynamic: media only while something plays, stocks once a quote came.
// The macOS Dock (DockWindow) is suppressed while either bar shows; both draw from its DockModel.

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

namespace cutefish::ui {
class Menu;
}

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
    // The tray: opens the Control Centre against the given rectangle (window coordinates).
    std::function<void(const ui::RectF &anchor)> controlCentre;
    std::function<void()> showDesktop;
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

    enum class Layout { MacOS, Windows, Unified };
    // [Dock] Layout from shell.conf, normalised ("taskbar" is Unified).
    static Layout layout();
    static const char *layoutName(Layout layout);
    // Writes [Dock] Layout to shell.conf now (Settings calls org.cutefish.Dock.setLayout).
    static bool writeLayout(const std::string &name);
    // Whether shell.conf asks for one of the bars (Layout is not macos).
    static bool wanted();
    Layout currentLayout() const { return m_layout; }
    bool windowsStyle() const { return m_layout == Layout::Windows; }
    bool isActive() const { return m_active; }
    // Reads the layout now (also every 2 s).
    void poll() { tick(); }
    // Runs when the layout switches (Settings writes shell.conf; read every 2 s): the shell hides
    // the macOS Dock while the taskbar shows.
    std::function<void(bool active)> activeChanged;
    // Runs when the layout itself changes (macos <-> windows <-> unified), after activeChanged.
    std::function<void(Layout layout)> layoutChanged;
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
    // Pops a menu up from the bar, above `anchor` (window coordinates).
    void popupMenu(std::unique_ptr<ui::Menu> menu, const ui::RectF &anchor);

private:
    void place();
    void tick();
    void setActive(bool active);
    void fetchStock();

    Shell *m_shell;
    Dock *m_dock;
    TaskbarSources m_sources;
    std::unique_ptr<ShellWindow> m_window;
    std::unique_ptr<ui::Menu> m_menu;
    TaskbarView *m_view = nullptr;
    base::Timer m_tick;
    std::vector<ui::RectF> m_shapes;
    bool m_glassDark = true;
    std::vector<base::Subscription> m_subscriptions;
    long long m_stockFetchedAt = 0;
    bool m_active = false;
    Layout m_layout = Layout::MacOS;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_DOCK_TASKBAR_TASKBAR_H_
