// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_STATE_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_STATE_H_

#include <string>
#include <vector>

namespace cutefish::shell {

// Explicit 5-tier priority state machine for the Notch / Dynamic Island:
// Approval (P5) > Expanded/Reply (P4) > HUD (P3) > Compact Live Activity (P2) > Idle Pill (P1).
enum class IslandPriority {
    Idle = 1,
    Compact = 2,
    Hud = 3,
    Expanded = 4,
    Approval = 5,
};

enum class IslandTab {
    None,
    Home,
    Media,
    Shelf,
    Clipboard,
    Calendar,
    Widgets,
    Tools,
    NotchFace,
    Spotlight,
};

struct ApprovalRequest {
    std::string approvalId;
    std::string agentName;
    std::string summary;
    std::string reason;
    std::string tokenFile;
};

struct IslandHud {
    std::string kind;   // "volume" | "brightness" | "airpods"
    std::string label;
    double level = 0.0; // 0.0..1.0
    bool active = false;
};

struct IslandToast {
    std::string message;
    bool warning = false; // semantic amber warning for refusals/errors
    bool active = false;
};

struct LiveActivity {
    std::string id;
    std::string kind;   // "media" | "recording" | "timer" | "download"
    std::string title;
    std::string subtitle;
};

class IslandStateMachine
{
public:
    IslandPriority priority() const;
    IslandTab activeTab() const { return m_activeTab; }
    bool isApprovalActive() const { return m_hasApproval; }
    const ApprovalRequest &approval() const { return m_approval; }
    const IslandHud &hud() const { return m_hud; }
    const IslandToast &toast() const { return m_toast; }
    const std::vector<LiveActivity> &activities() const { return m_activities; }
    bool lazyViewsAllocated() const { return m_lazyAllocated; }

    // Priority 5: always wins and cannot be displaced by HUD, media, hover, or Spotlight.
    void presentApproval(ApprovalRequest req);
    // Writes single-use verdict ("approved" or "denied") to req.tokenFile and clears P5.
    bool resolveApproval(bool approved);

    // Priority 4: blocked while Priority 5 Approval is active.
    bool openTab(IslandTab tab);
    void collapseExpanded();

    // Priority 3: HUD (Volume, Brightness, AirPods). Suppressed while P5 Approval is active.
    bool showHud(const std::string &kind, const std::string &label, double level);
    void clearHud();

    // Priority 2: Tri-island live activities (up to 3 simultaneous compact chips).
    void upsertActivity(const LiveActivity &activity);
    void removeActivity(const std::string &id);

    // Semantic feedback toast (amber warning vs green/accent success).
    void showToast(const std::string &message, bool warning = false);
    void clearToast();

    // Geometry targets (logical px) for the current priority tier.
    int targetWidth() const;
    int targetHeight() const;

private:
    bool m_hasApproval = false;
    ApprovalRequest m_approval;
    IslandTab m_activeTab = IslandTab::None;
    bool m_lazyAllocated = false;
    IslandHud m_hud;
    IslandToast m_toast;
    std::vector<LiveActivity> m_activities;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_STATE_H_
