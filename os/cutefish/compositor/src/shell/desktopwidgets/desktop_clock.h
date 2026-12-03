// nexiloop (W09): the optional desktop big clock (ref-26), off by default: [Desktop] BigClock=true.
// A panel windows cover, centred near the top of the work area, that takes no input.

#ifndef CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_CLOCK_H_
#define CUTEFISH_SHELL_DESKTOPWIDGETS_DESKTOP_CLOCK_H_

#include <memory>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"
#include "ui/view.h"

namespace cutefish::shell {

class ShellWindow;

class DesktopClock : public Component
{
public:
    static constexpr int kWidth = 720;
    static constexpr int kHeight = 200;

    explicit DesktopClock(Shell *shell);
    ~DesktopClock() override;

    static bool wanted();
    bool isShown() const { return m_shown; }

private:
    void place();
    void tick();

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    ui::View *m_view = nullptr;
    base::Timer m_tick;
    bool m_shown = false;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
