// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/island/island_desks.h"

#include <algorithm>
#include <cmath>

#include "base/desktop_entry.h"
#include "shell/common/applications.h"
#include "shell/island/island.h"
#include "shell/shell.h"
#include "ui/icon.h"
#include "wm/desks/desk.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_state.h"

namespace cutefish::shell {

namespace {

constexpr double kChipWidth = 132;
constexpr double kAddWidth = 76;
constexpr double kMaxBodyWidth = 760;

} // namespace

IslandDesks::IslandDesks(Island *island, Shell *shell)
    : m_island(island)
    , m_shell(shell)
    , m_createdAt(std::chrono::steady_clock::now())
{
    if (wm::DesksController *d = desks()) {
        d->addObserver(this);
        shell->windowManager()->setWindowDropTarget(this);
    }
}

IslandDesks::~IslandDesks()
{
    if (wm::DesksController *d = desks()) {
        d->removeObserver(this);
        if (m_shell->windowManager()->windowDropTarget() == this)
            m_shell->windowManager()->setWindowDropTarget(nullptr);
    }
}

wm::DesksController *IslandDesks::desks() const
{
    wm::WindowManager *manager = m_shell ? m_shell->windowManager() : nullptr;
    return manager ? manager->desks() : nullptr;
}

std::string IslandDesks::deskName(const wm::DesksController *desks, int index)
{
    const wm::Desk *desk = desks ? desks->deskAt(index) : nullptr;
    if (desk && !desk->name().empty())
        return desk->name();
    return "Desktop " + std::to_string(index + 1);
}

int IslandDesks::activeIndex() const
{
    wm::DesksController *d = desks();
    return d ? d->deskIndex(d->targetActiveDesk()) : 0;
}

std::string IslandDesks::activeName() const
{
    return deskName(desks(), activeIndex());
}

int IslandDesks::count() const
{
    wm::DesksController *d = desks();
    return d ? int(d->desks().size()) : 1;
}

ui::SizeF IslandDesks::size() const
{
    const int n = int(m_chips.size());
    const double chips = n * kChipWidth + (m_canAdd ? kAddWidth + kGap : 0) + std::max(0, n - 1) * kGap;
    const double scale = std::min(1.0, (kMaxBodyWidth - 2 * kPad) / std::max(1.0, chips));
    const double chipHeight = std::round(kChipWidth * scale * 9 / 16);
    return {std::round(std::max(300.0, chips * scale + 2 * kPad)),
            kPad + kCaption + 8 + chipHeight + 6 + kLabel + kPad - 6};
}

ui::RectF IslandDesks::chipRect(int index, const ui::RectF &body) const
{
    const int n = int(m_chips.size());
    const double chips = n * kChipWidth + (m_canAdd ? kAddWidth + kGap : 0) + std::max(0, n - 1) * kGap;
    const double scale = std::min(1.0, (kMaxBodyWidth - 2 * kPad) / std::max(1.0, chips));
    const double w = std::round(kChipWidth * scale), gap = std::round(kGap * scale);
    const double h = std::round(kChipWidth * scale * 9 / 16);
    const double total = n * w + std::max(0, n - 1) * gap + (m_canAdd ? gap + std::round(kAddWidth * scale) : 0);
    const double x0 = body.x + std::round((body.width - total) / 2);
    const double y = body.y + kPad + kCaption + 8;
    if (index < n)
        return {x0 + index * (w + gap), y, w, h};
    return {x0 + n * (w + gap), y, std::round(kAddWidth * scale), h};
}

std::string IslandDesks::iconFor(const wm::Window *window) const
{
    const std::string &id = window->applicationId();
    if (id.empty())
        return {};
    DesktopEntryPtr entry = m_shell->applications().resolveWindow(id, id, {}, {});
    const std::string name = entry && !entry->icon.empty() ? entry->icon : id;
    if (!name.empty() && name.front() == '/')
        return name;
    return ui::themeIconPath(name, 32, 2);
}

void IslandDesks::rebuild()
{
    wm::DesksController *d = desks();
    m_chips.clear();
    if (!d)
        return;
    m_canAdd = d->canCreateDesks();
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? output->bounds : base::Rect(0, 0, 1920, 1080);
    wm::Window *activeWindow = m_shell->windowManager()->activation()->activeWindow();
    for (int i = 0; i < int(d->desks().size()); ++i) {
        const wm::Desk *desk = d->deskAt(i);
        Chip chip;
        chip.name = deskName(d, i);
        chip.active = desk == d->activeDesk();
        // Bottom to top, as they stack.
        for (wm::Window *w : m_shell->windowManager()->windows()) {
            if (w->isShellWindow() || w->isPopup() || d->deskOf(w) != desk || w->state()->isMinimized()
                || w->isHidden())
                continue;
            const base::Rect b = w->bounds();
            if (b.isEmpty())
                continue;
            // The dragged one is shown where it was, as it lands there.
            Mini mini;
            mini.rect = {(b.x() - area.x()) / double(area.width()), (b.y() - area.y()) / double(area.height()),
                         b.width() / double(area.width()), b.height() / double(area.height())};
            mini.icon = iconFor(w);
            mini.active = w == activeWindow || w == m_dragged;
            chip.windows.push_back(std::move(mini));
        }
        m_chips.push_back(std::move(chip));
    }
}

ui::RectF IslandDesks::screenBody() const
{
    const base::Rect win = m_island->windowRect();
    const ui::RectF body = m_island->targetBody();
    return {win.x() + body.x, win.y() + body.y, body.width, body.height};
}

int IslandDesks::hit(const base::PointF &location) const
{
    const ui::RectF body = screenBody();
    const int n = int(m_chips.size());
    for (int i = 0; i <= n; ++i) {
        if (i == n && !m_canAdd)
            break;
        // Generous targets: the chip, its label and half the gap on each side.
        const ui::RectF r = chipRect(i, body).adjusted(-kGap / 2, -8, kGap / 2, kLabel + 4);
        if (r.contains({location.x(), location.y()}))
            return i;
    }
    return -1;
}

bool IslandDesks::windowDragMoved(wm::Window *window, const base::PointF &location)
{
    if (!m_island->canShowDesks())
        return false;
    if (!m_open) {
        const Shell::Output *output = m_shell->output({});
        const base::Rect area = output ? output->bounds : base::Rect(0, 0, 1920, 1080);
        const double cx = area.x() + area.width() / 2.0;
        if (std::abs(location.x() - cx) > kReachX || location.y() - area.y() > kReachY)
            return false;
        open(window);
        // nexiloop: opening the shelf does not claim the drag; only a chip does.
        return hit(location) >= 0;
    }
    const ui::RectF body = screenBody();
    const ui::RectF keep {body.x - kKeepMargin, body.y - 200, body.width + 2 * kKeepMargin,
                          body.height + 200 + kKeepMargin};
    if (!keep.contains({location.x(), location.y()})) {
        close();
        return false;
    }
    const int over = hit(location);
    // nexiloop: only a chip claims the drag. Over the shelf's empty area the snap
    // targets (top edge = maximize) keep working.
    if (over < 0) {
        if (m_hovered != -1) {
            m_hovered = -1;
            m_island->refresh();
        }
        return false;
    }
    if (over != m_hovered) {
        m_hovered = over;
        m_hoveredAt = std::chrono::steady_clock::now();
        m_island->refresh();
    }
    return true;
}

bool IslandDesks::windowDropped(wm::Window *window, const base::PointF &location)
{
    if (!m_open)
        return false;
    const int over = hit(location);
    const int n = int(m_chips.size());
    wm::DesksController *d = desks();
    if (!d || over < 0 || (over < n && m_chips[over].active))
        return false; // Over the shelf but no other desktop: settle the drag normally (snap/maximize).
    wm::WindowManager *manager = m_shell->windowManager();
    const bool add = over == n;
    const int index = over;
    const std::string title = window->title();
    // After the drag is over, never from inside it.
    manager->runLater(std::chrono::milliseconds(0), [this, manager, window, add, index, title] {
        wm::DesksController *d = desks();
        if (!d || !manager->hasWindow(window))
            return;
        wm::Desk *target = nullptr;
        if (add) {
            if (!d->canCreateDesks() || d->areDesksBeingModified())
                return;
            target = d->newDesk(wm::DesksCreationRemovalSource::Button);
        } else {
            target = d->deskAt(index);
        }
        if (!target || target == d->activeDesk() || d->areDesksBeingModified())
            return;
        if (!d->moveWindowFromActiveDeskTo(window, target))
            return;
        m_island->toast("Moved to " + deskName(d, d->deskIndex(target)), title, "widget-4-bold");
    });
    return true;
}

void IslandDesks::windowDragEnded()
{
    close();
}

void IslandDesks::open(wm::Window *window)
{
    m_dragged = window;
    m_draggedTitle = window ? window->title() : std::string();
    m_wallpaper = m_island->sources().wallpaper ? m_island->sources().wallpaper() : std::string();
    rebuild();
    m_hovered = -1;
    m_open = true;
    m_openedAt = std::chrono::steady_clock::now();
    m_island->showDesks(true);
}

void IslandDesks::close()
{
    if (!m_open)
        return;
    m_open = false;
    m_dragged = nullptr;
    m_hovered = -1;
    m_island->showDesks(false);
}

void IslandDesks::onDeskAdded(const wm::Desk *)
{
    if (m_open) {
        rebuild();
        m_island->showDesks(true);
    }
}

void IslandDesks::onDeskRemoved(const wm::Desk *)
{
    if (m_open) {
        rebuild();
        m_island->showDesks(true);
    }
}

void IslandDesks::onDeskNameChanged(const wm::Desk *)
{
    if (m_open)
        rebuild();
}

void IslandDesks::onWindowDeskChanged(wm::Window *)
{
    if (m_open) {
        rebuild();
        m_island->refresh();
    }
}

void IslandDesks::onDeskActivationChanged(const wm::Desk *activated, const wm::Desk *)
{
    // Not for the desk the session restores at start.
    if (!activated || std::chrono::steady_clock::now() - m_createdAt < std::chrono::seconds(4))
        return;
    wm::DesksController *d = desks();
    if (!d || m_open)
        return;
    const int n = int(d->desks().size());
    const int index = d->deskIndex(activated);
    m_island->hud("desk", n > 1 ? index / double(n - 1) : 0);
}

} // namespace cutefish::shell
