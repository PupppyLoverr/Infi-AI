// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "pages.h"

#include <iostream>
#include <string>

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
#include "ui/application.h"
#include "ui/button.h"
#include "ui/label.h"
#include "ui/nexiloop_material.h"
#include "ui/window.h"
#endif

int main(int argc, char** argv)
{
    // Non-interactive verification / headless CI mode (--list-pages | --apply-plan <path>).
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--list-pages") {
            for (const auto& p : nexiloop::setup::allPages())
                std::cout << p.index << "\t" << p.id << "\t" << p.title << "\n";
            return 0;
        }
        if (arg == "--list-ai-tools") {
            for (const auto& t : nexiloop::setup::aiToolCatalogue())
                std::cout << t.id << "\t" << t.category << "\t" << t.name << "\n";
            return 0;
        }
        if (arg == "--apply-plan" && i + 1 < argc) {
            nexiloop::setup::SetupPlan plan;
            return nexiloop::setup::submitSetupPlan(plan, argv[i + 1]) ? 0 : 1;
        }
    }

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
    cutefish::ui::Application app(argc, argv);
    cutefish::ui::Window win;
    win.setTitle("nexiloopOS Setup Assistant");
    win.resize({760, 540});
    win.setBackgroundGlass(cutefish::ui::nexiloopGlassMaterial(
            cutefish::ui::SurfaceRole::Windows, true));
    win.show();
    return app.exec();
#else
    std::cout << "nexiloopOS Setup Assistant (" << nexiloop::setup::allPages().size()
              << " pages). Pass --list-pages or --apply-plan <file>.\n";
    return 0;
#endif
}
