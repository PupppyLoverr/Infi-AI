// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_ISLAND_H_
#define CUTEFISH_SHELL_NEXILOOP_ISLAND_H_

#include <functional>
#include <string>
#include <vector>

#include "base/timer.h"
#include "shell/shell.h"

namespace cutefish::shell {

class ClipboardHistory;
class ShellWindow;

// Notch / Dynamic Island. Expanded pages are built the first time they show.
class Island : public Component
{
public:
    enum class Mode {
        Idle,
        Compact,
        Music,
        Clipboard,
        Shelf,
        Tools,
        Calendar,
        Face,
        Widgets,
        Pomodoro,
        Storage,
        Mixer,
        AiUsage,
        HudVolume,
        HudBrightness,
        Recording,
        Reply,
        Approval,
    };

    Island(Shell *shell, ClipboardHistory *clipboard);
    ~Island() override;

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);
    ShellWindow *window() const { return m_window.get(); }

    // Shelf items the user dropped in, newest last.
    const std::vector<std::string> &shelf() const { return m_shelf; }
    // "allowed", "denied", or empty.
    const std::string &approval() const { return m_approval; }
    bool replySent() const { return m_replySent; }
    int pomodoroSeconds() const { return m_pomodoroSeconds; }

private:
    class Root;
    class Page;

    void place();
    void ensurePage(Mode mode);
    void showCurrent();
    base::Size sizeFor(Mode mode) const;
    int radiusFor(Mode mode) const;
    void applyGlass();
    void refreshDynamic();
    std::string pageText(Mode mode) const;

    Shell *m_shell;
    ClipboardHistory *m_clipboard;
    std::unique_ptr<ShellWindow> m_window;
    Root *m_root = nullptr;
    Mode m_mode = Mode::Idle;
    bool m_pinned = false;
    std::vector<std::string> m_shelf;
    std::string m_approval;
    bool m_replySent = false;
    int m_pomodoroSeconds = 25 * 60;
    bool m_pomodoroRunning = false;
    base::Timer m_pomodoro;
    base::Subscription m_outputs;
    std::vector<base::Subscription> m_clipboardNotes;
};

const char *islandModeName(Island::Mode mode);

} // namespace cutefish::shell

#endif
