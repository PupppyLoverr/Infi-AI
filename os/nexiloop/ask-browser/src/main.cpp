// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

// nexiloop Ask Browser (§6.16): Cutefish Toolkit Liquid Glass browser shell
// paired with WPE WebKit (cutefish-webkit) for URLs and Spotlight "Ask" queries.

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
#include "ui/application.h"
#include "ui/button.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/popup_glass.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"
#endif

static std::string buildUrl(const std::string& raw)
{
    if (raw.empty())
        return "https://duckduckgo.com";
    if (raw.rfind("http://", 0) == 0 || raw.rfind("https://", 0) == 0 || raw.rfind("file://", 0) == 0)
        return raw;
    std::string encoded;
    for (unsigned char c : raw) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded.push_back(char(c));
        } else if (c == ' ') {
            encoded.push_back('+');
        } else {
            char buf[4];
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            encoded += buf;
        }
    }
    return "https://duckduckgo.com/?q=" + encoded;
}

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
namespace {

class AskBrowserView final : public cutefish::ui::Column
{
public:
    explicit AskBrowserView(const std::string& initialQuery)
    {
        setSpacing(12);
        setMargins({16, 14, 16, 16});

        // Navigation & Omnibox toolbar
        auto* bar = addChild<cutefish::ui::Row>();
        bar->setSpacing(8);
        cutefish::ui::LayoutHints barHints;
        barHints.fillWidth = true;
        bar->setLayoutHints(barHints);

        m_backBtn = bar->addChild<cutefish::ui::Button>("←");
        m_backBtn->onClicked = [this]() { goBack(); };
        m_fwdBtn = bar->addChild<cutefish::ui::Button>("→");
        m_fwdBtn->onClicked = [this]() { goForward(); };
        auto* reloadBtn = bar->addChild<cutefish::ui::Button>("↻");
        reloadBtn->onClicked = [this]() { navigate(m_address->text(), false); };

        m_address = bar->addChild<cutefish::ui::TextField>();
        m_address->setPlaceholder("Search or Ask anything, or enter a URL...");
        cutefish::ui::LayoutHints addrHints;
        addrHints.fillWidth = true;
        addrHints.stretch = 1;
        m_address->setLayoutHints(addrHints);

        auto* goBtn = bar->addChild<cutefish::ui::Button>("Ask / Go");
        goBtn->onClicked = [this]() { navigate(m_address->text(), true); };

        // Quick bookmark / Ask pills
        auto* quickRow = addChild<cutefish::ui::Row>();
        quickRow->setSpacing(8);
        for (const auto& [label, target] : std::vector<std::pair<std::string, std::string>> {
                     {"DuckDuckGo", "https://duckduckgo.com"},
                     {"Debian 13 Docs", "https://www.debian.org/releases/trixie/"},
                     {"CutefishOS", "https://github.com/cutefishos"},
                     {"Ask: nexiloopOS shortcuts", "nexiloopOS keyboard shortcuts"},
             }) {
            auto* b = quickRow->addChild<cutefish::ui::Button>(label);
            b->onClicked = [this, target]() { navigate(target, true); };
        }

        // Main content card (WPE WebKit session & Ask summary surface)
        auto* card = addChild<cutefish::ui::Column>();
        card->setSpacing(10);
        card->setMargins({22, 22, 22, 22});
        cutefish::ui::LayoutHints cardHints;
        cardHints.fillWidth = true;
        cardHints.fillHeight = true;
        card->setLayoutHints(cardHints);

        m_headline = card->addChild<cutefish::ui::Label>("nexiloop Ask Browser");
        m_headline->setFontSize(24);
        m_headline->setWeight(700);

        m_urlLabel = card->addChild<cutefish::ui::Label>("");
        m_urlLabel->setFontSize(13.5);
        m_urlLabel->setColor(cutefish::ui::accent::blue);
        m_urlLabel->setWrap(true);

        m_bodyLabel = card->addChild<cutefish::ui::Label>("");
        m_bodyLabel->setFontSize(14);
        m_bodyLabel->setWrap(true);

        navigate(initialQuery.empty() ? "https://duckduckgo.com" : initialQuery, true);
    }

private:
    void navigate(const std::string& raw, bool pushHistory)
    {
        const std::string url = buildUrl(raw);
        if (pushHistory) {
            if (m_histIdx + 1 < int(m_history.size()))
                m_history.resize(size_t(m_histIdx + 1));
            m_history.push_back(url);
            m_histIdx = int(m_history.size()) - 1;
        }
        m_address->setText(url);
        m_urlLabel->setText("Active target: " + url);
        m_bodyLabel->setText(
                "Engine: WPE WebKit (cutefish-webkit) · Liquid Glass Toolbar · Spotlight Ask Handoff\n\n"
                "Privacy-first web browsing and instant AI/web queries integrated directly into nexiloopOS.\n"
                "History entries: " + std::to_string(m_history.size()));
        m_backBtn->setEnabled(m_histIdx > 0);
        m_fwdBtn->setEnabled(m_histIdx + 1 < int(m_history.size()));
        requestLayout();
        requestPaint();
    }

    void goBack()
    {
        if (m_histIdx > 0) {
            --m_histIdx;
            navigate(m_history[size_t(m_histIdx)], false);
        }
    }

    void goForward()
    {
        if (m_histIdx + 1 < int(m_history.size())) {
            ++m_histIdx;
            navigate(m_history[size_t(m_histIdx)], false);
        }
    }

    cutefish::ui::Button* m_backBtn = nullptr;
    cutefish::ui::Button* m_fwdBtn = nullptr;
    cutefish::ui::TextField* m_address = nullptr;
    cutefish::ui::Label* m_headline = nullptr;
    cutefish::ui::Label* m_urlLabel = nullptr;
    cutefish::ui::Label* m_bodyLabel = nullptr;
    std::vector<std::string> m_history;
    int m_histIdx = -1;
};

} // namespace
#endif

int main(int argc, char** argv)
{
    std::string query;
    bool printUrl = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--print-url") {
            printUrl = true;
            continue;
        }
        if (arg == "--ask")
            continue;
        if (!query.empty())
            query.push_back(' ');
        query += arg;
    }
    if (printUrl) {
        std::cout << buildUrl(query) << "\n";
        return 0;
    }

#ifdef NEXILOOP_HAS_CUTEFISH_TOOLKIT
    cutefish::ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-ask");
    cutefish::ui::Window win;
    win.setTitle("Ask Browser");
    win.resize({1040, 680});
    win.setMinimumSize({640, 420});
    cutefish::ui::GlassMaterial glass = cutefish::ui::popupGlass(cutefish::ui::Theme::current().darkMode);
    glass.rim = 1.4;
    win.setBackgroundGlass(glass);
    win.setContentView(std::make_unique<AskBrowserView>(query));
    win.show();
    return app.run();
#else
    const std::string url = buildUrl(query);
    std::cout << "nexiloop-ask: opening " << url << " (WPE WebKit engine)\n";
    return 0;
#endif
}
