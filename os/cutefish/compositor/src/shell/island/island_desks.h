// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// nexiloop's desktops in the notch: drag a window by its title bar up into the
// notch and it opens into a shelf of the desktops (each a little map of its
// windows over the wallpaper) and a "+" for a new one; let go over one and the
// window moves there, back at the place it was dragged from. A desktop switch
// shows which desktop you are on as a notch HUD.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_DESKS_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_DESKS_H_

#include <chrono>
#include <string>
#include <vector>

#include "ui/geometry.h"
#include "wm/desks/desks_controller.h"
#include "wm/window_drop_target.h"

namespace cutefish::shell {

class Island;
class Shell;

class IslandDesks : public wm::WindowDropTarget, public wm::DesksObserver
{
public:
    struct Mini {
        ui::RectF rect; // in 0..1 of the desktop
        std::string icon; // a file, empty for none
        bool active = false;
    };
    struct Chip {
        std::string name;
        bool active = false;
        std::vector<Mini> windows;
    };

    // How near the notch a dragged title bar opens the shelf (logical px around the
    // notch, and down from the top of the screen).
    static constexpr double kReachX = 200;
    static constexpr double kReachY = 56;
    // Once open it stays while the pointer is this near the shelf.
    static constexpr double kKeepMargin = 28;

    static constexpr double kPad = 16;
    static constexpr double kCaption = 18;
    static constexpr double kGap = 12;
    static constexpr double kLabel = 20;

    IslandDesks(Island *island, Shell *shell);
    IslandDesks(const IslandDesks &) = delete;
    IslandDesks &operator=(const IslandDesks &) = delete;
    ~IslandDesks() override;

    bool isOpen() const { return m_open; }
    const std::vector<Chip> &chips() const { return m_chips; }
    bool canAdd() const { return m_canAdd; }
    // -1 for none, chips().size() for the "+".
    int hovered() const { return m_hovered; }
    std::chrono::steady_clock::time_point hoveredAt() const { return m_hoveredAt; }
    std::chrono::steady_clock::time_point openedAt() const { return m_openedAt; }
    const std::string &wallpaper() const { return m_wallpaper; }
    const std::string &draggedTitle() const { return m_draggedTitle; }

    // The shelf's body size, and a chip's rect in the body (index chips().size() is
    // the "+").
    ui::SizeF size() const;
    ui::RectF chipRect(int index, const ui::RectF &body) const;

    // The desktop HUD's text and dots.
    int activeIndex() const;
    std::string activeName() const;
    int count() const;

    // WindowDropTarget.
    bool windowDragMoved(wm::Window *window, const base::PointF &location) override;
    bool windowDropped(wm::Window *window, const base::PointF &location) override;
    void windowDragEnded() override;

    // DesksObserver.
    void onDeskAdded(const wm::Desk *desk) override;
    void onDeskRemoved(const wm::Desk *desk) override;
    void onDeskActivationChanged(const wm::Desk *activated, const wm::Desk *deactivated) override;
    void onDeskNameChanged(const wm::Desk *desk) override;
    void onWindowDeskChanged(wm::Window *window) override;

    static std::string deskName(const wm::DesksController *desks, int index);

private:
    wm::DesksController *desks() const;
    void open(wm::Window *window);
    void close();
    void rebuild();
    // The body on screen (output coordinates), as the shelf will rest.
    ui::RectF screenBody() const;
    int hit(const base::PointF &location) const;
    std::string iconFor(const wm::Window *window) const;

    Island *m_island;
    Shell *m_shell;
    bool m_open = false;
    bool m_canAdd = false;
    wm::Window *m_dragged = nullptr;
    std::string m_draggedTitle;
    std::vector<Chip> m_chips;
    int m_hovered = -1;
    std::chrono::steady_clock::time_point m_hoveredAt;
    std::chrono::steady_clock::time_point m_openedAt;
    std::chrono::steady_clock::time_point m_createdAt;
    std::string m_wallpaper;
};

} // namespace cutefish::shell

#endif
