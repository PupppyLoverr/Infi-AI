// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_

#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/island/island_state.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class ShellWindow;

// Compositor-native Notch / Dynamic Island shell component (§6.5).
// Draws idle pill, tri-island live activities, HUDs, Priority-5 agent approvals,
// and lazy expanded views using Cutefish's native GlassParams backdrop blur.
class IslandWindow : public Component
{
public:
    explicit IslandWindow(Shell *shell);
    ~IslandWindow() override;

    bool registerService();
    IslandStateMachine &state() { return m_state; }
    const IslandStateMachine &state() const { return m_state; }

    void presentApproval(const ApprovalRequest &req);
    void resolveApproval(bool approved);
    void toggleTab(IslandTab tab);
    void showHud(const std::string &kind, const std::string &label, double level);
    void showToast(const std::string &message, bool warning = false);

private:
    class RootView;

    void relayout();
    void applyMaterial();

    Shell *m_shell;
    IslandStateMachine m_state;
    std::unique_ptr<ShellWindow> m_window;
    RootView *m_root = nullptr;
    std::unique_ptr<base::dbus::Object> m_service;
    base::Timer m_hudTimer;
    base::Timer m_toastTimer;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_
