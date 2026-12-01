// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_WIDGETS_DESKTOP_WIDGETS_H_
#define CUTEFISH_SHELL_WIDGETS_DESKTOP_WIDGETS_H_

#include <memory>
#include "base/timer.h"
#include "base/dbus.h"
#include "base/signal.h"
#include "shell/shell.h"

namespace cutefish::shell {
class ShellWindow;

// Real desktop widgets owned by the compositor shell. The first edition is
// deliberately small: one glass board with live clock, memory, storage and
// battery widgets. They render on the desktop rather than as client windows,
// so they keep working with overview, desks and screen capture policy.
class DesktopWidgets : public Component
{
public:
    explicit DesktopWidgets(Shell *shell);
    ~DesktopWidgets() override;
    bool registerService();
    void setVisible(bool visible);
    bool visible() const { return m_visible; }

private:
    class Board;
    void relayout();
    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    Board *m_board = nullptr;
    std::unique_ptr<base::dbus::Object> m_service;
    base::Timer m_timer;
    bool m_visible = true;
    base::Subscription m_outputs;
};

} // namespace cutefish::shell
#endif
