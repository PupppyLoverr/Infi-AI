// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_WM_STAGE_MANAGER_H_
#define CUTEFISH_WM_STAGE_MANAGER_H_

#include <cstdint>
#include <string>
#include <vector>

#include "base/geometry.h"

namespace cutefish::wm {

struct StageCard {
    uint64_t windowId = 0;
    std::string appId;
    std::string title;
    base::Rect stripRect;
    double tiltDegrees = 8.0; // gentle macOS 27 Stage Manager lean
};

// Manages the active focus stage + left-edge waiting window strip (188x136 cards,
// §6.9). Clicking any waiting card swaps it cleanly onto the active stage.
class StageManager
{
public:
    static constexpr int kCardWidth = 188;
    static constexpr int kCardHeight = 136;
    static constexpr int kStripMargin = 16;
    static constexpr int kCardGap = 14;
    static constexpr int kMaxVisibleCards = 4;

    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }

    void registerWindow(uint64_t id, const std::string &appId, const std::string &title);
    void unregisterWindow(uint64_t id);
    bool activateWindow(uint64_t id);
    uint64_t activeWindowId() const { return m_activeId; }

    // Work area available for the active stage window (reserves strip width when enabled).
    base::Rect activeStageArea(const base::Rect &workArea) const;

    // Computes left-edge waiting thumbnail cards stacked vertically inside `workArea`.
    std::vector<StageCard> stripCards(const base::Rect &workArea) const;

    // Hit-test a pointer click on the strip; swaps the clicked window onto the active stage.
    uint64_t swapAtPoint(const base::Point &pt, const base::Rect &workArea);

private:
    struct Entry {
        uint64_t id = 0;
        std::string appId;
        std::string title;
    };

    bool m_enabled = false;
    uint64_t m_activeId = 0;
    std::vector<Entry> m_entries;
};

} // namespace cutefish::wm

#endif // CUTEFISH_WM_STAGE_MANAGER_H_
