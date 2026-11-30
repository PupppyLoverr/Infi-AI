// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island.h"

#include <algorithm>
#include <cmath>

#include "base/dbus.h"
#include "base/logging.h"
#include "core/main_loop.h"
#include "shell/menubar/mpris.h"
#include "shell/nexiloop/look.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/animation.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "wm/window.h"

namespace cutefish::shell {

namespace dbus = base::dbus;

static const base::LogCategory cfIsland("nexiloop.shell.island");

static bool playing(const MprisPlayer *player)
{
    return player && player->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

// The drawn body: a black capsule that grows between the states, with the
// player or the newest activity inside.
class IslandView : public ui::View
{
public:
    explicit IslandView(Island *island)
        : m_island(island)
    {
        m_title = addChild<ui::Label>();
        m_title->setWeight(600);
        m_title->setFontSize(15);
        m_title->setColor(ui::Color::rgb(0xFFFFFF));
        m_title->setElide(ui::Label::Elide::Right);
        m_detail = addChild<ui::Label>();
        m_detail->setFontSize(13);
        m_detail->setColor(ui::Color {255, 255, 255, 150});
        m_detail->setElide(ui::Label::Elide::Right);
        m_compact = addChild<ui::Label>();
        m_compact->setFontSize(12);
        m_compact->setWeight(600);
        m_compact->setColor(ui::Color::rgb(0xFFFFFF));
        m_compact->setElide(ui::Label::Elide::Right);
        m_art = addChild<ui::ImageView>();
        m_art->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
        m_art->setCornerRadius(10);
    }

    bool acceptsPointer() const override { return true; }
    void pointerEnter() override { m_island->pointerEntered(); }
    void pointerLeave() override { m_island->pointerLeft(); }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;
        if (m_island->state() != Island::State::Open) {
            m_island->open();
            return;
        }
        MprisPlayer *player = m_island->players()->current();
        if (!player)
            return;
        for (int i = 0; i < 3; ++i) {
            if (!buttonRect(i).contains(event.position))
                continue;
            if (i == 0)
                player->previous();
            else if (i == 1)
                player->playPause();
            else
                player->next();
            return;
        }
    }

    // Grows the body from what is drawn towards `width` × `height`.
    void animateTo(double width, double height)
    {
        m_fromW = m_width;
        m_fromH = m_height;
        m_toW = width;
        m_toH = height;
        if (!window() || !m_island->window() || !m_island->window()->isShown()) {
            setSizeNow(width, height);
            return;
        }
        if (!m_animation) {
            m_animation = std::make_unique<ui::Animation>(window());
            m_animation->setDuration(std::chrono::milliseconds(280));
            m_animation->onUpdate = [this](double t) {
                setSizeNow(m_fromW + (m_toW - m_fromW) * t, m_fromH + (m_toH - m_fromH) * t);
            };
        }
        m_animation->stop();
        // Opening springs out; closing settles in.
        m_animation->setEasing(height > m_height ? ui::Animation::Easing::OutCubic
                                                 : ui::Animation::Easing::InOutQuad);
        m_animation->start();
    }

    void setSizeNow(double width, double height)
    {
        m_width = width;
        m_height = height;
        if (onBodyChanged)
            onBodyChanged();
        requestLayout();
        requestPaint();
    }

    ui::RectF body() const
    {
        return {(localRect().width - m_width) / 2, 0, m_width, m_height};
    }

    void refresh()
    {
        const Island::State state = m_island->state();
        MprisPlayer *player = m_island->players()->current();
        const auto &activities = m_island->activities();
        std::string title, detail, art;
        if (!activities.empty()) {
            title = activities.back().title;
            detail = activities.back().detail;
        } else if (player) {
            title = player->title();
            detail = player->artist();
            art = player->artUrl();
            if (art.rfind("file://", 0) == 0)
                art = art.substr(7);
        }
        m_title->setText(title);
        m_detail->setText(detail);
        m_compact->setText(state == Island::State::Activity ? title : std::string());
        m_art->setSource(art);
        m_title->setVisible(state == Island::State::Open);
        m_detail->setVisible(state == Island::State::Open);
        m_compact->setVisible(state == Island::State::Activity);
        m_art->setVisible(state == Island::State::Open && !art.empty());
        m_showsPlayer = player && activities.empty();
        requestLayout();
        requestPaint();
    }

    std::function<void()> onBodyChanged;

protected:
    void layout() override
    {
        const ui::RectF b = body();
        const double pad = 18;
        const double artSize = m_art->isVisible() ? 72 : 0;
        m_art->setGeometry({b.x + pad, b.y + 34, artSize, artSize});
        const double textX = b.x + pad + (artSize > 0 ? artSize + 14 : 0);
        const double textW = std::max(0.0, b.x + b.width - pad - textX);
        m_title->setGeometry({textX, b.y + 40, textW, 22});
        m_detail->setGeometry({textX, b.y + 64, textW, 20});
        m_compact->setGeometry({b.x + 34, b.y + (b.height - 18) / 2, std::max(0.0, b.width - 68), 18});
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = body();
        if (b.width <= 0 || b.height <= 0)
            return;
        const double radius = std::min(b.height / 2, 26.0);
        // Over glass the body is a tint the compositor draws; otherwise solid
        // black, as a camera housing is.
        if (nexiloop::materialFor(nexiloop::Surface::Notch) == nexiloop::Material::Normal)
            painter.fillRoundedRect(b, radius, ui::Color::rgb(0x000000));

        const Island::State state = m_island->state();
        if (state == Island::State::Activity) {
            // A live dot (green while playing, the accent for other activity).
            const ui::Color dot = m_showsPlayer ? ui::Color::rgb(0x35C759) : ui::Color::rgb(0x3385FF);
            painter.fillEllipse({b.x + 14, b.y + b.height / 2 - 4, 8, 8}, dot);
            if (m_showsPlayer)
                paintBars(painter, {b.x + b.width - 30, b.y + b.height / 2 - 7, 16, 14});
        }
        if (state == Island::State::Open && m_showsPlayer) {
            for (int i = 0; i < 3; ++i)
                paintButton(painter, i, buttonRect(i));
        }
    }

private:
    ui::RectF buttonRect(int index) const
    {
        const ui::RectF b = body();
        const double size = 34;
        const double gap = 22;
        const double total = 3 * size + 2 * gap;
        const double x = b.x + (b.width - total) / 2 + index * (size + gap);
        return {x, b.y + b.height - size - 16, size, size};
    }

    void paintBars(ui::Painter &painter, ui::RectF rect)
    {
        const double heights[] = {0.55, 1.0, 0.7, 0.85};
        const double w = rect.width / 7;
        for (int i = 0; i < 4; ++i) {
            const double h = rect.height * heights[i];
            painter.fillRoundedRect({rect.x + i * 2 * w, rect.y + rect.height - h, w, h}, w / 2,
                                    ui::Color::rgb(0x35C759));
        }
    }

    void paintButton(ui::Painter &painter, int index, ui::RectF r)
    {
        const ui::Color white = ui::Color::rgb(0xFFFFFF);
        const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
        ui::Path path;
        const auto triangle = [&](double x, double dir) {
            path.moveTo(x, cy - 8);
            path.lineTo(x + dir * 12, cy);
            path.lineTo(x, cy + 8);
            path.close();
        };
        if (index == 1) {
            if (playing(m_island->players()->current())) {
                painter.fillRoundedRect({cx - 8, cy - 9, 5, 18}, 1.5, white);
                painter.fillRoundedRect({cx + 3, cy - 9, 5, 18}, 1.5, white);
                return;
            }
            triangle(cx - 5, 1);
        } else if (index == 0) {
            triangle(cx, -1);
            triangle(cx + 10, -1);
        } else {
            triangle(cx - 10, 1);
            triangle(cx, 1);
        }
        painter.fillPath(path, white);
    }

    Island *m_island;
    ui::Label *m_title;
    ui::Label *m_detail;
    ui::Label *m_compact;
    ui::ImageView *m_art;
    bool m_showsPlayer = false;
    double m_width = Island::kIdleWidth;
    double m_height = Island::kIdleHeight;
    double m_fromW = 0, m_fromH = 0, m_toW = 0, m_toH = 0;
    std::unique_ptr<ui::Animation> m_animation;
};

Island::Island(Shell *shell, base::dbus::Connection *bus)
    : m_shell(shell)
    , m_bus(bus)
    , m_hoverTimer(core::mainLoop())
    , m_closeTimer(core::mainLoop())
{
    m_players = std::make_unique<MprisManager>(bus);
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<IslandView>(this);
    m_view = view.get();
    m_view->onBodyChanged = [this] { applyMaterial(); };
    m_window->setContentView(std::move(view));
    m_window->setSize(base::Size(int(kOpenWidth), int(kOpenHeight)));

    m_hoverTimer.setSingleShot(true);
    m_hoverTimer.setInterval(kHoverDelay);
    m_hoverTimer.onTimeout = [this] { open(); };
    m_closeTimer.setSingleShot(true);
    m_closeTimer.setInterval(kCloseDelay);
    m_closeTimer.onTimeout = [this] { close(); };

    const auto follow = [this] {
        m_playerSubscriptions.clear();
        if (MprisPlayer *player = m_players->current()) {
            m_playerSubscriptions.push_back(player->changed.connect([this] { setState(m_state == State::Open ? State::Open : restingState()); }));
            m_playerSubscriptions.push_back(player->playbackStatusChanged.connect([this] {
                setState(m_state == State::Open ? State::Open : restingState());
            }));
        }
        setState(m_state == State::Open ? State::Open : restingState());
    };
    m_subscriptions.push_back(m_players->currentChanged.connect(follow));
    m_subscriptions.push_back(m_players->currentPlayerChanged.connect(follow));
    // Shown once there is a display to place it on.
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(nexiloop::changed().connect([this] {
        applyMaterial();
        m_view->requestPaint();
    }));

    place();
    follow();
}

Island::~Island()
{
    m_subscriptions.clear();
    m_playerSubscriptions.clear();
    if (m_service && m_bus)
        m_bus->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_window.reset();
}

bool Island::registerService()
{
    if (m_service)
        return true;
    if (!m_bus)
        return false;
    auto object = std::make_unique<dbus::Object>(m_bus, "/Island", "org.nexiloop.Island");
    object->addMethod("Post", [this](const std::string &id, const std::string &title, const std::string &detail) {
        post(id, title, detail);
    });
    object->addMethod("Clear", [this](const std::string &id) { clear(id); });
    object->addMethod("Open", [this] { open(); });
    object->addMethod("Close", [this] { close(); });
    if (!object->publish() || !m_bus->requestName("org.nexiloop.Island", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(object);
    return true;
}

Island::State Island::restingState() const
{
    if (!m_activities.empty() || playing(m_players->current()))
        return State::Activity;
    return State::Idle;
}

void Island::setState(State state)
{
    m_state = state;
    switch (state) {
    case State::Idle:
        m_view->animateTo(kIdleWidth, kIdleHeight);
        break;
    case State::Activity:
        m_view->animateTo(kActivityWidth, kIdleHeight);
        break;
    case State::Open:
        m_view->animateTo(kOpenWidth, kOpenHeight);
        break;
    }
    m_view->refresh();
}

void Island::open()
{
    m_closeTimer.stop();
    setState(State::Open);
}

void Island::close()
{
    m_hoverTimer.stop();
    setState(restingState());
}

void Island::post(const std::string &id, const std::string &title, const std::string &detail)
{
    auto it = std::find_if(m_activities.begin(), m_activities.end(), [&](const Activity &a) { return a.id == id; });
    if (it != m_activities.end())
        m_activities.erase(it);
    m_activities.push_back({id, title, detail});
    setState(m_state == State::Open ? State::Open : restingState());
}

void Island::clear(const std::string &id)
{
    std::erase_if(m_activities, [&](const Activity &a) { return a.id == id; });
    setState(m_state == State::Open ? State::Open : restingState());
}

void Island::pointerEntered()
{
    m_closeTimer.stop();
    if (m_state != State::Open)
        m_hoverTimer.start();
}

void Island::pointerLeft()
{
    m_hoverTimer.stop();
    if (m_state == State::Open)
        m_closeTimer.start();
}

base::Rect Island::bodyRect(double width, double height) const
{
    const base::Size size = m_window->size();
    return base::Rect(int(std::floor((size.width() - width) / 2)), 0, int(std::ceil(width)), int(std::ceil(height)));
}

void Island::place()
{
    const Shell::Output *output = m_shell->output({});
    if (!output) {
        if (m_window->isShown())
            m_window->hide();
        return;
    }
    const int width = int(kOpenWidth);
    const int height = int(kOpenHeight);
    const base::Rect bounds = output->bounds;
    m_window->setGeometry(base::Rect(bounds.x() + (bounds.width() - width) / 2, bounds.y() + int(kTopGap), width,
                                     height));
    applyMaterial();
    if (!m_window->isShown())
        m_window->show();
}

void Island::applyMaterial()
{
    const ui::RectF body = m_view->body();
    const base::Rect rect(int(std::floor(body.x)), int(std::floor(body.y)), int(std::ceil(body.width)),
                          int(std::ceil(body.height)));
    // Only the body takes the pointer; the menu bar keeps its clicks around it.
    m_window->setInputRegion(base::Region(rect));
    const int radius = int(std::min(body.height / 2, 26.0));
    if (nexiloop::materialFor(nexiloop::Surface::Notch) == nexiloop::Material::Normal) {
        m_window->setBackgroundBlur(base::Rect(), 0);
        return;
    }
    m_window->setBackgroundBlur(rect, radius, popupGlass(0.05, 0.05, 0.06, 0.55, nexiloop::Surface::Notch));
}

} // namespace cutefish::shell
