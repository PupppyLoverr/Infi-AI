// nexiloop: the decoration scene on the desktop.

#include "shell/scenes/scenes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/main_loop.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_window.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

using scenes::Anchor;
using scenes::ParticleKind;

class SceneView final : public ui::View
{
public:
    explicit SceneView(Scenes *scenes)
        : m_scenes(scenes)
    {
        setName("decoration-scene");
    }

protected:
    void paint(ui::Painter &p) override
    {
        const scenes::ParticleField &field = m_scenes->field();
        const scenes::Scene &scene = field.scene();
        const ui::RectF r = localRect();
        if (scene.tint)
            p.fillRect(r, scene.tint->withAlpha(scene.tintOpacity));
        for (const scenes::Layer &layer : scene.layers) {
            const double w = layer.width, h = layer.height > 0 ? layer.height : layer.width;
            const int col = int(layer.anchor) % 3, row = int(layer.anchor) / 3;
            const double x = (col == 0 ? 0 : col == 1 ? (r.width - w) / 2 : r.width - w) + layer.x;
            const double y = (row == 0 ? 0 : row == 1 ? (r.height - h) / 2 : r.height - h) + layer.y;
            p.save();
            p.multiplyOpacity(layer.opacity);
            if (layer.sway > 0)
                p.rotate(layer.sway * std::sin(m_scenes->elapsed() * 0.8), {x + w / 2, y + h});
            p.drawSvg(layer.svg, {x, y, w, h});
            p.restore();
        }
        for (const scenes::Particle &q : field.particles()) {
            const scenes::Particles &group = scene.particles[size_t(q.group)];
            const ui::Color color = group.colors[size_t(q.color)];
            const double s = q.size;
            switch (group.kind) {
            case ParticleKind::Snow:
                if (!group.svg.empty())
                    p.drawSvg(group.svg, {q.x - s, q.y - s, 2 * s, 2 * s});
                else
                    p.fillEllipse({q.x - s / 2, q.y - s / 2, s, s}, color.withAlpha(0.85));
                break;
            case ParticleKind::Leaves:
                p.save();
                p.rotate(q.rotation, {q.x, q.y});
                if (!group.svg.empty())
                    p.drawSvg(group.svg, {q.x - s, q.y - s, 2 * s, 2 * s}, color);
                else
                    p.fillEllipse({q.x - s, q.y - s / 2.4, 2 * s, s / 1.2}, color.withAlpha(0.9));
                p.restore();
                break;
            case ParticleKind::Rain:
                p.drawLine({q.x, q.y}, {q.x + q.vx * 0.02, q.y + s * 6}, color.withAlpha(0.45), 1.2);
                break;
            case ParticleKind::Bubbles:
                p.fillEllipse({q.x - s / 2, q.y - s / 2, s, s}, color.withAlpha(0.18));
                p.fillEllipse({q.x - s / 4, q.y - s / 3, s / 4, s / 4}, ui::Color::rgb(0xFFFFFF).withAlpha(0.55));
                break;
            case ParticleKind::Sparkles: {
                const double glow = 0.5 + 0.5 * std::sin(q.phase);
                const double g = s * (0.6 + 0.6 * glow);
                if (!group.svg.empty()) {
                    p.save();
                    p.multiplyOpacity(0.25 + 0.75 * glow);
                    p.drawSvg(group.svg, {q.x - g, q.y - g, 2 * g, 2 * g});
                    p.restore();
                } else {
                    p.drawLine({q.x - g, q.y}, {q.x + g, q.y}, color.withAlpha(0.3 + 0.7 * glow), 1.2);
                    p.drawLine({q.x, q.y - g}, {q.x, q.y + g}, color.withAlpha(0.3 + 0.7 * glow), 1.2);
                    p.fillEllipse({q.x - g / 4, q.y - g / 4, g / 2, g / 2}, color.withAlpha(0.4 + 0.6 * glow));
                }
                break;
            }
            }
        }
    }

private:
    Scenes *m_scenes;
};

Scenes::Scenes(Shell *shell)
    : m_shell(shell)
    , m_frame(core::mainLoop())
    , m_watch(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setPanelBehavior(wm::PanelBehavior::WindowsCanCover);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setInputRegion(base::Region());  // pointer events go through to the desktop
    auto view = std::make_unique<SceneView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    wm::WindowManager *manager = shell->windowManager();
    m_subscriptions.push_back(manager->outputsChanged.connect([this] { place(); }));
    m_frame.onTimeout = [this] { tick(); };
    // The setting is reread when shell.conf changes; a check every two seconds is a stat.
    m_watch.setInterval(std::chrono::seconds(2));
    m_watch.onTimeout = [this] { check(); };
    m_watch.start();
    check();
}

Scenes::~Scenes() = default;

void Scenes::check()
{
    const std::string name = nexiloop::Config::instance().value("Appearance/Scene");
    if (name != m_name || (name.empty() && m_window->isShown()))
        apply(name);
}

void Scenes::apply(const std::string &name)
{
    m_name = name;
    m_error.clear();
    m_frame.stop();
    std::optional<scenes::Scene> scene;
    if (!name.empty() && name != "none") {
        scene = scenes::loadScene(name, &m_error);
        if (!scene)
            std::fprintf(stderr, "nexiloop scene %s: %s\n", name.c_str(), m_error.c_str());
    }
    if (!scene) {
        m_window->hide();
        return;
    }
    place();
    const base::Rect g = m_window->geometry();
    m_field.reset(*scene, g.width(), g.height());
    m_elapsed = 0;
    m_last = std::chrono::steady_clock::now();
    m_window->show();
    m_view->requestPaint();
    const bool moving = !scene->particles.empty() ||
                        std::any_of(scene->layers.begin(), scene->layers.end(),
                                    [](const scenes::Layer &layer) { return layer.sway > 0; });
    if (moving)
        m_frame.start(std::chrono::nanoseconds(1'000'000'000LL / scene->fps));
}

void Scenes::place()
{
    const auto &outputs = m_shell->outputs();
    if (outputs.empty())
        return;
    const Shell::Output &output = outputs.front();
    m_window->setOutput(output.name);
    m_window->setGeometry(base::Rect(output.bounds.x(), output.bounds.y(), output.bounds.width(),
                                     output.bounds.height()));
}

void Scenes::tick()
{
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - m_last).count();
    m_last = now;
    // Nothing to see behind a maximized window: hold still and draw nothing new.
    const auto &outputs = m_shell->outputs();
    if (!outputs.empty() && m_shell->windowManager()->hasMaximizedWindow(outputs.front().bounds))
        return;
    m_elapsed += seconds;
    m_field.step(seconds);
    m_view->requestPaint();
}

} // namespace cutefish::shell
