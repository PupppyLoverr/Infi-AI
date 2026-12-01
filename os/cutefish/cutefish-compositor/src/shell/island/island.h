// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_H_

#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class MprisManager;
class ShellWindow;
class IslandView;

// nexiloop's notch / Dynamic Island: a black pill at the top centre of the
// screen, with the concave ears of a camera housing. Idle it is a small pill;
// while something plays or an activity is posted it widens to show the
// activity; held under the pointer it opens into the Droppy drawer: live
// media with a scrubber, transport, queue and lyrics, a two-column calendar
// glance, the clipboard history, a Pomodoro dial and the storage cleaner.
// Hardware HUDs (volume, brightness) ring it out of the same body.
// Other programs post activities and HUDs over D-Bus:
//
//   org.nexiloop.Island /Island
//     Post(s id, s title, s detail)   shows or updates an activity
//     Clear(s id)                     removes it
//     Open() / Close()
//     Hud(s kind, d value, s label)   volume | brightness | battery | mute
//     SetTab(s tab)                   media | calendar | clipboard | tools | usage
//
// The window covers only the drawn body for input, so the menu bar keeps its
// clicks everywhere else.
class Island : public Component
{
public:
    // Logical pixels. The pill is a MacBook notch: 176 x 32 with 8 px ears.
    static constexpr double kIdleWidth = 176;
    static constexpr double kIdleHeight = 32;
    static constexpr double kActivityWidth = 300;
    // While something plays, the resting pill becomes the compact media card
    // of the references: art, title, a live equaliser.
    // Droppy's compact player (reference 170834): 171 x 91 with a 20 px
    // corner, 8 px of padding, and a fixed header module every taller music
    // state hangs from, so opening only ever grows the bottom edge.
    static constexpr double kMediaActivityWidth = 171;
    static constexpr double kMediaActivityHeight = 91;
    static constexpr double kCompactRadius = 20;
    // The drawer is an expanded surface: Droppy's panels keep one constant
    // 47 px corner whatever their height (references 171111, 171137, 171238).
    static constexpr double kOpenRadius = 47;
    static constexpr double kPeekWidth = 392;
    static constexpr double kPeekHeight = 116;
    static constexpr double kOpenWidth = 560;
    static constexpr double kOpenHeight = 404;
    // Droppy's HUD (reference 171254's neighbours): 262 x 90, a ring at the
    // leading edge and one reading beside it.
    static constexpr double kHudWidth = 262;
    static constexpr double kHudHeight = 90;
    static constexpr double kTopGap = 8;
    static constexpr std::chrono::milliseconds kHoverDelay {260};
    static constexpr std::chrono::milliseconds kCloseDelay {420};
    static constexpr std::chrono::milliseconds kHudDuration {2200};

    enum class State {
        Idle,
        Activity,
        // Held under the pointer: the three-things-at-once rows.
        Peek,
        Open,
        // A transient hardware HUD: volume, brightness, battery.
        Hud,
    };

    // The drawer's pages, in the order of the tab row.
    enum class Tab {
        Media = 0,
        Calendar,
        Clipboard,
        Tools,
        // The AI usage rings; last, as it only shows when there is data.
        Usage,
        Count,
    };

    struct Activity
    {
        std::string id;
        std::string title;
        std::string detail;
    };

    Island(Shell *shell, base::dbus::Connection *bus);
    ~Island() override;

    bool registerService();

    void open();
    void close();
    void post(const std::string &id, const std::string &title, const std::string &detail);
    void clear(const std::string &id);
    // A transient HUD over the pill. `kind` is volume, brightness, battery or mute.
    void hud(const std::string &kind, double value, const std::string &label);
    void setTab(Tab tab);

    // The Pomodoro dial on the drawer's Tools page.
    void togglePomodoro();
    void resetPomodoro();
    bool pomodoroRunning() const { return m_pomodoroRunning; }
    int pomodoroRemaining() const { return m_pomodoroRemaining; }
    int pomodoroDuration() const { return m_pomodoroDuration; }
    // The AI usage rings' percentages, from ~/.config/nexiloop/usage.conf.
    int usagePercent(bool codex) const;
    // Bytes used and total on /, for the storage cleaner.
    void storage(double &used, double &total) const;
    // Empties the thumbnail and image caches the drawer's cleaner lists.
    void cleanCache();

    State state() const { return m_state; }
    Tab tab() const { return m_tab; }
    const std::vector<Activity> &activities() const { return m_activities; }
    MprisManager *players() const { return m_players.get(); }
    ShellWindow *window() const { return m_window.get(); }
    Shell *shell() const { return m_shell; }

    // The HUD's own state, for the view.
    const std::string &hudKind() const { return m_hudKind; }
    const std::string &hudLabel() const { return m_hudLabel; }
    double hudValue() const { return m_hudValue; }

    // From the view.
    void pointerEntered();
    void pointerLeft();

private:
    friend class IslandView;
    State restingState() const;
    void setState(State state);
    void peek();
    void place();
    void applyMaterial();
    base::Rect bodyRect(double width, double height) const;

    Shell *m_shell;
    base::dbus::Connection *m_bus;
    std::unique_ptr<MprisManager> m_players;
    std::unique_ptr<ShellWindow> m_window;
    IslandView *m_view = nullptr;
    State m_state = State::Idle;
    Tab m_tab = Tab::Media;
    std::vector<Activity> m_activities;
    base::Timer m_hoverTimer;
    base::Timer m_openTimer;
    base::Timer m_closeTimer;
    base::Timer m_hudTimer;
    base::Timer m_tickTimer;
    bool m_pomodoroRunning = false;
    int m_pomodoroRemaining = 25 * 60;
    int m_pomodoroDuration = 25 * 60;
    std::string m_hudKind;
    std::string m_hudLabel;
    double m_hudValue = 0;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
    std::vector<base::Subscription> m_playerSubscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_H_
