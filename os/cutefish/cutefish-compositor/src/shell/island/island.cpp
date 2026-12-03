// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island.h"

#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "base/dbus.h"
#include "base/json.h"
#include "base/logging.h"
#include "base/paths.h"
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
namespace fs = std::filesystem;

static const base::LogCategory cfIsland("nexiloop.shell.island");

static bool playing(const MprisPlayer *player)
{
    return player && player->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

namespace {

const ui::Color kWhite = ui::Color::rgb(0xFFFFFF);
const ui::Color kAccent = ui::Color::rgb(0x0A84FF);
const ui::Color kGreen = ui::Color::rgb(0x30D158);
const ui::Color kOrange = ui::Color::rgb(0xFF9F0A);
const ui::Color kRed = ui::Color::rgb(0xFF453A);
const ui::Color kViolet = ui::Color::rgb(0xBF5AF2);

ui::Color ink(double alpha)
{
    return kWhite.withAlpha(alpha);
}

std::string twoDigits(int value)
{
    return value < 10 ? "0" + std::to_string(value) : std::to_string(value);
}

std::string clockText(int seconds)
{
    if (seconds < 0)
        seconds = 0;
    return twoDigits(seconds / 60) + ":" + twoDigits(seconds % 60);
}

ui::Path ringPath(const ui::RectF &bounds, double startDeg, double sweepDeg)
{
    ui::Path p;
    p.arcTo(bounds, startDeg, sweepDeg);
    return p;
}

ui::Path wavePath(const ui::RectF &bounds, double startX, double height, double radius)
{
    ui::Path p;
    p.arcTo({bounds.x + startX - radius, bounds.y + height / 2 - radius, radius * 2, radius * 2}, -50, 100);
    return p;
}

std::string trim(const std::string &s)
{
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        --b;
    return s.substr(a, b - a);
}

std::string shelfDirectory()
{
    return base::paths::dataHome() + "/nexiloop/shelf";
}

std::string configDirectory()
{
    return base::paths::configHome() + "/nexiloop";
}

std::string approvalsDirectory()
{
    return base::paths::runtimeDirectory() + "/nexiloop-approvals";
}

} // namespace

// Desktop wallpaper overlay hosting the declarative Skia DecorationScene.
class Island::SceneOverlayView final : public ui::View
{
public:
    explicit SceneOverlayView(Island *island)
        : m_island(island)
    {
    }

protected:
    void paint(ui::Painter &painter) override
    {
        if (m_island->m_scene.active())
            m_island->m_scene.paint(painter, localRect(), m_island->m_sceneTime);
    }

private:
    Island *m_island;
};

// The drawn body with concave top ears, Tri-Island wings, HUD, P4 Reply,
// P5 Approval, lazy per-tab widget containers, and the detached bottom
// pill switcher.
class IslandView : public ui::View
{
public:
    static constexpr int kSwitcherCount = 9;

    explicit IslandView(Island *island)
        : m_island(island)
    {
        // Only core / resting labels are allocated up front; expanded drawer
        // tabs are created lazily on first open/switch.
        m_compact = makeLabel(12, 600, 1.0, ui::Label::TextAlignment::Center);
        m_title = makeLabel(16, 600, 1.0);
        m_artist = makeLabel(12, 400, 0.62);
        m_elapsed = makeLabel(10, 500, 0.55);
        m_length = makeLabel(10, 500, 0.55, ui::Label::TextAlignment::Right);

        m_peekHeading = makeLabel(9, 600, 0.45);
        m_peekHeading->setText("LIVE ACTIVITIES");
        for (int i = 0; i < 2; ++i) {
            m_peekTitle[i] = makeLabel(12, 600, 0.95);
            m_peekDetail[i] = makeLabel(10, 400, 0.55, ui::Label::TextAlignment::Right);
        }

        m_hudValue = makeLabel(20, 600, 0.96);
        m_hudKind = makeLabel(10, 600, 0.55);

        m_approvalHeader = makeLabel(10, 700, 0.92);
        m_approvalSummary = makeLabel(14, 600, 0.96);
        m_approvalReason = makeLabel(11, 400, 0.65);
        m_approvalDeny = makeLabel(12, 600, 0.95, ui::Label::TextAlignment::Center);
        m_approvalDeny->setText("Deny");
        m_approvalAllow = makeLabel(12, 600, 0.98, ui::Label::TextAlignment::Center);
        m_approvalAllow->setText("Allow");

        m_replyHeader = makeLabel(11, 600, 0.90);
        m_replyBody = makeLabel(12, 400, 0.72);
        static const char *const kQuickReplies[3] = {"On my way", "Thanks!", "Call soon"};
        for (int i = 0; i < 3; ++i) {
            m_replyChips[i] = makeLabel(11, 600, 0.92, ui::Label::TextAlignment::Center);
            m_replyChips[i]->setText(kQuickReplies[i]);
        }

        static const char *const kSwitchNames[kSwitcherCount] = {
                "Dash", "Media", "Shelf", "Clip", "Cal", "Tools", "Mix", "Usage", "Ask"};
        for (int i = 0; i < kSwitcherCount; ++i) {
            m_switcherLabels[i] = makeLabel(10, 600, 0.68, ui::Label::TextAlignment::Center);
            m_switcherLabels[i]->setText(kSwitchNames[i]);
        }

        m_toastLabel = makeLabel(11, 600, 0.96, ui::Label::TextAlignment::Center);

        m_art = addChild<ui::ImageView>();
        m_art->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
        m_art->setCornerRadius(16);
        m_art->setVisible(false);
    }

    static Island::Tab switcherTabAt(int idx)
    {
        static constexpr Island::Tab kOrder[kSwitcherCount] = {
                Island::Tab::Dashboard, Island::Tab::Media,  Island::Tab::Shelf,
                Island::Tab::Clipboard, Island::Tab::Calendar, Island::Tab::Tools,
                Island::Tab::Mixer,     Island::Tab::Usage,  Island::Tab::Spotlight,
        };
        return kOrder[std::clamp(idx, 0, kSwitcherCount - 1)];
    }

    bool hasLazyTabAllocated(Island::Tab tab) const
    {
        switch (tab) {
        case Island::Tab::Media: return m_mediaTab != nullptr;
        case Island::Tab::Calendar: return m_calendarTab != nullptr;
        case Island::Tab::Clipboard: return m_clipboardTab != nullptr;
        case Island::Tab::Tools: return m_toolsTab != nullptr;
        case Island::Tab::Usage: return m_usageTab != nullptr;
        case Island::Tab::Dashboard: return m_dashboardTab != nullptr;
        case Island::Tab::Shelf: return m_shelfTab != nullptr;
        case Island::Tab::Mixer: return m_mixerTab != nullptr;
        case Island::Tab::Spotlight: return m_spotlightTab != nullptr;
        case Island::Tab::Count: break;
        }
        return false;
    }

    int lazyAllocatedTabCount() const
    {
        int count = 0;
        for (int i = 0; i < int(Island::Tab::Count); ++i)
            count += hasLazyTabAllocated(static_cast<Island::Tab>(i));
        return count;
    }

    bool acceptsPointer() const override { return true; }
    void pointerEnter() override { m_island->pointerEntered(); }
    void pointerLeave() override { m_island->pointerLeft(); }

    void pointerRelease(const ui::PointerEvent &event) override
    {
        if (event.button != ui::MouseButton::Left)
            return;

        if (m_island->state() == Island::State::Approval) {
            if (m_denyRect.contains(event.position)) {
                m_island->resolveApproval(false);
                return;
            }
            if (m_allowRect.contains(event.position)) {
                m_island->resolveApproval(true);
                return;
            }
            return;
        }

        if (m_island->state() == Island::State::Reply) {
            for (int i = 0; i < 3; ++i) {
                if (m_replyChipRects[i].contains(event.position)) {
                    m_island->sendReply(m_replyChips[i]->text());
                    return;
                }
            }
            m_island->close();
            return;
        }

        if (m_island->state() != Island::State::Open) {
            if (m_island->state() == Island::State::Activity && m_showsPlayer) {
                MprisPlayer *player = m_island->players()->current();
                for (int i = 0; i < 3; ++i) {
                    if (player && m_transportRects[i].contains(event.position)) {
                        if (i == 0) player->previous();
                        else if (i == 1) player->playPause();
                        else player->next();
                        return;
                    }
                }
            }
            m_island->open();
            return;
        }

        for (int i = 0; i < kSwitcherCount; ++i) {
            if (m_switcherRects[i].contains(event.position)) {
                m_island->setTab(switcherTabAt(i));
                return;
            }
        }

        switch (m_island->tab()) {
        case Island::Tab::Media: {
            MprisPlayer *player = m_island->players()->current();
            for (int i = 0; i < 3; ++i) {
                if (m_transportRects[i].contains(event.position) && player) {
                    if (i == 0) player->previous();
                    else if (i == 1) player->playPause();
                    else player->next();
                    return;
                }
            }
            if (m_paneQueueRect.contains(event.position)) {
                m_pane = Pane::Queue;
                refresh();
                return;
            }
            if (m_paneLyricsRect.contains(event.position)) {
                m_pane = Pane::Lyrics;
                refresh();
                return;
            }
            break;
        }
        case Island::Tab::Tools:
            if (m_pomodoroStartRect.contains(event.position))
                m_island->togglePomodoro();
            else if (m_pomodoroResetRect.contains(event.position))
                m_island->resetPomodoro();
            else if (m_storageActionRect.contains(event.position))
                m_island->cleanCache();
            refresh();
            return;
        case Island::Tab::Dashboard:
            for (size_t i = 0; i < m_widgetCardRects.size(); ++i) {
                if (m_widgetCardRects[i].contains(event.position)) {
                    m_island->toggleWidget(i);
                    refresh();
                    return;
                }
            }
            break;
        case Island::Tab::Shelf:
            for (size_t i = 0; i < m_shelfCardRects.size(); ++i) {
                if (m_shelfCardRects[i].contains(event.position)) {
                    m_island->toggleShelfSelection(i);
                    refresh();
                    return;
                }
            }
            if (m_shelfZipRect.contains(event.position)) {
                m_island->compressSelectedShelfToZip();
                refresh();
                return;
            }
            break;
        case Island::Tab::Clipboard:
            for (int i = 0; i < 4; ++i) {
                if (m_clipPinRects[i].contains(event.position)) {
                    m_pinnedClip = (m_pinnedClip == i) ? -1 : i;
                    m_island->showToast(m_pinnedClip == i ? "Pinned item" : "Unpinned item");
                    refresh();
                    return;
                }
            }
            break;
        case Island::Tab::Mixer:
            for (size_t i = 0; i < m_mixerSliderRects.size(); ++i) {
                const ui::RectF r = m_mixerSliderRects[i];
                if (r.contains(event.position) && r.width > 0) {
                    const double v = std::clamp((event.position.x - r.x) / r.width, 0.0, 1.0);
                    m_island->setStreamVolume(i, v);
                    refresh();
                    return;
                }
            }
            break;
        case Island::Tab::Spotlight:
            for (int i = 0; i < 4; ++i) {
                if (m_spotHitRects[i].contains(event.position)) {
                    static const char *const kCmds[4] = {
                            "cutefish-filemanager", "nexiloop-terminal", "cupertino-settings", "nexiloop-ask"};
                    const std::string cmd = std::string(kCmds[i]) + " >/dev/null 2>&1 &";
                    std::system(cmd.c_str());
                    m_island->close();
                    return;
                }
            }
            break;
        default:
            break;
        }
    }

    void animateTo(double width, double height, bool instant = false)
    {
        m_fromW = m_width;
        m_fromH = m_height;
        m_toW = width;
        m_toH = height;
        if (instant || !window() || !m_island->window() || !m_island->window()->isShown()) {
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

    ui::RectF switcherBarRect() const
    {
        const ui::RectF b = body();
        return {(localRect().width - 420.0) / 2.0, b.y + b.height + Island::kSwitcherGap,
                420.0, Island::kSwitcherHeight};
    }

    std::vector<ui::RectF> triIslandRects() const
    {
        const ui::RectF b = body();
        const double centerW = 197.0;
        const double wingW = 57.0;
        const double h = std::max(44.0, b.height);
        const double gap = 12.0;
        const double leftX = b.x + (b.width - (wingW * 2 + centerW + gap * 2)) / 2.0;
        return {
                {leftX, b.y, wingW, h},
                {leftX + wingW + gap, b.y, centerW, h},
                {leftX + wingW + gap + centerW + gap, b.y, wingW, h},
        };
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

        m_showsPlayer = player && activities.empty();
        m_title->setText(title);
        m_artist->setText(detail);
        m_compact->setText(state == Island::State::Activity ? title : std::string());
        m_art->setSource(art);
        m_art->setVisible(!art.empty()
                          && ((state == Island::State::Open && m_island->tab() == Island::Tab::Media)
                              || (state == Island::State::Activity && m_showsPlayer)));

        const int64_t length = player ? player->length() : 0;
        const int64_t position = player ? player->position() : 0;
        m_progress = length > 0 ? std::clamp(double(position) / double(length), 0.0, 1.0) : 0.0;
        m_elapsed->setText(clockText(int(position / 1000000)));
        m_length->setText(clockText(int(length / 1000000)));

        // Peek rows.
        for (int i = 0; i < 2; ++i) {
            if (i < int(activities.size())) {
                const auto &act = activities[activities.size() - 1 - i];
                m_peekTitle[i]->setText(act.title);
                m_peekDetail[i]->setText(act.detail);
            } else if (i == 0 && player) {
                m_peekTitle[i]->setText(player->title());
                m_peekDetail[i]->setText(player->artist());
            } else {
                m_peekTitle[i]->setText(std::string());
                m_peekDetail[i]->setText(std::string());
            }
        }

        // HUD.
        m_hudValue->setText(m_island->hudLabel());
        m_hudKind->setText(m_island->hudKind() == "airpods" ? "AirPods Pro" : m_island->hudKind());
        m_hudFill = std::clamp(m_island->hudValue(), 0.0, 1.0);

        // Approval & Reply.
        m_approvalHeader->setText("AGENT APPROVAL  •  " + m_island->pendingApproval().agent);
        m_approvalSummary->setText(m_island->pendingApproval().summary);
        m_approvalReason->setText(m_island->pendingApproval().reason);
        m_replyHeader->setText("Reply to " + m_island->pendingReply().sender);
        m_replyBody->setText(m_island->pendingReply().message);
        m_toastLabel->setText(m_island->toastMessage());

        if (state == Island::State::Open) {
            ensureTabWidgets(m_island->tab());
            refreshActiveTab(player);
        }

        requestLayout();
        requestPaint();
    }

    std::function<void()> onBodyChanged;

protected:
    void layout() override
    {
        hideAllLabels();
        const ui::RectF b = body();
        const double x0 = b.x, y0 = b.y;
        const Island::State state = m_island->state();

        if (!m_island->toastMessage().empty()) {
            m_toastLabel->setColor(m_island->toastWarning() ? kOrange : kGreen);
            m_toastLabel->setGeometry({x0 + 18, y0 + b.height - 26, std::max(0.0, b.width - 36), 16});
            m_toastLabel->setVisible(true);
        }

        if (state == Island::State::Idle)
            return;

        if (state == Island::State::Approval) {
            m_approvalHeader->setColor(kOrange);
            m_approvalHeader->setGeometry({x0 + 22, y0 + 16, b.width - 44, 16});
            m_approvalSummary->setGeometry({x0 + 22, y0 + 40, b.width - 44, 22});
            m_approvalReason->setGeometry({x0 + 22, y0 + 66, b.width - 44, 34});
            m_approvalReason->setWrap(true);
            m_approvalReason->setMaximumLineCount(2);
            const double btnW = 104, btnH = 34;
            m_denyRect = {x0 + b.width - 22 - btnW * 2 - 12, y0 + b.height - btnH - 22, btnW, btnH};
            m_allowRect = {x0 + b.width - 22 - btnW, y0 + b.height - btnH - 22, btnW, btnH};
            m_approvalDeny->setGeometry({m_denyRect.x, m_denyRect.y + 8, btnW, 18});
            m_approvalAllow->setGeometry({m_allowRect.x, m_allowRect.y + 8, btnW, 18});
            for (auto *l : {m_approvalHeader, m_approvalSummary, m_approvalReason, m_approvalDeny, m_approvalAllow})
                l->setVisible(true);
            return;
        }

        if (state == Island::State::Reply) {
            m_replyHeader->setColor(kAccent);
            m_replyHeader->setGeometry({x0 + 22, y0 + 16, b.width - 44, 18});
            m_replyBody->setGeometry({x0 + 22, y0 + 40, b.width - 44, 36});
            m_replyBody->setWrap(true);
            m_replyBody->setMaximumLineCount(2);
            const double chipW = (b.width - 44 - 16) / 3.0;
            for (int i = 0; i < 3; ++i) {
                m_replyChipRects[i] = {x0 + 22 + i * (chipW + 8), y0 + b.height - 46, chipW, 30};
                m_replyChips[i]->setGeometry({m_replyChipRects[i].x, m_replyChipRects[i].y + 7, chipW, 16});
                m_replyChips[i]->setVisible(true);
            }
            m_replyHeader->setVisible(true);
            m_replyBody->setVisible(true);
            return;
        }

        if (state == Island::State::Activity) {
            if (m_island->isTriIsland()) {
                const auto rects = triIslandRects();
                m_compact->setGeometry({rects[1].x + 14, rects[1].y + (rects[1].height - 18) / 2,
                                        std::max(0.0, rects[1].width - 28), 18});
                m_compact->setVisible(true);
                return;
            }
            if (m_showsPlayer && b.height > 48) {
                m_art->setCornerRadius(7);
                m_art->setGeometry({x0 + 8, y0 + 8, 32, 32});
                const double textWidth = std::max(0.0, b.width - 46 - 28);
                m_title->setFontSize(13);
                m_title->setGeometry({x0 + 46, y0 + 8, textWidth, 16});
                m_artist->setFontSize(11);
                m_artist->setGeometry({x0 + 46, y0 + 24, textWidth, 14});
                m_elapsed->setGeometry({x0 + 8, y0 + 44, 30, 12});
                m_length->setGeometry({x0 + b.width - 42, y0 + 44, 34, 12});
                m_scrubberRect = {x0 + 40, y0 + 50, std::max(0.0, b.width - 84), 2};
                for (int i = 0; i < 3; ++i)
                    m_transportRects[i] = {x0 + b.width / 2 - 30.75 + i * 30.75 - 12, y0 + 62, 24, 24};
                m_title->setVisible(true);
                m_artist->setVisible(true);
                m_elapsed->setVisible(true);
                m_length->setVisible(true);
            } else {
                m_compact->setGeometry({x0 + 34, y0 + (b.height - 18) / 2, std::max(0.0, b.width - 68), 18});
                m_compact->setVisible(true);
            }
            return;
        }

        if (state == Island::State::Peek) {
            m_peekHeading->setGeometry({x0 + 18, y0 + 12, 200, 12});
            m_peekHeading->setVisible(true);
            for (int i = 0; i < 2; ++i) {
                const double top = y0 + 34 + i * 36;
                m_peekTitle[i]->setGeometry({x0 + 36, top + 2, b.width - 150, 18});
                m_peekDetail[i]->setGeometry({x0 + b.width - 128, top + 4, 110, 16});
                m_peekTitle[i]->setVisible(!m_peekTitle[i]->text().empty());
                m_peekDetail[i]->setVisible(!m_peekDetail[i]->text().empty());
            }
            return;
        }

        if (state == Island::State::Hud) {
            m_hudValue->setGeometry({x0 + 74, y0 + 26, 160, 26});
            m_hudKind->setGeometry({x0 + 74, y0 + 54, 160, 14});
            m_hudValue->setVisible(true);
            m_hudKind->setVisible(true);
            return;
        }

        // Open drawer + detached bottom switcher pill.
        const ui::RectF sw = switcherBarRect();
        const double itemW = (sw.width - 16) / double(kSwitcherCount);
        for (int i = 0; i < kSwitcherCount; ++i) {
            m_switcherRects[i] = {sw.x + 8 + i * itemW, sw.y + 4, itemW, sw.height - 8};
            const bool active = switcherTabAt(i) == m_island->tab();
            m_switcherLabels[i]->setColor(active ? kWhite : ink(0.62));
            m_switcherLabels[i]->setGeometry({m_switcherRects[i].x, m_switcherRects[i].y + 6, itemW, 16});
            m_switcherLabels[i]->setVisible(true);
        }

        switch (m_island->tab()) {
        case Island::Tab::Media: layoutMedia(b, x0, y0); break;
        case Island::Tab::Calendar: layoutCalendar(b, x0, y0); break;
        case Island::Tab::Clipboard: layoutClipboard(b, x0, y0); break;
        case Island::Tab::Tools: layoutTools(b, x0, y0); break;
        case Island::Tab::Usage: layoutUsage(b, x0, y0); break;
        case Island::Tab::Dashboard: layoutDashboard(b, x0, y0); break;
        case Island::Tab::Shelf: layoutShelf(b, x0, y0); break;
        case Island::Tab::Mixer: layoutMixer(b, x0, y0); break;
        case Island::Tab::Spotlight: layoutSpotlight(b, x0, y0); break;
        case Island::Tab::Count: break;
        }
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = body();
        if (b.width <= 0 || b.height <= 0)
            return;

        const Island::State state = m_island->state();
        if (m_island->isTriIsland()) {
            const auto rects = triIslandRects();
            for (size_t i = 0; i < rects.size(); ++i) {
                painter.fillRoundedRect(rects[i], 25.0, ui::Color::rgb(0x030306));
                painter.strokeRoundedRect(rects[i], 25.0, ink(0.16), 1);
            }
            // Coral calendar ring left, amber timer ring right.
            const ui::RectF lr {rects[0].x + 12, rects[0].y + 9, 33, 33};
            painter.strokePath(ringPath(lr, 0, 360), ink(0.14), 3.5);
            painter.strokePath(ringPath(lr, -90, 250), kRed, 3.5);
            const ui::RectF rr {rects[2].x + 12, rects[2].y + 9, 33, 33};
            painter.strokePath(ringPath(rr, 0, 360), ink(0.14), 3.5);
            painter.strokePath(ringPath(rr, -90, 290), kOrange, 3.5);
            return;
        }

        const bool compactPlayer = m_showsPlayer && state == Island::State::Activity && b.height > 48;
        const double radius = state == Island::State::Open || state == Island::State::Approval
                        || state == Island::State::Reply
                ? Island::kOpenRadius
                : compactPlayer ? Island::kCompactRadius
                : state == Island::State::Hud ? std::min(b.height / 2, 26.0)
                                              : std::min(b.height / 2, 16.0);

        painter.fillRoundedRect(b, radius, ui::Color::rgb(0x020205));
        {
            const double inset = std::min(b.width * 0.2, radius * 1.3);
            const double width = std::max(0.0, b.width - inset * 2);
            if (width > 0)
                painter.drawHorizontalLine(b.x + inset, b.y + 0.5, width, ink(0.30), 1);
        }

        if (state == Island::State::Idle)
            return;

        if (state == Island::State::Approval) {
            painter.strokeRoundedRect(b, radius, kOrange.withAlpha(0.55), 1);
            painter.fillRoundedRect(m_denyRect, 17, kRed.withAlpha(0.28));
            painter.strokeRoundedRect(m_denyRect, 17, kRed.withAlpha(0.65), 1);
            painter.fillRoundedRect(m_allowRect, 17, kGreen.withAlpha(0.32));
            painter.strokeRoundedRect(m_allowRect, 17, kGreen.withAlpha(0.75), 1);
            return;
        }

        if (state == Island::State::Reply) {
            painter.strokeRoundedRect(b, radius, kAccent.withAlpha(0.45), 1);
            for (int i = 0; i < 3; ++i)
                painter.fillRoundedRect(m_replyChipRects[i], 15, ink(0.14));
            return;
        }

        if (state == Island::State::Activity) {
            if (compactPlayer) {
                painter.fillRoundedRect(m_scrubberRect, 1, ink(0.12));
                painter.fillRoundedRect({m_scrubberRect.x, m_scrubberRect.y,
                                         m_scrubberRect.width * m_progress, m_scrubberRect.height},
                                        1, ink(0.9));
                const bool isPlaying = playing(m_island->players()->current());
                for (int i = 0; i < 3; ++i)
                    paintTransport(painter, i, m_transportRects[i], isPlaying);
                return;
            }
            painter.fillEllipse({b.x + 14, b.y + b.height / 2 - 4, 8, 8},
                                m_showsPlayer ? kGreen : kAccent);
            if (m_showsPlayer)
                paintBars(painter, {b.x + b.width - 30, b.y + b.height / 2 - 7, 16, 14});
            return;
        }

        if (state == Island::State::Peek) {
            for (int i = 0; i < 2; ++i) {
                if (!m_peekTitle[i]->text().empty())
                    painter.fillEllipse({b.x + 18, b.y + 46 + i * 36, 8, 8}, i == 0 ? kOrange : kViolet);
            }
            return;
        }

        if (state == Island::State::Hud) {
            const ui::RectF ring {b.x + 22, b.y + 25, 40, 40};
            painter.strokePath(ringPath(ring, 0.0, 360.0), ink(0.14), 4.0);
            const std::string &kind = m_island->hudKind();
            const ui::Color tint = kind == "brightness" ? kOrange
                    : (kind == "battery" || kind == "airpods") ? kGreen
                                                               : kAccent;
            painter.strokePath(ringPath(ring, -90.0, m_hudFill * 360.0), tint, 4.0);
            paintHudGlyph(painter, {b.x + 32, b.y + 35, 20, 20}, kind);
            return;
        }

        // Detached bottom switcher pill (#0A84FF active capsule).
        const ui::RectF sw = switcherBarRect();
        painter.fillRoundedRect(sw, 18, ui::Color::rgb(0x09090D));
        painter.strokeRoundedRect(sw, 18, ink(0.22), 1);
        for (int i = 0; i < kSwitcherCount; ++i) {
            if (switcherTabAt(i) == m_island->tab())
                painter.fillRoundedRect(m_switcherRects[i], 14, kAccent);
        }

        switch (m_island->tab()) {
        case Island::Tab::Media: paintMedia(painter, b); break;
        case Island::Tab::Calendar: paintCalendar(painter, b); break;
        case Island::Tab::Clipboard: paintClipboard(painter, b); break;
        case Island::Tab::Tools: paintTools(painter, b); break;
        case Island::Tab::Usage: paintUsage(painter, b); break;
        case Island::Tab::Dashboard: paintDashboard(painter, b); break;
        case Island::Tab::Shelf: paintShelf(painter, b); break;
        case Island::Tab::Mixer: paintMixer(painter, b); break;
        case Island::Tab::Spotlight: paintSpotlight(painter, b); break;
        case Island::Tab::Count: break;
        }
    }

private:
    enum class Pane { Queue, Lyrics };

    struct MediaWidgets {
        ui::Label *paneQueue = nullptr;
        ui::Label *paneLyrics = nullptr;
        ui::Label *paneEmpty = nullptr;
        ui::Label *queueTitle[3] = {};
        ui::Label *queueLength[3] = {};
        ui::Label *lyricsLines[4] = {};
    };
    struct CalendarWidgets {
        ui::Label *month = nullptr;
        ui::Label *monthDetail = nullptr;
        ui::Label *weekdays[7] = {};
        ui::Label *days[42] = {};
        ui::Label *agendaHeading = nullptr;
        ui::Label *agendaItems[3] = {};
    };
    struct ClipboardWidgets {
        ui::Label *text[4] = {};
        ui::Label *kind[4] = {};
        ui::Label *pin[4] = {};
    };
    struct ToolsWidgets {
        ui::Label *pomodoroTime = nullptr;
        ui::Label *pomodoroPhase = nullptr;
        ui::Label *pomodoroStart = nullptr;
        ui::Label *pomodoroReset = nullptr;
        ui::Label *storageTitle = nullptr;
        ui::Label *storageDetail = nullptr;
        ui::Label *storageAction = nullptr;
    };
    struct UsageWidgets {
        ui::Label *name[2] = {};
        ui::Label *percent[2] = {};
        ui::Label *faceLabel = nullptr;
    };
    struct DashboardWidgets {
        ui::Label *heading = nullptr;
        ui::Label *names[6] = {};
        ui::Label *states[6] = {};
    };
    struct ShelfWidgets {
        ui::Label *heading = nullptr;
        ui::Label *names[6] = {};
        ui::Label *sizes[6] = {};
        ui::Label *zipButton = nullptr;
    };
    struct MixerWidgets {
        ui::Label *heading = nullptr;
        ui::Label *appNames[4] = {};
        ui::Label *appPercents[4] = {};
    };
    struct SpotlightWidgets {
        ui::Label *prompt = nullptr;
        ui::Label *hits[4] = {};
    };

    ui::Label *makeLabel(double size, int weight, double alpha,
                         ui::Label::TextAlignment align = ui::Label::TextAlignment::Left)
    {
        ui::Label *item = addChild<ui::Label>();
        item->setFontSize(size);
        item->setWeight(weight);
        item->setColor(ink(alpha));
        item->setElide(ui::Label::Elide::Right);
        item->setTextAlignment(align);
        item->setVisible(false);
        m_allLabels.push_back(item);
        return item;
    }

    void hideAllLabels()
    {
        for (ui::Label *l : m_allLabels)
            l->setVisible(false);
    }

    void ensureTabWidgets(Island::Tab tab)
    {
        switch (tab) {
        case Island::Tab::Media:
            if (!m_mediaTab) {
                m_mediaTab = std::make_unique<MediaWidgets>();
                m_mediaTab->paneQueue = makeLabel(10, 600, 0.7);
                m_mediaTab->paneQueue->setText("PLAYING NEXT");
                m_mediaTab->paneLyrics = makeLabel(10, 600, 0.7);
                m_mediaTab->paneLyrics->setText("LYRICS");
                m_mediaTab->paneEmpty = makeLabel(11, 400, 0.55, ui::Label::TextAlignment::Center);
                for (int i = 0; i < 3; ++i) {
                    m_mediaTab->queueTitle[i] = makeLabel(12, 500, 0.92);
                    m_mediaTab->queueLength[i] = makeLabel(10, 400, 0.5, ui::Label::TextAlignment::Right);
                }
                for (int i = 0; i < 4; ++i) {
                    m_mediaTab->lyricsLines[i] = makeLabel(i == 1 ? 14 : 11, i == 1 ? 700 : 400,
                                                           i == 1 ? 0.98 : 0.42,
                                                           ui::Label::TextAlignment::Center);
                }
            }
            break;
        case Island::Tab::Calendar:
            if (!m_calendarTab) {
                m_calendarTab = std::make_unique<CalendarWidgets>();
                m_calendarTab->month = makeLabel(16, 600, 0.96);
                m_calendarTab->monthDetail = makeLabel(11, 400, 0.6);
                for (int i = 0; i < 7; ++i)
                    m_calendarTab->weekdays[i] = makeLabel(10, 600, 0.48, ui::Label::TextAlignment::Center);
                for (int i = 0; i < 42; ++i)
                    m_calendarTab->days[i] = makeLabel(12, 400, 0.85, ui::Label::TextAlignment::Center);
                m_calendarTab->agendaHeading = makeLabel(10, 700, 0.55);
                m_calendarTab->agendaHeading->setText("UPCOMING");
                for (int i = 0; i < 3; ++i)
                    m_calendarTab->agendaItems[i] = makeLabel(11, 500, 0.9);
            }
            break;
        case Island::Tab::Clipboard:
            if (!m_clipboardTab) {
                m_clipboardTab = std::make_unique<ClipboardWidgets>();
                for (int i = 0; i < 4; ++i) {
                    m_clipboardTab->text[i] = makeLabel(12, 500, 0.92);
                    m_clipboardTab->kind[i] = makeLabel(10, 400, 0.48);
                    m_clipboardTab->pin[i] = makeLabel(10, 600, 0.8, ui::Label::TextAlignment::Center);
                    m_clipboardTab->pin[i]->setText("Pin");
                }
            }
            break;
        case Island::Tab::Tools:
            if (!m_toolsTab) {
                m_toolsTab = std::make_unique<ToolsWidgets>();
                m_toolsTab->pomodoroTime = makeLabel(26, 600, 0.96, ui::Label::TextAlignment::Center);
                m_toolsTab->pomodoroPhase = makeLabel(10, 600, 0.5, ui::Label::TextAlignment::Center);
                m_toolsTab->pomodoroStart = makeLabel(11, 600, 0.92, ui::Label::TextAlignment::Center);
                m_toolsTab->pomodoroReset = makeLabel(11, 600, 0.92, ui::Label::TextAlignment::Center);
                m_toolsTab->pomodoroReset->setText("Reset");
                m_toolsTab->storageTitle = makeLabel(12, 600, 0.72);
                m_toolsTab->storageTitle->setText("Storage Cleaner");
                m_toolsTab->storageDetail = makeLabel(10, 400, 0.55);
                m_toolsTab->storageAction = makeLabel(11, 600, 0.92, ui::Label::TextAlignment::Center);
                m_toolsTab->storageAction->setText("Clean cache");
            }
            break;
        case Island::Tab::Usage:
            if (!m_usageTab) {
                m_usageTab = std::make_unique<UsageWidgets>();
                for (int i = 0; i < 2; ++i) {
                    m_usageTab->name[i] = makeLabel(11, 600, 0.68, ui::Label::TextAlignment::Center);
                    m_usageTab->name[i]->setText(i == 0 ? "Claude" : "Codex");
                    m_usageTab->percent[i] = makeLabel(15, 600, 0.96, ui::Label::TextAlignment::Center);
                }
                m_usageTab->faceLabel = makeLabel(12, 600, 0.9, ui::Label::TextAlignment::Center);
            }
            break;
        case Island::Tab::Dashboard:
            if (!m_dashboardTab) {
                m_dashboardTab = std::make_unique<DashboardWidgets>();
                m_dashboardTab->heading = makeLabel(13, 600, 0.95);
                m_dashboardTab->heading->setText("Widget Customiser");
                for (int i = 0; i < 6; ++i) {
                    m_dashboardTab->names[i] = makeLabel(12, 600, 0.95);
                    m_dashboardTab->states[i] = makeLabel(10, 600, 0.7);
                }
            }
            break;
        case Island::Tab::Shelf:
            if (!m_shelfTab) {
                m_shelfTab = std::make_unique<ShelfWidgets>();
                m_shelfTab->heading = makeLabel(13, 600, 0.95);
                m_shelfTab->heading->setText("Notch Shelf (~/.local/share/nexiloop/shelf)");
                for (int i = 0; i < 6; ++i) {
                    m_shelfTab->names[i] = makeLabel(12, 600, 0.94);
                    m_shelfTab->sizes[i] = makeLabel(10, 400, 0.55);
                }
                m_shelfTab->zipButton = makeLabel(11, 600, 0.98, ui::Label::TextAlignment::Center);
                m_shelfTab->zipButton->setText("Compress ZIP");
            }
            break;
        case Island::Tab::Mixer:
            if (!m_mixerTab) {
                m_mixerTab = std::make_unique<MixerWidgets>();
                m_mixerTab->heading = makeLabel(13, 600, 0.95);
                m_mixerTab->heading->setText("Per-App Audio Mixer (PipeWire)");
                for (int i = 0; i < 4; ++i) {
                    m_mixerTab->appNames[i] = makeLabel(12, 600, 0.92);
                    m_mixerTab->appPercents[i] = makeLabel(11, 600, 0.72, ui::Label::TextAlignment::Right);
                }
            }
            break;
        case Island::Tab::Spotlight:
            if (!m_spotlightTab) {
                m_spotlightTab = std::make_unique<SpotlightWidgets>();
                m_spotlightTab->prompt = makeLabel(13, 500, 0.75);
                m_spotlightTab->prompt->setText("Search apps, files, or Ask AI...");
                static const char *const kHits[4] = {"Files", "nexiloop Terminal", "Cupertino Settings", "Ask Browser"};
                for (int i = 0; i < 4; ++i) {
                    m_spotlightTab->hits[i] = makeLabel(12, 600, 0.94);
                    m_spotlightTab->hits[i]->setText(kHits[i]);
                }
            }
            break;
        case Island::Tab::Count:
            break;
        }
    }

    void refreshActiveTab(MprisPlayer *player)
    {
        switch (m_island->tab()) {
        case Island::Tab::Media: {
            int row = 0;
            for (const std::string &service : m_island->players()->availableServices()) {
                if (row >= 3)
                    break;
                if (service == (player ? player->service() : std::string()))
                    continue;
                m_mediaTab->queueTitle[row]->setText(service.substr(service.find('.') + 1));
                m_mediaTab->queueLength[row]->setText("Ready");
                ++row;
            }
            for (int i = row; i < 3; ++i) {
                m_mediaTab->queueTitle[i]->setText(std::string());
                m_mediaTab->queueLength[i]->setText(std::string());
            }
            if (row == 0) {
                m_mediaTab->queueTitle[0]->setText(player ? "Nothing else queued" : "Nothing playing");
                m_mediaTab->queueTitle[0]->setColor(ink(0.55));
            }
            const char *lrc[4] = {"[00:12] Soft glass catches skylight",
                                  "[00:18] Pines sway along the ridge",
                                  "[00:24] Clean pixels lock into grid",
                                  "[00:31] Ready for the next cue"};
            for (int i = 0; i < 4; ++i)
                m_mediaTab->lyricsLines[i]->setText(player ? lrc[i] : (i == 1 ? "Play music for synced LRC" : ""));
            break;
        }
        case Island::Tab::Calendar: {
            std::time_t now = std::time(nullptr);
            std::tm local {};
            localtime_r(&now, &local);
            static const char *const kMonths[] = {"January", "February", "March", "April", "May", "June",
                                                  "July", "August", "September", "October", "November", "December"};
            m_calendarTab->month->setText(std::string(kMonths[local.tm_mon]) + " " + std::to_string(local.tm_year + 1900));
            m_calendarTab->monthDetail->setText("Today, " + std::to_string(local.tm_mday));
            static const char *const kWd[] = {"M", "T", "W", "T", "F", "S", "S"};
            for (int i = 0; i < 7; ++i)
                m_calendarTab->weekdays[i]->setText(kWd[i]);
            const int monthStart = Island::mondayStartColumnForDay(local.tm_wday, local.tm_mday);
            static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            const int year = local.tm_year + 1900;
            const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
            const int daysInMonth = kDays[local.tm_mon] + (local.tm_mon == 1 && leap ? 1 : 0);
            int day = 1 - monthStart;
            for (int cell = 0; cell < 42; ++cell, ++day) {
                const bool inMonth = day >= 1 && day <= daysInMonth;
                m_calendarTab->days[cell]->setText(inMonth ? std::to_string(day) : std::string());
                m_calendarTab->days[cell]->setColor(inMonth ? ink(day == local.tm_mday ? 1.0 : 0.85) : ink(0.2));
            }
            m_todayCell = monthStart + local.tm_mday - 1;
            m_calendarTab->agendaItems[0]->setText("10:00  Build Verification");
            m_calendarTab->agendaItems[1]->setText("14:30  Design Sync");
            m_calendarTab->agendaItems[2]->setText("17:00  Release Gate");
            break;
        }
        case Island::Tab::Clipboard: {
            int row = 0;
            const std::string idx = base::paths::dataHome() + "/cutefish/clipboard-history/index.json";
            if (std::ifstream file(idx); file) {
                std::stringstream buf;
                buf << file.rdbuf();
                if (const auto parsed = base::json::Value::parse(buf.str()); parsed && parsed->isArray()) {
                    for (const base::json::Value &rec : parsed->toArray()) {
                        if (row >= 4) break;
                        std::string text = rec["text"].toString();
                        const int kind = int(rec["kind"].toInt(0));
                        if (kind == 1) text = "Image";
                        else if (kind == 2 && text.empty()) text = "Files";
                        std::replace(text.begin(), text.end(), '\n', ' ');
                        if (text.size() > 120) text = text.substr(0, 119) + "...";
                        m_clipboardTab->text[row]->setText(text);
                        m_clipboardTab->kind[row]->setText(kind == 1 ? "Image" : kind == 2 ? "Files" : "Text");
                        m_clipboardTab->pin[row]->setText(m_pinnedClip == row ? "Pinned" : "Pin");
                        ++row;
                    }
                }
            }
            for (int i = row; i < 4; ++i) {
                m_clipboardTab->text[i]->setText(i == 0 ? "Nothing copied yet" : std::string());
                m_clipboardTab->kind[i]->setText(std::string());
            }
            break;
        }
        case Island::Tab::Tools: {
            m_toolsTab->pomodoroTime->setText(clockText(m_island->pomodoroRemaining()));
            m_toolsTab->pomodoroPhase->setText(m_island->pomodoroRunning() ? "FOCUS" : "READY");
            m_toolsTab->pomodoroStart->setText(m_island->pomodoroRunning() ? "Pause" : "Start");
            double used = 0, total = 0;
            m_island->storage(used, total);
            m_toolsTab->storageDetail->setText(total > 0 ? std::to_string(int(std::lround(used / total * 100))) + "% used" : "0%");
            m_storagePercent = total > 0 ? used / total : 0;
            break;
        }
        case Island::Tab::Usage: {
            for (int i = 0; i < 2; ++i) {
                const int p = m_island->usagePercent(i == 1);
                m_usageTab->percent[i]->setText(std::to_string(p) + "%");
                m_usage[i] = p / 100.0;
            }
            m_usageTab->faceLabel->setText("( ^ _ ^ )   Notch Ready");
            break;
        }
        case Island::Tab::Dashboard: {
            const auto &w = m_island->dashboardWidgets();
            for (size_t i = 0; i < 6 && i < w.size(); ++i) {
                m_dashboardTab->names[i]->setText(w[i].first);
                m_dashboardTab->states[i]->setText(w[i].second ? "Visible" : "Hidden");
                m_dashboardTab->states[i]->setColor(w[i].second ? kGreen : ink(0.45));
            }
            break;
        }
        case Island::Tab::Shelf: {
            m_island->reloadShelf();
            const auto &items = m_island->shelfItems();
            for (size_t i = 0; i < 6; ++i) {
                if (i < items.size()) {
                    m_shelfTab->names[i]->setText(items[i].name);
                    m_shelfTab->sizes[i]->setText(std::to_string(std::max<uintmax_t>(1, items[i].sizeBytes / 1024)) + " KB");
                } else {
                    m_shelfTab->names[i]->setText(i == 0 ? "Drop files into shelf..." : std::string());
                    m_shelfTab->sizes[i]->setText(std::string());
                }
            }
            break;
        }
        case Island::Tab::Mixer: {
            m_island->reloadAudioStreams();
            const auto &streams = m_island->audioStreams();
            for (size_t i = 0; i < 4; ++i) {
                if (i < streams.size()) {
                    m_mixerTab->appNames[i]->setText(streams[i].appName);
                    m_mixerTab->appPercents[i]->setText(std::to_string(int(std::lround(streams[i].volume * 100))) + "%");
                } else {
                    m_mixerTab->appNames[i]->setText(i == 0 ? "System Output" : std::string());
                    m_mixerTab->appPercents[i]->setText(i == 0 ? "75%" : std::string());
                }
            }
            break;
        }
        case Island::Tab::Spotlight:
        case Island::Tab::Count:
            break;
        }
    }

    void layoutMedia(const ui::RectF &b, double x0, double y0)
    {
        if (!m_mediaTab) return;
        const double pad = 18;
        const double artW = std::floor(b.width * 0.45);
        m_art->setCornerRadius(18);
        if (m_art->isVisible())
            m_art->setGeometry({x0, y0, artW, b.height});

        const double railX = x0 + artW + 18;
        const double railW = std::max(0.0, b.width - artW - 36);
        m_mediaTab->paneQueue->setGeometry({railX, y0 + 18, railW, 14});
        m_mediaTab->paneLyrics->setGeometry({railX, y0 + 18, railW, 14});
        m_mediaTab->paneQueue->setVisible(m_pane == Pane::Queue);
        m_mediaTab->paneLyrics->setVisible(m_pane == Pane::Lyrics);

        m_paneTroughRect = {railX, y0 + 38, railW, 28};
        m_paneQueueRect = {railX + 3, y0 + 41, railW / 2 - 4, 22};
        m_paneLyricsRect = {railX + railW / 2 + 1, y0 + 41, railW / 2 - 4, 22};

        const double textX = x0 + pad;
        const double textW = std::max(0.0, artW - pad * 2);
        m_title->setFontSize(20);
        m_title->setGeometry({textX, y0 + b.height - 170, textW, 26});
        m_artist->setFontSize(14);
        m_artist->setGeometry({textX, y0 + b.height - 140, textW, 18});
        m_elapsed->setGeometry({textX, y0 + b.height - 86, 34, 14});
        m_length->setGeometry({textX + textW - 34, y0 + b.height - 86, 34, 14});
        m_title->setVisible(true);
        m_artist->setVisible(true);
        m_elapsed->setVisible(true);
        m_length->setVisible(true);

        m_scrubberRect = {textX, y0 + b.height - 102, textW, 3};
        const double size = 30, pitch = 46;
        const double startX = textX + (textW - (2 * pitch + size)) / 2;
        for (int i = 0; i < 3; ++i)
            m_transportRects[i] = {startX + i * pitch, y0 + b.height - 62, size, size};

        for (int i = 0; i < 3; ++i) {
            const double rowTop = y0 + 82 + i * 34;
            m_queueThumbRects[i] = {railX, rowTop + 4, 22, 22};
            m_mediaTab->queueTitle[i]->setGeometry({railX + 30, rowTop + 2, railW - 70, 15});
            m_mediaTab->queueLength[i]->setGeometry({railX + railW - 44, rowTop + 4, 44, 13});
            m_mediaTab->queueTitle[i]->setVisible(m_pane == Pane::Queue);
            m_mediaTab->queueLength[i]->setVisible(m_pane == Pane::Queue);
        }
        for (int i = 0; i < 4; ++i) {
            m_mediaTab->lyricsLines[i]->setGeometry({railX, y0 + 88 + i * 26, railW, 18});
            m_mediaTab->lyricsLines[i]->setVisible(m_pane == Pane::Lyrics);
        }
    }

    void layoutCalendar(const ui::RectF &b, double x0, double y0)
    {
        if (!m_calendarTab) return;
        m_calendarTab->month->setGeometry({x0 + 24, y0 + 24, 220, 22});
        m_calendarTab->monthDetail->setGeometry({x0 + 24, y0 + 48, 220, 14});
        m_calendarTab->month->setVisible(true);
        m_calendarTab->monthDetail->setVisible(true);

        const double gridX = x0 + 22;
        const double gridW = 320;
        const double cellW = gridW / 7.0;
        for (int i = 0; i < 7; ++i) {
            m_calendarTab->weekdays[i]->setGeometry({gridX + i * cellW, y0 + 76, cellW, 14});
            m_calendarTab->weekdays[i]->setVisible(true);
        }
        for (int cell = 0; cell < 42; ++cell) {
            const int row = cell / 7, col = cell % 7;
            m_calendarTab->days[cell]->setGeometry({gridX + col * cellW, y0 + 98 + row * 40, cellW, 22});
            m_cells[cell] = {gridX + col * cellW, y0 + 94 + row * 40, cellW, 30};
            m_calendarTab->days[cell]->setVisible(!m_calendarTab->days[cell]->text().empty());
        }
        const double agX = x0 + 366;
        const double agW = std::max(0.0, b.width - 390);
        m_calendarTab->agendaHeading->setGeometry({agX, y0 + 32, agW, 14});
        m_calendarTab->agendaHeading->setVisible(true);
        for (int i = 0; i < 3; ++i) {
            m_agendaRects[i] = {agX, y0 + 58 + i * 52, agW, 42};
            m_calendarTab->agendaItems[i]->setGeometry({agX + 12, m_agendaRects[i].y + 12, agW - 24, 18});
            m_calendarTab->agendaItems[i]->setVisible(true);
        }
    }

    void layoutClipboard(const ui::RectF &b, double x0, double y0)
    {
        if (!m_clipboardTab) return;
        for (int i = 0; i < 4; ++i) {
            m_clipRects[i] = {x0 + 24, y0 + 28 + i * 74, b.width - 48, 62};
            m_clipPinRects[i] = {m_clipRects[i].x + m_clipRects[i].width - 66, m_clipRects[i].y + 17, 54, 28};
            m_clipboardTab->text[i]->setGeometry({m_clipRects[i].x + 44, m_clipRects[i].y + 12,
                                                  m_clipRects[i].width - 120, 18});
            m_clipboardTab->kind[i]->setGeometry({m_clipRects[i].x + 44, m_clipRects[i].y + 34, 120, 14});
            m_clipboardTab->pin[i]->setGeometry({m_clipPinRects[i].x, m_clipPinRects[i].y + 6, 54, 16});
            const bool vis = !m_clipboardTab->text[i]->text().empty();
            m_clipboardTab->text[i]->setVisible(vis);
            m_clipboardTab->kind[i]->setVisible(vis && !m_clipboardTab->kind[i]->text().empty());
            m_clipboardTab->pin[i]->setVisible(vis && !m_clipboardTab->kind[i]->text().empty());
        }
    }

    void layoutTools(const ui::RectF &b, double x0, double y0)
    {
        if (!m_toolsTab) return;
        m_toolsTab->pomodoroPhase->setGeometry({x0 + 76, y0 + 62, 128, 14});
        m_toolsTab->pomodoroTime->setGeometry({x0 + 76, y0 + 82, 128, 34});
        m_pomodoroStartRect = {x0 + 76, y0 + 236, 128, 32};
        m_pomodoroResetRect = {x0 + 96, y0 + 276, 88, 24};
        m_toolsTab->pomodoroStart->setGeometry({x0 + 76, y0 + 243, 128, 18});
        m_toolsTab->pomodoroReset->setGeometry({x0 + 96, y0 + 280, 88, 16});
        for (auto *item : {m_toolsTab->pomodoroTime, m_toolsTab->pomodoroPhase,
                           m_toolsTab->pomodoroStart, m_toolsTab->pomodoroReset})
            item->setVisible(true);

        m_toolsTab->storageTitle->setGeometry({x0 + 300, y0 + 48, 240, 18});
        m_storageBarRect = {x0 + 300, y0 + 76, std::max(120.0, b.width - 332), 10};
        m_toolsTab->storageDetail->setGeometry({x0 + 300, y0 + 96, 200, 14});
        m_storageActionRect = {x0 + 300, y0 + 236, 136, 32};
        m_toolsTab->storageAction->setGeometry({x0 + 300, y0 + 243, 136, 18});
        for (auto *item : {m_toolsTab->storageTitle, m_toolsTab->storageDetail, m_toolsTab->storageAction})
            item->setVisible(true);
    }

    void layoutUsage(const ui::RectF &b, double x0, double y0)
    {
        if (!m_usageTab) return;
        m_usageCenter[0] = {x0 + b.width * 0.30, y0 + 148};
        m_usageCenter[1] = {x0 + b.width * 0.70, y0 + 148};
        for (int i = 0; i < 2; ++i) {
            m_usageTab->name[i]->setGeometry({m_usageCenter[i].x - 70, y0 + 216, 140, 16});
            m_usageTab->percent[i]->setGeometry({m_usageCenter[i].x - 40, y0 + 138, 80, 20});
            m_usageTab->name[i]->setVisible(true);
            m_usageTab->percent[i]->setVisible(true);
        }
        m_usageTab->faceLabel->setGeometry({x0 + 60, y0 + 290, b.width - 120, 24});
        m_usageTab->faceLabel->setVisible(true);
    }

    void layoutDashboard(const ui::RectF &b, double x0, double y0)
    {
        if (!m_dashboardTab) return;
        m_dashboardTab->heading->setGeometry({x0 + 26, y0 + 24, b.width - 52, 20});
        m_dashboardTab->heading->setVisible(true);
        m_widgetCardRects.resize(6);
        const double colW = (b.width - 52 - 24) / 3.0;
        const double rowH = 112;
        for (int i = 0; i < 6; ++i) {
            const int r = i / 3, c = i % 3;
            m_widgetCardRects[i] = {x0 + 26 + c * (colW + 12), y0 + 62 + r * (rowH + 14), colW, rowH};
            m_dashboardTab->names[i]->setGeometry({m_widgetCardRects[i].x + 14, m_widgetCardRects[i].y + 18,
                                                   colW - 28, 18});
            m_dashboardTab->states[i]->setGeometry({m_widgetCardRects[i].x + 14, m_widgetCardRects[i].y + 74,
                                                    colW - 28, 16});
            m_dashboardTab->names[i]->setVisible(true);
            m_dashboardTab->states[i]->setVisible(true);
        }
    }

    void layoutShelf(const ui::RectF &b, double x0, double y0)
    {
        if (!m_shelfTab) return;
        m_shelfTab->heading->setGeometry({x0 + 26, y0 + 24, b.width - 170, 20});
        m_shelfTab->heading->setVisible(true);
        m_shelfZipRect = {x0 + b.width - 148, y0 + 18, 122, 30};
        m_shelfTab->zipButton->setGeometry({m_shelfZipRect.x, m_shelfZipRect.y + 6, 122, 18});
        m_shelfTab->zipButton->setVisible(true);

        const size_t n = std::min<size_t>(6, m_island->shelfItems().size());
        m_shelfCardRects.resize(n);
        const double colW = (b.width - 52 - 24) / 3.0;
        for (size_t i = 0; i < 6; ++i) {
            const int r = int(i) / 3, c = int(i) % 3;
            const ui::RectF card {x0 + 26 + c * (colW + 12), y0 + 66 + r * 124, colW, 110};
            if (i < n)
                m_shelfCardRects[i] = card;
            m_shelfTab->names[i]->setGeometry({card.x + 12, card.y + 52, colW - 24, 18});
            m_shelfTab->sizes[i]->setGeometry({card.x + 12, card.y + 74, colW - 24, 14});
            const bool vis = !m_shelfTab->names[i]->text().empty();
            m_shelfTab->names[i]->setVisible(vis);
            m_shelfTab->sizes[i]->setVisible(vis && !m_shelfTab->sizes[i]->text().empty());
        }
    }

    void layoutMixer(const ui::RectF &b, double x0, double y0)
    {
        if (!m_mixerTab) return;
        m_mixerTab->heading->setGeometry({x0 + 26, y0 + 24, b.width - 52, 20});
        m_mixerTab->heading->setVisible(true);
        const auto &streams = m_island->audioStreams();
        m_mixerSliderRects.resize(std::max<size_t>(1, std::min<size_t>(4, streams.size())));
        for (int i = 0; i < 4; ++i) {
            const double ry = y0 + 68 + i * 68;
            const ui::RectF bar {x0 + 26, ry + 26, b.width - 52, 14};
            if (size_t(i) < m_mixerSliderRects.size())
                m_mixerSliderRects[i] = bar;
            m_mixerTab->appNames[i]->setGeometry({x0 + 26, ry, 240, 18});
            m_mixerTab->appPercents[i]->setGeometry({x0 + b.width - 96, ry, 70, 18});
            const bool vis = !m_mixerTab->appNames[i]->text().empty();
            m_mixerTab->appNames[i]->setVisible(vis);
            m_mixerTab->appPercents[i]->setVisible(vis);
        }
    }

    void layoutSpotlight(const ui::RectF &b, double x0, double y0)
    {
        if (!m_spotlightTab) return;
        m_spotSearchRect = {x0 + 26, y0 + 26, b.width - 52, 42};
        m_spotlightTab->prompt->setGeometry({m_spotSearchRect.x + 18, m_spotSearchRect.y + 11, b.width - 88, 20});
        m_spotlightTab->prompt->setVisible(true);
        for (int i = 0; i < 4; ++i) {
            m_spotHitRects[i] = {x0 + 26, y0 + 88 + i * 56, b.width - 52, 44};
            m_spotlightTab->hits[i]->setGeometry({m_spotHitRects[i].x + 18, m_spotHitRects[i].y + 13, b.width - 88, 18});
            m_spotlightTab->hits[i]->setVisible(true);
        }
    }

    void paintMedia(ui::Painter &painter, const ui::RectF &b)
    {
        const double artW = std::floor(b.width * 0.45);
        const double railX = b.x + artW + 18;
        const double railW = std::max(0.0, b.width - artW - 36);
        painter.fillRoundedRect({b.x, b.y, artW, b.height}, 18, ink(0.04));
        painter.fillRoundedRect({railX - 9, b.y, railW + 27, b.height}, 18, ink(0.06));
        painter.fillRoundedRect(m_scrubberRect, 1.5, ink(0.14));
        painter.fillRoundedRect({m_scrubberRect.x, m_scrubberRect.y,
                                 m_scrubberRect.width * m_progress, m_scrubberRect.height},
                                1.5, ink(0.92));
        MprisPlayer *player = m_island->players()->current();
        const bool isPlaying = playing(player);
        for (int i = 0; i < 3; ++i)
            paintTransport(painter, i, m_transportRects[i], isPlaying);

        painter.fillRoundedRect(m_paneTroughRect, 14, ui::Color::rgb(0x1D1D1F));
        painter.fillRoundedRect(m_pane == Pane::Queue ? m_paneQueueRect : m_paneLyricsRect, 11, ink(0.95));
        if (m_mediaTab) {
            if (m_pane == Pane::Queue) {
                for (int i = 0; i < 3; ++i) {
                    if (!m_mediaTab->queueTitle[i]->text().empty())
                        painter.fillRoundedRect(m_queueThumbRects[i], 5, ink(0.12));
                }
            }
        }
    }

    void paintCalendar(ui::Painter &painter, const ui::RectF &b)
    {
        if (m_todayCell >= 0 && m_todayCell < 42) {
            const ui::RectF cell = m_cells[m_todayCell];
            painter.fillEllipse({cell.x + cell.width / 2 - 13, cell.y + cell.height / 2 - 13, 26, 26}, kRed);
        }
        painter.drawVerticalLine(b.x + 354, b.y + 24, b.height - 48, ink(0.08), 1);
        for (int i = 0; i < 3; ++i) {
            painter.fillRoundedRect(m_agendaRects[i], 12, ink(0.07));
            painter.fillRoundedRect({m_agendaRects[i].x, m_agendaRects[i].y + 8, 3, 26}, 1.5,
                                    i == 0 ? kAccent : i == 1 ? kGreen : kOrange);
        }
    }

    void paintClipboard(ui::Painter &painter, const ui::RectF &)
    {
        for (int i = 0; i < 4; ++i) {
            if (!m_clipboardTab || m_clipboardTab->text[i]->text().empty())
                continue;
            painter.fillRoundedRect(m_clipRects[i], 14, ink(0.06));
            painter.fillRoundedRect({m_clipRects[i].x + 12, m_clipRects[i].y + 18, 22, 22}, 6, ink(0.14));
            if (m_pinnedClip == i)
                painter.strokeRoundedRect(m_clipRects[i], 14, kAccent, 1);
            painter.fillRoundedRect(m_clipPinRects[i], 10, m_pinnedClip == i ? kAccent : ink(0.12));
        }
    }

    void paintTools(ui::Painter &painter, const ui::RectF &)
    {
        if (!m_toolsTab) return;
        const double cx = m_toolsTab->pomodoroTime->geometry().x + m_toolsTab->pomodoroTime->geometry().width / 2;
        const double cy = m_toolsTab->pomodoroTime->geometry().y + 18;
        const ui::RectF dial {cx - 56, cy - 56, 112, 112};
        painter.strokePath(ringPath(dial, 0, 360), ink(0.12), 7.0);
        const double dur = std::max(1, m_island->pomodoroDuration());
        const double frac = std::clamp(double(m_island->pomodoroRemaining()) / dur, 0.0, 1.0);
        painter.strokePath(ringPath(dial, -90, frac * 360.0), kOrange, 7.0);

        // Droppy Pomodoro precision tick-mark ruler beneath dial.
        const double rulerX = m_pomodoroStartRect.x - 10;
        const double rulerY = m_pomodoroStartRect.y - 34;
        for (int t = 0; t <= 24; ++t) {
            const double tx = rulerX + t * 6.0;
            const bool major = (t % 6) == 0;
            painter.drawLine({tx, rulerY + (major ? 0.0 : 4.0)}, {tx, rulerY + 14.0},
                             ink(t <= int(frac * 24) ? 0.85 : 0.25), major ? 1.5 : 1.0);
        }

        painter.fillRoundedRect(m_pomodoroStartRect, 16, m_island->pomodoroRunning() ? kRed : ink(0.18));
        painter.fillRoundedRect(m_pomodoroResetRect, 12, ink(0.08));

        painter.fillRoundedRect(m_storageBarRect, 5, ink(0.12));
        painter.fillRoundedRect({m_storageBarRect.x, m_storageBarRect.y,
                                 m_storageBarRect.width * m_storagePercent, m_storageBarRect.height},
                                5, m_storagePercent > 0.85 ? kRed : m_storagePercent > 0.65 ? kOrange : kGreen);
        // Dot-matrix storage gauge (5 rows x 8 columns).
        const int lit = int(std::round(m_storagePercent * 40.0));
        int dot = 0;
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 8; ++c) {
                const bool on = dot++ < lit;
                painter.fillEllipse({m_storageBarRect.x + c * 22.0, m_storageBarRect.y + 38 + r * 14.0, 8, 8},
                                    on ? kGreen : ink(0.12));
            }
        }
        painter.fillRoundedRect(m_storageActionRect, 16, kAccent.withAlpha(0.28));
    }

    void paintUsage(ui::Painter &painter, const ui::RectF &)
    {
        for (int i = 0; i < 2; ++i) {
            const ui::RectF ring {m_usageCenter[i].x - 44, m_usageCenter[i].y - 44, 88, 88};
            painter.strokePath(ringPath(ring, 0, 360), ink(0.1), 7.0);
            painter.strokePath(ringPath(ring, -90, std::clamp(m_usage[i], 0.0, 1.0) * 360.0),
                               i == 0 ? kOrange : kGreen, 7.0);
        }
    }

    void paintDashboard(ui::Painter &painter, const ui::RectF &)
    {
        const auto &w = m_island->dashboardWidgets();
        for (size_t i = 0; i < m_widgetCardRects.size() && i < w.size(); ++i) {
            painter.fillRoundedRect(m_widgetCardRects[i], 16, ink(w[i].second ? 0.12 : 0.05));
            painter.strokeRoundedRect(m_widgetCardRects[i], 16, w[i].second ? kAccent.withAlpha(0.6) : ink(0.12), 1);
            painter.fillEllipse({m_widgetCardRects[i].x + 14, m_widgetCardRects[i].y + 48, 12, 12},
                                w[i].second ? kGreen : ink(0.25));
        }
    }

    void paintShelf(ui::Painter &painter, const ui::RectF &)
    {
        painter.fillRoundedRect(m_shelfZipRect, 15, kAccent);
        const auto &items = m_island->shelfItems();
        for (size_t i = 0; i < m_shelfCardRects.size() && i < items.size(); ++i) {
            const ui::RectF r = m_shelfCardRects[i];
            painter.fillRoundedRect(r, 14, ink(0.08));
            // Droppy #008EFB multi-select border.
            if (items[i].selected)
                painter.strokeRoundedRect(r, 14, ui::Color::rgb(0x008EFB), 2);
            painter.fillRoundedRect({r.x + 14, r.y + 14, 28, 30}, 6, ink(0.2));
        }
    }

    void paintMixer(ui::Painter &painter, const ui::RectF &)
    {
        const auto &streams = m_island->audioStreams();
        for (size_t i = 0; i < m_mixerSliderRects.size(); ++i) {
            const double val = i < streams.size() ? streams[i].volume : 0.75;
            const ui::RectF r = m_mixerSliderRects[i];
            painter.fillRoundedRect(r, 7, ink(0.12));
            painter.fillRoundedRect({r.x, r.y, std::max(14.0, r.width * val), r.height}, 7, kAccent);
        }
    }

    void paintSpotlight(ui::Painter &painter, const ui::RectF &)
    {
        painter.fillRoundedRect(m_spotSearchRect, 21, ink(0.12));
        painter.strokeRoundedRect(m_spotSearchRect, 21, kAccent.withAlpha(0.55), 1);
        for (int i = 0; i < 4; ++i)
            painter.fillRoundedRect(m_spotHitRects[i], 14, ink(0.06));
    }

    void paintHudGlyph(ui::Painter &painter, const ui::RectF &r, const std::string &kind)
    {
        if (kind == "airpods") {
            painter.fillRoundedRect({r.x + 3, r.y + 4, 6, 8}, 3, kWhite);
            painter.fillRoundedRect({r.x + 4, r.y + 10, 2, 8}, 1, kWhite);
            painter.fillRoundedRect({r.x + 11, r.y + 4, 6, 8}, 3, kWhite);
            painter.fillRoundedRect({r.x + 14, r.y + 10, 2, 8}, 1, kWhite);
            return;
        }
        if (kind == "volume" || kind == "mute") {
            ui::Path sp;
            sp.moveTo(r.x + 4, r.y + 8);
            sp.lineTo(r.x + 9, r.y + 8);
            sp.lineTo(r.x + 15, r.y + 2);
            sp.lineTo(r.x + 15, r.y + 22);
            sp.lineTo(r.x + 9, r.y + 16);
            sp.lineTo(r.x + 4, r.y + 16);
            sp.close();
            painter.fillPath(sp, kWhite);
            if (kind != "mute")
                painter.strokePath(wavePath(r, 18, 18, 5), kWhite, 1.6);
            return;
        }
        if (kind == "brightness") {
            painter.fillEllipse({r.x + 6, r.y + 6, 8, 8}, kWhite);
            return;
        }
        painter.strokeRoundedRect({r.x + 2, r.y + 6, 16, 10}, 3, kWhite, 1.5);
        painter.fillRoundedRect({r.x + 4, r.y + 8, 12 * m_hudFill, 6}, 2, kWhite);
    }

    void paintTransport(ui::Painter &painter, int index, const ui::RectF &r, bool isPlaying)
    {
        painter.fillEllipse(r, index == 1 ? ink(0.92) : ink(0.12));
        const ui::Color glyph = index == 1 ? ui::Color::rgb(0x0B0B0D) : kWhite;
        const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
        ui::Path path;
        if (index == 1) {
            if (isPlaying) {
                painter.fillRoundedRect({cx - 6, cy - 7, 4, 14}, 1.5, glyph);
                painter.fillRoundedRect({cx + 2, cy - 7, 4, 14}, 1.5, glyph);
            } else {
                path.moveTo(cx - 4, cy - 7);
                path.lineTo(cx + 7, cy);
                path.lineTo(cx - 4, cy + 7);
                path.close();
                painter.fillPath(path, glyph);
            }
            return;
        }
        const auto tri = [&](double x, double dir) {
            path.moveTo(x, cy - 6);
            path.lineTo(x + dir * 9, cy);
            path.lineTo(x, cy + 6);
            path.close();
        };
        if (index == 0) { tri(cx + 4, -1); tri(cx - 2, -1); }
        else { tri(cx - 4, 1); tri(cx + 2, 1); }
        painter.fillPath(path, glyph);
    }

    void paintBars(ui::Painter &painter, ui::RectF rect)
    {
        static constexpr double h[4] = {0.55, 1.0, 0.7, 0.85};
        const double w = 2.5, gap = (rect.width - 4 * w) / 3;
        for (int i = 0; i < 4; ++i) {
            const double bh = rect.height * h[i];
            painter.fillRoundedRect({rect.x + i * (w + gap), rect.y + (rect.height - bh) / 2, w, bh}, 1.2, kGreen);
        }
    }

    Island *m_island;
    ui::ImageView *m_art = nullptr;
    std::vector<ui::Label *> m_allLabels;

    ui::Label *m_compact = nullptr;
    ui::Label *m_title = nullptr;
    ui::Label *m_artist = nullptr;
    ui::Label *m_elapsed = nullptr;
    ui::Label *m_length = nullptr;
    ui::Label *m_peekHeading = nullptr;
    ui::Label *m_peekTitle[2] = {};
    ui::Label *m_peekDetail[2] = {};
    ui::Label *m_hudValue = nullptr;
    ui::Label *m_hudKind = nullptr;
    ui::Label *m_approvalHeader = nullptr;
    ui::Label *m_approvalSummary = nullptr;
    ui::Label *m_approvalReason = nullptr;
    ui::Label *m_approvalDeny = nullptr;
    ui::Label *m_approvalAllow = nullptr;
    ui::Label *m_replyHeader = nullptr;
    ui::Label *m_replyBody = nullptr;
    ui::Label *m_replyChips[3] = {};
    ui::Label *m_switcherLabels[kSwitcherCount] = {};
    ui::Label *m_toastLabel = nullptr;

    std::unique_ptr<MediaWidgets> m_mediaTab;
    std::unique_ptr<CalendarWidgets> m_calendarTab;
    std::unique_ptr<ClipboardWidgets> m_clipboardTab;
    std::unique_ptr<ToolsWidgets> m_toolsTab;
    std::unique_ptr<UsageWidgets> m_usageTab;
    std::unique_ptr<DashboardWidgets> m_dashboardTab;
    std::unique_ptr<ShelfWidgets> m_shelfTab;
    std::unique_ptr<MixerWidgets> m_mixerTab;
    std::unique_ptr<SpotlightWidgets> m_spotlightTab;

    ui::RectF m_switcherRects[kSwitcherCount] = {};
    ui::RectF m_denyRect, m_allowRect;
    ui::RectF m_replyChipRects[3] = {};
    ui::RectF m_transportRects[3] = {};
    ui::RectF m_paneTroughRect, m_paneQueueRect, m_paneLyricsRect, m_scrubberRect;
    ui::RectF m_queueThumbRects[3] = {};
    ui::RectF m_cells[42] = {};
    ui::RectF m_agendaRects[3] = {};
    ui::RectF m_clipRects[4] = {};
    ui::RectF m_clipPinRects[4] = {};
    ui::RectF m_pomodoroStartRect, m_pomodoroResetRect, m_storageActionRect, m_storageBarRect;
    std::vector<ui::RectF> m_widgetCardRects;
    std::vector<ui::RectF> m_shelfCardRects;
    ui::RectF m_shelfZipRect;
    std::vector<ui::RectF> m_mixerSliderRects;
    ui::RectF m_spotSearchRect;
    ui::RectF m_spotHitRects[4] = {};
    ui::PointF m_usageCenter[2] = {};

    int m_todayCell = -1;
    int m_pinnedClip = -1;
    double m_progress = 0;
    double m_hudFill = 0;
    double m_storagePercent = 0;
    double m_usage[2] = {0, 0};
    bool m_showsPlayer = false;
    Pane m_pane = Pane::Queue;
    double m_width = Island::kIdleWidth;
    double m_height = Island::kIdleHeight;
    double m_fromW = 0, m_fromH = 0, m_toW = 0, m_toH = 0;
    std::unique_ptr<ui::Animation> m_animation;
};

int Island::mondayStartColumnForDay(int tmWday, int tmMday)
{
    const int firstWdaySun = ((tmWday - (tmMday - 1)) % 7 + 7) % 7;
    return (firstWdaySun + 6) % 7;
}

Island::Island(Shell *shell, base::dbus::Connection *bus)
    : m_shell(shell)
    , m_bus(bus)
    , m_sceneTimer(core::mainLoop())
    , m_toastTimer(core::mainLoop())
    , m_hoverTimer(core::mainLoop())
    , m_openTimer(core::mainLoop())
    , m_closeTimer(core::mainLoop())
    , m_hudTimer(core::mainLoop())
    , m_tickTimer(core::mainLoop())
{
    loadWidgetsConfig();

    m_players = std::make_unique<MprisManager>(bus);
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto view = std::make_unique<IslandView>(this);
    m_view = view.get();
    m_view->onBodyChanged = [this] { applyMaterial(); };
    m_window->setContentView(std::move(view));
    m_window->setSize(base::Size(int(kOpenWidth), int(kWindowHeight)));

    m_sceneTimer.setInterval(std::chrono::milliseconds(80));
    m_sceneTimer.onTimeout = [this] {
        if (!m_scene.active() || !m_sceneView)
            return;
        m_sceneTime += 0.08;
        m_sceneView->requestPaint();
    };

    m_toastTimer.setSingleShot(true);
    m_toastTimer.setInterval(std::chrono::milliseconds(2600));
    m_toastTimer.onTimeout = [this] {
        m_toastText.clear();
        if (m_view) m_view->refresh();
    };

    m_hoverTimer.setSingleShot(true);
    m_hoverTimer.setInterval(kHoverDelay);
    m_hoverTimer.onTimeout = [this] { peek(); };

    m_openTimer.setSingleShot(true);
    m_openTimer.setInterval(std::chrono::milliseconds(520));
    m_openTimer.onTimeout = [this] { open(); };

    m_closeTimer.setSingleShot(true);
    m_closeTimer.setInterval(kCloseDelay);
    m_closeTimer.onTimeout = [this] { close(); };

    m_hudTimer.setSingleShot(true);
    m_hudTimer.setInterval(kHudDuration);
    m_hudTimer.onTimeout = [this] {
        if (m_state == State::Hud)
            setState(restingState());
    };

    m_tickTimer.setInterval(std::chrono::milliseconds(1000));
    m_tickTimer.onTimeout = [this] {
        if (m_pomodoroRunning) {
            if (m_pomodoroRemaining > 0)
                --m_pomodoroRemaining;
            if (m_pomodoroRemaining == 0) {
                m_pomodoroRunning = false;
                m_pomodoroRemaining = m_pomodoroDuration;
                post("pomodoro", "Pomodoro complete", "Time for a break");
            }
        }
        if (m_view && m_pomodoroRunning && m_state == State::Open)
            m_view->refresh();
    };
    m_tickTimer.start();

    const auto follow = [this] {
        m_playerSubscriptions.clear();
        if (MprisPlayer *player = m_players->current()) {
            m_playerSubscriptions.push_back(player->changed.connect([this] {
                if (m_view) m_view->refresh();
                if (m_state != State::Approval && m_state != State::Reply)
                    setState(m_state == State::Open ? State::Open : restingState());
            }));
            m_playerSubscriptions.push_back(player->playbackStatusChanged.connect([this] {
                if (m_state != State::Approval && m_state != State::Reply)
                    setState(m_state == State::Open ? State::Open : restingState());
            }));
        }
        if (m_state != State::Approval && m_state != State::Reply)
            setState(m_state == State::Open ? State::Open : restingState());
    };
    m_subscriptions.push_back(m_players->currentChanged.connect(follow));
    m_subscriptions.push_back(m_players->currentPlayerChanged.connect(follow));
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(nexiloop::changed().connect([this] {
        applyMaterial();
        if (m_view) m_view->requestPaint();
    }));

    reloadSceneConfig();
    place();
    follow();
}

Island::~Island()
{
    m_sceneTimer.stop();
    m_tickTimer.stop();
    m_subscriptions.clear();
    m_playerSubscriptions.clear();
    if (m_service && m_bus)
        m_bus->releaseName("org.nexiloop.Island");
    m_service.reset();
    m_sceneWindow.reset();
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
    object->addMethod("Hud", [this](const std::string &kind, double value, const std::string &label) {
        hud(kind, value, label);
    });
    object->addMethod("SetTab", [this](const std::string &tab) { setTabByName(tab); });
    object->addMethod("Approve", [this](const std::string &id, const std::string &agent,
                                        const std::string &summary, const std::string &reason) {
        approve(id, agent, summary, reason);
    });
    object->addMethod("ApproveWithToken", [this](const std::string &id, const std::string &agent,
                                                 const std::string &summary, const std::string &reason,
                                                 const std::string &tokenFile) {
        approve(id, agent, summary, reason, tokenFile);
    });
    object->addMethod("ResolveApproval", [this](bool allowed) { resolveApproval(allowed); });
    object->addMethod("ReplyPrompt", [this](const std::string &id, const std::string &sender,
                                            const std::string &message) {
        replyPrompt(id, sender, message);
    });
    object->addMethod("ApplyScene", [this](const std::string &pathOrJson) { applyScene(pathOrJson); });
    object->addMethod("ClearScene", [this] { clearScene(); });
    object->addSignal("ApprovalResolved", "sb");
    object->addSignal("ReplySent", "ss");

    if (!object->publish() || !m_bus->requestName("org.nexiloop.Island", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(object);
    return true;
}

bool Island::hasLazyTabViewAllocated(Tab tab) const
{
    return m_view && m_view->hasLazyTabAllocated(tab);
}

int Island::lazyAllocatedTabCount() const
{
    return m_view ? m_view->lazyAllocatedTabCount() : 0;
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
        if (m_activities.size() >= 3)
            m_view->animateTo(kTriWidth, kTriHeight);
        else if (playing(m_players->current()) && m_activities.empty())
            m_view->animateTo(kMediaActivityWidth, kMediaActivityHeight);
        else
            m_view->animateTo(kActivityWidth, kIdleHeight);
        break;
    case State::Peek:
        m_view->animateTo(kPeekWidth, kPeekHeight);
        break;
    case State::Open:
        m_view->animateTo(kOpenWidth, kOpenHeight);
        break;
    case State::Hud:
        m_view->animateTo(kHudWidth, kHudHeight);
        break;
    case State::Reply:
        m_view->animateTo(kReplyWidth, kReplyHeight);
        break;
    case State::Approval:
        m_view->animateTo(kApprovalWidth, kApprovalHeight);
        break;
    }
    m_view->refresh();
}

void Island::open()
{
    if (m_state == State::Approval)
        return;
    m_closeTimer.stop();
    m_hoverTimer.stop();
    setState(State::Open);
}

void Island::peek()
{
    if (m_state == State::Open || m_state == State::Approval || m_state == State::Reply)
        return;
    setState(State::Peek);
    m_openTimer.start();
}

void Island::close()
{
    if (m_state == State::Approval)
        return;
    m_hoverTimer.stop();
    m_openTimer.stop();
    setState(restingState());
}

void Island::hud(const std::string &kind, double value, const std::string &label)
{
    if (m_state == State::Approval)
        return;
    m_hudKind = kind;
    m_hudValue = value;
    m_hudLabel = label.empty() ? std::to_string(int(std::lround(value * 100))) + "%" : label;
    setState(State::Hud);
    m_hudTimer.start();
}

void Island::setTab(Tab tab)
{
    if (m_state == State::Approval)
        return;
    m_tab = tab;
    if (m_state != State::Open)
        open();
    else
        m_view->refresh();
}

bool Island::setTabByName(const std::string &tab)
{
    if (tab == "media") setTab(Tab::Media);
    else if (tab == "calendar") setTab(Tab::Calendar);
    else if (tab == "clipboard") setTab(Tab::Clipboard);
    else if (tab == "tools") setTab(Tab::Tools);
    else if (tab == "usage") setTab(Tab::Usage);
    else if (tab == "dashboard" || tab == "widgets") setTab(Tab::Dashboard);
    else if (tab == "shelf") setTab(Tab::Shelf);
    else if (tab == "mixer") setTab(Tab::Mixer);
    else if (tab == "spotlight") setTab(Tab::Spotlight);
    else return false;
    return true;
}

void Island::approve(const std::string &id, const std::string &agent,
                     const std::string &summary, const std::string &reason,
                     const std::string &tokenFile)
{
    m_hoverTimer.stop();
    m_openTimer.stop();
    m_closeTimer.stop();
    m_hudTimer.stop();
    std::string tok = tokenFile;
    if (tok.empty()) {
        std::error_code ec;
        fs::create_directories(approvalsDirectory(), ec);
        tok = approvalsDirectory() + "/" + id + ".json";
    }
    m_approval = {id, agent.empty() ? "Agent" : agent, summary, reason, tok};
    setState(State::Approval);
}

bool Island::resolveApproval(bool allowed)
{
    if (m_state != State::Approval)
        return false;
    const ApprovalRequest req = m_approval;
    if (!req.tokenFile.empty()) {
        std::error_code ec;
        fs::create_directories(fs::path(req.tokenFile).parent_path(), ec);
        std::ofstream out(req.tokenFile, std::ios::trunc);
        if (out) {
            out << "{\"approvalId\":\"" << req.id << "\",\"verdict\":\""
                << (allowed ? "approved" : "denied") << "\",\"used\":false}\n";
        }
    }
    if (m_service)
        m_service->emitSignal("ApprovalResolved", req.id, allowed);
    approvalResolved.emit(req.id, allowed);
    m_approval = {};
    showToast(allowed ? ("Approved: " + req.summary) : ("Denied: " + req.summary), !allowed);
    setState(restingState());
    return true;
}

void Island::replyPrompt(const std::string &id, const std::string &sender, const std::string &message)
{
    if (m_state == State::Approval)
        return;
    m_reply = {id, sender, message};
    setState(State::Reply);
}

void Island::sendReply(const std::string &text)
{
    const std::string id = m_reply.id;
    if (m_service)
        m_service->emitSignal("ReplySent", id, text);
    replySent.emit(id, text);
    m_reply = {};
    showToast("Reply sent");
    setState(restingState());
}

void Island::post(const std::string &id, const std::string &title, const std::string &detail)
{
    auto it = std::find_if(m_activities.begin(), m_activities.end(), [&](const Activity &a) { return a.id == id; });
    if (it != m_activities.end())
        m_activities.erase(it);
    m_activities.push_back({id, title, detail});
    if (m_state != State::Approval && m_state != State::Reply)
        setState(m_state == State::Open ? State::Open : restingState());
}

void Island::clear(const std::string &id)
{
    std::erase_if(m_activities, [&](const Activity &a) { return a.id == id; });
    if (m_state != State::Approval && m_state != State::Reply)
        setState(m_state == State::Open ? State::Open : restingState());
}

void Island::pointerEntered()
{
    m_closeTimer.stop();
    if (m_state == State::Open || m_state == State::Approval || m_state == State::Reply)
        return;
    if (restingState() == State::Activity)
        m_hoverTimer.start();
    else
        m_openTimer.start();
}

void Island::pointerLeft()
{
    m_hoverTimer.stop();
    m_openTimer.stop();
    if (m_state == State::Open || m_state == State::Peek)
        m_closeTimer.start();
}

void Island::togglePomodoro()
{
    if (m_pomodoroRemaining <= 0)
        m_pomodoroRemaining = m_pomodoroDuration;
    m_pomodoroRunning = !m_pomodoroRunning;
    if (m_view) m_view->refresh();
}

void Island::resetPomodoro()
{
    m_pomodoroRunning = false;
    m_pomodoroRemaining = m_pomodoroDuration;
    if (m_view) m_view->refresh();
}

int Island::usagePercent(bool codex) const
{
    std::ifstream file(configDirectory() + "/usage.conf");
    if (!file)
        return 0;
    const std::string key = codex ? "codex" : "claude";
    std::string line;
    while (std::getline(file, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos || line.substr(0, eq) != key)
            continue;
        try {
            return std::clamp(std::stoi(line.substr(eq + 1)), 0, 100);
        } catch (...) {
            return 0;
        }
    }
    return 0;
}

void Island::storage(double &used, double &total) const
{
    used = 0;
    total = 0;
    struct statvfs info {};
    if (::statvfs("/", &info) != 0)
        return;
    total = double(info.f_blocks) * info.f_frsize;
    used = double(info.f_blocks - info.f_bfree) * info.f_frsize;
}

void Island::cleanCache()
{
    uintmax_t removed = 0;
    std::error_code error;
    for (const std::string &directory : {base::paths::cacheHome() + "/thumbnails",
                                         base::paths::cacheHome() + "/cutefish"}) {
        for (fs::recursive_directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
            if (!it->is_regular_file(error))
                continue;
            const uintmax_t size = it->file_size(error);
            if (fs::remove(it->path(), error))
                removed += size;
        }
        error.clear();
    }
    showToast("Storage cleaned (" + std::to_string(removed / (1024 * 1024)) + " MB freed)");
    post("cleaner", "Storage cleaned", std::to_string(removed / (1024 * 1024)) + " MB freed");
    if (m_view)
        m_view->refresh();
}

void Island::reloadShelf()
{
    const std::string dir = shelfDirectory();
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::vector<ShelfItem> next;
    for (const auto &entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec))
            continue;
        const std::string name = entry.path().filename().string();
        bool wasSelected = false;
        for (const ShelfItem &old : m_shelf) {
            if (old.name == name) {
                wasSelected = old.selected;
                break;
            }
        }
        next.push_back({name, entry.path().string(), entry.file_size(ec), wasSelected});
    }
    std::sort(next.begin(), next.end(), [](const ShelfItem &a, const ShelfItem &b) { return a.name < b.name; });
    m_shelf = std::move(next);
}

void Island::toggleShelfSelection(size_t index)
{
    if (index < m_shelf.size())
        m_shelf[index].selected = !m_shelf[index].selected;
}

std::string Island::compressSelectedShelfToZip()
{
    reloadShelf();
    if (m_shelf.empty()) {
        showToast("No shelf files to compress", true);
        return {};
    }
    std::vector<std::string> targets;
    for (const ShelfItem &it : m_shelf) {
        if (it.selected && it.name != "shelf-bundle.zip")
            targets.push_back(it.path);
    }
    if (targets.empty()) {
        for (const ShelfItem &it : m_shelf) {
            if (it.name != "shelf-bundle.zip")
                targets.push_back(it.path);
        }
    }
    if (targets.empty())
        return {};

    const std::string zipPath = shelfDirectory() + "/shelf-bundle.zip";
    pid_t pid = ::fork();
    if (pid == 0) {
        std::vector<std::string> args = {
                "python3", "-c",
                "import os,sys,zipfile;z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED);"
                "[z.write(p,os.path.basename(p)) for p in sys.argv[2:] if os.path.isfile(p)];z.close()",
                zipPath};
        args.insert(args.end(), targets.begin(), targets.end());
        std::vector<char *> argv;
        for (auto &a : args)
            argv.push_back(a.data());
        argv.push_back(nullptr);
        ::execvp("python3", argv.data());
        ::_exit(127);
    }
    if (pid > 0) {
        int status = 0;
        ::waitpid(pid, &status, 0);
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            reloadShelf();
            showToast("Compressed to shelf-bundle.zip");
            return zipPath;
        }
    }
    showToast("Compression failed", true);
    return {};
}

void Island::loadWidgetsConfig()
{
    m_widgets = {{"Media", true}, {"Calendar", true}, {"Timer", true},
                 {"System", true}, {"Shelf", true}, {"Weather", false}};
    std::ifstream in(configDirectory() + "/island.conf");
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = trim(line.substr(0, eq));
        const std::string v = trim(line.substr(eq + 1));
        for (auto &w : m_widgets) {
            if (w.first == k)
                w.second = (v == "1" || v == "true");
        }
    }
}

void Island::saveWidgetsConfig() const
{
    std::error_code ec;
    fs::create_directories(configDirectory(), ec);
    std::ofstream out(configDirectory() + "/island.conf", std::ios::trunc);
    if (!out) return;
    out << "[Widgets]\n";
    for (const auto &w : m_widgets)
        out << w.first << "=" << (w.second ? "true" : "false") << "\n";
}

void Island::toggleWidget(size_t index)
{
    if (index >= m_widgets.size())
        return;
    m_widgets[index].second = !m_widgets[index].second;
    saveWidgetsConfig();
}

void Island::reloadAudioStreams()
{
    m_streams.clear();
    if (FILE *fp = ::popen("wpctl status 2>/dev/null", "r")) {
        char buf[512];
        bool inStreams = false;
        while (std::fgets(buf, sizeof(buf), fp)) {
            const std::string line = buf;
            if (line.find("Streams:") != std::string::npos) {
                inStreams = true;
                continue;
            }
            if (inStreams && line.find("Video") != std::string::npos)
                break;
            if (inStreams && line.find('.') != std::string::npos) {
                const auto dot = line.find('.');
                const std::string id = trim(line.substr(0, dot));
                const bool numeric = !id.empty() && std::all_of(id.begin(), id.end(), ::isdigit);
                if (numeric) {
                    const std::string rest = trim(line.substr(dot + 1));
                    m_streams.push_back({id, rest.empty() ? "Stream " + id : rest, 0.75, false});
                    if (m_streams.size() >= 4) break;
                }
            }
        }
        ::pclose(fp);
    }
    if (m_streams.empty() && m_players) {
        for (const std::string &svc : m_players->availableServices()) {
            m_streams.push_back({svc, svc.substr(svc.rfind('.') + 1), 0.75, false});
            if (m_streams.size() >= 4) break;
        }
    }
    if (m_streams.empty())
        m_streams.push_back({"master", "System Output", 0.75, false});
}

void Island::setStreamVolume(size_t index, double volume)
{
    if (index >= m_streams.size())
        return;
    volume = std::clamp(volume, 0.0, 1.0);
    m_streams[index].volume = volume;
    const std::string &id = m_streams[index].id;
    const bool numeric = !id.empty() && std::all_of(id.begin(), id.end(), ::isdigit);
    if (numeric) {
        const std::string cmd = "wpctl set-volume " + id + " " + std::to_string(volume) + " >/dev/null 2>&1";
        std::system(cmd.c_str());
    }
}

void Island::showToast(const std::string &message, bool warning)
{
    m_toastText = message;
    m_toastWarning = warning;
    m_toastTimer.start();
    if (m_view) m_view->refresh();
}

bool Island::applyScene(const std::string &pathOrJson)
{
    bool ok = false;
    if (pathOrJson.find('{') != std::string::npos)
        ok = m_scene.loadFromJson(pathOrJson);
    else
        ok = m_scene.loadFromFile(pathOrJson);

    if (!ok) {
        clearScene();
        return false;
    }

    if (!m_sceneWindow) {
        m_sceneWindow = std::make_unique<ShellWindow>(m_shell, wm::WindowRole::Desktop);
        m_sceneWindow->setFocusPolicy(wm::FocusPolicy::NoFocus);
        auto v = std::make_unique<SceneOverlayView>(this);
        m_sceneView = v.get();
        m_sceneWindow->setContentView(std::move(v));
    }
    place();
    m_sceneWindow->setInputRegion(base::Region());
    if (!m_sceneWindow->isShown())
        m_sceneWindow->show();
    m_sceneView->requestPaint();
    m_sceneTimer.start();
    return true;
}

void Island::clearScene()
{
    m_scene.clear();
    m_sceneTimer.stop();
    if (m_sceneWindow && m_sceneWindow->isShown())
        m_sceneWindow->hide();
}

void Island::reloadSceneConfig()
{
    const std::string path = configDirectory() + "/scene.json";
    if (fs::exists(path))
        applyScene(path);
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
        if (m_sceneWindow && m_sceneWindow->isShown())
            m_sceneWindow->hide();
        return;
    }
    const int width = int(kOpenWidth);
    const int height = int(kWindowHeight);
    const base::Rect bounds = output->bounds;
    m_window->setGeometry(base::Rect(bounds.x() + (bounds.width() - width) / 2,
                                     bounds.y() + int(kTopGap), width, height));
    if (m_sceneWindow) {
        m_sceneWindow->setGeometry(bounds);
        m_sceneWindow->setInputRegion(base::Region());
    }
    applyMaterial();
    if (!m_window->isShown())
        m_window->show();
}

void Island::applyMaterial()
{
    const ui::RectF body = m_view->body();
    const base::Rect rect(int(std::floor(body.x)), int(std::floor(body.y)),
                          int(std::ceil(body.width)), int(std::ceil(body.height)));

    base::Region input;
    ui::Path blurShape;
    if (isTriIsland()) {
        for (const ui::RectF &r : m_view->triIslandRects()) {
            const base::Rect br(int(std::floor(r.x)), int(std::floor(r.y)),
                                int(std::ceil(r.width)), int(std::ceil(r.height)));
            input = input.united(base::Region(br));
            blurShape.addRoundedRect(r, 25, 25);
        }
    } else {
        input = base::Region(rect);
        if (m_state == State::Open) {
            const ui::RectF sw = m_view->switcherBarRect();
            const base::Rect sr(int(std::floor(sw.x)), int(std::floor(sw.y)),
                                int(std::ceil(sw.width)), int(std::ceil(sw.height)));
            input = input.united(base::Region(sr));
            const int r = int(std::min(body.height / 2, 26.0));
            blurShape.addRoundedRect(body, r, r);
            blurShape.addRoundedRect(sw, 18, 18);
        }
    }
    m_window->setInputRegion(input);

    const int radius = int(std::min(body.height / 2, 26.0));
    if (nexiloop::materialFor(nexiloop::Surface::Notch) == nexiloop::Material::Normal) {
        m_window->setBackgroundBlur(base::Rect(), 0);
        return;
    }
    const base::Rect blurBounds = m_state == State::Open
            ? base::Rect(rect.x(), rect.y(), rect.width(), int(kWindowHeight))
            : rect;
    m_window->setBackgroundBlur(blurBounds, radius,
                                popupGlass(0.05, 0.05, 0.06, 0.55, nexiloop::Surface::Notch),
                                blurShape);
}

} // namespace cutefish::shell
