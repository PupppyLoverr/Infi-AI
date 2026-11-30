// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/island/island_state.h"
#include "shell/scene/decoration_scene.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class ShellWindow;

// Compositor-native Notch / Dynamic Island shell component (§6.5) + live
// declarative Skia DecorationScene overlay (§6.15) controlled via org.nexiloop.Island.
class IslandWindow : public Component
{
public:
    explicit IslandWindow(Shell *shell);
    ~IslandWindow() override;

    bool registerService();
    IslandStateMachine &state() { return m_state; }
    const IslandStateMachine &state() const { return m_state; }
    const DecorationScene &scene() const { return m_scene; }

    void presentApproval(const ApprovalRequest &req);
    void resolveApproval(bool approved);
    void toggleTab(IslandTab tab);
    void openTabByName(const std::string &name);
    void setActivity(const std::string &kind, const std::string &title, const std::string &subtitle);
    void clearActivity(const std::string &kind);
    void showHud(const std::string &kind, const std::string &label, double level);
    void showToast(const std::string &message, bool warning = false);
    bool applySceneFile(const std::string &path);
    void clearScene();
    void reloadLook();

    std::function<void()> onToggleControlCenter;
    std::function<void()> onClosePanels;

private:
    class RootView;
    class SceneOverlayView;

    void relayout();
    void relayoutScene();
    void applyMaterial();
    void syncLabels();

    Shell *m_shell;
    IslandStateMachine m_state;
    DecorationScene m_scene;
    double m_sceneTime = 0.0;
    std::unique_ptr<ShellWindow> m_window;
    RootView *m_root = nullptr;
    std::unique_ptr<ShellWindow> m_sceneWindow;
    SceneOverlayView *m_sceneView = nullptr;
    std::unique_ptr<base::dbus::Object> m_service;
    base::Timer m_hudTimer;
    base::Timer m_toastTimer;
    base::Timer m_sceneTimer;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_
