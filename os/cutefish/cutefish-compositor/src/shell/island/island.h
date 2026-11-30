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
// screen. Idle it is a small pill; while something plays it widens to show
// the activity; held under the pointer for a moment it opens into a panel
// with the player (art, title, artist, previous / play-pause / next) or the
// newest live activity. Other programs post activities over D-Bus:
//
//   org.nexiloop.Island /Island
//     Post(s id, s title, s detail)   shows or updates an activity
//     Clear(s id)                     removes it
//     Open() / Close()
//
// The window covers only the drawn body for input, so the menu bar keeps its
// clicks everywhere else.
class Island : public Component
{
public:
    // Logical pixels.
    static constexpr double kIdleWidth = 170;
    static constexpr double kIdleHeight = 30;
    static constexpr double kActivityWidth = 290;
    static constexpr double kOpenWidth = 510;
    static constexpr double kOpenHeight = 172;
    static constexpr double kTopGap = 4;
    static constexpr std::chrono::milliseconds kHoverDelay {300};
    static constexpr std::chrono::milliseconds kCloseDelay {450};

    enum class State {
        Idle,
        Activity,
        Open,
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

    State state() const { return m_state; }
    const std::vector<Activity> &activities() const { return m_activities; }
    MprisManager *players() const { return m_players.get(); }
    ShellWindow *window() const { return m_window.get(); }

    // From the view.
    void pointerEntered();
    void pointerLeft();

private:
    friend class IslandView;
    State restingState() const;
    void setState(State state);
    void place();
    void applyMaterial();
    base::Rect bodyRect(double width, double height) const;

    Shell *m_shell;
    base::dbus::Connection *m_bus;
    std::unique_ptr<MprisManager> m_players;
    std::unique_ptr<ShellWindow> m_window;
    IslandView *m_view = nullptr;
    State m_state = State::Idle;
    std::vector<Activity> m_activities;
    base::Timer m_hoverTimer;
    base::Timer m_closeTimer;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
    std::vector<base::Subscription> m_playerSubscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_H_
