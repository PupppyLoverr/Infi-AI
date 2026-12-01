// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_STAGEMANAGER_STAGE_MANAGER_H_
#define CUTEFISH_SHELL_STAGEMANAGER_STAGE_MANAGER_H_

#include <memory>
#include <vector>
#include "base/dbus.h"
#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"

namespace cutefish::wm { class Window; }
namespace cutefish::shell {
class ShellWindow;

// nexiloop Stage Manager: one application window stays on the desk while the
// rest wait in a compositor-owned strip. Unlike minimizing, waiting clients
// continue committing frames; only their scene presentation is hidden, so the
// strip can be upgraded to live thumbnails without freezing or reloading them.
class StageManager : public Component
{
public:
    explicit StageManager(Shell *shell);
    ~StageManager() override;
    bool registerService();
    void setEnabled(bool enabled);
    bool enabled() const { return m_enabled; }
    void refresh();
    void scheduleRefresh();

private:
    class Strip;
    void relayout();
    std::vector<wm::Window *> candidates() const;
    void applyWindowStates();
    void activate(int row);

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    Strip *m_strip = nullptr;
    std::unique_ptr<base::dbus::Object> m_service;
    base::Timer m_timer;
    base::Timer m_refreshTimer;
    bool m_enabled = true;
    std::vector<wm::Window *> m_waiting;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell
#endif
