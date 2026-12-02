// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_H_
#define CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "shell/shell.h"

namespace cutefish::base::dbus {
class Object;
}

namespace cutefish::shell {

class ShellWindow;
class SpotlightView;

// "Search or Ask": the nexiloop Spotlight capsule. Filters All, Apps, Files,
// Actions, Clipboard and Ask (Ctrl+1..6, Tab cycles), ranked results, Return
// opens the selection; Ask hands the query to the Ask browser / agent.
// Serves org.nexiloop.Spotlight.
class Spotlight : public Component
{
public:
    enum class Filter { All, Apps, Files, Actions, Clipboard, Ask };
    enum class Kind { App, File, Action, Clipboard, Ask };

    struct Result {
        Kind kind;
        std::string title;
        std::string subtitle;
        std::string icon;    // theme icon name or file
        std::string target;  // desktop id, path, action id, clipboard row, query
        int score = 0;
    };

    struct Sources {
        std::function<std::vector<std::string>()> clipboard;
        std::function<void(int row)> copyClipboard;
        std::function<void(const std::vector<std::string> &command)> run;
    };

    static const std::vector<std::string> &filterNames();

    Spotlight(Shell *shell, Sources sources);
    ~Spotlight() override;

    bool registerService();
    void show();
    void hide();
    void toggle();
    bool isShown() const;

    void setQuery(const std::string &query);
    const std::string &query() const { return m_query; }
    void setFilter(Filter filter);
    Filter filter() const { return m_filter; }
    void cycleFilter(int step);
    void moveSelection(int step);
    int selection() const { return m_selection; }
    void activate(int index = -1);
    const std::vector<Result> &results() const { return m_results; }

    // Ranking, exposed for tests: prefix > word prefix > substring > in order.
    static int match(const std::string &query, const std::string &text);

private:
    void search();
    void indexFiles();
    void place();
    void applyGlass();
    void resize();

    Shell *m_shell;
    Sources m_sources;
    std::unique_ptr<ShellWindow> m_window;
    SpotlightView *m_view = nullptr;
    std::string m_query;
    Filter m_filter = Filter::All;
    int m_selection = 0;
    std::vector<Result> m_results;
    std::vector<std::string> m_files;
    bool m_hadKeyboard = false;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
