// nexiloop: the Snap Layouts popover under a window's green button.

#include "shell/snaplayouts/snap_layouts_popover.h"

#include <algorithm>

#include "base/event_loop.h"
#include "core/main_loop.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/nexiloop/nexiloop_config.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/event.h"
#include "ui/painter.h"
#include "ui/view.h"
#include "wm/snap_layouts.h"
#include "input/seat.h"
#include "wm/window.h"
#include "wm/window_manager.h"

namespace cutefish::shell {

namespace {
const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
const ui::Color kAccent = ui::Color::rgb(0x0A84FF);

ui::RectF tileRect(size_t index)
{
    using P = SnapLayoutsPopover;
    const double x = P::kPadding + double(index % 2) * (P::kTileWidth + P::kGap);
    const double y = P::kPadding + 18 + double(index / 2) * (P::kTileHeight + P::kGap);
    return {x, y, double(P::kTileWidth), double(P::kTileHeight)};
}

ui::RectF zoneRect(const ui::RectF &tile, const wm::SnapZone &zone)
{
    const double inset = 2;
    return {tile.x + tile.width * zone.x + inset, tile.y + tile.height * zone.y + inset,
            tile.width * zone.width - 2 * inset, tile.height * zone.height - 2 * inset};
}
} // namespace

class SnapLayoutsView final : public ui::View
{
public:
    explicit SnapLayoutsView(SnapLayoutsPopover *popover)
        : m_popover(popover)
    {
        setName("snap-layouts");
    }

    static base::Size preferredSize()
    {
        using P = SnapLayoutsPopover;
        const size_t rows = (wm::snapLayouts().size() + 1) / 2;
        return base::Size(2 * P::kPadding + 2 * P::kTileWidth + P::kGap,
                          2 * P::kPadding + 18 + int(rows) * P::kTileHeight + int(rows - 1) * P::kGap);
    }

    bool acceptsPointer() const override { return true; }
    void pointerEnter() override { m_popover->setHovered(true); }
    void pointerLeave() override
    {
        setHot(-1, -1);
        m_popover->setHovered(false);
    }
    void pointerMove(const ui::PointerEvent &event) override
    {
        const auto [layout, zone] = hit(event.position);
        setHot(layout, zone);
    }
    void pointerPress(const ui::PointerEvent &event) override
    {
        const auto [layout, zone] = hit(event.position);
        if (layout >= 0)
            m_popover->apply(size_t(layout), size_t(zone));
    }

    void reset() { setHot(-1, -1); }

protected:
    void paint(ui::Painter &p) override
    {
        const ui::RectF r = localRect();
        p.fillRoundedRect(r, 14, ui::Color::rgb(0x1C1C1E).withAlpha(0.94));
        nexiloop::TextDrawer::draw(p, "Snap Layouts", {double(SnapLayoutsPopover::kPadding), 8, r.width - 24, 16}, 9,
                                   true, kWhite.withAlpha(0.6));
        const auto &layouts = wm::snapLayouts();
        for (size_t i = 0; i < layouts.size(); ++i) {
            const ui::RectF tile = tileRect(i);
            p.fillRoundedRect(tile, 7, kWhite.withAlpha(0.08));
            for (size_t z = 0; z < layouts[i].zones.size(); ++z) {
                const bool hot = int(i) == m_hotLayout && int(z) == m_hotZone;
                p.fillRoundedRect(zoneRect(tile, layouts[i].zones[z]), 4, hot ? kAccent : kWhite.withAlpha(0.28));
            }
        }
    }

private:
    std::pair<int, int> hit(const ui::PointF &point) const
    {
        const auto &layouts = wm::snapLayouts();
        for (size_t i = 0; i < layouts.size(); ++i) {
            const ui::RectF tile = tileRect(i);
            for (size_t z = 0; z < layouts[i].zones.size(); ++z)
                if (zoneRect(tile, layouts[i].zones[z]).contains(point))
                    return {int(i), int(z)};
        }
        return {-1, -1};
    }

    void setHot(int layout, int zone)
    {
        if (layout == m_hotLayout && zone == m_hotZone)
            return;
        m_hotLayout = layout;
        m_hotZone = zone;
        requestPaint();
    }

    SnapLayoutsPopover *m_popover;
    int m_hotLayout = -1;
    int m_hotZone = -1;
};

SnapLayoutsPopover::SnapLayoutsPopover(Shell *shell)
    : m_shell(shell)
    , m_dismiss(core::mainLoop())
    , m_rest(core::mainLoop())
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<SnapLayoutsView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    m_dismiss.setSingleShot(true);
    m_dismiss.onTimeout = [this] { hide(); };
    shell->windowManager()->setSnapLayoutsPrompt(
            [this](wm::Window *window, const base::Rect &anchor) { show(window, anchor); });
    m_rest.setSingleShot(true);
    m_rest.onTimeout = [this] {
        wm::Window *window = m_shell->windowManager()->windowById(m_restWindow);
        input::Seat *seat = m_shell->seat();
        if (!window || !seat || isShown())
            return;
        const base::Rect zone = toolkitZoomZone(window->bounds());
        if (zone.contains(seat->cursorPosition().toPoint()) &&
            m_shell->windowManager()->windowAt(seat->cursorPosition()) == window)
            show(window, zone);
    };
    if (input::Seat *seat = shell->seat())
        seat->addObserver(this);
}

SnapLayoutsPopover::~SnapLayoutsPopover()
{
    if (input::Seat *seat = m_shell->seat())
        seat->removeObserver(this);
    m_shell->windowManager()->setSnapLayoutsPrompt({});
}

base::Rect SnapLayoutsPopover::toolkitZoomZone(const base::Rect &windowBounds)
{
    return base::Rect(windowBounds.x() + 58, windowBounds.y() + 4, 32, 32);
}

bool SnapLayoutsPopover::drawsOwnTrafficLights(const wm::Window *window)
{
    if (!window || window->isShellWindow() || window->isPopup() || window->frame())
        return false;
    const std::string &id = window->applicationId();
    return id.rfind("cutefish-", 0) == 0 || id.rfind("nexiloop-", 0) == 0 || id.rfind("org.cutefish.", 0) == 0;
}

void SnapLayoutsPopover::onCursorPositionChanged()
{
    input::Seat *seat = m_shell->seat();
    if (!seat)
        return;
    const base::PointF at = seat->cursorPosition();
    if (isShown()) {
        // Stays while the pointer is on the button, on the popover or on its way between them.
        const base::Rect popover = m_window->geometry();
        const base::Rect bridge(std::min(m_anchor.x(), popover.x()), m_anchor.y(),
                                std::max(m_anchor.width(), popover.width()), popover.y() - m_anchor.y() + 1);
        const base::Point p = at.toPoint();
        if (m_anchor.contains(p) || popover.contains(p) || bridge.contains(p))
            m_dismiss.stop();
        else if (!m_dismiss.isActive())
            m_dismiss.start(std::chrono::milliseconds(400));
        return;
    }
    wm::Window *window = m_shell->windowManager()->windowAt(at);
    if (!drawsOwnTrafficLights(window) || !toolkitZoomZone(window->bounds()).contains(at.toPoint())) {
        m_rest.stop();
        m_restWindow = 0;
        return;
    }
    // Restart while the pointer moves inside: it has to rest.
    m_restWindow = window->id();
    m_rest.start(std::chrono::milliseconds(500));
}

void SnapLayoutsPopover::show(wm::Window *window, const base::Rect &anchor)
{
    if (!window || window->isShellWindow())
        return;
    m_windowId = window->id();
    const base::Size size = SnapLayoutsView::preferredSize();
    int x = anchor.x() + anchor.width() / 2 - size.width() / 2;
    int y = anchor.y() + anchor.height() + 6;
    if (const Shell::Output *output = m_shell->outputAt(anchor.center())) {
        m_window->setOutput(output->name);
        const base::Rect area = m_shell->workArea(*output);
        x = std::clamp(x, area.x() + 4, std::max(area.x() + 4, area.x() + area.width() - size.width() - 4));
        y = std::clamp(y, area.y() + 4, std::max(area.y() + 4, area.y() + area.height() - size.height() - 4));
    }
    m_view->reset();
    m_hovered = false;
    m_window->setGeometry(base::Rect(x, y, size.width(), size.height()));
    m_anchor = anchor;
    m_window->show();
}

void SnapLayoutsPopover::hide()
{
    m_dismiss.stop();
    m_hovered = false;
    if (m_window->isShown())
        m_window->hide();
}

bool SnapLayoutsPopover::isShown() const
{
    return m_window->isShown();
}

void SnapLayoutsPopover::setHovered(bool hovered)
{
    m_hovered = hovered;
    if (hovered)
        m_dismiss.stop();
}

bool SnapLayoutsPopover::apply(size_t layout, size_t zone)
{
    const auto &layouts = wm::snapLayouts();
    wm::Window *window = m_shell->windowManager()->windowById(m_windowId);
    // Hidden on the next loop turn: this may run inside the popover's own press.
    core::mainLoop()->post([this] { hide(); });
    if (!window || layout >= layouts.size() || zone >= layouts[layout].zones.size())
        return false;
    const wm::SnapZone &target = layouts[layout].zones[zone];
    switch (wm::snapZoneState(target)) {
    case 0:
        window->snapPrimary();
        break;
    case 1:
        window->snapSecondary();
        break;
    case 2:
        window->maximize();
        break;
    default: {
        const Shell::Output *output = m_shell->outputAt(window->bounds().center());
        if (!output)
            return false;
        window->restore();
        window->requestBounds(wm::snapZoneBounds(target, m_shell->workArea(*output)));
        break;
    }
    }
    window->activate();
    return true;
}

} // namespace cutefish::shell
