// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "pages.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
#include "ui/application.h"
#include "ui/button.h"
#include "ui/check_box.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/popup_glass.h"
#include "ui/theme.h"
#include "ui/window.h"
#endif

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
namespace {

std::string defaultPlanPath()
{
    if (const char* home = std::getenv("HOME"); home && *home)
        return std::string(home) + "/.config/nexiloop/setup-plan.json";
    return "/tmp/nexiloop-setup-plan.json";
}

class SetupWindowView final : public cutefish::ui::Column
{
public:
    SetupWindowView(cutefish::ui::Application& app, int initialPage)
        : m_app(app)
        , m_pageIndex(std::clamp(initialPage, 0, int(nexiloop::setup::allPages().size()) - 1))
    {
        setSpacing(14);
        setMargins({28, 24, 28, 24});

        m_stepLabel = addChild<cutefish::ui::Label>("");
        m_stepLabel->setFontSize(12);
        m_stepLabel->setWeight(600);
        m_stepLabel->setColor(cutefish::ui::accent::blue);

        m_titleLabel = addChild<cutefish::ui::Label>("");
        m_titleLabel->setFontSize(26);
        m_titleLabel->setWeight(700);

        m_subtitleLabel = addChild<cutefish::ui::Label>("");
        m_subtitleLabel->setFontSize(14);
        m_subtitleLabel->setWrap(true);

        m_body = addChild<cutefish::ui::Column>();
        m_body->setSpacing(10);
        cutefish::ui::LayoutHints bodyHints;
        bodyHints.fillWidth = true;
        bodyHints.fillHeight = true;
        m_body->setLayoutHints(bodyHints);

        // Build reusable interactive rows for key pages (AI tools, Look/Material, Browser).
        m_infoLabel = m_body->addChild<cutefish::ui::Label>("");
        m_infoLabel->setFontSize(13.5);
        m_infoLabel->setWrap(true);

        for (const auto& tool : nexiloop::setup::aiToolCatalogue()) {
            auto* cb = m_body->addChild<cutefish::ui::CheckBox>(
                    std::string(tool.name) + "  (" + tool.category + " — official source)");
            const bool initiallySelected = std::string(tool.id) == "opencode";
            cb->setChecked(initiallySelected);
            std::string toolId = tool.id;
            cb->onToggled = [this, toolId](bool checked) {
                auto& v = m_plan.selectedAiTools;
                v.erase(std::remove(v.begin(), v.end(), toolId), v.end());
                if (checked)
                    v.push_back(toolId);
            };
            m_toolBoxes.push_back({tool.category, cb});
        }

        // Material selector row (Page 13: Look)
        m_materialRow = m_body->addChild<cutefish::ui::Row>();
        m_materialRow->setSpacing(10);
        for (const char* mode : {"Normal", "Acrylic", "Glass"}) {
            auto* b = m_materialRow->addChild<cutefish::ui::Button>(mode);
            std::string m = mode;
            std::transform(m.begin(), m.end(), m.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            b->onClicked = [this, m]() {
                m_plan.materialMode = m;
                m_infoLabel->setText("Selected material: " + m + " · Inter typography · Liquid Glass 1.4 px rim");
            };
        }

        // Browser selector row (Page 14: Default Browser)
        m_browserRow = m_body->addChild<cutefish::ui::Row>();
        m_browserRow->setSpacing(10);
        auto* askBtn = m_browserRow->addChild<cutefish::ui::Button>("Ask Browser (WPE WebKit — Recommended)");
        askBtn->onClicked = [this]() {
            m_plan.defaultBrowser = "nexiloop-ask";
            m_infoLabel->setText("Default browser set to Ask Browser (WPE WebKit).");
        };
        auto* ffBtn = m_browserRow->addChild<cutefish::ui::Button>("Firefox");
        ffBtn->onClicked = [this]() {
            m_plan.defaultBrowser = "firefox";
            m_infoLabel->setText("Default browser set to Firefox.");
        };

        // Footer navigation bar
        auto* footer = addChild<cutefish::ui::Row>();
        footer->setSpacing(10);
        cutefish::ui::LayoutHints fh;
        fh.fillWidth = true;
        footer->setLayoutHints(fh);

        m_backBtn = footer->addChild<cutefish::ui::Button>("Back");
        m_backBtn->onClicked = [this]() {
            if (m_pageIndex > 0) {
                --m_pageIndex;
                renderPage();
            }
        };

        footer->addStretch(1);

        m_skipBtn = footer->addChild<cutefish::ui::Button>("Skip");
        m_skipBtn->onClicked = [this]() {
            if (m_pageIndex + 1 < int(nexiloop::setup::allPages().size())) {
                ++m_pageIndex;
                renderPage();
            }
        };

        m_nextBtn = footer->addChild<cutefish::ui::Button>("Continue");
        m_nextBtn->onClicked = [this]() {
            const int total = int(nexiloop::setup::allPages().size());
            if (m_pageIndex + 1 < total) {
                ++m_pageIndex;
                renderPage();
            } else {
                nexiloop::setup::submitSetupPlan(m_plan, defaultPlanPath());
                m_app.quit(0);
            }
        };

        renderPage();
    }

private:
    void renderPage()
    {
        const auto& pages = nexiloop::setup::allPages();
        const auto& p = pages[size_t(m_pageIndex)];
        m_stepLabel->setText("STEP " + std::to_string(p.index) + " OF " + std::to_string(pages.size())
                             + "  ·  nexiloopOS 1.0 (Debian 13 + Cutefish)");
        m_titleLabel->setText(p.title);
        m_subtitleLabel->setText(p.subtitle);

        const std::string id = p.id;
        const bool showAde = (id == "ade");
        const bool showCli = (id == "cli");
        for (auto& tb : m_toolBoxes) {
            tb.second->setVisible((showAde && tb.first == "ade") || (showCli && tb.first == "cli"));
        }
        m_materialRow->setVisible(id == "look");
        m_browserRow->setVisible(id == "browser");

        if (id == "hello") {
            m_infoLabel->setText("hello, welcome to nexiloopOS.\n\n"
                                 "Debian 13 Trixie · Cutefish Skia Compositor · Liquid Glass · "
                                 "Cupertino Settings · nexiloop Terminal (zgx + Luau) · "
                                 "Mac Apps (Darling / Reef-ready) · Windows Apps (Wine + DXVK / Proton).");
        } else if (id == "ade") {
            m_infoLabel->setText("Select AI development environments to install directly from their official sources:");
        } else if (id == "cli") {
            m_infoLabel->setText("Select terminal AI agents pre-wired to cutefish-computer-use MCP:");
        } else if (id == "look") {
            m_infoLabel->setText("Choose your desktop glass material (Normal, Acrylic, or Liquid Glass — 1.4 px rim):");
        } else if (id == "browser") {
            m_infoLabel->setText("Choose your default web browser:");
        } else if (id == "finish" || id == "done") {
            m_infoLabel->setText("Ready to write nexiloop.setup.v1 plan:\n"
                                 "• Language: " + m_plan.language + "\n"
                                 "• Material: " + m_plan.materialMode + " (Dark Mode, Inter)\n"
                                 "• Default Terminal: " + m_plan.defaultTerminal + " (+ Terminal (Basic))\n"
                                 "• Default Browser: " + m_plan.defaultBrowser + "\n"
                                 "• Selected AI Tools: " + std::to_string(m_plan.selectedAiTools.size()));
        } else {
            m_infoLabel->setText("Configured for Debian 13 + Cutefish live/installed session. Click Continue to proceed.");
        }

        m_backBtn->setEnabled(m_pageIndex > 0);
        m_skipBtn->setVisible(m_pageIndex + 1 < int(pages.size()));
        m_nextBtn->setText(m_pageIndex + 1 == int(pages.size()) ? "Finish Setup" : "Continue");
        requestLayout();
        requestPaint();
    }

    cutefish::ui::Application& m_app;
    int m_pageIndex = 0;
    nexiloop::setup::SetupPlan m_plan;
    cutefish::ui::Label* m_stepLabel = nullptr;
    cutefish::ui::Label* m_titleLabel = nullptr;
    cutefish::ui::Label* m_subtitleLabel = nullptr;
    cutefish::ui::Column* m_body = nullptr;
    cutefish::ui::Label* m_infoLabel = nullptr;
    cutefish::ui::Row* m_materialRow = nullptr;
    cutefish::ui::Row* m_browserRow = nullptr;
    cutefish::ui::Button* m_backBtn = nullptr;
    cutefish::ui::Button* m_skipBtn = nullptr;
    cutefish::ui::Button* m_nextBtn = nullptr;
    std::vector<std::pair<std::string, cutefish::ui::CheckBox*>> m_toolBoxes;
};

} // namespace
#endif

int main(int argc, char** argv)
{
    int startPage = 0;
    bool autostart = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--autostart") {
            autostart = true;
            continue;
        }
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
        if (arg == "--page" && i + 1 < argc) {
            startPage = std::max(0, std::atoi(argv[++i]) - 1);
        }
    }

    if (autostart) {
        std::error_code ec;
        const bool firstBoot = std::filesystem::exists("/etc/nexiloop-first-boot", ec);
        const char* home = std::getenv("HOME");
        const std::string donePath = (home && *home)
                ? (std::string(home) + "/.config/nexiloop/setup-done")
                : "/tmp/nexiloop-setup-done";
        if (!firstBoot || std::filesystem::exists(donePath, ec))
            return 0;
    }

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
    cutefish::ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-setup");
    cutefish::ui::Window win;
    win.setTitle("nexiloopOS Setup Assistant");
    win.resize({780, 560});
    win.setMinimumSize({680, 480});
    cutefish::ui::GlassMaterial glass = cutefish::ui::popupGlass(cutefish::ui::Theme::current().darkMode);
    glass.rim = 1.4;
    win.setBackgroundGlass(glass);
    win.setContentView(std::make_unique<SetupWindowView>(app, startPage));
    win.show();
    return app.run();
#else
    std::cout << "nexiloopOS Setup Assistant (" << nexiloop::setup::allPages().size()
              << " pages). Pass --list-pages or --apply-plan <file>.\n";
    return 0;
#endif
}
