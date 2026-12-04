// nexiloop: rounded screen corners. See screen_corners.h.

#include "shell/desktopwidgets/screen_corners.h"

#include <algorithm>

#include "core/main_loop.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_window.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace {

class CornerView : public ui::View
{
public:
    CornerView(ScreenCorners::Corner corner, int radius)
        : m_corner(corner)
        , m_radius(radius)
    {
    }

    void paint(ui::Painter &p) override
    {
        p.fillPath(ScreenCorners::mask(m_corner, m_radius), ui::Color::rgb(0x000000));
    }

private:
    ScreenCorners::Corner m_corner;
    int m_radius;
};

} // namespace

ui::Path ScreenCorners::mask(Corner corner, double r)
{
    ui::Path path;
    const ui::RectF circle {corner == Corner::TopLeft || corner == Corner::BottomLeft ? 0 : -r,
                           corner == Corner::TopLeft || corner == Corner::TopRight ? 0 : -r, 2 * r, 2 * r};
    switch (corner) {
    case Corner::TopLeft:
        path.moveTo(0, 0);
        path.lineTo(r, 0);
        path.arcTo(circle, 90, 90);
        break;
    case Corner::TopRight:
        path.moveTo(r, 0);
        path.lineTo(r, r);
        path.arcTo(circle, 0, 90);
        break;
    case Corner::BottomLeft:
        path.moveTo(0, r);
        path.lineTo(0, 0);
        path.arcTo(circle, 180, 90);
        break;
    case Corner::BottomRight:
        path.moveTo(r, r);
        path.lineTo(0, r);
        path.arcTo(circle, 270, 90);
        break;
    }
    path.close();
    return path;
}

ScreenCorners::ScreenCorners(Shell *shell)
    : m_shell(shell)
    , m_poll(core::mainLoop())
{
    wm::WindowManager *manager = shell->windowManager();
    m_subscriptions.push_back(manager->outputsChanged.connect([this] {
        m_placedOn.clear();
        sync();
    }));
    // The setting: the file is only reread when it changed, so polling it is cheap.
    m_poll.setInterval(std::chrono::seconds(2));
    m_poll.onTimeout = [this] { sync(); };
    m_poll.start();
    sync();
}

ScreenCorners::~ScreenCorners() = default;

bool ScreenCorners::wanted()
{
    return nexiloop::Config::instance().flag("Appearance/ScreenCorners", false);
}

int ScreenCorners::radius()
{
    const double r = nexiloop::Config::instance().number("Appearance/ScreenCornerRadius", kDefaultRadius);
    return std::clamp(int(r + 0.5), 4, 40);
}

void ScreenCorners::sync()
{
    const bool on = wanted();
    const int r = on ? radius() : 0;
    const auto &outputs = m_shell->outputs();
    if (on == m_on && r == m_radius && outputs == m_placedOn)
        return;
    m_on = on;
    m_radius = r;
    m_placedOn = outputs;
    m_windows.clear();
    if (!on)
        return;
    for (const Shell::Output &output : outputs) {
        const base::Rect b = output.bounds;
        const struct {
            Corner corner;
            int x, y;
        } places[] = {{Corner::TopLeft, b.x(), b.y()},
                      {Corner::TopRight, b.x() + b.width() - r, b.y()},
                      {Corner::BottomLeft, b.x(), b.y() + b.height() - r},
                      {Corner::BottomRight, b.x() + b.width() - r, b.y() + b.height() - r}};
        for (const auto &place : places) {
            auto window = std::make_unique<ShellWindow>(m_shell, wm::WindowRole::Panel);
            window->setPanelBehavior(wm::PanelBehavior::StayAbove);
            window->setFocusPolicy(wm::FocusPolicy::NoFocus);
            window->setContentView(std::make_unique<CornerView>(place.corner, r));
            // Clicks reach whatever is under the corner.
            window->setInputRegion(base::Region());
            window->setOutput(output.name);
            window->setGeometry(base::Rect(place.x, place.y, r, r));
            window->show();
            m_windows.push_back(std::move(window));
        }
    }
}

} // namespace cutefish::shell
