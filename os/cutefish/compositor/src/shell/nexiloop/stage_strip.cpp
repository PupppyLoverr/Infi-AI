// Copyright 2026 nexiloop
// BSD-3-Clause

#include "shell/nexiloop/stage_strip.h"

#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "wm/window.h"
#include "wm/window_manager.h"

#include <algorithm>
#include <cmath>

namespace cutefish::shell {

namespace {
constexpr int kWidth = 168;
constexpr int kCardH = 72;
constexpr int kGap = 10;
} // namespace

class StageStrip::Card : public ui::View
{
public:
    Card(StageStrip *strip, uint64_t id, std::string title)
        : m_strip(strip)
        , m_id(id)
    {
        setName("stage-card");
        m_label = addChild<ui::Label>(std::move(title));
        m_label->setFontSize(12);
        m_label->setColor(ui::Color {20, 20, 24, 255});
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        m_label->setGeometry({12, 28, std::max(0.0, geometry().width - 20), 20});
    }

    void paint(ui::Painter &painter) override
    {
        painter.save();
        const ui::RectF rect = localRect();
        painter.rotate(-8, {rect.width / 2, rect.height / 2});
        painter.fillRoundedRect(rect.adjusted(6, 4, -6, -8), 14, ui::Color {255, 255, 255, 210});
        painter.strokeRoundedRect(rect.adjusted(6, 4, -6, -8), 14, ui::Color {255, 255, 255, 255}, 1);
        painter.restore();
    }

    void pointerPress(const ui::PointerEvent &) override
    {
        wm::WindowManager *manager = m_strip->m_shell->windowManager();
        if (!manager)
            return;
        wm::Window *window = manager->windowById(m_id);
        if (!window)
            return;
        window->activate();
        manager->raise(window);
    }

private:
    StageStrip *m_strip;
    uint64_t m_id;
    ui::Label *m_label;
};

StageStrip::StageStrip(Shell *shell)
    : m_shell(shell)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setPanelBehavior(wm::PanelBehavior::StayAbove);
    auto root = std::make_unique<ui::View>();
    root->setName("stage-strip");
    m_root = root.get();
    m_window->setContentView(std::move(root));
    if (wm::WindowManager *manager = shell->windowManager()) {
        m_notes.push_back(manager->windowAdded.connect([this](wm::Window *) { rebuild(); }));
        m_notes.push_back(manager->windowRemoved.connect([this](wm::Window *) { rebuild(); }));
        m_notes.push_back(manager->activeWindowChanged.connect([this](wm::Window *) { rebuild(); }));
    }
    m_notes.push_back(shell->outputsChanged.connect([this] { place(); }));
    rebuild();
}

StageStrip::~StageStrip()
{
    m_notes.clear();
    m_window.reset();
}

void StageStrip::rebuild()
{
    // Showing the strip adds a window, which asks for another rebuild.
    if (m_updating)
        return;
    m_updating = true;
    std::vector<std::unique_ptr<ui::View>> retired;
    while (!m_root->children().empty())
        retired.push_back(m_root->takeChild(m_root->children().back().get()));
    wm::WindowManager *manager = m_shell->windowManager();
    int shown = 0;
    if (manager) {
        for (wm::Window *window : manager->windows()) {
            if (!window || window->role() != wm::WindowRole::Normal)
                continue;
            const std::string title = window->title().empty() ? window->applicationId() : window->title();
            auto *card = m_root->addChild<Card>(this, window->id(), title.empty() ? "Window" : title);
            card->setGeometry({8, double(12 + shown * (kCardH + kGap)), double(kWidth - 16), double(kCardH)});
            ++shown;
        }
    }
    if (shown == 0) {
        auto *empty = m_root->addChild<ui::Label>("Stage");
        empty->setFontSize(13);
        empty->setColor(ui::Color {255, 255, 255, 230});
        empty->setGeometry({16, 16, kWidth - 32, 24});
        shown = 1;
    }
    const int height = std::max(80, 12 + shown * (kCardH + kGap));
    m_window->setSize({kWidth, height});
    render::GlassParams glass = popupGlass(0.96, 0.96, 0.97, 0.45);
    glass.rim = glassFixed(1.4);
    m_window->setBackgroundBlur(base::Rect(0, 0, kWidth, height), 24, glass);
    place();
    if (!m_window->isShown())
        m_window->show();
    m_updating = false;
}

void StageStrip::place()
{
    const Shell::Output *output = m_shell->output({});
    if (!output) {
        m_window->setPosition({8, 40});
        return;
    }
    const base::Rect area = m_shell->workArea(*output);
    m_window->setPosition({area.x() + 8, area.y() + 8});
}

} // namespace cutefish::shell
