// nexiloop (W07): Snap assist.

#include "shell/snaplayouts/snap_assist.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "base/event_loop.h"
#include "core/main_loop.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/screenshot/screen_grabber.h"
#include "shell/shell_window.h"
#include "shell/stagemanager/stage_manager.h"
#include "ui/bitmap.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/window.h"
#include "wm/window_manager.h"
#include "wm/window_snap.h"
#include "wm/window_state.h"

namespace cutefish::shell {

namespace {
const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
constexpr size_t kMaxCards = 6;

bool eligible(const wm::Window *window)
{
    return window && !window->isShellWindow() && !window->isPopup() && !window->transientParent() &&
           !window->skipTaskbar() && window->targetVisibility() && !window->state()->isMinimized();
}
} // namespace

class SnapAssistView final : public ui::View
{
public:
    explicit SnapAssistView(SnapAssist *assist)
        : m_assist(assist)
    {
        setName("snap-assist");
    }

    bool acceptsPointer() const override { return true; }
    void pointerMove(const ui::PointerEvent &event) override { setHot(hit(event.position)); }
    void pointerLeave() override { setHot(-1); }
    void pointerPress(const ui::PointerEvent &event) override
    {
        const int index = hit(event.position);
        core::mainLoop()->post([assist = m_assist, index] {
            if (index >= 0)
                assist->pick(size_t(index));
            else
                assist->dismiss();
        });
    }

protected:
    void paint(ui::Painter &p) override
    {
        const ui::RectF all {0, 0, geometry().width, geometry().height};
        // The free half: a dim glass with a hairline, as Windows 11 shows it.
        p.fillRoundedRect(all.adjusted(6, 6, -6, -6), 14, ui::Color::rgb(0x101114).withAlpha(0.62));
        p.strokeRoundedRect(all.adjusted(6, 6, -6, -6), 14, kWhite.withAlpha(0.18), 1);
        const auto &cards = m_assist->cards();
        nexiloop::TextDrawer::draw(p, "Snap a window here", {0, 22, all.width, 22}, 13, true, kWhite.withAlpha(0.9),
                                   nexiloop::Align::Center);
        const std::vector<ui::RectF> rects = SnapAssist::layoutCards({all.width, all.height}, cards.size());
        for (size_t i = 0; i < cards.size() && i < rects.size(); ++i) {
            const SnapAssist::Card &card = cards[i];
            const ui::RectF r = rects[i];
            const bool hot = int(i) == m_hot;
            const ui::RectF pic {r.x, r.y, r.width, r.height - 26};
            p.drawShadow(pic, 10, 14, ui::Color::rgb(0).withAlpha(0.5), {0, 6});
            if (!card.picture.isNull()) {
                // Fit the picture in the card, centred.
                const double s = std::min(pic.width / card.picture.width(), pic.height / card.picture.height());
                const double w = card.picture.width() * s, h = card.picture.height() * s;
                p.save();
                p.clipRoundedRect(pic, 10);
                p.fillRect(pic, ui::Color::rgb(0x1C1C1E));
                p.drawImage(card.picture, {pic.x + (pic.width - w) / 2, pic.y + (pic.height - h) / 2, w, h});
                p.restore();
            } else {
                p.fillRoundedRect(pic, 10, ui::Color::rgb(0x2C2C2E));
                p.fillRoundedRect({pic.x, pic.y, pic.width, 22}, 10, ui::Color::rgb(0x3A3A3C));
                nexiloop::TextDrawer::draw(p, card.app, {pic.x + 8, pic.y + pic.height / 2 - 9, pic.width - 16, 18}, 11,
                                           false, kWhite.withAlpha(0.7), nexiloop::Align::Center);
            }
            if (hot)
                p.strokeRoundedRect(pic.adjusted(-3, -3, 3, 3), 12, ui::Color::rgb(0x0A84FF), 3);
            nexiloop::TextDrawer::draw(p, card.title.empty() ? card.app : card.title,
                                       {r.x, r.y + r.height - 20, r.width, 18}, 10.5, true, kWhite.withAlpha(0.95),
                                       nexiloop::Align::Center);
        }
    }

private:
    int hit(const ui::PointF &point) const
    {
        const std::vector<ui::RectF> rects =
                SnapAssist::layoutCards({geometry().width, geometry().height}, m_assist->cards().size());
        for (size_t i = 0; i < rects.size(); ++i)
            if (rects[i].contains(point))
                return int(i);
        return -1;
    }
    void setHot(int index)
    {
        if (index == m_hot)
            return;
        m_hot = index;
        requestPaint();
    }

    SnapAssist *m_assist;
    int m_hot = -1;
};

std::vector<ui::RectF> SnapAssist::layoutCards(const ui::SizeF &size, size_t count)
{
    std::vector<ui::RectF> rects;
    if (count == 0)
        return rects;
    const size_t cols = count <= 2 ? count : (count <= 4 ? 2 : 3);
    const size_t rows = (count + cols - 1) / cols;
    const double pad = 28, gap = 22, top = 60;
    const double cellW = (size.width - 2 * pad - gap * double(cols - 1)) / double(cols);
    const double maxH = (size.height - top - pad - gap * double(rows - 1)) / double(rows);
    // 16:10 pictures plus a title line.
    const double cardW = std::min(cellW, (maxH - 26) * 1.6);
    const double cardH = cardW / 1.6 + 26;
    const double blockH = cardH * double(rows) + gap * double(rows - 1);
    const double y0 = top + std::max(0.0, (size.height - top - pad - blockH) / 2);
    for (size_t i = 0; i < count; ++i) {
        const size_t r = i / cols, c = i % cols;
        const size_t inRow = std::min(cols, count - r * cols);
        const double rowW = cardW * double(inRow) + gap * double(inRow - 1);
        const double x0 = (size.width - rowW) / 2;
        rects.push_back({x0 + double(c) * (cardW + gap), y0 + double(r) * (cardH + gap), cardW, cardH});
    }
    return rects;
}

SnapAssist::SnapAssist(Shell *shell, std::unique_ptr<ScreenGrabber> grabber)
    : m_shell(shell)
    , m_grabber(std::move(grabber))
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->setPanelBehavior(wm::PanelBehavior::StayAbove);
    auto view = std::make_unique<SnapAssistView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));

    wm::WindowManager *manager = shell->windowManager();
    m_subscriptions.push_back(manager->windowSnapped.connect([this](wm::Window *window, bool primary) {
        if (m_picking)
            return;
        const uint64_t id = window->id();
        // After the snap has settled.
        core::mainLoop()->post([this, id, primary] {
            if (wm::Window *w = m_shell->windowManager()->windowById(id))
                offer(w, primary);
        });
    }));
    m_subscriptions.push_back(manager->activeWindowChanged.connect([this](wm::Window *window) {
        if (isShown() && window && window->id() != m_snapped && !window->isShellWindow())
            dismiss();
    }));
    m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *window) {
        if (!isShown())
            return;
        const uint64_t id = window->id();
        if (id == m_snapped) {
            dismiss();
            return;
        }
        m_cards.erase(std::remove_if(m_cards.begin(), m_cards.end(), [id](const Card &c) { return c.window == id; }),
                      m_cards.end());
        if (m_cards.empty())
            dismiss();
        else
            m_view->requestPaint();
    }));
}

SnapAssist::~SnapAssist() = default;

bool SnapAssist::isShown() const
{
    return m_window && m_window->isShown();
}

void SnapAssist::offer(wm::Window *snapped, bool primary)
{
    if (!nexiloop::Config::instance().flag("WindowManager/SnapAssist", true))
        return;
    const Shell::Output *output = m_shell->outputAt(snapped->bounds().center());
    if (!output)
        return;
    m_cards.clear();
    for (wm::Window *window : m_shell->windowManager()->windows()) {
        if (window == snapped || !eligible(window))
            continue;
        if (m_shell->outputAt(window->bounds().center()) != output)
            continue;
        Card card;
        card.window = window->id();
        card.title = window->title();
        card.app = window->applicationId();
        m_cards.push_back(std::move(card));
    }
    // Most recently stacked first.
    std::reverse(m_cards.begin(), m_cards.end());
    if (m_cards.size() > kMaxCards)
        m_cards.resize(kMaxCards);
    if (m_cards.empty()) {
        dismiss();
        return;
    }
    m_snapped = snapped->id();
    m_freeIsPrimary = !primary;
    const base::Rect area = m_shell->workArea(*output);
    const base::Rect free = wm::snapBounds(primary ? wm::SnapType::Secondary : wm::SnapType::Primary, area);
    m_window->setOutput(output->name);
    m_window->setGeometry(free);
    if (!m_window->isShown())
        m_window->show();
    m_view->requestPaint();
    const uint64_t generation = ++m_generation;
    if (!m_grabber)
        return;
    for (const Card &card : m_cards) {
        wm::Window *window = m_shell->windowManager()->windowById(card.window);
        if (!window)
            continue;
        const uint64_t id = card.window;
        // The window drawn offscreen by the compositor (no capture protocol); under software
        // rendering the read-back waits for an output frame and the grabs run one after another, so the
        // last card may wait tens of seconds (TCG).
        m_grabber->grabWindowWithin(window, false, std::chrono::milliseconds(60000),
                                    [this, id, generation](std::vector<ui::Bitmap> images) {
            if (generation != m_generation || images.empty() || images.front().isNull())
                return;
            const ui::Bitmap &shot = images.front();
            const double scale = std::min(1.0, 520.0 / std::max(1, shot.width()));
            const ui::Bitmap small =
                    shot.scaled(std::max(1, int(shot.width() * scale)), std::max(1, int(shot.height() * scale)));
            for (Card &card : m_cards)
                if (card.window == id)
                    card.picture = StageManager::imageOf(small);
            if (m_view)
                m_view->requestPaint();
        });
    }
}

void SnapAssist::pick(size_t index)
{
    if (index >= m_cards.size())
        return;
    wm::Window *window = m_shell->windowManager()->windowById(m_cards[index].window);
    const bool freePrimary = m_freeIsPrimary;
    dismiss();
    if (!window)
        return;
    m_picking = true;
    window->restore();
    if (freePrimary)
        window->snapPrimary();
    else
        window->snapSecondary();
    m_picking = false;
    window->activate();
}

void SnapAssist::dismiss()
{
    ++m_generation;
    m_cards.clear();
    m_snapped = 0;
    if (m_window && m_window->isShown())
        m_window->hide();
}

} // namespace cutefish::shell
