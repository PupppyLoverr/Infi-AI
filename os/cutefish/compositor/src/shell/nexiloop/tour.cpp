// Copyright 2026 nexiloop
// BSD-3-Clause

#include "shell/nexiloop/tour.h"

#include "core/main_loop.h"
#include "shell/controlcenter/control_center.h"
#include "shell/launchpad/launchpad.h"
#include "shell/menubar/menu_bar_panels.h"
#include "shell/menubar/menu_bar_window.h"
#include "shell/nexiloop/island.h"
#include "shell/nexiloop/snap_layouts.h"
#include "shell/nexiloop/spotlight.h"
#include "shell/nexiloop/stage_strip.h"
#include "wm/activation.h"
#include "wm/window_manager.h"

#include <cstdlib>
#include <fstream>
#include <vector>

namespace cutefish::shell {

Tour::Tour(Shell *shell, Targets targets)
    : m_shell(shell)
    , m_targets(targets)
    , m_timer(core::mainLoop())
{
    m_timer.setInterval(std::chrono::seconds(4));
    m_timer.onTimeout = [this] { step(); };
    step();
    m_timer.start();
}

Tour::~Tour()
{
    m_timer.stop();
}

void Tour::publish()
{
    const char *path = std::getenv("NEXILOOP_TOUR_FILE");
    if (!path || !*path)
        path = "/tmp/nexiloop-tour-phase";
    std::ofstream out(path);
    out << m_phase << '\n';
}

void Tour::step()
{
    if (m_targets.launchpad)
        m_targets.launchpad->hide();
    if (m_targets.controlCenter)
        m_targets.controlCenter->closePanels();
    if (m_targets.spotlight)
        m_targets.spotlight->hide();
    if (m_targets.snap)
        m_targets.snap->hide();
    if (m_targets.island)
        m_targets.island->setMode(Island::Mode::Idle);

    const std::vector<std::string> phases = {
            "desktop", "launchpad", "control-center", "notifications", "spotlight",
            "island-compact", "island-music", "island-clipboard", "island-shelf",
            "island-calendar", "island-face", "island-widgets", "island-pomodoro",
            "island-storage", "island-mixer", "island-approval", "stage", "snap",
    };
    const char *only = std::getenv("NEXILOOP_TOUR_ONLY");
    if (only && *only) {
        m_phase = only;
    } else {
        if (m_index >= int(phases.size()))
            m_index = 0;
        m_phase = phases[size_t(m_index++)];
    }

    if (m_phase == "launchpad" && m_targets.launchpad)
        m_targets.launchpad->show();
    else if (m_phase == "control-center" && m_targets.controlCenter && m_targets.menuBar)
        m_targets.controlCenter->openPanel(MenuBarPanels::Panel::ControlCenter, m_targets.menuBar->window(),
                                           base::Rect(0, 0, 40, 30));
    else if (m_phase == "notifications" && m_targets.controlCenter && m_targets.menuBar)
        m_targets.controlCenter->openPanel(MenuBarPanels::Panel::NotificationCenter, m_targets.menuBar->window(),
                                           base::Rect(0, 0, 40, 30));
    else if (m_phase == "spotlight" && m_targets.spotlight)
        m_targets.spotlight->show();
    else if (m_phase == "island-compact" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Compact);
    else if (m_phase == "island-music" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Music);
    else if (m_phase == "island-clipboard" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Clipboard);
    else if (m_phase == "island-shelf" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Shelf);
    else if (m_phase == "island-calendar" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Calendar);
    else if (m_phase == "island-face" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Face);
    else if (m_phase == "island-widgets" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Widgets);
    else if (m_phase == "island-pomodoro" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Pomodoro);
    else if (m_phase == "island-storage" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Storage);
    else if (m_phase == "island-mixer" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Mixer);
    else if (m_phase == "island-approval" && m_targets.island)
        m_targets.island->setMode(Island::Mode::Approval);
    else if (m_phase == "snap" && m_targets.snap) {
        wm::Window *target = nullptr;
        if (wm::WindowManager *manager = m_shell->windowManager()) {
            if (manager->activation())
                target = manager->activation()->activeWindow();
        }
        m_targets.snap->present(target);
    }
    publish();
    if (only && *only)
        m_timer.stop();
}

} // namespace cutefish::shell
