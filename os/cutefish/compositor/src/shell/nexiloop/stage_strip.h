// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_STAGE_STRIP_H_
#define CUTEFISH_SHELL_NEXILOOP_STAGE_STRIP_H_

#include "shell/shell.h"

namespace cutefish::ui {
class View;
}

namespace cutefish::shell {

class ShellWindow;

// Stage Manager strip: tilted cards for ordinary windows. Clicking one
// activates it and raises it, which is the swap.
class StageStrip : public Component
{
public:
    explicit StageStrip(Shell *shell);
    ~StageStrip() override;

    ShellWindow *window() const { return m_window.get(); }
    void rebuild();

private:
    class Card;

    void place();

    Shell *m_shell;
    bool m_updating = false;
    std::unique_ptr<ShellWindow> m_window;
    ui::View *m_root = nullptr;
    std::vector<base::Subscription> m_notes;
};

} // namespace cutefish::shell

#endif
