// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_SNAP_LAYOUTS_H_
#define CUTEFISH_SHELL_NEXILOOP_SNAP_LAYOUTS_H_

#include "base/geometry.h"
#include "shell/shell.h"

namespace cutefish::wm {
class Window;
}

namespace cutefish::shell {

class ShellWindow;

enum class SnapLayout {
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
    LeftThird,
    CenterThird,
    RightThird,
    Maximize,
};

base::Rect snapLayoutBounds(SnapLayout layout, const base::Rect &workArea);
const char *snapLayoutName(SnapLayout layout);
// Left and right go through the window state's snap events. The other
// layouts set the bounds directly and keep the previous bounds to restore.
void applySnapLayout(wm::Window *window, SnapLayout layout, const base::Rect &workArea);

// Chooser shown when the green caption button is hovered.
class SnapLayouts : public Component
{
public:
    explicit SnapLayouts(Shell *shell);
    ~SnapLayouts() override;

    void onMaximizeHover(wm::Window *window, bool hovering);
    // Shows the chooser. A null window still draws the grid.
    void present(wm::Window *window);
    void hide();
    ShellWindow *window() const { return m_window.get(); }

private:
    void showFor(wm::Window *window);

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    wm::Window *m_target = nullptr;
    static SnapLayouts *s_active;
};

} // namespace cutefish::shell

#endif
