// nexiloop (W07): Snap assist. After a window snaps to one half, the other half offers the other
// windows as live thumbnails (each window drawn offscreen by the compositor, the same pictures as
// Stage Manager's strip, W10); picking one snaps it there. Clicking the backdrop or activating
// another window dismisses it. [WindowManager] SnapAssist=false turns it off.

#ifndef CUTEFISH_SHELL_SNAPLAYOUTS_SNAP_ASSIST_H_
#define CUTEFISH_SHELL_SNAPLAYOUTS_SNAP_ASSIST_H_

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "shell/shell.h"
#include "ui/geometry.h"
#include "ui/image.h"

namespace cutefish::wm {
class Window;
}

namespace cutefish::shell {

class ScreenGrabber;
class ShellWindow;
class SnapAssistView;

class SnapAssist : public Component
{
public:
    struct Card {
        uint64_t window = 0;
        std::string title;
        std::string app;
        ui::Image picture;
    };

    SnapAssist(Shell *shell, std::unique_ptr<ScreenGrabber> grabber);
    ~SnapAssist() override;

    const std::vector<Card> &cards() const { return m_cards; }
    // Snaps the card's window into the free half and closes.
    void pick(size_t card);
    void dismiss();
    bool isShown() const;

    // Card rectangles in a free half of `size` for `count` cards (columns of 2 or 3).
    static std::vector<ui::RectF> layoutCards(const ui::SizeF &size, size_t count);

private:
    void offer(wm::Window *snapped, bool primary);

    Shell *m_shell;
    std::unique_ptr<ScreenGrabber> m_grabber;
    std::unique_ptr<ShellWindow> m_window;
    SnapAssistView *m_view = nullptr;
    std::vector<Card> m_cards;
    uint64_t m_snapped = 0;
    bool m_freeIsPrimary = false;
    bool m_picking = false;
    // Bumped on each offer so late pictures of an earlier one are dropped.
    uint64_t m_generation = 0;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
