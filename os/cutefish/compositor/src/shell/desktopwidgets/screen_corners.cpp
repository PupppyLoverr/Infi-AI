// nexiloop: rounded screen corners; see screen_corners.h.

#include "shell/desktopwidgets/screen_corners.h"

#include "base/region.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_window.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/view.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace {

class CornersView final : public ui::View
{
protected:
    void paint(ui::Painter &painter) override
    {
        const ui::RectF r = localRect();
        const double cr = ScreenCorners::kRadius;
        if (r.width < cr * 2 || r.height < cr * 2)
            return;
        const auto corner = [&](double x, double y, double sx, double sy) {
            ui::Path path;
            path.moveTo(x, y);
            path.lineTo(x + sx * cr, y);
            path.quadTo(x, y, x, y + sy * cr);
            path.close();
            painter.fillPath(path, ui::Color::rgb(0));
        };
        corner(0, 0, 1, 1);
        corner(r.width, 0, -1, 1);
        corner(0, r.height, 1, -1);
        corner(r.width, r.height, -1, -1);
    }
};

} // namespace

bool ScreenCorners::enabled()
{
    return nexiloop::Config::instance().flag("Appearance/ScreenCorners", false);
}

ScreenCorners::ScreenCorners(Shell *shell)
    : m_shell(shell)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setContentView(std::make_unique<CornersView>());
    m_window->setInputRegion(base::Region());
    m_subscriptions.push_back(shell->windowManager()->outputsChanged.connect([this] { place(); }));
    place();
    m_window->show();
}

ScreenCorners::~ScreenCorners() = default;

void ScreenCorners::place()
{
    const auto &outputs = m_shell->outputs();
    if (outputs.empty())
        return;
    m_window->setOutput(outputs.front().name);
    m_window->setGeometry(outputs.front().bounds);
    m_window->setInputRegion(base::Region());
}

} // namespace cutefish::shell
