// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_TOUR_H_
#define CUTEFISH_SHELL_NEXILOOP_TOUR_H_

#include <functional>
#include <string>

#include "base/timer.h"
#include "shell/shell.h"

namespace cutefish::shell {

class ControlCenter;
class Island;
class Launchpad;
class MenuBarWindow;
class SnapLayouts;
class Spotlight;
class StageStrip;

// Walks the shell surfaces when NEXILOOP_TOUR is set, and writes the phase
// name to NEXILOOP_TOUR_FILE (default /tmp/nexiloop-tour-phase) so a VM
// capture can screenshot each one.
class Tour : public Component
{
public:
    struct Targets {
        Island *island = nullptr;
        Spotlight *spotlight = nullptr;
        StageStrip *stage = nullptr;
        SnapLayouts *snap = nullptr;
        Launchpad *launchpad = nullptr;
        ControlCenter *controlCenter = nullptr;
        MenuBarWindow *menuBar = nullptr;
    };

    Tour(Shell *shell, Targets targets);
    ~Tour() override;

    const std::string &phase() const { return m_phase; }

private:
    void step();
    void publish();

    Shell *m_shell;
    Targets m_targets;
    base::Timer m_timer;
    int m_index = 0;
    std::string m_phase;
};

} // namespace cutefish::shell

#endif
