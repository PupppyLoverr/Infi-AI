// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_H_

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/timer.h"
#include "shell/scene/decoration_scene.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class MprisManager;
class ShellWindow;
class IslandView;

// nexiloop's notch / Dynamic Island: black pill at the top centre of the
// screen with concave camera ears, Tri-Island live activities, hardware &
// AirPods HUDs, P4 Inline Reply, P5 Agent Approval gate, lazy-allocated
// Droppy tabs (Dashboard, Media+LRC Lyrics, Shelf+ZIP, Clipboard, Calendar,
// Pomodoro+Storage, PipeWire Mixer, Usage+Face, Spotlight), and the ambient
// DecorationScene wallpaper overlay.
//
//   org.nexiloop.Island /Island
//     Post(s id, s title, s detail)
//     Clear(s id)
//     Open() / Close()
//     Hud(s kind, d value, s label)        volume | brightness | battery | mute | airpods
//     SetTab(s tab)                        media | calendar | clipboard | tools | usage | dashboard | shelf | mixer | spotlight
//     Approve(s id, s agent, s summary, s reason)
//     ApproveWithToken(s id, s agent, s summary, s reason, s tokenFile)
//     ResolveApproval(b allowed)
//     ReplyPrompt(s id, s sender, s message)
//     ApplyScene(s pathOrJson)
//     ClearScene()
class Island : public Component
{
public:
    static constexpr double kIdleWidth = 176;
    static constexpr double kIdleHeight = 32;
    static constexpr double kActivityWidth = 300;
    static constexpr double kTriWidth = 335; // 57 + 12 + 197 + 12 + 57
    static constexpr double kTriHeight = 51;
    static constexpr double kMediaActivityWidth = 171;
    static constexpr double kMediaActivityHeight = 91;
    static constexpr double kCompactRadius = 20;
    static constexpr double kOpenRadius = 47;
    static constexpr double kPeekWidth = 392;
    static constexpr double kPeekHeight = 116;
    static constexpr double kOpenWidth = 600;
    static constexpr double kOpenHeight = 412;
    static constexpr double kSwitcherGap = 8;
    static constexpr double kSwitcherHeight = 36;
    static constexpr double kWindowHeight = kOpenHeight + kSwitcherGap + kSwitcherHeight;
    static constexpr double kHudWidth = 262;
    static constexpr double kHudHeight = 90;
    static constexpr double kApprovalWidth = 468;
    static constexpr double kApprovalHeight = 186;
    static constexpr double kReplyWidth = 432;
    static constexpr double kReplyHeight = 152;
    static constexpr double kTopGap = 8;
    static constexpr std::chrono::milliseconds kHoverDelay {260};
    static constexpr std::chrono::milliseconds kCloseDelay {420};
    static constexpr std::chrono::milliseconds kHudDuration {2200};

    enum class State {
        Idle,
        Activity,
        Peek,
        Open,
        Hud,
        Reply,
        Approval,
    };

    enum class Tab {
        Media = 0,
        Calendar,
        Clipboard,
        Tools,
        Usage,
        Dashboard,
        Shelf,
        Mixer,
        Spotlight,
        Count,
    };

    struct Activity
    {
        std::string id;
        std::string title;
        std::string detail;
    };

    struct ApprovalRequest
    {
        std::string id;
        std::string agent;
        std::string summary;
        std::string reason;
        std::string tokenFile;
    };

    struct ReplyRequest
    {
        std::string id;
        std::string sender;
        std::string message;
    };

    struct ShelfItem
    {
        std::string name;
        std::string path;
        uintmax_t sizeBytes = 0;
        bool selected = false;
    };

    struct AudioStream
    {
        std::string id;
        std::string appName;
        double volume = 1.0; // 0..1
        bool muted = false;
    };

    Island(Shell *shell, base::dbus::Connection *bus);
    ~Island() override;

    bool registerService();

    void open();
    void close();
    void post(const std::string &id, const std::string &title, const std::string &detail);
    void clear(const std::string &id);
    // Transient HUD (`kind`: volume, brightness, battery, mute, airpods).
    void hud(const std::string &kind, double value, const std::string &label);
    void setTab(Tab tab);
    bool setTabByName(const std::string &tab);

    // P5 Agent Approval (highest priority; cannot be displaced until resolved).
    void approve(const std::string &id, const std::string &agent,
                 const std::string &summary, const std::string &reason,
                 const std::string &tokenFile = {});
    bool resolveApproval(bool allowed);
    const ApprovalRequest &pendingApproval() const { return m_approval; }

    // P4 Inline Reply card.
    void replyPrompt(const std::string &id, const std::string &sender, const std::string &message);
    void sendReply(const std::string &text);
    const ReplyRequest &pendingReply() const { return m_reply; }

    // Decorative Skia wallpaper scene (§6.15).
    bool applyScene(const std::string &pathOrJson);
    void clearScene();
    const DecorationScene &scene() const { return m_scene; }

    // Lazy view diagnostics & calendar date helper (public for unit tests).
    bool hasLazyTabViewAllocated(Tab tab) const;
    int lazyAllocatedTabCount() const;
    static int mondayStartColumnForDay(int tmWday, int tmMday);

    // Pomodoro dial on Tools page.
    void togglePomodoro();
    void resetPomodoro();
    bool pomodoroRunning() const { return m_pomodoroRunning; }
    int pomodoroRemaining() const { return m_pomodoroRemaining; }
    int pomodoroDuration() const { return m_pomodoroDuration; }

    int usagePercent(bool codex) const;
    void storage(double &used, double &total) const;
    void cleanCache();

    // Shelf (~/.local/share/nexiloop/shelf/).
    std::vector<ShelfItem> &shelfItems() { return m_shelf; }
    const std::vector<ShelfItem> &shelfItems() const { return m_shelf; }
    void reloadShelf();
    void toggleShelfSelection(size_t index);
    std::string compressSelectedShelfToZip();

    // Dashboard widgets config (~/.config/nexiloop/island.conf).
    const std::vector<std::pair<std::string, bool>> &dashboardWidgets() const { return m_widgets; }
    void toggleWidget(size_t index);

    // PipeWire per-app audio mixer.
    const std::vector<AudioStream> &audioStreams() const { return m_streams; }
    void reloadAudioStreams();
    void setStreamVolume(size_t index, double volume);

    // Feedback toast (green or warning amber).
    const std::string &toastMessage() const { return m_toastText; }
    bool toastWarning() const { return m_toastWarning; }
    void showToast(const std::string &message, bool warning = false);

    State state() const { return m_state; }
    Tab tab() const { return m_tab; }
    const std::vector<Activity> &activities() const { return m_activities; }
    bool isTriIsland() const { return m_state == State::Activity && m_activities.size() >= 3; }
    MprisManager *players() const { return m_players.get(); }
    ShellWindow *window() const { return m_window.get(); }
    ShellWindow *sceneWindow() const { return m_sceneWindow.get(); }
    Shell *shell() const { return m_shell; }

    const std::string &hudKind() const { return m_hudKind; }
    const std::string &hudLabel() const { return m_hudLabel; }
    double hudValue() const { return m_hudValue; }

    base::Signal<const std::string &, bool> approvalResolved;
    base::Signal<const std::string &, const std::string &> replySent;

    void pointerEntered();
    void pointerLeft();

private:
    friend class IslandView;
    class SceneOverlayView;
    State restingState() const;
    void setState(State state);
    void peek();
    void place();
    void applyMaterial();
    void reloadSceneConfig();
    void loadWidgetsConfig();
    void saveWidgetsConfig() const;
    base::Rect bodyRect(double width, double height) const;

    Shell *m_shell;
    base::dbus::Connection *m_bus;
    std::unique_ptr<MprisManager> m_players;
    std::unique_ptr<ShellWindow> m_window;
    IslandView *m_view = nullptr;
    std::unique_ptr<ShellWindow> m_sceneWindow;
    SceneOverlayView *m_sceneView = nullptr;
    DecorationScene m_scene;
    double m_sceneTime = 0.0;
    base::Timer m_sceneTimer;
    base::Timer m_toastTimer;
    std::string m_toastText;
    bool m_toastWarning = false;

    State m_state = State::Idle;
    Tab m_tab = Tab::Media;
    std::vector<Activity> m_activities;
    ApprovalRequest m_approval;
    ReplyRequest m_reply;
    std::vector<ShelfItem> m_shelf;
    std::vector<std::pair<std::string, bool>> m_widgets;
    std::vector<AudioStream> m_streams;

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
