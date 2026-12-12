// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "base/signal.h"
#include "ui/window.h"

#include <memory>
#include <string>
#include <vector>

namespace cutefish::ui {
class Animation;
}

class Page;
class LanguagePage;
class TimeZonePage;
struct TimeZone;
class OptionsPage;
class BrowserPage;
class FinishPage;

// The sixteen pages of the nexiloop Setup Assistant (§6.1): hello, language, accessibility, Wi-Fi,
// migrate, terms, account, AI development environments, terminal agents, time zone, analytics,
// Focus, look, browser, finish, done.
class SetupWindow
{
public:
    enum Step {
        Hello, Language, Accessibility, WiFi, Migrate, Terms, Account, AiTools, Agents, Intelligence, Extras, TimeZone,
        Analytics, Focus, Look, Browser, Finish, Done, StepCount
    };

    SetupWindow();
    ~SetupWindow();

    cutefish::ui::Window& window() { return m_window; }
    void showStep(int step);
    int step() const { return m_step; }

private:
    class Root;

    void go(int step);
    void updateButtons();
    void fillFinish();
    void apply();

    cutefish::ui::Window m_window;
    Root* m_root = nullptr;
    std::vector<Page*> m_pages;
    LanguagePage* m_language = nullptr;
    TimeZonePage* m_timeZone = nullptr;
    bool m_timeZoneSet = false;
    const ::TimeZone* chosenZone() const;
    static std::string currentTimeZone();
    OptionsPage *m_accessibility = nullptr, *m_wifi = nullptr, *m_migrate = nullptr, *m_aiTools = nullptr,
                *m_agents = nullptr, *m_intelligence = nullptr, *m_extras = nullptr, *m_analytics = nullptr,
                *m_focus = nullptr, *m_look = nullptr;
    BrowserPage* m_browser = nullptr;
    FinishPage* m_finish = nullptr;
    int m_step = Hello;
    std::unique_ptr<cutefish::ui::Animation> m_transition;
};
