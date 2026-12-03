// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_DESKTOP_EXTRAS_H_
#define CUTEFISH_SHELL_NEXILOOP_DESKTOP_EXTRAS_H_

#include <memory>
#include <string>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/timer.h"
#include "shell/shell.h"
#include "wm/stage_manager.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class ControlCenter;
class MenuBarWindow;
class PowerActions;
class ShellWindow;

// Hosts the nexiloopOS desktop & WM surfaces on Cutefish's compositor shell:
//   - Desktop Widgets (Calendar & Weather cards, dim automatically when windows open)
//   - 14 px rounded screen corners
//   - Stage Manager left thumbnail strip (toggled via look.conf or D-Bus)
//   - Standalone Spotlight glass search capsule (6 category filter chips + Ask handoff)
//   - Green-button Snap Flyout (Left/Right, 2/3, 3 Columns, Quarters -> layouts::apply)
//   - org.nexiloop.Shell /Shell D-Bus API for deterministic probe & agent control
class DesktopExtras : public Component
{
public:
    enum class SpotlightChip {
        All = 0,
        Apps,
        Files,
        Actions,
        Math,
        AskAI,
        Count,
    };

    DesktopExtras(Shell *shell, base::dbus::Connection *bus,
                  MenuBarWindow *menuBar, ControlCenter *controlCenter, PowerActions *power);
    ~DesktopExtras() override;

    bool registerService();

    void openSpotlight(const std::string &initialQuery = {});
    void closeSpotlight();
    void toggleSpotlight();

    void setStageManagerEnabled(bool enabled);
    bool stageManagerEnabled() const { return m_stage.enabled(); }

    void openSnapFlyout();
    void closeSnapFlyout();
    bool snapActive(const std::string &layoutName);

    void setWidgetsVisible(bool visible);
    bool widgetsVisible() const { return m_widgetsVisible; }
    bool widgetsDimmed() const { return m_widgetsDimmed; }

    void setLockLayout(const std::string &layoutName);
    void lockScreen();

private:
    class CornersView;
    class WidgetsView;
    class StageView;
    class SpotlightView;
    class SnapFlyoutView;

    void refreshStage();
    void refreshWidgetsDim();
    void placeAll();
    void loadConfig();
    void saveStageConfig(bool enabled) const;

    Shell *m_shell;
    base::dbus::Connection *m_bus;
    MenuBarWindow *m_menuBar;
    ControlCenter *m_controlCenter;
    PowerActions *m_power;

    wm::StageManager m_stage;
    bool m_widgetsVisible = true;
    bool m_widgetsDimmed = false;

    std::unique_ptr<ShellWindow> m_cornersWindow;
    std::unique_ptr<ShellWindow> m_widgetsWindow;
    WidgetsView *m_widgetsView = nullptr;
    std::unique_ptr<ShellWindow> m_stageWindow;
    StageView *m_stageView = nullptr;
    std::unique_ptr<ShellWindow> m_spotlightWindow;
    SpotlightView *m_spotlightView = nullptr;
    std::unique_ptr<ShellWindow> m_snapWindow;
    SnapFlyoutView *m_snapView = nullptr;

    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_NEXILOOP_DESKTOP_EXTRAS_H_
