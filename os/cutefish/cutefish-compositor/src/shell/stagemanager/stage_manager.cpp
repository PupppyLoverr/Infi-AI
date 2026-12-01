// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/stagemanager/stage_manager.h"

#include <algorithm>
#include <chrono>

#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "wm/mru_window_tracker.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_state.h"

namespace cutefish::shell {

namespace {
constexpr int kWidth = 132;
constexpr int kCardHeight = 74;
constexpr int kGap = 8;
constexpr int kMargin = 8;
constexpr int kMaximumCards = 8;

ui::Color cardColor(uint64_t id)
{
    static constexpr ui::Color colors[] = {
        ui::Color::rgb(0x3385ff), ui::Color::rgb(0x30d158), ui::Color::rgb(0xff9f0a),
        ui::Color::rgb(0xbf5af2), ui::Color::rgb(0x64d2ff), ui::Color::rgb(0xff453a),
    };
    return colors[id % 6];
}
} // namespace

class StageManager::Strip : public ui::View
{
public:
    explicit Strip(StageManager *owner) : m_owner(owner) {}

    bool acceptsPointer() const override { return true; }

    void sync(const std::vector<wm::Window *> &windows)
    {
        while (m_labels.size() < windows.size()) {
            ui::Label *label = addChild<ui::Label>();
            label->setFontSize(10.5);
            label->setWeight(600);
            label->setColor(ui::Color{248,250,252,245});
            label->setMaximumLineCount(2);
            label->setWrap(true);
            m_labels.push_back(label);
        }
        for (size_t i = 0; i < m_labels.size(); ++i) {
            const bool use = i < windows.size();
            m_labels[i]->setVisible(use);
            if (use) {
                const double y = 10 + i * (kCardHeight + kGap);
                m_labels[i]->setText(windows[i]->title().empty() ? windows[i]->applicationId() : windows[i]->title());
                m_labels[i]->setGeometry({11, y + 42, kWidth - 22, 26});
            }
        }
        requestPaint();
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        const int row = int((event.position.y - 10) / (kCardHeight + kGap));
        m_owner->activate(row);
    }

    void paint(ui::Painter &p) override
    {
        const ui::RectF b = localRect();
        p.drawSmoothRectangle(b, 22, {8,10,16,178}, 1.0, {255,255,255,35});
        const auto &waiting = m_owner->m_waiting;
        for (size_t i = 0; i < waiting.size() && i < kMaximumCards; ++i) {
            const double y = 10 + i * (kCardHeight + kGap);
            const ui::RectF r {8, y, kWidth - 16, kCardHeight};
            p.fillRoundedRect(r, 13.0, ui::Color{255,255,255,24});
            // The live content itself remains committed in the hidden client;
            // this card is its interaction proxy. The coloured preview field
            // carries a stable per-window identity even before icons resolve.
            p.fillRoundedRect({r.x + 5, r.y + 5, r.width - 10, 34}, 9,
                              cardColor(waiting[i]->id()).withAlpha(0.78));
        }
    }

private:
    StageManager *m_owner;
    std::vector<ui::Label *> m_labels;
};

StageManager::StageManager(Shell *shell)
    : m_shell(shell)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto strip = std::make_unique<Strip>(this);
    m_strip = strip.get();
    m_window->setContentView(std::move(strip));
    m_timer.setSingleShot(false);
    m_timer.setInterval(std::chrono::milliseconds(500));
    m_timer.onTimeout = [this] { refresh(); };
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(std::chrono::milliseconds(0));
    m_refreshTimer.onTimeout = [this] { refresh(); };
    wm::WindowManager *manager = m_shell->windowManager();
    m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *) { scheduleRefresh(); }));
    m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *) { scheduleRefresh(); }));
    m_subscriptions.push_back(manager->activeWindowChanged.connect([this](wm::Window *) { scheduleRefresh(); }));
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { scheduleRefresh(); }));
    relayout();
    m_timer.start();
    refresh();
}

StageManager::~StageManager()
{
    m_timer.stop();
    m_refreshTimer.stop();
    setEnabled(false);
    m_subscriptions.clear();
    if (m_service && m_shell->bus()) m_shell->bus()->releaseName("org.nexiloop.StageManager");
    m_service.reset();
    m_window.reset();
}

bool StageManager::registerService()
{
    if (m_service) return true;
    if (!m_shell->bus()) return false;
    auto object = std::make_unique<base::dbus::Object>(m_shell->bus(), "/StageManager", "org.nexiloop.StageManager");
    object->addMethod("Enable", [this] { setEnabled(true); });
    object->addMethod("Disable", [this] { setEnabled(false); });
    object->addMethod("Toggle", [this] { setEnabled(!m_enabled); });
    if (!object->publish() || !m_shell->bus()->requestName("org.nexiloop.StageManager", base::dbus::Connection::DoNotQueue))
        return false;
    m_service = std::move(object);
    return true;
}

void StageManager::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) {
        for (wm::Window *window : m_waiting)
            window->setPresentationHidden(false);
        m_waiting.clear();
    }
    refresh();
}

std::vector<wm::Window *> StageManager::candidates() const
{
    std::vector<wm::Window *> out;
    for (wm::Window *window : m_shell->windowManager()->windows()) {
        if (!window || window->isShellWindow() || window->isPopup() || window->skipTaskbar()
            || !wm::canIncludeWindowInMruList(window) || window->state()->isMinimized() || window->isHidden())
            continue;
        out.push_back(window);
    }
    return out;
}

void StageManager::applyWindowStates()
{
    const std::vector<wm::Window *> all = candidates();
    wm::Window *active = nullptr;
    for (wm::Window *window : all) {
        if (window->isActive()) { active = window; break; }
    }
    if (!active && !all.empty()) active = all.front();
    std::vector<wm::Window *> waiting;
    if (m_enabled && active && all.size() > 1) {
        for (wm::Window *window : all) {
            if (window != active) waiting.push_back(window);
        }
    }
    if (waiting.size() > kMaximumCards) waiting.resize(kMaximumCards);
    for (wm::Window *window : m_waiting) {
        if (std::find(waiting.begin(), waiting.end(), window) == waiting.end())
            window->setPresentationHidden(false);
    }
    for (wm::Window *window : waiting)
        window->setPresentationHidden(true);
    m_waiting = waiting;
}

void StageManager::scheduleRefresh()
{
    if (!m_refreshTimer.isActive())
        m_refreshTimer.start();
}

void StageManager::refresh()
{
    if (!m_enabled) {
        if (m_strip) m_strip->sync({});
        m_window->hide();
        return;
    }
    applyWindowStates();
    if (m_waiting.empty()) {
        m_window->hide();
        if (m_strip) m_strip->sync({});
        return;
    }
    relayout();
    if (m_strip) m_strip->sync(m_waiting);
    m_window->show();
}

void StageManager::relayout()
{
    const Shell::Output *output = m_shell->output({});
    if (!output) return;
    const int rows = std::max(1, int(m_waiting.size()));
    const int height = std::min(output->bounds.height() - 92, rows * (kCardHeight + kGap) + 14);
    const int x = output->bounds.x() + 8;
    const int y = output->bounds.y() + (output->bounds.height() - height) / 2;
    m_window->setGeometry({x, y, kWidth, height});
    m_window->setBackgroundBlur({0, 0, kWidth, height}, 22, popupGlass(0.04, 0.05, 0.08, 0.56));
}

void StageManager::activate(int row)
{
    if (row < 0 || row >= int(m_waiting.size())) return;
    wm::Window *window = m_waiting[size_t(row)];
    if (!window) return;
    window->setPresentationHidden(false);
    window->activate();
    refresh();
}

} // namespace cutefish::shell
