// nexiloop: the Snap Layouts popover under a window's green button.

#ifndef CUTEFISH_SHELL_SNAPLAYOUTS_SNAP_LAYOUTS_POPOVER_H_
#define CUTEFISH_SHELL_SNAPLAYOUTS_SNAP_LAYOUTS_POPOVER_H_

#include <cstdint>
#include <memory>

#include "base/geometry.h"
#include "base/timer.h"
#include "input/seat_observer.h"
#include "shell/shell.h"

namespace cutefish::wm {
class Window;
}

namespace cutefish::shell {

class ShellWindow;
class SnapLayoutsView;

class SnapLayoutsPopover : public Component, public input::SeatObserver
{
public:
    static constexpr int kTileWidth = 84;
    static constexpr int kTileHeight = 54;
    static constexpr int kGap = 10;
    static constexpr int kPadding = 12;

    explicit SnapLayoutsPopover(Shell *shell);
    ~SnapLayoutsPopover() override;

    // Opens under `anchor` (output coordinates) for the window.
    void show(wm::Window *window, const base::Rect &anchor);
    void hide();
    bool isShown() const;
    uint64_t windowId() const { return m_windowId; }

    // Puts the window in zone `zone` of layout `layout` (the order of wm::snapLayouts()).
    bool apply(size_t layout, size_t zone);

    // The pointer entered or left the popover.
    void setHovered(bool hovered);

    // Cutefish toolkit windows draw their own traffic lights: the green one sits in this band of
    // the window's top-left corner (window_controls: 22 px dots, 6 px apart, after a 6-10 px
    // margin). Resting the pointer there opens the popover as the server-side frame's does.
    static base::Rect toolkitZoomZone(const base::Rect &windowBounds);
    static bool drawsOwnTrafficLights(const wm::Window *window);

    void onSurfaceFocused(compositor::Surface *, compositor::Surface *) override {}
    void onCursorPositionChanged() override;

private:
    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    SnapLayoutsView *m_view = nullptr;
    uint64_t m_windowId = 0;
    bool m_hovered = false;
    base::Timer m_dismiss;
    base::Timer m_rest;
    uint64_t m_restWindow = 0;
    base::Rect m_anchor;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_SNAPLAYOUTS_SNAP_LAYOUTS_POPOVER_H_
