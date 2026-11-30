// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "wm/stage_manager.h"

#include <algorithm>

namespace cutefish::wm {

void StageManager::registerWindow(uint64_t id, const std::string &appId, const std::string &title)
{
    for (Entry &e : m_entries) {
        if (e.id == id) {
            e.appId = appId;
            e.title = title;
            return;
        }
    }
    m_entries.push_back({id, appId, title});
    if (m_activeId == 0)
        m_activeId = id;
}

void StageManager::unregisterWindow(uint64_t id)
{
    m_entries.erase(
            std::remove_if(m_entries.begin(), m_entries.end(),
                           [id](const Entry &e) { return e.id == id; }),
            m_entries.end());
    if (m_activeId == id)
        m_activeId = m_entries.empty() ? 0 : m_entries.front().id;
}

bool StageManager::activateWindow(uint64_t id)
{
    const auto it = std::find_if(m_entries.begin(), m_entries.end(),
                                 [id](const Entry &e) { return e.id == id; });
    if (it == m_entries.end())
        return false;
    m_activeId = id;
    return true;
}

base::Rect StageManager::activeStageArea(const base::Rect &workArea) const
{
    if (!m_enabled || workArea.width() < kCardWidth + 320)
        return workArea;
    const int reserve = kStripMargin * 2 + kCardWidth;
    return base::Rect(workArea.x() + reserve, workArea.y(),
                      std::max(1, workArea.width() - reserve), workArea.height());
}

std::vector<StageCard> StageManager::stripCards(const base::Rect &workArea) const
{
    std::vector<StageCard> out;
    if (!m_enabled || workArea.isEmpty())
        return out;

    std::vector<Entry> waiting;
    for (const Entry &e : m_entries) {
        if (e.id != m_activeId)
            waiting.push_back(e);
    }
    if (waiting.empty())
        return out;

    const int count = std::min<int>(int(waiting.size()), kMaxVisibleCards);
    const int totalH = count * kCardHeight + (count - 1) * kCardGap;
    const int startY = workArea.y() + std::max(kStripMargin, (workArea.height() - totalH) / 2);
    const int x = workArea.x() + kStripMargin;

    for (int i = 0; i < count; ++i) {
        StageCard card;
        card.windowId = waiting[size_t(i)].id;
        card.appId = waiting[size_t(i)].appId;
        card.title = waiting[size_t(i)].title;
        card.stripRect = base::Rect(x, startY + i * (kCardHeight + kCardGap), kCardWidth, kCardHeight);
        card.tiltDegrees = 8.0;
        out.push_back(std::move(card));
    }
    return out;
}

uint64_t StageManager::swapAtPoint(const base::Point &pt, const base::Rect &workArea)
{
    for (const StageCard &card : stripCards(workArea)) {
        if (card.stripRect.contains(pt)) {
            m_activeId = card.windowId;
            return card.windowId;
        }
    }
    return 0;
}

} // namespace cutefish::wm
