// nexiloop: rounded screen corners (14 px, click-through), off unless
// shell.conf [Appearance] ScreenCorners=true. Ported from the
// nexiloop-debian-cutefish branch's desktop extras.

#ifndef CUTEFISH_SHELL_DESKTOPWIDGETS_SCREEN_CORNERS_H_
#define CUTEFISH_SHELL_DESKTOPWIDGETS_SCREEN_CORNERS_H_

#include <memory>
#include <vector>

#include "base/signal.h"
#include "shell/shell.h"

namespace cutefish::shell {

class ShellWindow;

class ScreenCorners : public Component
{
public:
    static constexpr double kRadius = 14;
    // Whether shell.conf asks for them; default off.
    static bool enabled();

    explicit ScreenCorners(Shell *shell);
    ~ScreenCorners() override;

private:
    void place();

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
