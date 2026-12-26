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
#include "ui/geometry.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class ShellWindow;
class IslandView;
class IslandDesks;
class MprisManager;
class MprisPlayer;

namespace island {
class Page;
struct Services;
} // namespace island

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
    // nexiloop notch v2: the players (most recently playing first) for Now Playing.
    std::function<MprisManager *()> players;
    // Answers a notification inline (org.freedesktop.Notifications NotificationReplied).
    std::function<void(uint32_t id, const std::string &text)> replyTo;
    // nexiloop desktops: the wallpaper picture's file (empty for a colour), for the
    // desktop shelf's thumbnails.
    std::function<std::string()> wallpaper;
};

// nexiloop's notch / Dynamic Island (master plan §5-§7): the idle squircle in
// the menu bar (dot or hardware shape), compact and tri-island activities, the
// hover peek, HUDs, the expanded pages under a tab pill, toasts, inline reply
// and agent approvals at top priority. Draws on the shell's raster/GPU path in
// the compositor (the plan's F1 host); serves org.nexiloop.Island.
class Island : public Component
{
public:
    enum class State { Idle, Compact, Peek, Expanded, Hud, Approval, Reply, Desks };

    // Whether the notch shows: [Island] Enabled and, for the current [Dock] Layout,
    // ShowMacos / ShowWindows / ShowUnified (all shown by default).
    static bool wanted();

    struct Activity {
        std::string id;     // "music", "recording", "timer", "agent", "event", "charging", "call"
        std::string label;
        std::string detail;
        uint32_t color = 0xFFFFFF;
        double progress = -1; // 0..1 ring, -1 none
    };

    struct Approval {
        uint32_t id = 0;
        std::string agent;
        std::string action;
        std::string detail;
        int answer = -1; // -1 pending, 0 denied, 1 allowed
    };

    // The pages expand() takes (the older names music/mixer still work).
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
    // Only from a click in the island (not on the bus).
    void answerApproval(bool allow);
    void setRecording(bool recording);
    // nexiloop: hidden while a layout without a top bar shows (Windows, dock-only).
    void setSuppressed(bool suppressed);
    bool isSuppressed() const { return m_suppressed; }
    void setActivity(const Activity &activity);
    void clearActivity(const std::string &id);
    void reply(const std::string &text);
    void toast(const std::string &title, const std::string &detail, const std::string &icon = "check-circle-bold");
    void setLocked(bool locked);

    State state() const { return m_state; }
    std::string stateName() const;
    const std::string &currentView() const { return m_view; }
    const std::vector<Activity> &activities() const { return m_activities; }
    // The activities in priority order (§6.1).
    std::vector<Activity> ranked() const;
    const Approval *pendingApproval() const;
    IslandSources &sources() { return m_sources; }
    island::Services &services() { return *m_services; }
    MprisPlayer *player() const;
    island::Page *page(const std::string &name);
    int createdPages() const { return int(m_pages.size()); }
    double hudLevel() const { return m_hudLevel; }
    // The level the HUD bar shows: it springs from the last shown level to the new one.
    double hudShownLevel() const;
    const std::string &hudKind() const { return m_hudKind; }
    const std::string &hudDetail() const { return m_hudDetail; }
    void setHudDetail(std::string detail) { m_hudDetail = std::move(detail); }
    std::chrono::steady_clock::time_point recordingSince() const { return m_recordingSince; }
    ShellWindow *window() const { return m_window.get(); }
    bool editing() const { return m_editing; }
    void setEditing(bool editing);
    const std::string &replyApp() const { return m_replyApp; }
    const std::string &replySummary() const { return m_replySummary; }
    void startReply(const std::string &app, const std::string &summary, uint32_t notification);
    void refresh();

    // Geometry of the body for the current state (logical px, window coordinates).
    ui::RectF bodyRect() const { return m_body; }
    // Where the island sits on its output and the window placement.
    ui::SizeF targetSize() const;
    bool flush() const;          // flush with the top edge, with ears
    std::string idleShape() const;
    std::string material() const;
    bool lightTone() const;
    double animationValue() const { return m_anim; }
    std::string toastTitle, toastDetail, toastIcon;
    std::chrono::steady_clock::time_point toastAt;
    bool toastVisible() const;
    bool hovering() const { return m_hovering; }
    // The pointer over the body (body-local), far outside when it is not over the island.
    ui::PointF hoverPoint() const { return m_hoverPoint; }
    void hoverChanged(bool inside);
    void grabKeyboard();
    void releaseKeyboard();
    // The tri-island: the activities past the first as circles beside the pill (ref-19).
    struct CompactLayout {
        std::vector<ui::RectF> circles;
    };
    CompactLayout compactLayout() const;
    ui::RectF targetBody() const;

    // nexiloop desktops: the shelf a dragged window drops on (IslandDesks drives it).
    IslandDesks *desks() const { return m_desks.get(); }
    bool canShowDesks() const;
    void showDesks(bool show);
    // The island's window on its output (output coordinates).
    base::Rect windowRect() const { return m_windowRect; }

private:
    void apply();
    void layout();
    void applyGlass();
    void startMorph();
    void frame();
    // Moves the morph to now (from the clock, so a late frame never leaves it half-way).
    bool advance();
    void tick();
    void updateWindow();
    bool needsFrames() const;
    // G2: drops the pages not shown for a minute (all hidden ones when `all`), and with `all` the
    // notch's pictures and laid-out text; then returns freed heap to the system.
    void trim(bool all);
    bool paintLive();

    Shell *m_shell;
    IslandSources m_sources;
    std::unique_ptr<island::Services> m_services;
    std::unique_ptr<ShellWindow> m_window;
    IslandView *m_view_ = nullptr;
    State m_state = State::Idle;
    State m_before = State::Idle;
    State m_beforeDesks = State::Idle;
    std::unique_ptr<IslandDesks> m_desks;
    std::string m_view = "home";
    std::map<std::string, std::unique_ptr<island::Page>> m_pages;
    std::vector<Activity> m_activities;
    std::vector<Approval> m_approvals;
    uint32_t m_nextApproval = 1;
    std::string m_hudKind, m_hudDetail;
    double m_hudLevel = 0;
    double m_hudFrom = 0;
    std::chrono::steady_clock::time_point m_hudAt;
    bool m_recording = false;
    bool m_locked = false;
    bool m_suppressed = false;
    long long m_configRevision = -1;
    bool m_hovering = false;
    ui::PointF m_hoverPoint {-1e6, -1e6};
    bool m_editing = false;
    std::string m_replyApp, m_replySummary;
    uint32_t m_replyNotification = 0;
    std::chrono::steady_clock::time_point m_recordingSince;
    // Morph: from the previous body size to the target, spring-driven.
    ui::RectF m_body, m_from, m_to;
    std::chrono::steady_clock::time_point m_morphAt;
    bool m_opening = true;
    double m_anim = 1;
    base::Timer m_hudTimer;
    base::Timer m_tick;
    base::Timer m_frame;
    base::Timer m_hoverTimer;
    base::Timer m_trimTimer;
    std::map<std::string, std::chrono::steady_clock::time_point> m_pageSeen;
    bool m_hoverWanted = false;
    bool m_keyboard = false;
    bool m_shown = false;
    int m_ticks = 0;
    std::string m_tickSignature;
    int m_settle = 0;
    bool m_windowStale = false; // frames painted after a morph or resize, so the last state lands
    double m_windowHeight = 0;
    std::vector<ui::RectF> m_glassRects;
    base::Rect m_windowRect;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;

    friend class IslandView;
};

} // namespace cutefish::shell

#endif
