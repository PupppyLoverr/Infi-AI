// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island_state.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace cutefish::shell {

IslandPriority IslandStateMachine::priority() const
{
    if (m_hasApproval)
        return IslandPriority::Approval;
    if (m_activeTab != IslandTab::None)
        return IslandPriority::Expanded;
    if (m_hud.active)
        return IslandPriority::Hud;
    if (!m_activities.empty())
        return IslandPriority::Compact;
    return IslandPriority::Idle;
}

void IslandStateMachine::presentApproval(ApprovalRequest req)
{
    m_approval = std::move(req);
    m_hasApproval = true;
}

bool IslandStateMachine::resolveApproval(bool approved)
{
    if (!m_hasApproval)
        return false;
    if (!m_approval.tokenFile.empty()) {
        std::ifstream ifs(m_approval.tokenFile);
        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        ifs.close();
        const std::string verdict = approved ? "\"approved\"" : "\"denied\"";
        const std::string needle = "\"pending\"";
        if (const size_t pos = body.find(needle); pos != std::string::npos) {
            body.replace(pos, needle.size(), verdict);
        } else if (body.empty()) {
            body = "{\"approvalId\":\"" + m_approval.approvalId + "\",\"verdict\":" + verdict
                   + ",\"used\":false}\n";
        }
        std::ofstream ofs(m_approval.tokenFile, std::ios::trunc);
        ofs << body;
    }
    const std::string summary = m_approval.summary;
    m_hasApproval = false;
    m_approval = {};
    showToast(approved ? ("Approved · " + summary) : ("Denied · " + summary), !approved);
    return true;
}

bool IslandStateMachine::openTab(IslandTab tab)
{
    if (m_hasApproval)
        return false; // P5 approval cannot be displaced by expanded drawer or Spotlight.
    m_activeTab = tab;
    if (tab != IslandTab::None)
        m_lazyAllocated = true;
    return true;
}

void IslandStateMachine::collapseExpanded()
{
    m_activeTab = IslandTab::None;
}

bool IslandStateMachine::showHud(const std::string &kind, const std::string &label, double level)
{
    m_hud.kind = kind;
    m_hud.label = label;
    m_hud.level = std::clamp(level, 0.0, 1.0);
    m_hud.active = true;
    // Recorded internally, but never displaces P5 approval or P4 expanded drawer visually.
    return !m_hasApproval && m_activeTab == IslandTab::None;
}

void IslandStateMachine::clearHud()
{
    m_hud.active = false;
}

void IslandStateMachine::upsertActivity(const LiveActivity &activity)
{
    for (LiveActivity &existing : m_activities) {
        if (existing.id == activity.id) {
            existing = activity;
            return;
        }
    }
    if (m_activities.size() >= 3)
        m_activities.erase(m_activities.begin());
    m_activities.push_back(activity);
}

void IslandStateMachine::removeActivity(const std::string &id)
{
    m_activities.erase(
            std::remove_if(m_activities.begin(), m_activities.end(),
                           [&id](const LiveActivity &a) { return a.id == id; }),
            m_activities.end());
}

void IslandStateMachine::showToast(const std::string &message, bool warning)
{
    m_toast = {message, warning, true};
}

void IslandStateMachine::clearToast()
{
    m_toast.active = false;
}

int IslandStateMachine::targetWidth() const
{
    switch (priority()) {
    case IslandPriority::Idle:
        return 144;
    case IslandPriority::Compact:
        return m_activities.size() >= 2 ? 320 : 236;
    case IslandPriority::Hud:
        return 300;
    case IslandPriority::Expanded:
        return m_activeTab == IslandTab::Spotlight ? 560 : 540;
    case IslandPriority::Approval:
        return 420;
    }
    return 144;
}

int IslandStateMachine::targetHeight() const
{
    switch (priority()) {
    case IslandPriority::Idle:
    case IslandPriority::Compact:
        return 30;
    case IslandPriority::Hud:
        return 52;
    case IslandPriority::Expanded:
        return m_activeTab == IslandTab::Spotlight ? 340 : 232;
    case IslandPriority::Approval:
        return 132;
    }
    return 30;
}

} // namespace cutefish::shell
