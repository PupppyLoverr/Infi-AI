// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_SPOTLIGHT_H_
#define CUTEFISH_SHELL_NEXILOOP_SPOTLIGHT_H_

#include <string>
#include <vector>

#include "shell/shell.h"

namespace cutefish::ui {
class Label;
}

namespace cutefish::shell {

class ClipboardHistory;
class ShellWindow;

// Search capsule: All, Apps, Files, Actions, Clipboard, Ask.
class Spotlight : public Component
{
public:
    enum class Filter { All, Apps, Files, Actions, Clipboard, Ask };

    Spotlight(Shell *shell, ClipboardHistory *clipboard);
    ~Spotlight() override;

    void toggle();
    void show();
    void hide();
    bool isShown() const;
    Filter filter() const { return m_filter; }
    const std::string &query() const { return m_query; }

private:
    class Field;

    void place();
    void setFilter(Filter filter);
    void refresh();
    std::string results() const;

    Shell *m_shell;
    ClipboardHistory *m_clipboard;
    std::unique_ptr<ShellWindow> m_window;
    ui::Label *m_results = nullptr;
    ui::Label *m_filterLabel = nullptr;
    Field *m_field = nullptr;
    Filter m_filter = Filter::All;
    std::string m_query;
    base::Subscription m_outputs;
};

} // namespace cutefish::shell

#endif
