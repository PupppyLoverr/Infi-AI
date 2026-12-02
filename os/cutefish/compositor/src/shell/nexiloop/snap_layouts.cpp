// Copyright 2026 nexiloop
// BSD-3-Clause

#include "shell/nexiloop/snap_layouts.h"

#include "decoration/decoration.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/button.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_state.h"
#include "wm/wm_event.h"

namespace cutefish::shell {

SnapLayouts *SnapLayouts::s_active = nullptr;

const char *snapLayoutName(SnapLayout layout)
{
    switch (layout) {
    case SnapLayout::Left: return "Left";
    case SnapLayout::Right: return "Right";
    case SnapLayout::Top: return "Top";
    case SnapLayout::Bottom: return "Bottom";
    case SnapLayout::TopLeft: return "Top left";
    case SnapLayout::TopRight: return "Top right";
    case SnapLayout::BottomLeft: return "Bottom left";
    case SnapLayout::BottomRight: return "Bottom right";
    case SnapLayout::LeftThird: return "Left third";
    case SnapLayout::CenterThird: return "Center";
    case SnapLayout::RightThird: return "Right third";
    case SnapLayout::Maximize: return "Fill";
    }
    return "Left";
}

base::Rect snapLayoutBounds(SnapLayout layout, const base::Rect &area)
{
    const int x = area.x();
    const int y = area.y();
    const int w = area.width();
    const int h = area.height();
    const int halfW = w / 2;
    const int halfH = h / 2;
    const int third = w / 3;
    switch (layout) {
    case SnapLayout::Left: return {x, y, halfW, h};
    case SnapLayout::Right: return {x + halfW, y, w - halfW, h};
    case SnapLayout::Top: return {x, y, w, halfH};
    case SnapLayout::Bottom: return {x, y + halfH, w, h - halfH};
    case SnapLayout::TopLeft: return {x, y, halfW, halfH};
    case SnapLayout::TopRight: return {x + halfW, y, w - halfW, halfH};
    case SnapLayout::BottomLeft: return {x, y + halfH, halfW, h - halfH};
    case SnapLayout::BottomRight: return {x + halfW, y + halfH, w - halfW, h - halfH};
    case SnapLayout::LeftThird: return {x, y, third, h};
    case SnapLayout::CenterThird: return {x + third, y, third, h};
    case SnapLayout::RightThird: return {x + 2 * third, y, w - 2 * third, h};
    case SnapLayout::Maximize: return area;
    }
    return area;
}

void applySnapLayout(wm::Window *window, SnapLayout layout, const base::Rect &workArea)
{
    if (!window || !window->state())
        return;
    if (layout == SnapLayout::Maximize) {
        window->maximize();
        return;
    }
    if (layout == SnapLayout::Left) {
        window->state()->onEvent(wm::WMEvent(wm::WMEventType::SnapPrimary));
        return;
    }
    if (layout == SnapLayout::Right) {
        window->state()->onEvent(wm::WMEvent(wm::WMEventType::SnapSecondary));
        return;
    }
    if (!window->state()->hasRestoreBounds())
        window->state()->saveCurrentBoundsForRestore();
    window->setBounds(snapLayoutBounds(layout, workArea));
}

SnapLayouts::SnapLayouts(Shell *shell)
    : m_shell(shell)
{
    s_active = this;
    decoration::Decoration::setSnapHoverHandler([](wm::Window *window, bool hovering) {
        if (s_active)
            s_active->onMaximizeHover(window, hovering);
    });
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto root = std::make_unique<ui::View>();
    root->setName("snap-layouts");
    const SnapLayout layouts[] = {
            SnapLayout::Left,        SnapLayout::Right,       SnapLayout::Top,         SnapLayout::Bottom,
            SnapLayout::TopLeft,     SnapLayout::TopRight,    SnapLayout::BottomLeft,  SnapLayout::BottomRight,
            SnapLayout::LeftThird,   SnapLayout::CenterThird, SnapLayout::RightThird,  SnapLayout::Maximize,
    };
    int index = 0;
    for (SnapLayout layout : layouts) {
        auto *button = root->addChild<ui::Button>(snapLayoutName(layout));
        const int col = index % 4;
        const int row = index / 4;
        button->setGeometry({12 + col * 104, 12 + row * 36, 96, 28});
        button->onClicked = [this, layout] {
            if (!m_target || !m_shell->windowManager())
                return;
            if (!m_shell->windowManager()->hasWindow(m_target))
                return;
            applySnapLayout(m_target, layout, m_shell->windowManager()->workAreaFor(m_target));
            hide();
        };
        ++index;
    }
    m_window->setContentView(std::move(root));
    m_window->setSize({432, 128});
    render::GlassParams glass = popupGlass(0.97, 0.97, 0.98, 0.78);
    glass.rim = glassFixed(1.4);
    m_window->setBackgroundBlur(base::Rect(0, 0, 432, 128), 16, glass);
}

SnapLayouts::~SnapLayouts()
{
    if (s_active == this)
        s_active = nullptr;
    decoration::Decoration::setSnapHoverHandler(nullptr);
    m_window.reset();
}

void SnapLayouts::onMaximizeHover(wm::Window *window, bool hovering)
{
    // Leaving the button must not dismiss the chooser: the pointer is on its
    // way to a layout. A chosen layout, or present() of another window, closes it.
    if (hovering)
        showFor(window);
}

void SnapLayouts::present(wm::Window *window)
{
    if (window)
        showFor(window);
    else {
        m_target = nullptr;
        const Shell::Output *output = m_shell->output({});
        if (output)
            m_window->setPosition({output->bounds.x() + std::max(0, (output->bounds.width() - 432) / 2),
                                   output->bounds.y() + 80});
        m_window->show();
    }
}

void SnapLayouts::showFor(wm::Window *window)
{
    m_target = window;
    const base::Rect bounds = window->bounds();
    m_window->setPosition({bounds.x() + std::max(0, bounds.width() - 440), bounds.y() + 28});
    m_window->show();
}

void SnapLayouts::hide()
{
    m_target = nullptr;
    if (m_window)
        m_window->hide();
}

} // namespace cutefish::shell
