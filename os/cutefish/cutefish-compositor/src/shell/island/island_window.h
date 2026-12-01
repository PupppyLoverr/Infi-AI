// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_WINDOW_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/timer.h"
#include "shell/clipboard/clipboard_store.h"
#include "shell/menubar/mpris.h"
#include "shell/shell.h"
#include "shell/common/applications.h"

namespace cutefish::base::dbus { class Object; }
namespace cutefish::ui { class TextField; }

namespace cutefish::shell {

class ShellWindow;

class IslandWindow : public Component
{
public:
    enum class Tab { Home, Media, Clipboard, Shelf, Tools, Calendar, Widgets, Spotlight };

    explicit IslandWindow(Shell *shell);
    ~IslandWindow() override;

    bool registerService();
    void toggle();
    void openSpotlight();
    void openTab(Tab tab);
    void collapse();
    bool isExpanded() const { return m_expanded; }
    std::function<void()> openControlCenter;

    void showHud(const std::string &label, double level);
    void setActivity(const std::string &kind, const std::string &title, const std::string &subtitle);
    void clearActivity(const std::string &kind);

private:
    class RootView;
    friend class RootView;

    struct Activity { std::string kind, title, subtitle; };
    struct SearchResult { std::string kind, title, detail, action; DesktopEntryPtr application; };

    void relayout();
    void refresh();
    void updateSearch();
    void activateResult(int row);
    std::string pageTitle() const;
    std::string pageBody() const;
    std::vector<SearchResult> searchResults(const std::string &query) const;
    void launchAsk(const std::string &query);

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    RootView *m_root = nullptr;
    ui::TextField *m_searchField = nullptr;
    std::unique_ptr<MprisManager> m_mpris;
    ClipboardStore m_clipboard;
    std::unique_ptr<base::dbus::Object> m_service;
    base::Timer m_refreshTimer;
    base::Timer m_hudTimer;
    bool m_expanded = false;
    Tab m_tab = Tab::Home;
    std::string m_hudLabel;
    double m_hudLevel = 0;
    bool m_hudVisible = false;
    std::vector<Activity> m_activities;
    std::vector<SearchResult> m_results;
    int m_selectedResult = -1;
    std::vector<base::Subscription> m_subscriptions;
    base::Subscription m_clipboardSubscription;
};

} // namespace cutefish::shell

#endif
