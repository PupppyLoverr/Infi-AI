// nexiloop: rounded screen corners, off by default: [Appearance] ScreenCorners=true in
// ~/.config/nexiloop/shell.conf (ScreenCornerRadius, 14 px). Four small click-through panels per
// output, above windows, each filling the outside of a quarter circle in black, so a flat panel
// shows the rounded corners of a laptop display. Ported from J's desktop_extras corners.

#ifndef CUTEFISH_SHELL_DESKTOPWIDGETS_SCREEN_CORNERS_H_
#define CUTEFISH_SHELL_DESKTOPWIDGETS_SCREEN_CORNERS_H_

#include <memory>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"
#include "ui/path.h"

namespace cutefish::shell {

class ShellWindow;

class ScreenCorners : public Component
{
public:
    enum class Corner { TopLeft, TopRight, BottomLeft, BottomRight };
    static constexpr int kDefaultRadius = 14;

    explicit ScreenCorners(Shell *shell);
    ~ScreenCorners() override;

    static bool wanted();
    static int radius();
    // The black outside of the quarter circle, in a radius x radius square at that corner.
    static ui::Path mask(Corner corner, double radius);

    int windowCount() const { return int(m_windows.size()); }

private:
    void sync();

    Shell *m_shell;
    base::Timer m_poll;
    std::vector<std::unique_ptr<ShellWindow>> m_windows;
    bool m_on = false;
    int m_radius = 0;
    std::vector<Shell::Output> m_placedOn;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
