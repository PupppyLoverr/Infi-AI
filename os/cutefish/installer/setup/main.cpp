// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "setup_window.h"

#include "base/command_line.h"
#include "base/i18n.h"
#include "ui/application.h"

#include <cstdlib>
#include <filesystem>
#include <string>

using namespace cutefish;

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("nexiloopOS Setup Assistant: the first run after installing.");
    parser.addHelpOption();
    parser.addOption({"autostart", "Started with the session: only until setup is done, never on the live system."});
    const std::string pageRange = std::to_string(SetupWindow::Hello) + "-" +
        std::to_string(SetupWindow::StepCount - 1);
    parser.addOption({"page", "Open on this page (" + pageRange + "), for screenshots and tests.", "n"});
    parser.process(argc, argv);
    const char* home = getenv("HOME");
    if (parser.isSet("autostart")
        && (std::filesystem::exists("/run/live/medium")
            || (home && std::filesystem::exists(std::string(home) + "/.config/nexiloop/setup-done"))))
        return 0;

    ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-setup-assistant");
    i18n::setDomain("cutefish-installer");

    SetupWindow window;
    if (parser.isSet("page"))
        window.showStep(std::atoi(parser.value("page").c_str()));
    window.window().show();
    return app.run();
}
