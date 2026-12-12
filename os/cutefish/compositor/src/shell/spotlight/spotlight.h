// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_H_
#define CUTEFISH_SHELL_SPOTLIGHT_SPOTLIGHT_H_

#include <chrono>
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

namespace spotlight {
class FileIndex;
}
class ShellWindow;
class SpotlightView;

// nexiloop Spotlight: one resident glass panel (Super+Space) that finds apps, files, Settings
// panes, actions, clipboard entries, sums and unit conversions. It lives in the compositor
// process: the window and its views are built once at start and show()/hide() only flip
// visibility, so opening is a repaint, never a launch.
//
// Layout: a field slab and four "keys" (Apps, Files, Actions, Clipboard) on one row; below them
// a results card with sections on the left and a preview on the right. Serves org.nexiloop.Spotlight.
class Spotlight : public Component
{
public:
    enum class Filter { All, Apps, Files, Actions, Clipboard, Ask };
    enum class Kind { Calc, App, Setting, File, Action, Clipboard, Ask, Web };

    struct Result {
        Kind kind;
        std::string title;
        std::string subtitle;
        std::string icon;    // theme icon name, or a K22 glyph name when `glyph`
        std::string target;  // desktop id, path, action id, settings page, clipboard row, query
        int score = 0;
        bool glyph = false;
        bool directory = false;
    };

    struct Sources {
        std::function<std::vector<std::string>()> clipboard;
        std::function<void(int row)> copyClipboard;
        std::function<void(const std::string &text)> copyText;
        std::function<void(const std::vector<std::string> &command)> run;
        // `cutefish-settings -m <page>`
        std::function<void(const std::string &page)> openSettings;
        // Actions only the shell can do ("overview", "clipboard"); false when it cannot.
        std::function<bool(const std::string &id)> special;
    };

    struct Preview;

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
    // Ctrl+1..4 on a key: pressing the active one again returns to All.
    void toggleFilter(Filter filter);
    void cycleFilter(int step);
    void moveSelection(int step);
    // Tab: the first result of the next (or previous) section.
    void moveSection(int step);
    void activate(int index = -1);
    // Ctrl+Enter: show the file in Files (or open the folder that holds it).
    void reveal(int index = -1);
    int selection() const { return m_selection; }
    const std::vector<Result> &results() const { return m_results; }

    // Ranking, exposed for tests: prefix > word prefix > substring > in order.
    static int match(const std::string &query, const std::string &text);

    // Milliseconds from the last show() to the first frame that carried the panel (0 until one).
    double lastOpenMs() const { return m_lastOpenMs; }

private:
    friend class SpotlightView;
    void search();
    Preview buildPreview(int index) const;
    void place();
    void runScriptLine(const std::string &line);
    void resizeWindow();
    void applyGlassFromView();

    Shell *m_shell;
    Sources m_sources;
    std::unique_ptr<ShellWindow> m_window;
    SpotlightView *m_view = nullptr;
    std::unique_ptr<spotlight::FileIndex> m_index;
    std::string m_query;
    Filter m_filter = Filter::All;
    int m_selection = 0;
    std::vector<Result> m_results;
    bool m_hadKeyboard = false;
    std::chrono::steady_clock::time_point m_shownAt;
    bool m_awaitingFrame = false;
    double m_lastOpenMs = 0;
    std::unique_ptr<base::dbus::Object> m_service;
    std::unique_ptr<base::Timer> m_script;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
