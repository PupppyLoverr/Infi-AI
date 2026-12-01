// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island_window.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/dbus.h"
#include "base/logging.h"
#include "render/glass.h"
#include "shell/shell_window.h"
#include "ui/embedded_window.h"
#include "ui/label.h"
#include "ui/nexiloop_material.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/view.h"

namespace cutefish::shell {

namespace {

static const base::LogCategory cfIsland("nexiloop.shell.island");

struct TabSpec {
    IslandTab tab;
    const char *id;
    const char *label;
    const char *headline;
    const char *detail;
};

constexpr std::array<TabSpec, 9> kTabs = {{
        {IslandTab::Home, "home", "Home", "AI Agents & System",
         "cutefish-computer-use MCP active · OpenCode ready · Approval guard ON"},
        {IslandTab::Media, "media", "Music", "Now Playing",
         "MPRIS media controls — track art, scrubber, queue & lyrics"},
        {IslandTab::Clipboard, "clipboard", "Clip", "Clipboard History",
         "Recent text & images stored locally with instant paste"},
        {IslandTab::Shelf, "shelf", "Shelf", "Drop Shelf",
         "Drag files into the notch to stage, compress, or drop anywhere"},
        {IslandTab::Tools, "tools", "Tools", "Quick Tools & Audio",
         "Pomodoro · Storage Cleaner · PipeWire Audio Mixer · OCR · Screenshot"},
        {IslandTab::Calendar, "calendar", "Cal", "Calendar Glance",
         "Today's schedule & upcoming reminders at a glance"},
        {IslandTab::Widgets, "widgets", "Widgets", "Notch Widgets",
         "3-column live widgets — Weather · System · Battery"},
        {IslandTab::NotchFace, "face", "Face", "Notch Face",
         "Ambient companion status & focus indicator"},
        {IslandTab::Spotlight, "spotlight", "Ask", "Spotlight · Search or Ask",
         "All · Apps · Files · Actions · Clipboard · Ask Browser handoff"},
}};

const TabSpec &tabSpec(IslandTab tab)
{
    for (const TabSpec &t : kTabs) {
        if (t.tab == tab)
            return t;
    }
    return kTabs[0];
}

IslandTab tabFromName(const std::string &raw)
{
    std::string low = raw;
    std::transform(low.begin(), low.end(), low.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    if (low == "music")
        return IslandTab::Media;
    if (low == "ai")
        return IslandTab::Home;
    for (const TabSpec &t : kTabs) {
        if (low == t.id)
            return t.tab;
    }
    return IslandTab::Media;
}

std::string defaultScenePath()
{
    if (const char *xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg)
        return std::string(xdg) + "/nexiloop/scene.json";
    if (const char *home = std::getenv("HOME"); home && *home)
        return std::string(home) + "/.config/nexiloop/scene.json";
    return {};
}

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

class IslandWindow::SceneOverlayView final : public ui::View
{
public:
    explicit SceneOverlayView(IslandWindow *owner)
        : m_owner(owner)
    {
    }

protected:
    void paint(ui::Painter &painter) override
    {
        if (!m_owner->scene().active())
            return;
        m_owner->scene().paint(painter, localRect(), m_timeSeconds);
    }

public:
    void setTimeSeconds(double t)
    {
        m_timeSeconds = t;
        requestPaint();
    }

private:
    IslandWindow *m_owner;
    double m_timeSeconds = 0.0;
};

class IslandWindow::RootView final : public ui::View
{
public:
    explicit RootView(IslandWindow *owner)
        : m_owner(owner)
    {
        m_title = addChild<ui::Label>("");
        m_title->setFontSize(13.0);
        m_title->setWeight(600);
        m_title->setColor(ui::Color {248, 250, 252, 255});

        m_subtitle = addChild<ui::Label>("");
        m_subtitle->setFontSize(11.5);
        m_subtitle->setWeight(400);
        m_subtitle->setColor(ui::Color {205, 214, 224, 225});
        m_subtitle->setWrap(true);
        m_subtitle->setMaximumLineCount(2);

        m_denyLabel = addChild<ui::Label>("Deny");
        m_denyLabel->setFontSize(12.0);
        m_denyLabel->setWeight(600);
        m_denyLabel->setColor(ui::Color {245, 247, 250, 240});
        m_denyLabel->setTextAlignment(ui::Label::TextAlignment::Center);
        m_denyLabel->setVerticallyCentered(true);

        m_allowLabel = addChild<ui::Label>("Allow");
        m_allowLabel->setFontSize(12.0);
        m_allowLabel->setWeight(600);
        m_allowLabel->setColor(ui::Color {255, 255, 255, 255});
        m_allowLabel->setTextAlignment(ui::Label::TextAlignment::Center);
        m_allowLabel->setVerticallyCentered(true);

        for (const TabSpec &spec : kTabs) {
            auto *tl = addChild<ui::Label>(spec.label);
            tl->setFontSize(10.5);
            tl->setWeight(600);
            tl->setColor(ui::Color {242, 245, 250, 235});
            tl->setTextAlignment(ui::Label::TextAlignment::Center);
            tl->setVerticallyCentered(true);
            tl->setVisible(false);
            m_tabLabels.push_back(tl);
        }
    }

    bool acceptsPointer() const override { return true; }

    void syncContent()
    {
        const IslandStateMachine &st = m_owner->state();
        const IslandPriority prio = st.priority();
        m_denyLabel->setVisible(prio == IslandPriority::Approval);
        m_allowLabel->setVisible(prio == IslandPriority::Approval);
        for (ui::Label *tl : m_tabLabels)
            tl->setVisible(prio == IslandPriority::Expanded);

        if (prio == IslandPriority::Approval) {
            const ApprovalRequest &req = st.approval();
            m_title->setVisible(true);
            m_subtitle->setVisible(true);
            m_title->setText("Approval Required · " + (req.agentName.empty() ? std::string("Agent") : req.agentName));
            m_subtitle->setText(req.summary + (req.reason.empty() ? "" : " — " + req.reason));
        } else if (prio == IslandPriority::Expanded) {
            const TabSpec &spec = tabSpec(st.activeTab());
            m_title->setVisible(true);
            m_subtitle->setVisible(true);
            m_title->setText(std::string("Dynamic Island · ") + spec.headline);
            m_subtitle->setText(spec.detail);
        } else if (prio == IslandPriority::Hud) {
            const int pct = int(std::lround(std::clamp(st.hud().level, 0.0, 1.0) * 100.0));
            m_title->setVisible(true);
            m_subtitle->setVisible(false);
            m_title->setText(st.hud().label + "  " + std::to_string(pct) + "%");
        } else if (prio == IslandPriority::Compact) {
            m_title->setVisible(true);
            m_subtitle->setVisible(false);
            if (st.toast().active && !st.toast().message.empty()) {
                m_title->setText(st.toast().message);
            } else if (!st.activities().empty()) {
                m_title->setText(st.activities().front().title);
            } else {
                m_title->setText("nexiloopOS");
            }
        } else {
            m_title->setVisible(false);
            m_subtitle->setVisible(false);
        }
        requestLayout();
        requestPaint();
    }

protected:
    void layout() override
    {
        const ui::RectF b = localRect();
        const IslandPriority prio = m_owner->state().priority();
        if (prio == IslandPriority::Approval) {
            m_title->setGeometry({34, 12, std::max(40.0, b.width - 50), 20});
            m_subtitle->setGeometry({18, 36, std::max(40.0, b.width - 36), 36});
            m_denyLabel->setGeometry({b.width - 172, b.height - 40, 72, 28});
            m_allowLabel->setGeometry({b.width - 90, b.height - 40, 74, 28});
        } else if (prio == IslandPriority::Expanded) {
            const double cellW = (b.width - 24.0) / double(kTabs.size());
            for (size_t i = 0; i < m_tabLabels.size(); ++i)
                m_tabLabels[i]->setGeometry({12.0 + double(i) * cellW + 2.0, 14.0, cellW - 4.0, 26.0});
            m_title->setGeometry({20, 56, std::max(40.0, b.width - 40), 22});
            m_subtitle->setGeometry({20, 86, std::max(40.0, b.width - 40), 48});
        } else if (prio == IslandPriority::Hud) {
            m_title->setGeometry({16, 6, std::max(40.0, b.width - 32), 18});
        } else if (prio == IslandPriority::Compact) {
            m_title->setGeometry({48, 7, std::max(40.0, b.width - 62), 18});
        }
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        const ui::RectF b = localRect();
        const IslandStateMachine &st = m_owner->state();
        if (st.priority() == IslandPriority::Approval) {
            const ui::RectF denyBtn {b.width - 172, b.height - 40, 72, 28};
            const ui::RectF allowBtn {b.width - 90, b.height - 40, 74, 28};
            if (allowBtn.contains(event.position)) {
                m_owner->resolveApproval(true);
                return;
            }
            if (denyBtn.contains(event.position)) {
                m_owner->resolveApproval(false);
                return;
            }
            return;
        }
        if (st.priority() == IslandPriority::Expanded) {
            if (event.position.y >= 12.0 && event.position.y <= 42.0) {
                const double cellW = (b.width - 24.0) / double(kTabs.size());
                const int idx = int((event.position.x - 12.0) / cellW);
                if (idx >= 0 && idx < int(kTabs.size())) {
                    m_owner->toggleTab(kTabs[size_t(idx)].tab);
                    return;
                }
            }
            m_owner->state().collapseExpanded();
            m_owner->syncLabels();
            m_owner->relayout();
            return;
        }
        // Clicking Idle or Compact pill expands the Dynamic Island drawer lazily.
        m_owner->toggleTab(IslandTab::Media);
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = localRect();
        if (b.width <= 0 || b.height <= 0)
            return;

        const IslandStateMachine &st = m_owner->state();
        const double radius = st.priority() == IslandPriority::Idle || st.priority() == IslandPriority::Compact
                ? b.height / 2.0
                : 24.0;

        // Deep obsidian-glass pill body with crisp 1.4 px specular highlight rim.
        const ui::Color body = st.priority() == IslandPriority::Approval
                ? ui::Color {16, 18, 26, 242}
                : ui::Color {12, 13, 18, 224};
        const ui::Color rim = st.priority() == IslandPriority::Approval
                ? ui::Color {245, 166, 35, 228}
                : ui::Color {255, 255, 255, 68};

        painter.drawSmoothRectangle(b, radius, body, 1.4, rim);

        if (st.priority() == IslandPriority::Approval) {
            // Priority-5 Agent Approval badge + Deny/Allow action pills (never obscured by lower tiers).
            painter.fillEllipse({16, 17, 10, 10}, ui::Color {245, 166, 35, 255});
            painter.fillRoundedRect({b.width - 172, b.height - 40, 72, 28}, 14, ui::Color {255, 255, 255, 34});
            painter.fillRoundedRect({b.width - 90, b.height - 40, 74, 28}, 14, ui::Color {51, 133, 255, 248});
        } else if (st.priority() == IslandPriority::Expanded) {
            // Top tab strip chips (10 lazy views).
            const double cellW = (b.width - 24.0) / double(kTabs.size());
            for (size_t i = 0; i < kTabs.size(); ++i) {
                const bool active = kTabs[i].tab == st.activeTab();
                const ui::RectF chip {12.0 + double(i) * cellW + 2.0, 14.0, cellW - 4.0, 26.0};
                painter.fillRoundedRect(chip, 13.0,
                                        active ? ui::Color {51, 133, 255, 235} : ui::Color {255, 255, 255, 24});
            }
            // Inner glass card for active lazy drawer view.
            painter.fillRoundedRect({14, 144, b.width - 28, b.height - 158}, 14.0, ui::Color {255, 255, 255, 18});
        } else if (st.priority() == IslandPriority::Hud) {
            const double pad = 16.0;
            const double trackW = std::max(24.0, b.width - 2.0 * pad);
            painter.fillRoundedRect({pad, b.height - 14.0, trackW, 6.0}, 3.0, ui::Color {255, 255, 255, 42});
            painter.fillRoundedRect({pad, b.height - 14.0, trackW * std::clamp(st.hud().level, 0.0, 1.0), 6.0},
                                    3.0, ui::Color {255, 255, 255, 245});
        } else if (st.priority() == IslandPriority::Compact) {
            const size_t n = st.activities().size();
            for (size_t i = 0; i < n; ++i) {
                const ui::Color dot = st.activities()[i].kind == "recording"
                        ? ui::Color {255, 69, 58, 255}
                        : ui::Color {52, 199, 89, 255};
                painter.fillEllipse({14.0 + double(i) * 11.0, b.height / 2.0 - 4.0, 8.0, 8.0}, dot);
            }
        } else {
            // Idle pill: subtle nexiloop camera-sensor + live status accent dot.
            painter.fillEllipse({b.width / 2.0 - 4.0, b.height / 2.0 - 4.0, 8.0, 8.0},
                                ui::Color {32, 36, 48, 255});
            painter.fillEllipse({b.width - 18.0, b.height / 2.0 - 3.0, 6.0, 6.0},
                                ui::Color {52, 199, 89, 190});
        }
    }

private:
    IslandWindow *m_owner;
    ui::Label *m_title = nullptr;
    ui::Label *m_subtitle = nullptr;
    ui::Label *m_denyLabel = nullptr;
    ui::Label *m_allowLabel = nullptr;
    std::vector<ui::Label *> m_tabLabels;
};

IslandWindow::IslandWindow(Shell *shell)
    : m_shell(shell)
{
    // 1. Declarative Skia decoration scene overlay (click-through, behind apps, above wallpaper).
    m_sceneWindow = std::make_unique<ShellWindow>(shell, wm::WindowRole::Desktop);
    m_sceneWindow->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_sceneWindow->window()->setBackgroundColor(ui::Color {0, 0, 0, 0});
    m_sceneWindow->window()->setInputTransparent(true);
    auto sceneView = std::make_unique<SceneOverlayView>(this);
    m_sceneView = sceneView.get();
    m_sceneWindow->setContentView(std::move(sceneView));

    // 2. Dynamic Island / Notch floating OSD surface.
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->window()->setBackgroundColor(ui::Color {0, 0, 0, 0});
    auto root = std::make_unique<RootView>(this);
    m_root = root.get();
    m_window->setContentView(std::move(root));

    m_hudTimer.setSingleShot(true);
    m_hudTimer.setInterval(std::chrono::milliseconds(1800));
    m_hudTimer.onTimeout = [this] {
        m_state.clearHud();
        syncLabels();
        relayout();
    };
    m_toastTimer.setSingleShot(true);
    m_toastTimer.setInterval(std::chrono::milliseconds(2800));
    m_toastTimer.onTimeout = [this] {
        m_state.clearToast();
        syncLabels();
        relayout();
    };
    m_sceneTimer.setSingleShot(false);
    m_sceneTimer.setInterval(std::chrono::milliseconds(80));
    m_sceneTimer.onTimeout = [this] {
        if (!m_scene.active() || !m_sceneView)
            return;
        m_sceneTime += 0.08;
        m_sceneView->setTimeSeconds(m_sceneTime);
    };

    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] {
        relayout();
        relayoutScene();
    }));
    m_subscriptions.push_back(ui::Theme::changed().connect([this] { applyMaterial(); }));

    if (const std::string sp = defaultScenePath(); !sp.empty() && std::filesystem::exists(sp))
        applySceneFile(sp);

    syncLabels();
    relayout();
    applyMaterial();
    m_window->show();
}

IslandWindow::~IslandWindow()
{
    m_sceneTimer.stop();
    m_subscriptions.clear();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_window.reset();
    m_sceneWindow.reset();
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
    obj->addMethod("OpenTab", [this](const std::string &name) { openTabByName(name); });
    obj->addMethod("SetActivity", [this](const std::string &kind, const std::string &title,
                                         const std::string &subtitle) { setActivity(kind, title, subtitle); });
    obj->addMethod("ClearActivity", [this](const std::string &kind) { clearActivity(kind); });
    obj->addMethod("ShowHud", [this](const std::string &kind, const std::string &label, double level) {
        showHud(kind, label, level);
    });
    obj->addMethod("ShowToast", [this](const std::string &msg, bool warning) { showToast(msg, warning); });
    obj->addMethod("ApplyScene", [this](const std::string &path) { return applySceneFile(path); });
    obj->addMethod("ClearScene", [this] { clearScene(); });
    obj->addMethod("ReloadLook", [this] { reloadLook(); });
    obj->addMethod("Collapse", [this] {
        m_state.collapseExpanded();
        m_state.clearToast();
        m_state.clearHud();
        syncLabels();
        relayout();
    });
    obj->addMethod("ToggleControlCenter", [this] {
        if (onToggleControlCenter)
            onToggleControlCenter();
    });
    obj->addMethod("ClosePanels", [this] {
        if (onClosePanels)
            onClosePanels();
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
    syncLabels();
    relayout();
}

void IslandWindow::resolveApproval(bool approved)
{
    m_state.resolveApproval(approved);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_toastTimer.start();
    syncLabels();
    relayout();
}

void IslandWindow::toggleTab(IslandTab tab)
{
    if (m_state.activeTab() == tab)
        m_state.collapseExpanded();
    else
        m_state.openTab(tab);
    syncLabels();
    relayout();
}

void IslandWindow::openTabByName(const std::string &name)
{
    m_state.openTab(tabFromName(name));
    syncLabels();
    relayout();
}

void IslandWindow::setActivity(const std::string &kind, const std::string &title, const std::string &subtitle)
{
    m_state.upsertActivity({kind, kind, title, subtitle});
    syncLabels();
    relayout();
}

void IslandWindow::clearActivity(const std::string &kind)
{
    m_state.removeActivity(kind);
    syncLabels();
    relayout();
}

void IslandWindow::showHud(const std::string &kind, const std::string &label, double level)
{
    if (m_state.showHud(kind, label, level)) {
        m_hudTimer.start();
        syncLabels();
        relayout();
    }
}

void IslandWindow::showToast(const std::string &message, bool warning)
{
    m_state.showToast(message, warning);
    m_toastTimer.start();
    syncLabels();
    relayout();
}

bool IslandWindow::applySceneFile(const std::string &path)
{
    if (!m_scene.loadFromFile(path))
        return false;
    relayoutScene();
    m_sceneWindow->show();
    m_sceneTimer.start();
    if (m_sceneView)
        m_sceneView->setTimeSeconds(m_sceneTime);
    return true;
}

void IslandWindow::clearScene()
{
    m_scene.clear();
    m_sceneTimer.stop();
    if (m_sceneWindow)
        m_sceneWindow->hide();
}

void IslandWindow::reloadLook()
{
    applyMaterial();
    if (const std::string sp = defaultScenePath(); !sp.empty() && std::filesystem::exists(sp))
        applySceneFile(sp);
    if (m_root)
        m_root->requestPaint();
}

void IslandWindow::syncLabels()
{
    if (m_root)
        m_root->syncContent();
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
        m_root->requestPaint();
}

void IslandWindow::relayoutScene()
{
    const Shell::Output *primary = m_shell->output({});
    if (!primary || !m_sceneWindow)
        return;
    m_sceneWindow->setGeometry(primary->bounds);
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
