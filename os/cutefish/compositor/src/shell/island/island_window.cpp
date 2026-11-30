// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island_window.h"

#include <algorithm>
#include <chrono>

#include "base/dbus.h"
#include "base/logging.h"
#include "core/main_loop.h"
#include "render/glass.h"
#include "shell/shell_window.h"
#include "ui/embedded_window.h"
#include "ui/nexiloop_material.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/view.h"

namespace cutefish::shell {

namespace {

static const base::LogCategory cfIsland("nexiloop.shell.island");

render::GlassParams toRenderGlass(const ui::GlassMaterial &g, ui::MaterialMode mode)
{
    render::GlassParams p;
    p.enabled = (mode == ui::MaterialMode::Glass);
    p.blurSigma = float(g.blurSigma);
    p.bevel = float(g.bevel);
    p.depth = float(g.depth);
    p.ior = float(g.ior);
    p.profile = float(g.profile);
    p.displacement = float(g.displacement);
    p.chroma = float(g.chroma);
    p.lightAngle = float(g.lightAngle);
    p.specularIntensity = float(g.specularIntensity);
    p.shininess = float(g.shininess);
    p.sheen = float(g.sheen);
    p.saturation = float(g.saturation);
    p.rim = float(g.rim);
    p.tintRed = float(g.tintRed);
    p.tintGreen = float(g.tintGreen);
    p.tintBlue = float(g.tintBlue);
    p.tintAlpha = float(g.tintAlpha);
    p.plainSigma = (mode == ui::MaterialMode::Normal) ? 0.0f : 26.0f;
    return p;
}

} // namespace

class IslandWindow::RootView final : public ui::View
{
public:
    explicit RootView(IslandWindow *owner)
        : m_owner(owner)
    {
    }

protected:
    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = bounds();
        if (b.width <= 0 || b.height <= 0)
            return;

        const IslandStateMachine &st = m_owner->state();
        const double radius = st.priority() == IslandPriority::Idle || st.priority() == IslandPriority::Compact
                ? b.height / 2.0
                : 24.0;

        // Deep obsidian-glass pill body with crisp 1.4 px specular highlight rim.
        const ui::Color body = st.priority() == IslandPriority::Approval
                ? ui::Color {16, 18, 24, 242}
                : ui::Color {12, 13, 18, 224};
        const ui::Color rim = st.priority() == IslandPriority::Approval
                ? ui::Color {245, 166, 35, 220}
                : ui::Color {255, 255, 255, 58};

        painter.drawSmoothRectangle(b, radius, body, 1.4, rim);

        // Priority-5 Approval indicator bar at top edge (cannot be covered by lower tiers).
        if (st.priority() == IslandPriority::Approval) {
            const ui::RectF badge {16, 14, 10, 10};
            painter.fillEllipse(badge, ui::Color {245, 166, 35, 255});
            const ui::RectF denyBtn {b.width - 172, b.height - 42, 72, 28};
            const ui::RectF allowBtn {b.width - 90, b.height - 42, 74, 28};
            painter.fillRoundedRect(denyBtn, 14, ui::Color {255, 255, 255, 30});
            painter.fillRoundedRect(allowBtn, 14, ui::Color {51, 133, 255, 245});
        } else if (st.priority() == IslandPriority::Hud) {
            const double pad = 18.0;
            const double trackW = std::max(24.0, b.width - 2.0 * pad);
            const ui::RectF track {pad, b.height / 2.0 - 4.0, trackW, 8.0};
            painter.fillRoundedRect(track, 4.0, ui::Color {255, 255, 255, 42});
            const ui::RectF fill {pad, b.height / 2.0 - 4.0, trackW * std::clamp(st.hud().level, 0.0, 1.0), 8.0};
            painter.fillRoundedRect(fill, 4.0, ui::Color {255, 255, 255, 240});
        } else if (st.priority() == IslandPriority::Compact) {
            // Draw live activity indicator dots inside the compact pill.
            const size_t n = st.activities().size();
            for (size_t i = 0; i < n; ++i) {
                const ui::Color dot = st.activities()[i].kind == "recording"
                        ? ui::Color {255, 69, 58, 255}
                        : ui::Color {52, 199, 89, 255};
                painter.fillEllipse({14.0 + double(i) * 14.0, b.height / 2.0 - 4.0, 8.0, 8.0}, dot);
            }
        }
    }

private:
    IslandWindow *m_owner;
};

IslandWindow::IslandWindow(Shell *shell)
    : m_shell(shell)
    , m_hudTimer(core::mainLoop())
    , m_toastTimer(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto root = std::make_unique<RootView>(this);
    m_root = root.get();
    m_window->setContentView(std::move(root));

    m_hudTimer.setSingleShot(true);
    m_hudTimer.setInterval(std::chrono::milliseconds(1600));
    m_hudTimer.onTimeout = [this] {
        m_state.clearHud();
        relayout();
    };
    m_toastTimer.setSingleShot(true);
    m_toastTimer.setInterval(std::chrono::milliseconds(2600));
    m_toastTimer.onTimeout = [this] {
        m_state.clearToast();
        relayout();
    };

    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { relayout(); }));
    m_subscriptions.push_back(ui::Theme::changed().connect([this] { applyMaterial(); }));

    relayout();
    applyMaterial();
    m_window->show();
}

IslandWindow::~IslandWindow()
{
    m_subscriptions.clear();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_window.reset();
}

bool IslandWindow::registerService()
{
    if (m_service)
        return true;
    base::dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto obj = std::make_unique<base::dbus::Object>(bus, "/Island", "org.nexiloop.Island");
    obj->addMethod("PresentApproval",
                   [this](const std::string &id, const std::string &agent, const std::string &summary,
                          const std::string &reason, const std::string &tokenFile) {
                       presentApproval({id, agent, summary, reason, tokenFile});
                   });
    obj->addMethod("ResolveApproval", [this](bool approved) { resolveApproval(approved); });
    obj->addMethod("ShowHud", [this](const std::string &kind, const std::string &label, double level) {
        showHud(kind, label, level);
    });
    obj->addMethod("ShowToast", [this](const std::string &msg, bool warning) { showToast(msg, warning); });
    obj->addMethod("Collapse", [this] {
        m_state.collapseExpanded();
        relayout();
    });
    if (!obj->publish() || !bus->requestName("org.nexiloop.Island", base::dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(obj);
    return true;
}

void IslandWindow::presentApproval(const ApprovalRequest &req)
{
    m_state.presentApproval(req);
    m_window->setFocusPolicy(wm::FocusPolicy::Normal);
    relayout();
}

void IslandWindow::resolveApproval(bool approved)
{
    m_state.resolveApproval(approved);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_toastTimer.start();
    relayout();
}

void IslandWindow::toggleTab(IslandTab tab)
{
    if (m_state.activeTab() == tab)
        m_state.collapseExpanded();
    else
        m_state.openTab(tab);
    relayout();
}

void IslandWindow::showHud(const std::string &kind, const std::string &label, double level)
{
    if (m_state.showHud(kind, label, level)) {
        m_hudTimer.start();
        relayout();
    }
}

void IslandWindow::showToast(const std::string &message, bool warning)
{
    m_state.showToast(message, warning);
    m_toastTimer.start();
    relayout();
}

void IslandWindow::relayout()
{
    const Shell::Output *primary = m_shell->output({});
    if (!primary)
        return;
    const int w = m_state.targetWidth();
    const int h = m_state.targetHeight();
    const int x = primary->bounds.x() + (primary->bounds.width() - w) / 2;
    const int y = primary->bounds.y() + 4;
    m_window->setGeometry(base::Rect(x, y, w, h));
    applyMaterial();
    if (m_root)
        m_root->schedulePaint();
}

void IslandWindow::applyMaterial()
{
    const ui::NexiloopLook look = ui::NexiloopLook::load();
    const ui::MaterialMode mode = look.effectiveMode(ui::SurfaceRole::Notch);
    const ui::GlassMaterial gm = ui::nexiloopGlassMaterial(ui::SurfaceRole::Notch, ui::Theme::current().darkMode, look);
    const base::Size sz = m_window->size();
    const int radius = m_state.priority() == IslandPriority::Idle || m_state.priority() == IslandPriority::Compact
            ? sz.height() / 2
            : 24;
    if (mode == ui::MaterialMode::Normal) {
        m_window->setBackgroundBlur(base::Rect(), 0, {});
    } else {
        m_window->setBackgroundBlur(base::Rect(0, 0, sz.width(), sz.height()), radius, toRenderGlass(gm, mode));
    }
}

} // namespace cutefish::shell
