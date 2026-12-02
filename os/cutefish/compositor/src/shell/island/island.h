// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_H_

#include <chrono>
#include <functional>
#include <map>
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

class ShellWindow;
class IslandView;
class IslandPage;

// The data the island shows, each a callback so the island needs no module.
struct IslandSources {
    struct Track {
        bool present = false;
        bool playing = false;
        std::string title, artist, player;
    };
    std::function<Track()> track;
    std::function<void(const std::string &command)> media; // "prev", "playpause", "next"
    std::function<std::vector<std::string>()> clipboard;    // newest first
    std::function<void(int row)> copyClipboard;
    std::function<double()> volume;                         // 0..1, negative for none
    std::function<void(double)> setVolume;
    std::function<double()> microphone;
    std::function<void(const std::vector<std::string> &command)> run;
};

// nexiloop's notch / Dynamic Island: a pill at the top centre over the menu
// bar. Idle pill; compact with up to three live activities; hover peek; the
// expanded drawer with its views; HUDs; agent approvals at top priority.
// Every drawer view is created on first show. Serves org.nexiloop.Island.
class Island : public Component
{
public:
    enum class State { Idle, Compact, Peek, Expanded, Hud, Approval };

    struct Activity {
        std::string id;     // "music", "recording", "timer", "agent"
        std::string label;
        std::string detail;
        uint32_t color = 0xFFFFFF;
    };

    struct Approval {
        uint32_t id = 0;
        std::string agent;
        std::string action;
        std::string detail;
        int answer = -1; // -1 pending, 0 denied, 1 allowed
    };

    static const std::vector<std::string> &viewNames();

    Island(Shell *shell, IslandSources sources);
    ~Island() override;

    bool registerService();

    void idle();
    void compact();
    void peek(bool hovering);
    void expand(const std::string &view);
    void collapse();
    void hud(const std::string &kind, double level);
    uint32_t requestApproval(const std::string &agent, const std::string &action, const std::string &detail);
    int approvalAnswer(uint32_t id) const;
    void answerApproval(bool allow);
    void setRecording(bool recording);
    void setActivity(const Activity &activity);
    void clearActivity(const std::string &id);
    void reply(const std::string &text);

    State state() const { return m_state; }
    std::string stateName() const;
    const std::string &currentView() const { return m_view; }
    const std::vector<Activity> &activities() const { return m_activities; }
    const Approval *pendingApproval() const;
    IslandSources &sources() { return m_sources; }
    // Created on first use; null for an unknown name.
    IslandPage *page(const std::string &name);
    int createdPages() const { return int(m_pages.size()); }
    double hudLevel() const { return m_hudLevel; }
    const std::string &hudKind() const { return m_hudKind; }
    std::chrono::steady_clock::time_point recordingSince() const { return m_recordingSince; }
    ShellWindow *window() const { return m_window.get(); }
    void refresh();

private:
    void apply();
    base::Rect geometry() const;
    void applyGlass();

    Shell *m_shell;
    IslandSources m_sources;
    std::unique_ptr<ShellWindow> m_window;
    IslandView *m_view_ = nullptr;
    State m_state = State::Idle;
    State m_before = State::Idle;
    std::string m_view = "music";
    std::map<std::string, std::unique_ptr<IslandPage>> m_pages;
    std::vector<Activity> m_activities;
    std::vector<Approval> m_approvals;
    uint32_t m_nextApproval = 1;
    std::string m_hudKind;
    double m_hudLevel = 0;
    bool m_recording = false;
    std::chrono::steady_clock::time_point m_recordingSince;
    base::Timer m_hudTimer;
    base::Timer m_tick;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
