// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/island/island_window.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <sstream>
#include <sys/sysinfo.h>

#include "base/dbus.h"
#include "base/logging.h"
#include "base/process.h"
#include "base/paths.h"
#include "shell/shell_data.h"
#include "shell/common/app_launcher.h"
#include "shell/shell_window.h"
#include "ui/window.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/text_field.h"
#include "ui/theme.h"

namespace cutefish::shell {

namespace {
const base::LogCategory cfIsland("nexiloop.shell.island");
constexpr int kPillWidth = 224;
constexpr int kPillHeight = 38;
constexpr int kExpandedWidth = 680;
constexpr int kExpandedHeight = 420;
constexpr int kHudWidth = 340;
constexpr int kHudHeight = 68;
constexpr double kRadius = 26.0;

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

bool containsCase(const std::string &haystack, const std::string &needle)
{
    return lower(haystack).find(lower(needle)) != std::string::npos;
}

std::string oneLine(std::string text, size_t maximum = 120)
{
    std::replace(text.begin(), text.end(), '\n', ' ');
    while (text.find("  ") != std::string::npos)
        text.erase(text.find("  "), 1);
    if (text.size() > maximum)
        text = text.substr(0, maximum - 1) + "…";
    return text;
}

std::string shellQuote(const std::string &text)
{
    std::string out = "'";
    for (char c : text) out += c == '\'' ? std::string("'\\''") : std::string(1, c);
    out += "'";
    return out;
}

ui::Color ink(uint8_t alpha = 255) { return {248, 250, 252, alpha}; }
ui::Color dim(uint8_t alpha = 210) { return {184, 194, 207, alpha}; }
ui::Color accent() { return ui::Color::rgb(0x4b7cff); }
ui::Color accentBlue() { return ui::Color::rgb(0x7dd8ff); }

} // namespace


class IslandCard : public ui::View
{
public:
    explicit IslandCard(ui::Color accent) : m_accent(accent)
    {
        m_title = addChild<ui::Label>();
        m_title->setFontSize(11);
        m_title->setWeight(750);
        m_title->setColor(ui::Color {248, 250, 252, 235});
        m_body = addChild<ui::Label>();
        m_body->setFontSize(10.5);
        m_body->setColor(ui::Color {184, 194, 207, 215});
        m_body->setWrap(true);
        m_body->setMaximumLineCount(5);
    }

    void setContent(std::string title, std::string body)
    {
        m_title->setText(std::move(title));
        m_body->setText(std::move(body));
        requestLayout();
    }

    void layout() override
    {
        m_title->setGeometry({16, 13, geometry().width - 32, 18});
        m_body->setGeometry({16, 39, geometry().width - 32, geometry().height - 51});
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = localRect();
        painter.fillRoundedRect(b, 18, ui::Color {255, 255, 255, 22});
        painter.drawSmoothRectangle(b, 18, ui::Color {0, 0, 0, 0}, 1, ui::Color {255, 255, 255, 32});
        painter.fillRoundedRect({12, 12, 4, b.height - 24}, 2, m_accent);
    }

private:
    ui::Color m_accent;
    ui::Label *m_title = nullptr;
    ui::Label *m_body = nullptr;
};

class IslandWindow::RootView : public ui::View
{
public:
    explicit RootView(IslandWindow *owner) : m_owner(owner)
    {
        setTracksHover(true);
        m_brand = addChild<ui::Label>("nL");
        m_brand->setFontSize(12);
        m_brand->setWeight(800);
        m_brand->setColor(ink());
        m_brand->setTextAlignment(ui::Label::TextAlignment::Center);
        m_brand->setVerticallyCentered(true);
        m_title = addChild<ui::Label>();
        m_title->setFontSize(13);
        m_title->setWeight(650);
        m_title->setColor(ink());
        m_body = addChild<ui::Label>();
        m_body->setFontSize(11.5);
        m_body->setColor(dim());
        m_body->setWrap(true);
        m_body->setMaximumLineCount(12);
        static constexpr const char *tabNames[] = {"Home","Media","Clip","Shelf","Tools","Cal","Widgets","Ask"};
        for (int i = 0; i < 8; ++i) {
            m_tabLabels[i] = addChild<ui::Label>(tabNames[i]);
            m_tabLabels[i]->setFontSize(10.5);
            m_tabLabels[i]->setWeight(650);
            m_tabLabels[i]->setColor(dim());
            m_tabLabels[i]->setTextAlignment(ui::Label::TextAlignment::Center);
            m_tabLabels[i]->setVerticallyCentered(true);
        }
        static constexpr ui::Color cardColors[] = {
            ui::Color::rgb(0x30d158), ui::Color::rgb(0xff9f0a),
            ui::Color::rgb(0x64d2ff), ui::Color::rgb(0xbf5af2)
        };
        for (int i = 0; i < 4; ++i)
            m_cards[i] = addChild<IslandCard>(cardColors[i]);
    }

    bool acceptsPointer() const override { return true; }

    void layout()
    {
        const ui::RectF b = localRect();
        for (auto *label : m_tabLabels)
            if (label) label->setVisible(m_owner->m_expanded);
        for (auto *card : m_cards)
            if (card) card->setVisible(false);
        if (!m_owner->m_expanded) {
            m_brand->setVisible(true);
            m_title->setVisible(true);
            m_body->setVisible(false);
            if (m_owner->m_searchField)
                m_owner->m_searchField->setVisible(false);
            m_brand->setGeometry({9, 6, 34, 26});
            m_title->setGeometry({52, 9, b.width - 68, 19});
            return;
        }
        m_brand->setVisible(false);
        m_title->setVisible(true);
        m_body->setVisible(true);
        const double cell = (b.width - 32) / 8.0;
        for (int i = 0; i < 8; ++i) {
            if (!m_tabLabels[i]) continue;
            m_tabLabels[i]->setGeometry({16 + i * cell + 2, 12, cell - 4, 24});
            m_tabLabels[i]->setColor(int(m_owner->m_tab) == i ? ink() : dim(170));
        }
        m_title->setGeometry({24, 52, b.width - 48, 24});
        if (m_owner->m_tab == Tab::Home) {
            if (m_owner->m_searchField)
                m_owner->m_searchField->setVisible(false);
            m_body->setVisible(false);
            const double cardWidth = (b.width - 60) / 2;
            const double cardHeight = 145;
            const double left = 24;
            const double right = left + cardWidth + 12;
            const double top = 88;
            const double bottom = top + cardHeight + 12;
            for (int i = 0; i < 4; ++i) {
                if (!m_cards[i]) continue;
                m_cards[i]->setVisible(true);
                m_cards[i]->setGeometry({i % 2 ? right : left, i < 2 ? top : bottom, cardWidth, cardHeight});
            }
            return;
        }
        if (m_owner->m_tab == Tab::Spotlight && m_owner->m_searchField) {
            m_owner->m_searchField->setVisible(true);
            m_owner->m_searchField->setGeometry({22, 86, b.width - 44, 40});
            m_body->setGeometry({26, 140, b.width - 52, b.height - 158});
        } else {
            if (m_owner->m_searchField)
                m_owner->m_searchField->setVisible(false);
            m_body->setGeometry({26, 96, b.width - 52, b.height - 126});
        }
    }

    void syncText()
    {
        if (!m_owner->m_expanded) {
            if (m_owner->m_hudVisible)
                m_title->setText(m_owner->m_hudLabel);
            else if (!m_owner->m_activities.empty())
                m_title->setText(m_owner->m_activities.front().title);
            else
                m_title->setText("nexiloop");
            m_body->setText({});
        } else {
            m_title->setText(m_owner->pageTitle());
            m_body->setText(m_owner->pageBody());
            if (m_owner->m_tab == Tab::Home) {
                std::string activity = "No live activities\nRecording, agents and background work appear here.";
                if (!m_owner->m_activities.empty()) {
                    std::ostringstream text;
                    for (const Activity &a : m_owner->m_activities)
                        text << "● " << a.title << (a.subtitle.empty() ? "" : "\n" + a.subtitle) << '\n';
                    activity = text.str();
                }
                m_cards[0]->setContent("LIVE ACTIVITY", activity);

                std::string media = "Nothing playing\nMedia controls and artwork appear here.";
                if (MprisPlayer *player = m_owner->m_mpris ? m_owner->m_mpris->current() : nullptr) {
                    if (player->isReady()) {
                        media = player->title();
                        if (!player->artist().empty())
                            media += "\n" + player->artist();
                        media += player->playbackStatus() == MprisPlayer::PlaybackStatus::Playing ? "\nPlaying" : "\nPaused";
                    }
                }
                m_cards[1]->setContent("NOW PLAYING", media);

                std::string clip = "Clipboard is empty\nCopied text, images and files appear here.";
                const auto &entries = m_owner->m_clipboard.entries();
                if (!entries.empty()) {
                    const ClipboardEntry &entry = entries.front();
                    clip = oneLine(entry.kind == ClipboardEntry::Kind::Text ? entry.text
                                   : entry.kind == ClipboardEntry::Kind::Files && !entry.files.empty() ? entry.files.front()
                                   : entry.imageType, 90);
                    clip += "\n" + std::to_string(entries.size()) + (entries.size() == 1 ? " item" : " items");
                }
                m_cards[2]->setContent("CLIPBOARD", clip);

                std::string system = "System telemetry unavailable";
                struct sysinfo info {};
                if (sysinfo(&info) == 0) {
                    const double total = double(info.totalram) * info.mem_unit / 1024 / 1024;
                    const double freeish = double(info.freeram + info.bufferram) * info.mem_unit / 1024 / 1024;
                    std::ostringstream text;
                    text << int(total - freeish) << " / " << int(total) << " MB memory\n";
                    text << info.uptime / 3600 << "h " << (info.uptime / 60) % 60 << "m uptime\n";
                    text << "Tap Tools for actions";
                    system = text.str();
                }
                m_cards[3]->setContent("SYSTEM", system);
            }
        }
        layout();
        requestPaint();
    }

    void pointerPress(const ui::PointerEvent &event) override
    {
        const ui::PointF p = event.position;
        if (!m_owner->m_expanded) {
            m_owner->openTab(Tab::Home);
            return;
        }
        if (p.y <= 38) {
            static constexpr const char *names[] = {"Home","Media","Clip","Shelf","Tools","Cal","Widgets","Ask"};
            const double cell = (localRect().width - 24) / 8.0;
            int index = int((p.x - 12) / cell);
            if (index >= 0 && index < 8) {
                (void)names[index];
                m_owner->openTab(Tab(index));
                return;
            }
        }
        if (m_owner->m_tab == Tab::Media) {
            MprisPlayer *player = m_owner->m_mpris ? m_owner->m_mpris->current() : nullptr;
            if (!player)
                return;
            const ui::RectF b = localRect();
            const double y = b.height - 44;
            if (p.y >= y) {
                if (p.x < b.width / 3)
                    player->previous();
                else if (p.x < 2 * b.width / 3)
                    player->playPause();
                else
                    player->next();
                m_owner->refresh();
                return;
            }
        }
        if (m_owner->m_tab == Tab::Spotlight && !m_owner->m_results.empty()) {
            const int row = int((p.y - 130) / 34);
            if (row >= 0 && row < int(m_owner->m_results.size())) {
                m_owner->activateResult(row);
                return;
            }
        }
        if (m_owner->m_tab == Tab::Tools) {
            const int row = int((p.y - 106) / 34);
            if (row == 0)
                ApplicationLauncher::startDetached("cutefish-screenshot");
            else if (row == 1)
                m_owner->m_shell->openSettings();
            else if (row == 2)
                ApplicationLauncher::startDetached("nexiloop-terminal");
            else if (row == 3)
                ApplicationLauncher::startDetached("cutefish-filemanager");
        }
    }

    void paint(ui::Painter &painter) override
    {
        const ui::RectF b = localRect();
        painter.drawSmoothRectangle(b, m_owner->m_expanded ? kRadius : b.height / 2,
                                    ui::Color {6, 8, 13, uint8_t(m_owner->m_expanded ? 238 : 226)},
                                    1.1, ui::Color {150, 205, 255, 72});
        if (!m_owner->m_expanded) {
            painter.fillRoundedRect({8, 5, 36, 28}, 14, ui::Color {75, 124, 255, 58});
            painter.drawSmoothRectangle({8, 5, 36, 28}, 14, ui::Color {0, 0, 0, 0}, 1, ui::Color {125, 216, 255, 96});
            const bool live = !m_owner->m_activities.empty() || m_owner->m_hudVisible;
            painter.fillEllipse({b.width - 18, b.height / 2 - 4, 8, 8}, live ? ui::Color::rgb(0x30d158) : ui::Color {255,255,255,54});
            if (m_owner->m_hudVisible) {
                painter.fillRoundedRect({76, b.height - 8, b.width - 100, 4}, 2, ui::Color {255,255,255,44});
                painter.fillRoundedRect({76, b.height - 8, (b.width - 100) * std::clamp(m_owner->m_hudLevel, 0.0, 1.0), 4}, 2, accentBlue());
            }
            return;
        }
        painter.fillRoundedRect({14, 8, b.width - 28, 36}, 18, ui::Color {255,255,255,18});
        const double cell = (b.width - 32) / 8.0;
        for (int i = 0; i < 8; ++i) {
            const bool active = int(m_owner->m_tab) == i;
            if (active) {
                painter.fillRoundedRect({16 + i * cell + 2, 11, cell - 4, 30}, 15, accent());
                painter.drawSmoothRectangle({16 + i * cell + 2, 11, cell - 4, 30}, 15, ui::Color {0, 0, 0, 0}, 1, accentBlue());
            }
        }
        painter.fillRoundedRect({18, 78, b.width - 36, b.height - 96}, 20, ui::Color {255,255,255,14});
        painter.drawSmoothRectangle({18, 78, b.width - 36, b.height - 96}, 20, ui::Color {0, 0, 0, 0}, 1, ui::Color {255,255,255,24});
        if (m_owner->m_tab == Tab::Spotlight) {
            double y = 142;
            for (size_t i = 0; i < m_owner->m_results.size() && i < 7; ++i, y += 34) {
                if (int(i) == m_owner->m_selectedResult)
                    painter.fillRoundedRect({24, y - 4, b.width - 48, 31}, 10, ui::Color {75,124,255,52});
                const auto &r = m_owner->m_results[i];
                painter.fillRoundedRect({30, y + 1, 42, 20}, 8, r.kind == "Ask" ? accent() : ui::Color {255,255,255,24});
                (void)r;
            }
        } else if (m_owner->m_tab == Tab::Media) {
            const double y = b.height - 48;
            for (int i = 0; i < 3; ++i)
                painter.fillRoundedRect({b.width * i / 3 + 10, y, b.width / 3 - 20, 32}, 16, ui::Color {255,255,255,30});
        }
    }

private:
    ui::Color activeTabColor(int tab, bool active) const
    {
        if (active)
            return ink();
        static constexpr ui::Color colors[] = {
            ui::Color::rgb(0x3385ff), ui::Color::rgb(0xff9f0a), ui::Color::rgb(0x30d158),
            ui::Color::rgb(0xbf5af2), ui::Color::rgb(0x64d2ff), ui::Color::rgb(0xff453a),
            ui::Color::rgb(0xffd60a), ui::Color::rgb(0xac8e68)
        };
        return colors[tab];
    }

    IslandWindow *m_owner;
    ui::Label *m_brand = nullptr;
    ui::Label *m_title = nullptr;
    ui::Label *m_body = nullptr;
    ui::Label *m_tabLabels[8] = {};
    IslandCard *m_cards[4] = {};
};

IslandWindow::IslandWindow(Shell *shell)
    : m_shell(shell)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Osd);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    auto root = std::make_unique<RootView>(this);
    m_root = root.get();
    m_window->setContentView(std::move(root));
    if (shell->bus())
        m_mpris = std::make_unique<MprisManager>(shell->bus());
    if (m_mpris) {
        m_subscriptions.push_back(m_mpris->currentPlayerChanged.connect([this] { refresh(); }));
        m_subscriptions.push_back(m_mpris->currentChanged.connect([this] { refresh(); }));
    }
    m_clipboardSubscription = m_clipboard.changed.connect([this] { refresh(); });
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { relayout(); }));
    m_refreshTimer.setSingleShot(false);
    m_refreshTimer.setInterval(std::chrono::seconds(1));
    m_refreshTimer.onTimeout = [this] { refresh(); };
    m_hudTimer.setSingleShot(true);
    m_hudTimer.setInterval(std::chrono::milliseconds(1800));
    m_hudTimer.onTimeout = [this] {
        m_hudVisible = false;
        relayout();
    };
    relayout();
    m_window->show();
    m_refreshTimer.start();
}

IslandWindow::~IslandWindow()
{
    m_refreshTimer.stop();
    m_hudTimer.stop();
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
    auto object = std::make_unique<base::dbus::Object>(bus, "/Island", "org.nexiloop.Island");
    object->addMethod("Toggle", [this] { toggle(); });
    object->addMethod("OpenSpotlight", [this] { openSpotlight(); });
    object->addMethod("Collapse", [this] { collapse(); });
    object->addMethod("OpenControlCenter", [this] {
        if (openControlCenter) openControlCenter();
    });
    object->addMethod("ShowHud", [this](const std::string &label, double level) { showHud(label, level); });
    object->addMethod("SetActivity", [this](const std::string &kind, const std::string &title, const std::string &subtitle) {
        setActivity(kind, title, subtitle);
    });
    object->addMethod("ClearActivity", [this](const std::string &kind) { clearActivity(kind); });
    if (!object->publish() || !bus->requestName("org.nexiloop.Island", base::dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfIsland) << "Cannot own org.nexiloop.Island";
        return false;
    }
    m_service = std::move(object);
    return true;
}

void IslandWindow::toggle()
{
    m_expanded ? collapse() : openTab(Tab::Home);
}

void IslandWindow::openSpotlight()
{
    openTab(Tab::Spotlight);
}

void IslandWindow::openTab(Tab tab)
{
    m_tab = tab;
    m_expanded = true;
    m_hudVisible = false;
    if (tab == Tab::Spotlight && !m_searchField) {
        m_searchField = m_root->addChild<ui::TextField>();
        m_searchField->setPlaceholder("Search or Ask");
        m_searchField->setFontSize(14);
        m_searchField->onTextEdited = [this] { updateSearch(); };
        m_searchField->onAccepted = [this] {
            if (!m_results.empty())
                activateResult(std::max(0, m_selectedResult));
        };
    }
    if (tab == Tab::Spotlight) {
        m_window->setFocusPolicy(wm::FocusPolicy::Normal);
        updateSearch();
    } else {
        m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    }
    relayout();
    if (m_searchField && tab == Tab::Spotlight)
        m_searchField->setFocus();
}

void IslandWindow::collapse()
{
    m_expanded = false;
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    relayout();
}

void IslandWindow::showHud(const std::string &label, double level)
{
    m_hudLabel = label;
    m_hudLevel = std::clamp(level, 0.0, 1.0);
    m_hudVisible = true;
    m_expanded = false;
    m_hudTimer.start();
    relayout();
}

void IslandWindow::setActivity(const std::string &kind, const std::string &title, const std::string &subtitle)
{
    std::erase_if(m_activities, [&](const Activity &a) { return a.kind == kind; });
    m_activities.insert(m_activities.begin(), {kind, title, subtitle});
    if (m_activities.size() > 3)
        m_activities.resize(3);
    refresh();
}

void IslandWindow::clearActivity(const std::string &kind)
{
    std::erase_if(m_activities, [&](const Activity &a) { return a.kind == kind; });
    refresh();
}

void IslandWindow::relayout()
{
    const Shell::Output *output = m_shell->output({});
    if (!output)
        return;
    const int width = m_expanded ? kExpandedWidth : (m_hudVisible ? kHudWidth : kPillWidth);
    const int height = m_expanded ? kExpandedHeight : (m_hudVisible ? kHudHeight : kPillHeight);
    const int x = output->bounds.x() + (output->bounds.width() - width) / 2;
    const int y = output->bounds.y() + 5;
    m_window->setGeometry({x, y, width, height});
    m_window->setBackgroundBlur({0, 0, width, height}, m_expanded ? int(kRadius) : height / 2,
                                m_expanded ? popupGlass(0.035, 0.045, 0.075, 0.78)
                                           : popupGlass(0.025, 0.035, 0.065, 0.68));
    refresh();
}

void IslandWindow::refresh()
{
    if (m_root) {
        m_root->syncText();
    }
}

std::string IslandWindow::pageTitle() const
{
    switch (m_tab) {
    case Tab::Home: return "Agents & system";
    case Tab::Media: return "Now playing";
    case Tab::Clipboard: return "Clipboard history";
    case Tab::Shelf: return "Drop shelf";
    case Tab::Tools: return "Quick tools";
    case Tab::Calendar: return "Calendar";
    case Tab::Widgets: return "System widgets";
    case Tab::Spotlight: return "Search or Ask";
    }
    return {};
}

std::string IslandWindow::pageBody() const
{
    std::ostringstream out;
    switch (m_tab) {
    case Tab::Home: {
        out << "Computer-use consent is controlled by Cutefish's agent permission service.\n";
        if (m_activities.empty())
            out << "No live activities. Recording, agents and background tasks appear here.";
        for (const Activity &a : m_activities)
            out << "● " << a.title << (a.subtitle.empty() ? "" : " — " + a.subtitle) << '\n';
        break;
    }
    case Tab::Media: {
        MprisPlayer *p = m_mpris ? m_mpris->current() : nullptr;
        if (!p || !p->isReady()) {
            out << "No MPRIS player is active.\nStart music or video and controls appear here.";
        } else {
            out << p->title() << (p->artist().empty() ? "" : "\n" + p->artist()) << '\n';
            out << "Status: " << (p->playbackStatus() == MprisPlayer::PlaybackStatus::Playing ? "Playing" : "Paused") << '\n';
            out << "Controls: previous · play/pause · next";
        }
        break;
    }
    case Tab::Clipboard: {
        const auto &entries = m_clipboard.entries();
        if (entries.empty())
            out << "Clipboard history is empty. Copy text, images or files first.";
        for (size_t i = 0; i < entries.size() && i < 7; ++i) {
            const ClipboardEntry &e = entries[i];
            out << (e.kind == ClipboardEntry::Kind::Text ? "Text: " : e.kind == ClipboardEntry::Kind::Image ? "Image" : "Files: ")
                << oneLine(e.kind == ClipboardEntry::Kind::Text ? e.text : e.kind == ClipboardEntry::Kind::Files && !e.files.empty() ? e.files.front() : e.imageType, 100) << '\n';
        }
        break;
    }
    case Tab::Shelf: {
        namespace fs = std::filesystem;
        const fs::path shelf = base::paths::dataHome() + "/nexiloop/shelf";
        std::error_code ec;
        if (!fs::exists(shelf, ec))
            out << "Drop shelf is empty. Files dragged here are staged locally before reuse.";
        else {
            int count = 0;
            for (const auto &entry : fs::directory_iterator(shelf, ec)) {
                out << entry.path().filename().string() << '\n';
                if (++count == 8) break;
            }
            if (!count) out << "Drop shelf is empty.";
        }
        break;
    }
    case Tab::Tools:
        out << "1  Screenshot tool\n2  Settings\n3  Terminal\n4  Files\n\nEach row performs the real system action when clicked.";
        break;
    case Tab::Calendar: {
        std::time_t now = std::time(nullptr);
        std::tm tm = *std::localtime(&now);
        char buf[128];
        std::strftime(buf, sizeof(buf), "%A %d %B %Y\n%H:%M", &tm);
        out << buf << "\n\nCalendar events are read when Cutefish Calendar publishes them; the date and time here are live.";
        break;
    }
    case Tab::Widgets: {
        struct sysinfo info {};
        if (sysinfo(&info) == 0) {
            double total = double(info.totalram) * info.mem_unit / 1024 / 1024;
            double freeish = double(info.freeram + info.bufferram) * info.mem_unit / 1024 / 1024;
            out << "Memory: " << int(total - freeish) << " / " << int(total) << " MB used\n";
            out << "Uptime: " << info.uptime / 3600 << " h " << (info.uptime / 60) % 60 << " m\n";
        }
        namespace fs = std::filesystem;
        std::error_code ec;
        for (const auto &bat : fs::directory_iterator("/sys/class/power_supply", ec)) {
            std::ifstream capacity(bat.path() / "capacity");
            int value = -1;
            if (capacity >> value)
                out << "Battery " << bat.path().filename().string() << ": " << value << "%\n";
        }
        break;
    }
    case Tab::Spotlight: {
        if (m_results.empty())
            out << "Type to search applications, files and actions. Prefix or choose Ask to hand the question to the browser.";
        else {
            for (size_t i = 0; i < m_results.size() && i < 7; ++i)
                out << m_results[i].kind << "  " << m_results[i].title << (m_results[i].detail.empty() ? "" : " — " + m_results[i].detail) << '\n';
        }
        break;
    }
    }
    return out.str();
}

std::vector<IslandWindow::SearchResult> IslandWindow::searchResults(const std::string &query) const
{
    std::vector<SearchResult> out;
    if (query.empty())
        return out;
    for (const DesktopEntryPtr &entry : m_shell->applications().applications()) {
        if (!entry || (!containsCase(entry->name, query) && !containsCase(entry->genericName, query) && !containsCase(entry->id, query)))
            continue;
        out.push_back({"App", entry->name, entry->comment, {}, entry});
        if (out.size() >= 5)
            break;
    }
    namespace fs = std::filesystem;
    const fs::path home = base::paths::home();
    std::error_code ec;
    int files = 0;
    const auto searchStarted = std::chrono::steady_clock::now();
    for (fs::recursive_directory_iterator it(home, fs::directory_options::skip_permission_denied, ec), end;
         it != end && files < 4 && out.size() < 10; it.increment(ec)) {
        // Spotlight must never make the compositor's input thread crawl a large
        // checkout. This shallow, time-bounded pass favours the files people
        // keep in their home and desktop folders; applications and actions are
        // already indexed in memory.
        if (std::chrono::steady_clock::now() - searchStarted > std::chrono::milliseconds(8))
            break;
        const std::string name = it->path().filename().string();
        if (it->is_directory(ec)
            && (it.depth() > 2 || name == "node_modules" || name == "target" || name == ".git"
                || (!name.empty() && name[0] == '.'))) {
            it.disable_recursion_pending();
            continue;
        }
        if (!name.empty() && name[0] != '.' && containsCase(name, query)) {
            out.push_back({"File", name, it->path().parent_path().string(), it->path().string(), {}});
            ++files;
        }
    }
    static constexpr struct { const char *name; const char *command; } actions[] = {
        {"Open Settings", "cutefish-settings"}, {"Open Terminal", "nexiloop-terminal"},
        {"Open Files", "cutefish-filemanager"}, {"Take Screenshot", "cutefish-screenshot"},
    };
    for (const auto &a : actions) {
        if (containsCase(a.name, query))
            out.push_back({"Action", a.name, "System action", a.command, {}});
    }
    out.push_back({"Ask", "Ask: " + query, "Open the question in the browser", "ask:" + query, {}});
    if (out.size() > 8)
        out.resize(8);
    return out;
}

void IslandWindow::updateSearch()
{
    const std::string query = m_searchField ? m_searchField->text() : std::string();
    m_results = searchResults(query);
    m_selectedResult = m_results.empty() ? -1 : 0;
    refresh();
}

void IslandWindow::activateResult(int row)
{
    if (row < 0 || row >= int(m_results.size()))
        return;
    SearchResult result = m_results[size_t(row)];
    if (result.application) {
        m_shell->launcher().launch(*result.application);
    } else if (result.action.rfind("ask:", 0) == 0) {
        launchAsk(result.action.substr(4));
    } else if (!result.action.empty() && result.kind == "File") {
        ApplicationLauncher::startDetached("xdg-open", {result.action});
    } else if (!result.action.empty()) {
        ApplicationLauncher::startDetached(result.action);
    }
    collapse();
}

void IslandWindow::launchAsk(const std::string &query)
{
    std::string encoded;
    static constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char c : query) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            encoded += char(c);
        else {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 15];
        }
    }
    ApplicationLauncher::startDetached("xdg-open", {"https://duckduckgo.com/?q=" + encoded});
}

} // namespace cutefish::shell
