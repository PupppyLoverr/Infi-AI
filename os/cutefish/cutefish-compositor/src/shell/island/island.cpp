// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island.h"

#include <sys/statvfs.h>

#include <algorithm>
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

static const base::LogCategory cfIsland("nexiloop.shell.island");

static bool playing(const MprisPlayer *player)
{
    return player && player->playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

namespace {

// The Droppy palette, taken from the reference pack: labels are white on the
// smoked glass, the accents are iOS's.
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

} // namespace

// The drawn body: a black notch that grows between the states. Idle and
// Activity hang from the top edge with concave ears; the drawer and the HUD
// are free-floating rounded cards below it.
class IslandView : public ui::View
{
public:
    explicit IslandView(Island *island)
        : m_island(island)
    {
        const auto label = [this](double size, int weight, double alpha) {
            ui::Label *item = addChild<ui::Label>();
            item->setFontSize(size);
            item->setWeight(weight);
            item->setColor(ink(alpha));
            item->setElide(ui::Label::Elide::Right);
            item->setVisible(false);
            return item;
        };

        m_title = label(17, 600, 1.0);
        m_artist = label(13, 400, 0.62);
        m_elapsed = label(10, 500, 0.55);
        m_length = label(10, 500, 0.55);
        m_compact = label(12, 600, 1.0);
        m_compact->setTextAlignment(ui::Label::TextAlignment::Center);

        m_month = label(16, 600, 0.95);
        m_monthDetail = label(11, 400, 0.55);
        for (int i = 0; i < 7; ++i) {
            m_weekdays[i] = label(10, 600, 0.45);
            m_weekdays[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }
        for (int i = 0; i < 42; ++i) {
            m_days[i] = label(12, 400, 0.85);
            m_days[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }

        for (int i = 0; i < 4; ++i) {
            m_clipText[i] = label(12, 500, 0.92);
            m_clipTime[i] = label(10, 400, 0.45);
        }
        for (int i = 0; i < 3; ++i) {
            m_queueTitle[i] = label(12, 500, 0.9);
            m_queueLength[i] = label(10, 400, 0.45);
            m_queueLength[i]->setTextAlignment(ui::Label::TextAlignment::Right);
        }

        for (int i = 0; i < static_cast<int>(Island::Tab::Count); ++i) {
            m_tabs[i] = label(11, 600, 0.55);
            m_tabs[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }
        static const char *const kTabNames[] = {"Media", "Calendar", "Clipboard", "Tools", "Usage"};
        for (int i = 0; i < static_cast<int>(Island::Tab::Count); ++i)
            m_tabs[i]->setText(kTabNames[i]);

        m_paneQueue = label(10, 600, 0.45);
        m_paneQueue->setText("PLAYING NEXT");
        m_paneLyrics = label(10, 600, 0.45);
        m_paneLyrics->setText("LYRICS");
        m_paneEmpty = label(11, 400, 0.45);
        m_paneEmpty->setTextAlignment(ui::Label::TextAlignment::Center);

        m_pomodoroTime = label(26, 600, 0.96);
        m_pomodoroTime->setTextAlignment(ui::Label::TextAlignment::Center);
        m_pomodoroPhase = label(10, 600, 0.45);
        m_pomodoroPhase->setTextAlignment(ui::Label::TextAlignment::Center);
        m_pomodoroStart = label(11, 600, 0.9);
        m_pomodoroStart->setTextAlignment(ui::Label::TextAlignment::Center);
        m_pomodoroReset = label(11, 600, 0.9);
        m_pomodoroReset->setTextAlignment(ui::Label::TextAlignment::Center);
        m_pomodoroReset->setText("Reset");

        m_storageTitle = label(12, 600, 0.6);
        m_storageTitle->setText("Storage");
        m_storageDetail = label(10, 400, 0.5);
        m_storageAction = label(11, 600, 0.9);
        m_storageAction->setText("Clean cache");
        m_storageAction->setTextAlignment(ui::Label::TextAlignment::Center);

        for (int i = 0; i < 2; ++i) {
            m_usageName[i] = label(11, 600, 0.6);
            m_usageName[i]->setText(i == 0 ? "Claude" : "Codex");
            m_usageName[i]->setTextAlignment(ui::Label::TextAlignment::Center);
            m_usagePercent[i] = label(15, 600, 0.95);
            m_usagePercent[i]->setTextAlignment(ui::Label::TextAlignment::Center);
        }

        for (int i = 0; i < 2; ++i) {
            m_peekTitle[i] = label(12, 600, 0.95);
            m_peekDetail[i] = label(10, 400, 0.5);
            m_peekDetail[i]->setTextAlignment(ui::Label::TextAlignment::Right);
        }
        m_peekHeading = label(9, 600, 0.4);
        m_peekHeading->setText("LIVE ACTIVITIES");

        m_hudValue = label(20, 600, 0.96);
        m_hudKind = label(10, 600, 0.5);

        m_art = addChild<ui::ImageView>();
        m_art->setFillMode(ui::ImageView::FillMode::PreserveAspectCrop);
        m_art->setCornerRadius(18);
        m_art->setVisible(false);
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

        for (int i = 0; i < static_cast<int>(Island::Tab::Count); ++i) {
            if (m_tabRects[i].contains(event.position)) {
                m_island->setTab(static_cast<Island::Tab>(i));
                return;
            }
        }

        if (m_island->state() == Island::State::Activity && m_showsPlayer) {
            MprisPlayer *player = m_island->players()->current();
            for (int i = 0; i < 3; ++i) {
                if (player && m_transportRects[i].contains(event.position)) {
                    if (i == 0)
                        player->previous();
                    else if (i == 1)
                        player->playPause();
                    else
                        player->next();
                    return;
                }
            }
        }

        if (m_island->tab() == Island::Tab::Media) {
            MprisPlayer *player = m_island->players()->current();
            for (int i = 0; i < 3; ++i) {
                if (!m_transportRects[i].contains(event.position))
                    continue;
                if (!player)
                    return;
                if (i == 0)
                    player->previous();
                else if (i == 1)
                    player->playPause();
                else
                    player->next();
                return;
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
        }

        if (m_island->tab() == Island::Tab::Tools) {
            if (m_pomodoroStartRect.contains(event.position))
                m_island->togglePomodoro();
            else if (m_pomodoroResetRect.contains(event.position))
                m_island->resetPomodoro();
            else if (m_storageActionRect.contains(event.position))
                m_island->cleanCache();
            refresh();
        }
    }

    // Grows the body from what is drawn towards `width` x `height`.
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
            m_animation->setDuration(std::chrono::milliseconds(300));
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
        m_artist->setText(detail);
        m_compact->setText(state == Island::State::Activity ? title : std::string());
        m_art->setSource(art);
        m_art->setVisible(!art.empty()
                          && ((state == Island::State::Open && m_island->tab() == Island::Tab::Media)
                              || (state == Island::State::Activity && m_showsPlayer)));
        m_showsPlayer = player && activities.empty();

        // Media times.
        const int64_t length = player ? player->length() : 0;
        const int64_t position = player ? player->position() : 0;
        m_progress = length > 0 ? std::clamp(double(position) / double(length), 0.0, 1.0) : 0.0;
        m_elapsed->setText(clockText(int(position / 1000000)));
        m_length->setText(clockText(int(length / 1000000)));

        // The queue lists the other players, which is what "up next" can
        // honestly mean for MPRIS.
        int row = 0;
        for (const std::string &service : m_island->players()->availableServices()) {
            if (row >= 3)
                break;
            MprisPlayer *other = nullptr;
            if (service == (player ? player->service() : std::string()))
                continue;
            other = nullptr;
            (void)other;
            m_queueTitle[row]->setText(service.substr(service.find('.') + 1));
            m_queueLength[row]->setText("Ready");
            ++row;
        }
        for (int i = row; i < 3; ++i) {
            m_queueTitle[i]->setText(std::string());
            m_queueLength[i]->setText(std::string());
        }
        if (row == 0) {
            m_queueTitle[0]->setText(player ? "Nothing else queued" : "Nothing playing");
            m_queueTitle[0]->setColor(ink(0.45));
        } else {
            m_queueTitle[0]->setColor(ink(0.9));
        }

        // Calendar glance.
        std::time_t now = std::time(nullptr);
        std::tm local {};
        localtime_r(&now, &local);
        static const char *const kMonths[] = {"January", "February", "March", "April", "May", "June", "July",
                                             "August", "September", "October", "November", "December"};
        m_month->setText(std::string(kMonths[local.tm_mon]) + " " + std::to_string(local.tm_year + 1900));
        m_monthDetail->setText("Today, " + std::to_string(local.tm_mday));
        static const char *const kWeekdays[] = {"M", "T", "W", "T", "F", "S", "S"};
        for (int i = 0; i < 7; ++i)
            m_weekdays[i]->setText(kWeekdays[i]);
        const int monthStart = (local.tm_wday + 6) % 7; // Monday first
        const int daysInMonth = [&] {
            static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            const int year = local.tm_year + 1900;
            const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
            return kDays[local.tm_mon] + (local.tm_mon == 1 && leap ? 1 : 0);
        }();
        int day = 1 - monthStart;
        for (int cell = 0; cell < 42; ++cell, ++day) {
            const bool inMonth = day >= 1 && day <= daysInMonth;
            m_days[cell]->setText(inMonth ? std::to_string(day) : std::string());
            m_days[cell]->setColor(inMonth ? ink(day == local.tm_mday ? 1.0 : 0.82) : ink(0.2));
        }
        m_todayCell = monthStart + local.tm_mday - 1;

        // The clipboard history, read from the store the clipboard service
        // keeps (~/.local/share/cutefish/clipboard-history/index.json), and
        // only while that tab is the one drawn.
        int clipRow = 0;
        const std::string index = base::paths::dataHome() + "/cutefish/clipboard-history/index.json";
        if (m_island->tab() == Island::Tab::Clipboard) {
            if (std::ifstream file(index); file) {
                std::stringstream buffer;
                buffer << file.rdbuf();
                const auto parsed = base::json::Value::parse(buffer.str());
                if (parsed && parsed->isArray()) {
                    for (const base::json::Value &record : parsed->toArray()) {
                        if (clipRow >= 4)
                            break;
                        std::string text = record["text"].toString();
                        const int kind = int(record["kind"].toInt(0));
                        if (kind == 1)
                            text = "Image";
                        else if (kind == 2 && text.empty())
                            text = "Files";
                        std::replace(text.begin(), text.end(), '\n', ' ');
                        if (text.size() > 160)
                            text = text.substr(0, 159) + "...";
                        m_clipText[clipRow]->setText(text);
                        m_clipTime[clipRow]->setText(kind == 1 ? "Image" : kind == 2 ? "Files" : "Text");
                        ++clipRow;
                    }
                }
            }
            for (int i = clipRow; i < 4; ++i) {
                m_clipText[i]->setText(i == 0 ? "Nothing copied yet" : std::string());
                m_clipTime[i]->setText(std::string());
            }
        }

        // Tools.
        m_pomodoroTime->setText(clockText(m_island->pomodoroRemaining()));
        m_pomodoroPhase->setText(m_island->pomodoroRunning() ? "FOCUS" : "READY");
        m_pomodoroStart->setText(m_island->pomodoroRunning() ? "Pause" : "Start");
        double used = 0, total = 0;
        m_island->storage(used, total);
        m_storageDetail->setText(total > 0 ? std::to_string(int(std::lround(used / total * 100))) + "% used"
                                          : std::string());
        m_storagePercent = total > 0 ? used / total : 0;

        for (int i = 0; i < 2; ++i) {
            const int percent = m_island->usagePercent(i == 1);
            m_usagePercent[i]->setText(std::to_string(percent) + "%");
            m_usage[i] = percent / 100.0;
        }

        // The peek rows: the newest two activities, or the player as one.
        for (int i = 0; i < 2; ++i) {
            if (i < int(activities.size())) {
                const auto &activity = activities[activities.size() - 1 - i];
                m_peekTitle[i]->setText(activity.title);
                m_peekDetail[i]->setText(activity.detail);
            } else if (i == 0 && player) {
                m_peekTitle[i]->setText(player->title());
                m_peekDetail[i]->setText(player->artist());
            } else {
                m_peekTitle[i]->setText(std::string());
                m_peekDetail[i]->setText(std::string());
            }
        }

        // The HUD.
        m_hudValue->setText(m_island->hudLabel());
        m_hudKind->setText(m_island->hudKind());
        m_hudFill = std::clamp(m_island->hudValue(), 0.0, 1.0);

        requestLayout();
        requestPaint();
    }

    std::function<void()> onBodyChanged;

protected:
    void layout() override
    {
        const ui::RectF b = body();
        const double x0 = b.x, y0 = b.y;

        for (auto *item : allLabels())
            item->setVisible(false);

        const Island::State state = m_island->state();
        if (state == Island::State::Idle) {
            return;
        }

        if (state == Island::State::Activity) {
            if (m_showsPlayer && b.height > 48) {
                // Droppy's compact player: art 32 at r 7 in the corner, the
                // track at 13 over the artist at 11 beside it, the times at 9
                // either side of the rail, the transport on a 30.75 pitch.
                m_art->setCornerRadius(7);
                m_art->setGeometry({x0 + 8, y0 + 8, 32, 32});
                const double textWidth = std::max(0.0, b.width - 46 - 28);
                m_title->setFontSize(13);
                m_title->setColor(ink(0.93));
                m_title->setGeometry({x0 + 46, y0 + 8, textWidth, 16});
                m_artist->setFontSize(11);
                m_artist->setColor(ink(0.58));
                m_artist->setGeometry({x0 + 46, y0 + 24, textWidth, 14});
                m_elapsed->setFontSize(9);
                m_elapsed->setGeometry({x0 + 8, y0 + 44, 30, 12});
                m_length->setFontSize(9);
                m_length->setTextAlignment(ui::Label::TextAlignment::Right);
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
            m_hudValue->setGeometry({x0 + 74, y0 + 30, 150, 26});
            m_hudKind->setGeometry({x0 + 74, y0 + 56, 150, 14});
            m_hudValue->setVisible(true);
            m_hudKind->setVisible(true);
            return;
        }

        // The drawer.
        const double gap = 6;
        const double tabWidth = (b.width - 32 - 4 * gap) / 5;
        for (int i = 0; i < static_cast<int>(Island::Tab::Count); ++i) {
            m_tabRects[i] = {x0 + 16 + i * (tabWidth + gap), y0 + 12, tabWidth, 30};
            m_tabs[i]->setGeometry({m_tabRects[i].x, m_tabRects[i].y + 7, tabWidth, 16});
            m_tabs[i]->setVisible(true);
            m_tabs[i]->setColor(i == static_cast<int>(m_island->tab())
                                        ? ui::Color::rgb(0x000000)
                                        : ink(0.62));
        }

        switch (m_island->tab()) {
        case Island::Tab::Media:
            layoutMedia(b, x0, y0);
            break;
        case Island::Tab::Calendar:
            layoutCalendar(b, x0, y0);
            break;
        case Island::Tab::Clipboard:
            layoutClipboard(b, x0, y0);
            break;
        case Island::Tab::Tools:
            layoutTools(b, x0, y0);
            break;
        case Island::Tab::Usage:
            layoutUsage(b, x0, y0);
            break;
        case Island::Tab::Count:
            break;
        }
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = body();
        if (b.width <= 0 || b.height <= 0)
            return;

        const Island::State state = m_island->state();
        const bool compactPlayer = m_showsPlayer && state == Island::State::Activity && b.height > 48;
        const double radius = state == Island::State::Open ? Island::kOpenRadius
                : compactPlayer                         ? Island::kCompactRadius
                : state == Island::State::Hud           ? std::min(b.height / 2, 26.0)
                                                        : std::min(b.height / 2, 16.0);

        // Droppy's fill is black: #000000 to #030306 flat across every state,
        // opaque, nothing tinted by the cover. The only chrome it carries is a
        // hairline along the top edge, so nothing is stroked round the body.
        painter.fillRoundedRect(b, radius, ui::Color::rgb(0x000000));
        {
            const double inset = std::min(b.width * 0.2, radius * 1.3);
            const double width = std::max(0.0, b.width - inset * 2);
            if (width > 0)
                painter.drawHorizontalLine(b.x + inset, b.y + 0.5, width, ink(0.30), 1);
        }

        if (state == Island::State::Idle)
            return;

        if (state == Island::State::Activity) {
            if (compactPlayer) {
                // The header module's scrub row and its bare transport, on
                // Droppy's 30.75 px pitch: where the track is, the rail, what
                // is left of it, then previous, play/pause and next.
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
                if (m_peekTitle[i]->text().empty())
                    continue;
                painter.fillEllipse({b.x + 18, b.y + 46 + i * 36, 8, 8}, i == 0 ? kOrange : kViolet);
            }
            return;
        }

        if (state == Island::State::Hud) {
            const ui::RectF ring {b.x + 22, b.y + 25, 40, 40};
            painter.strokePath(ringPath(ring, 0.0, 360.0), ink(0.14), 4.0);
            const ui::Color tint = m_island->hudKind() == "brightness" ? kOrange
                    : m_island->hudKind() == "battery" ? kGreen
                                                       : kAccent;
            painter.strokePath(ringPath(ring, -90.0, m_hudFill * 360.0), tint, 4.0);
            paintHudGlyph(painter, {b.x + 32, b.y + 35, 20, 20}, tint);
            return;
        }

        // The tab row: Droppy's segmented trough (171205) — one 30 px trough,
        // the selected segment a white capsule carrying a black label, every
        // other label white at 62 %. No stroke anywhere.
        painter.fillRoundedRect({m_tabRects[0].x, m_tabRects[0].y,
                                 m_tabRects[static_cast<int>(Island::Tab::Count) - 1].x
                                         + m_tabRects[static_cast<int>(Island::Tab::Count) - 1].width
                                         - m_tabRects[0].x,
                                 m_tabRects[0].height},
                                15, ui::Color::rgb(0x1D1D1F));
        for (int i = 0; i < static_cast<int>(Island::Tab::Count); ++i) {
            const bool active = i == static_cast<int>(m_island->tab());
            if (active)
                painter.fillRoundedRect(m_tabRects[i], 15, ink(0.96));
        }

        switch (m_island->tab()) {
        case Island::Tab::Media:
            paintMedia(painter, b);
            break;
        case Island::Tab::Calendar:
            paintCalendar(painter, b);
            break;
        case Island::Tab::Clipboard:
            paintClipboard(painter, b);
            break;
        case Island::Tab::Tools:
            paintTools(painter, b);
            break;
        case Island::Tab::Usage:
            paintUsage(painter, b);
            break;
        case Island::Tab::Count:
            break;
        }
    }

private:
    enum class Pane { Queue, Lyrics };

    std::vector<ui::Label *> allLabels() const
    {
        std::vector<ui::Label *> labels = {m_title,       m_artist,      m_elapsed,      m_length,
                                           m_compact,    m_month,       m_monthDetail,  m_paneQueue,
                                           m_paneLyrics, m_paneEmpty,   m_pomodoroTime, m_pomodoroPhase,
                                           m_pomodoroStart, m_pomodoroReset, m_storageTitle, m_storageDetail,
                                           m_storageAction, m_peekHeading, m_hudValue,    m_hudKind};
        for (auto *item : m_weekdays)
            labels.push_back(item);
        for (auto *item : m_days)
            labels.push_back(item);
        for (auto *item : m_clipText)
            labels.push_back(item);
        for (auto *item : m_clipTime)
            labels.push_back(item);
        for (auto *item : m_queueTitle)
            labels.push_back(item);
        for (auto *item : m_queueLength)
            labels.push_back(item);
        for (auto *item : m_tabs)
            labels.push_back(item);
        for (auto *item : m_peekTitle)
            labels.push_back(item);
        for (auto *item : m_peekDetail)
            labels.push_back(item);
        for (auto *item : m_usageName)
            labels.push_back(item);
        for (auto *item : m_usagePercent)
            labels.push_back(item);
        return labels;
    }

    // Droppy's full-window player, at the drawer's size (references 171023
    // and 171029): the cover as the ground of the leading half with the
    // transport on it, the queue rail beside it, the clock and the pane
    // switch along the top.
    void layoutMedia(const ui::RectF &b, double x0, double y0)
    {
        const double pad = 18;
        const double artW = std::floor(b.width * 0.46);

        m_art->setCornerRadius(18);
        if (m_art->isVisible())
            m_art->setGeometry({x0, y0, artW, b.height});

        // The rail: its heading, then the pane switch, both right of the art.
        const double railX = x0 + artW + 18;
        const double railW = std::max(0.0, b.width - artW - 36);
        m_paneQueue->setGeometry({railX, y0 + 16, railW, 14});
        m_paneLyrics->setGeometry({railX, y0 + 16, railW, 14});
        m_paneQueue->setVisible(m_pane == Pane::Queue);
        m_paneLyrics->setVisible(m_pane == Pane::Lyrics);

        m_paneTroughRect = {railX, y0 + 36, railW, 28};
        m_paneQueueRect = {railX + 3, y0 + 39, railW / 2 - 4, 22};
        m_paneLyricsRect = {railX + railW / 2 + 1, y0 + 39, railW / 2 - 4, 22};

        // The track block sits on the cover, low and left, as 171029 lays it.
        const double textX = pad;
        const double textW = std::max(0.0, artW - pad * 2 - 12);
        m_title->setFontSize(22);
        m_title->setWeight(600);
        m_title->setColor(ink(0.97));
        m_title->setGeometry({textX, y0 + b.height - 168, textW, 28});
        m_artist->setFontSize(15);
        m_artist->setColor(ink(0.62));
        m_artist->setGeometry({textX, y0 + b.height - 138, textW, 20});
        m_elapsed->setFontSize(10);
        m_elapsed->setGeometry({textX, y0 + b.height - 84, 34, 14});
        m_length->setFontSize(10);
        m_length->setTextAlignment(ui::Label::TextAlignment::Right);
        m_length->setGeometry({textX + textW - 34, y0 + b.height - 84, 34, 14});
        m_title->setVisible(true);
        m_artist->setVisible(true);
        m_elapsed->setVisible(true);
        m_length->setVisible(true);

        m_scrubberRect = {textX, y0 + b.height - 100, textW, 2};

        const double size = 30;
        const double pitch = 46;
        const double total = 2 * pitch + size;
        const double startX = textX + (textW - total) / 2;
        for (int i = 0; i < 3; ++i)
            m_transportRects[i] = {startX + i * pitch, y0 + b.height - 62, size, size};

        // The queue: 22 px thumbs on Droppy's 30 px pitch, title over artist.
        for (int i = 0; i < 3; ++i) {
            const double rowTop = y0 + 76 + i * 30;
            m_queueThumbRects[i] = {railX, rowTop + 4, 22, 22};
            m_queueTitle[i]->setGeometry({railX + 30, rowTop + 1, railW - 30, 15});
            m_queueLength[i]->setGeometry({railX + 30, rowTop + 15, railW - 30, 13});
            m_queueTitle[i]->setVisible(m_pane == Pane::Queue);
            m_queueLength[i]->setVisible(m_pane == Pane::Queue);
        }
        m_paneEmpty->setGeometry({railX, y0 + 76, railW, 18});
        m_paneEmpty->setText(m_pane == Pane::Lyrics ? "No synced lyrics for this track" : std::string());
        m_paneEmpty->setVisible(m_pane == Pane::Lyrics);
    }

    void layoutCalendar(const ui::RectF &b, double x0, double y0)
    {
        m_month->setGeometry({x0 + 24, y0 + 56, 300, 20});
        m_monthDetail->setGeometry({x0 + 24, y0 + 76, 300, 14});
        m_month->setVisible(true);
        m_monthDetail->setVisible(true);

        const double gridX = x0 + 20;
        const double gridW = b.width - 40;
        const double cellW = gridW / 7;
        for (int i = 0; i < 7; ++i) {
            m_weekdays[i]->setGeometry({gridX + i * cellW, y0 + 100, cellW, 14});
            m_weekdays[i]->setVisible(true);
        }
        for (int cell = 0; cell < 42; ++cell) {
            const int row = cell / 7;
            const int column = cell % 7;
            m_days[cell]->setGeometry({gridX + column * cellW, y0 + 122 + row * 38, cellW, 22});
            m_cells[cell] = {gridX + column * cellW, y0 + 118 + row * 38, cellW, 30};
            m_days[cell]->setVisible(!m_days[cell]->text().empty());
        }
    }

    void layoutClipboard(const ui::RectF &b, double x0, double y0)
    {
        for (int i = 0; i < 4; ++i) {
            m_clipRects[i] = {x0 + 24, y0 + 56 + i * 68, b.width - 48, 60};
            m_clipText[i]->setGeometry({m_clipRects[i].x + 44, m_clipRects[i].y + 10, m_clipRects[i].width - 60, 18});
            m_clipTime[i]->setGeometry({m_clipRects[i].x + 44, m_clipRects[i].y + 32, m_clipRects[i].width - 60, 14});
            m_clipText[i]->setVisible(!m_clipText[i]->text().empty());
            m_clipTime[i]->setVisible(!m_clipTime[i]->text().empty());
        }
    }

    void layoutTools(const ui::RectF &b, double x0, double y0)
    {
        m_pomodoroTime->setGeometry({x0 + 88, y0 + 116, 128, 34});
        m_pomodoroPhase->setGeometry({x0 + 88, y0 + 96, 128, 14});
        m_pomodoroStart->setGeometry({x0 + 88, y0 + 222, 128, 30});
        m_pomodoroReset->setGeometry({x0 + 108, y0 + 258, 88, 24});
        for (auto *item : {m_pomodoroTime, m_pomodoroPhase, m_pomodoroStart, m_pomodoroReset})
            item->setVisible(true);

        m_pomodoroStartRect = {x0 + 88, y0 + 222, 128, 30};
        m_pomodoroResetRect = {x0 + 108, y0 + 258, 88, 24};

        m_storageTitle->setGeometry({x0 + 300, y0 + 96, 200, 16});
        m_storageDetail->setGeometry({x0 + 300, y0 + 140, 200, 14});
        m_storageAction->setGeometry({x0 + 300, y0 + 180, 128, 30});
        m_storageActionRect = {x0 + 300, y0 + 180, 128, 30};
        for (auto *item : {m_storageTitle, m_storageDetail, m_storageAction})
            item->setVisible(true);
        m_storageBarRect = {x0 + 300, y0 + 118, b.width - 324, 10};
    }

    void layoutUsage(const ui::RectF &b, double x0, double y0)
    {
        const double first = x0 + b.width * 0.28;
        const double second = x0 + b.width * 0.72;
        m_usageCenter[0] = {first, y0 + 140};
        m_usageCenter[1] = {second, y0 + 140};
        for (int i = 0; i < 2; ++i) {
            m_usageName[i]->setGeometry({m_usageCenter[i].x - 70, y0 + 206, 140, 16});
            m_usagePercent[i]->setGeometry({m_usageCenter[i].x - 40, y0 + 130, 80, 20});
            m_usageName[i]->setVisible(true);
            m_usagePercent[i]->setVisible(true);
        }
        m_paneEmpty->setGeometry({x0 + 24, y0 + 250, b.width - 48, 18});
        m_paneEmpty->setText("Usage comes from ~/.config/nexiloop/usage.conf");
        m_paneEmpty->setVisible(true);
    }

    void paintMedia(ui::Painter &painter, const ui::RectF &b)
    {
        const double artW = std::floor(b.width * 0.46);
        const double railX = b.x + artW + 18;
        const double railW = std::max(0.0, b.width - artW - 36);

        // The cover field: the artwork, darkened, so the track block reads on
        // it — 171023's two materials (art ground, black rail beside it).
        painter.fillRoundedRect({b.x, b.y, artW, b.height}, 18, ink(0.04));
        painter.fillRoundedRect({railX - 9, b.y, railW + 27, b.height}, 18, ink(0.06));

        // The scrubber: 2 px played over a 2 px rail, as the header module.
        painter.fillRoundedRect(m_scrubberRect, 1, ink(0.14));
        const ui::RectF played {m_scrubberRect.x, m_scrubberRect.y,
                                m_scrubberRect.width * m_progress, m_scrubberRect.height};
        painter.fillRoundedRect(played, 1, ink(0.92));

        MprisPlayer *player = m_island->players()->current();
        const bool isPlaying = playing(player);
        for (int i = 0; i < 3; ++i)
            paintTransport(painter, i, m_transportRects[i], isPlaying);

        // The pane switch: a 28 px trough with the selected segment a white
        // capsule and a black label, Droppy's control (reference 171205).
        painter.fillRoundedRect(m_paneTroughRect, 14, ui::Color::rgb(0x1D1D1F));
        for (auto *rect : {&m_paneQueueRect, &m_paneLyricsRect}) {
            const bool active = (rect == &m_paneQueueRect) == (m_pane == Pane::Queue);
            painter.fillRoundedRect(*rect, 11, active ? ink(0.96) : ink(0.0));
        }
        m_paneQueue->setColor(m_pane == Pane::Queue ? ui::Color::rgb(0x000000) : ink(0.62));
        m_paneLyrics->setColor(m_pane == Pane::Lyrics ? ui::Color::rgb(0x000000) : ink(0.62));

        // The queue rows: a thumb, the track, then its length.
        if (m_pane == Pane::Queue && !m_queueTitle[0]->text().empty()) {
            for (int i = 0; i < 3; ++i) {
                if (m_queueTitle[i]->text().empty())
                    continue;
                painter.fillRoundedRect(m_queueThumbRects[i], 5, ink(0.1));
            }
        }
        // Lyrics: three centred lines on Droppy's 19 px pitch, the active one
        // full white and the neighbours dimmed (reference 170848).
        if (m_pane == Pane::Lyrics) {
            for (int i = 0; i < 4; ++i) {
                const double alpha = i == 1 ? 0.95 : (i == 0 || i == 2) ? 0.4 : 0.25;
                const double inset = i == 1 ? 0.0 : 12.0;
                painter.fillRoundedRect({railX + inset, b.y + 84 + i * 19,
                                         railW - inset * 2, 9},
                                        4, ink(alpha * 0.35));
            }
        }
    }

    void paintCalendar(ui::Painter &painter, const ui::RectF &b)
    {
        if (m_todayCell >= 0 && m_todayCell < 42) {
            const ui::RectF cell = m_cells[m_todayCell];
            painter.fillEllipse({cell.x + cell.width / 2 - 13, cell.y + cell.height / 2 - 13, 26, 26}, kAccent);
        }
        painter.drawHorizontalLine(b.x + 24, b.y + 118, b.width - 48, ink(0.08), 1);
    }

    void paintClipboard(ui::Painter &painter, const ui::RectF &b)
    {
        (void)b;
        for (int i = 0; i < 4; ++i) {
            if (m_clipText[i]->text().empty())
                continue;
            painter.fillRoundedRect(m_clipRects[i], 12, ink(0.06));
            painter.fillRoundedRect({m_clipRects[i].x + 12, m_clipRects[i].y + 18, 22, 22}, 6, ink(0.12));
        }
        if (m_clipText[0]->text() == "Nothing copied yet") {
            painter.fillRoundedRect(m_clipRects[0], 12, ink(0.04));
            painter.fillRoundedRect({m_clipRects[0].x + 12, m_clipRects[0].y + 18, 22, 22}, 6, ink(0.08));
        }
    }

    void paintTools(ui::Painter &painter, const ui::RectF &b)
    {
        (void)b;
        const double cx = m_pomodoroTime->geometry().x + m_pomodoroTime->geometry().width / 2;
        const double cy = m_pomodoroTime->geometry().y + 18;
        const ui::RectF dial {cx - 54, cy - 54, 108, 108};
        painter.strokePath(ringPath(dial, 0, 360), ink(0.12), 7.0);
        const double duration = std::max(1, m_island->pomodoroDuration());
        const double fraction = std::clamp(double(m_island->pomodoroRemaining()) / duration, 0.0, 1.0);
        painter.strokePath(ringPath(dial, -90, fraction * 360.0), kOrange, 7.0);
        painter.fillRoundedRect(m_pomodoroStartRect, 15, m_island->pomodoroRunning() ? kRed : ink(0.16));
        painter.fillRoundedRect(m_pomodoroResetRect, 12, ink(0.08));

        painter.fillRoundedRect(m_storageBarRect, 5, ink(0.12));
        painter.fillRoundedRect({m_storageBarRect.x, m_storageBarRect.y, m_storageBarRect.width * m_storagePercent,
                                 m_storageBarRect.height},
                                5, m_storagePercent > 0.85 ? kRed : m_storagePercent > 0.65 ? kOrange : kGreen);
        painter.fillRoundedRect(m_storageActionRect, 15, ink(0.12));
        for (int i = 0; i < 5; ++i) {
            const bool on = m_storagePercent > (i + 1) * 0.18;
            painter.fillRoundedRect({m_storageBarRect.x + i * 26, m_storageBarRect.y + 22, 18, 6}, 3,
                                    on ? kGreen : ink(0.1));
        }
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

    void paintHudGlyph(ui::Painter &painter, const ui::RectF &r, ui::Color tint)
    {
        (void)tint;
        const std::string kind = m_island->hudKind();
        if (kind == "volume" || kind == "mute") {
            ui::Path speaker;
            speaker.moveTo(r.x + 4, r.y + 8);
            speaker.lineTo(r.x + 9, r.y + 8);
            speaker.lineTo(r.x + 15, r.y + 2);
            speaker.lineTo(r.x + 15, r.y + 22);
            speaker.lineTo(r.x + 9, r.y + 16);
            speaker.lineTo(r.x + 4, r.y + 16);
            speaker.close();
            painter.fillPath(speaker, kWhite);
            if (kind != "mute")
                painter.strokePath(wavePath(r, 18, 18, 5), kWhite, 1.6);
            return;
        }
        if (kind == "brightness") {
            painter.fillEllipse({r.x + 7, r.y + 7, 10, 10}, kWhite);
            for (int i = 0; i < 8; ++i) {
                const double angle = i * M_PI / 4;
                painter.drawLine({r.x + 12 + std::cos(angle) * 10, r.y + 12 + std::sin(angle) * 10},
                                 {r.x + 12 + std::cos(angle) * 13, r.y + 12 + std::sin(angle) * 13}, kWhite, 1.6);
            }
            return;
        }
        // Battery.
        painter.strokeRoundedRect({r.x + 2, r.y + 6, 18, 12}, 3, kWhite, 1.5);
        painter.fillRoundedRect({r.x + 21, r.y + 10, 2, 4}, 1, kWhite);
        painter.fillRoundedRect({r.x + 4, r.y + 8, 14 * m_hudFill, 8}, 2, kWhite);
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
        const double direction = index == 0 ? -1.0 : 1.0;
        const auto triangle = [&](double x, double dir) {
            path.moveTo(x, cy - 6);
            path.lineTo(x + dir * 9, cy);
            path.lineTo(x, cy + 6);
            path.close();
        };
        if (index == 0) {
            triangle(cx + 4, -1);
            triangle(cx - 2, -1);
        } else {
            triangle(cx - 4, 1);
            triangle(cx + 2, 1);
        }
        painter.fillPath(path, glyph);
    }

    void paintBars(ui::Painter &painter, ui::RectF rect)
    {
        const double heights[] = {0.55, 1.0, 0.7, 0.85};
        const double w = rect.width / 7;
        for (int i = 0; i < 4; ++i) {
            const double h = rect.height * heights[i];
            painter.fillRoundedRect({rect.x + i * 2 * w, rect.y + rect.height - h, w, h}, w / 2, kGreen);
        }
    }

    static ui::Path ringPath(const ui::RectF &rect, double start, double sweep)
    {
        ui::Path path;
        path.arcTo(rect, start, sweep);
        return path;
    }

    static ui::Path wavePath(const ui::RectF &r, double cx, double cy, double radius)
    {
        ui::Path path;
        path.moveTo(r.x + cx - 2, r.y + cy - radius);
        path.quadTo(r.x + cx + radius, r.y + cy, r.x + cx - 2, r.y + cy + radius);
        return path;
    }

    Island *m_island;
    ui::Label *m_title = nullptr;
    ui::Label *m_artist = nullptr;
    ui::Label *m_elapsed = nullptr;
    ui::Label *m_length = nullptr;
    ui::Label *m_compact = nullptr;
    ui::ImageView *m_art = nullptr;
    ui::Label *m_month = nullptr;
    ui::Label *m_monthDetail = nullptr;
    ui::Label *m_weekdays[7] = {};
    ui::Label *m_days[42] = {};
    ui::Label *m_clipText[4] = {};
    ui::Label *m_clipTime[4] = {};
    ui::Label *m_queueTitle[3] = {};
    ui::Label *m_queueLength[3] = {};
    ui::Label *m_tabs[static_cast<int>(Island::Tab::Count)] = {};
    ui::Label *m_paneQueue = nullptr;
    ui::Label *m_paneLyrics = nullptr;
    ui::Label *m_paneEmpty = nullptr;
    ui::Label *m_pomodoroTime = nullptr;
    ui::Label *m_pomodoroPhase = nullptr;
    ui::Label *m_pomodoroStart = nullptr;
    ui::Label *m_pomodoroReset = nullptr;
    ui::Label *m_storageTitle = nullptr;
    ui::Label *m_storageDetail = nullptr;
    ui::Label *m_storageAction = nullptr;
    ui::Label *m_usageName[2] = {};
    ui::Label *m_usagePercent[2] = {};
    ui::Label *m_peekTitle[2] = {};
    ui::Label *m_peekDetail[2] = {};
    ui::Label *m_peekHeading = nullptr;
    ui::Label *m_hudValue = nullptr;
    ui::Label *m_hudKind = nullptr;

    ui::RectF m_tabRects[static_cast<int>(Island::Tab::Count)] = {};
    ui::RectF m_transportRects[3] = {};
    ui::RectF m_paneTroughRect;
    ui::RectF m_queueThumbRects[3];
    ui::RectF m_paneQueueRect;
    ui::RectF m_paneLyricsRect;
    ui::RectF m_clipRects[4] = {};
    ui::RectF m_cells[42] = {};
    ui::RectF m_pomodoroStartRect;
    ui::RectF m_pomodoroResetRect;
    ui::RectF m_storageActionRect;
    ui::RectF m_storageBarRect;
    ui::RectF m_scrubberRect;
    ui::PointF m_usageCenter[2] = {};
    int m_todayCell = -1;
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

Island::Island(Shell *shell, base::dbus::Connection *bus)
    : m_shell(shell)
    , m_bus(bus)
    , m_hoverTimer(core::mainLoop())
    , m_openTimer(core::mainLoop())
    , m_closeTimer(core::mainLoop())
    , m_hudTimer(core::mainLoop())
    , m_tickTimer(core::mainLoop())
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
        // Only the dial ticks; re-reading the clipboard index and relaying
        // the drawer every second would cost more than it shows.
        if (m_view && m_pomodoroRunning && m_state == State::Open)
            m_view->refresh();
    };
    m_tickTimer.start();

    const auto follow = [this] {
        m_playerSubscriptions.clear();
        if (MprisPlayer *player = m_players->current()) {
            m_playerSubscriptions.push_back(player->changed.connect([this] {
                if (m_view)
                    m_view->refresh();
                setState(m_state == State::Open ? State::Open : restingState());
            }));
            m_playerSubscriptions.push_back(player->playbackStatusChanged.connect([this] {
                setState(m_state == State::Open ? State::Open : restingState());
            }));
        }
        setState(m_state == State::Open ? State::Open : restingState());
    };
    m_subscriptions.push_back(m_players->currentChanged.connect(follow));
    m_subscriptions.push_back(m_players->currentPlayerChanged.connect(follow));
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { place(); }));
    m_subscriptions.push_back(nexiloop::changed().connect([this] {
        applyMaterial();
        if (m_view)
            m_view->requestPaint();
    }));

    place();
    follow();
}

Island::~Island()
{
    m_tickTimer.stop();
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
    object->addMethod("Hud", [this](const std::string &kind, double value, const std::string &label) {
        hud(kind, value, label);
    });
    object->addMethod("SetTab", [this](const std::string &tab) {
        if (tab == "media")
            setTab(Tab::Media);
        else if (tab == "calendar")
            setTab(Tab::Calendar);
        else if (tab == "clipboard")
            setTab(Tab::Clipboard);
        else if (tab == "tools")
            setTab(Tab::Tools);
        else if (tab == "usage")
            setTab(Tab::Usage);
    });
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
        if (playing(m_players->current()))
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
    }
    m_view->refresh();
}

void Island::open()
{
    m_closeTimer.stop();
    m_hoverTimer.stop();
    setState(State::Open);
}

void Island::peek()
{
    if (m_state == State::Open)
        return;
    setState(State::Peek);
    m_openTimer.start();
}

void Island::close()
{
    m_hoverTimer.stop();
    m_openTimer.stop();
    setState(restingState());
}

void Island::hud(const std::string &kind, double value, const std::string &label)
{
    m_hudKind = kind;
    m_hudValue = value;
    m_hudLabel = label.empty() ? std::to_string(int(std::lround(value * 100))) + "%" : label;
    setState(State::Hud);
    m_hudTimer.start();
}

void Island::setTab(Tab tab)
{
    m_tab = tab;
    if (m_state != State::Open)
        open();
    else
        m_view->refresh();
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
    if (m_state == State::Open)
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
    m_view->refresh();
}

void Island::resetPomodoro()
{
    m_pomodoroRunning = false;
    m_pomodoroRemaining = m_pomodoroDuration;
    m_view->refresh();
}

int Island::usagePercent(bool codex) const
{
    const char *home = std::getenv("HOME");
    if (!home)
        return 0;
    std::ifstream file(std::string(home) + "/.config/nexiloop/usage.conf");
    if (!file)
        return 0;
    const std::string key = codex ? "codex" : "claude";
    std::string line;
    while (std::getline(file, line)) {
        const auto equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        if (line.substr(0, equals) != key)
            continue;
        try {
            return std::clamp(std::stoi(line.substr(equals + 1)), 0, 100);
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
    namespace fs = std::filesystem;
    uintmax_t removed = 0;
    std::error_code error;
    for (const std::string &directory : {base::paths::cacheHome() + "/thumbnails",
                                         base::paths::cacheHome() + "/cutefish"}) {
        for (fs::recursive_directory_iterator it(directory, error), end; !error && it != end;
             it.increment(error)) {
            if (!it->is_regular_file(error))
                continue;
            const uintmax_t size = it->file_size(error);
            if (fs::remove(it->path(), error))
                removed += size;
        }
        error.clear();
    }
    post("cleaner", "Storage cleaned", std::to_string(removed / (1024 * 1024)) + " MB freed");
    if (m_view)
        m_view->refresh();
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
