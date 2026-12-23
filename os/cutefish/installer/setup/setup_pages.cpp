// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "setup_pages.h"

#include "base/i18n.h"
#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <unistd.h>

using namespace cutefish::ui;
using cutefish::i18n::tr;

static constexpr double kGap = 10;

OptionsPage::OptionsPage(std::string title, std::string subtitle, std::string icon, std::vector<SetupOption> options,
                         bool multiple, std::vector<std::string> initial)
    : m_multiple(multiple)
{
    setThemeIcon(icon);
    setTitle(std::move(title));
    setSubtitle(std::move(subtitle));
    m_card = content()->addChild<Card>();
    setOptions(std::move(options), std::move(initial));
}

void OptionsPage::setOptions(std::vector<SetupOption> options, std::vector<std::string> initial)
{
    for (ChoiceRow* row : m_rows)
        m_card->takeChild(row);
    m_rows.clear();
    m_options = std::move(options);
    for (size_t i = 0; i < m_options.size(); ++i) {
        ChoiceRow* row = m_card->addChild<ChoiceRow>();
        row->setCard(m_card);
        row->setIconName(m_options[i].icon);
        row->setTitle(m_options[i].title);
        row->setDetail(m_options[i].detail);
        row->setSeparatorVisible(i + 1 < m_options.size());
        for (const std::string& id : initial)
            if (id == m_options[i].id)
                row->setSelected(true);
        row->onClicked = [this, i] { toggle(i); };
        m_rows.push_back(row);
    }
    requestLayout();
}

void OptionsPage::toggle(size_t index)
{
    if (m_multiple) {
        m_rows[index]->setSelected(!m_rows[index]->isSelected());
    } else {
        for (size_t i = 0; i < m_rows.size(); ++i)
            m_rows[i]->setSelected(i == index);
    }
    if (onChanged)
        onChanged();
}

std::vector<std::string> OptionsPage::selected() const
{
    std::vector<std::string> ids;
    for (size_t i = 0; i < m_rows.size(); ++i)
        if (m_rows[i]->isSelected())
            ids.push_back(m_options[i].id);
    return ids;
}

double OptionsPage::contentHeight() const
{
    return double(m_rows.size()) * ChoiceRow::kTallHeight;
}

void OptionsPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setGeometry({0, 0, bounds.width, contentHeight()});
    for (size_t i = 0; i < m_rows.size(); ++i)
        m_rows[i]->setGeometry({0, double(i) * ChoiceRow::kTallHeight, bounds.width, ChoiceRow::kTallHeight});
}


static constexpr double kBrowserWidth = 720;
static constexpr double kTileGap = 10;
static constexpr double kGridIcon = 40;
static constexpr double kFeaturedHeight = 88;
static constexpr double kGridHeight = 108;
static constexpr double kCheck = 16;
static constexpr double kBadgeHeight = 18;

static std::string browserLogoPath(const std::string& id)
{
    const std::string file = id + ".svg";
    if (const char* root = getenv("NEXILOOP_SETUP_BROWSER_ICONS")) {
        const std::string path = std::string(root) + "/" + file;
        if (access(path.c_str(), R_OK) == 0)
            return path;
    }
    const std::string installed = "/usr/share/nexiloop/setup-browsers/" + file;
    if (access(installed.c_str(), R_OK) == 0)
        return installed;
    return installed;
}

class BrowserPage::Tile : public View
{
public:
    Tile(const SetupOption& option, bool featured)
        : m_featured(featured)
    {
        m_logo = addChild<Picture>(browserLogoPath(option.id));
        m_title = addLabel(this, option.title, featured ? 15 : 13, 600);
        m_detail = addLabel(this, option.detail, 12);
        m_detail->setWrap(true);
        m_detail->setMaximumLineCount(featured ? 2 : 3);
        m_detail->setElide(Label::Elide::Right);
        if (featured) {
            m_badge = addLabel(this, tr("Recommended"), 10, 600);
            m_badge->setTextAlignment(Label::TextAlignment::Center);
        }
        m_check = addChild<Icon>("check", kCheck);
        m_check->setVisible(false);
        setTracksHover(true);
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        m_check->setVisible(selected);
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const RectF bounds = localRect();
        const double pad = m_featured ? 16 : 12;
        if (m_featured) {
            const double logo = 56;
            m_logo->setGeometry({pad, (bounds.height - logo) / 2, logo, logo});
            double x = pad + logo + 14;
            double textWidth = bounds.width - x - pad - kCheck - 8;
            double y = pad;
            if (m_badge) {
                const SizeF b = m_badge->sizeHint();
                const double bw = b.width + 12;
                m_badge->setGeometry({x, y, bw, kBadgeHeight});
                y += kBadgeHeight + 4;
            }
            const double titleH = m_title->sizeHint().height;
            m_title->setGeometry({x, y, textWidth, titleH});
            y += titleH + 2;
            m_detail->setGeometry({x, y, textWidth, std::max(16.0, bounds.height - y - pad)});
        } else {
            m_logo->setGeometry({pad, pad, kGridIcon, kGridIcon});
            m_title->setGeometry({pad + kGridIcon + 8, pad + 2, bounds.width - pad * 2 - kGridIcon - 8 - kCheck,
                                  m_title->sizeHint().height});
            const double y = pad + kGridIcon + 8;
            m_detail->setGeometry({pad, y, bounds.width - pad * 2, bounds.height - y - pad});
        }
        m_check->setGeometry({bounds.width - pad - kCheck, pad, kCheck, kCheck});
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        const RectF bounds = localRect();
        const Corners corners = themeCorners();
        painter.fillRoundedRect(bounds, kCardRadius, cardColor(), corners);
        if (m_featured && !m_selected)
            painter.strokeRoundedRect(bounds, kCardRadius, theme.highlight.withAlpha(0.55), painter.borderWidth(1.5),
                                      corners);
        if (m_selected) {
            painter.fillRoundedRect(bounds, kCardRadius, theme.highlight.withAlpha(theme.darkMode ? 0.24 : 0.12),
                                    corners);
            painter.strokeRoundedRect(bounds, kCardRadius, theme.highlight, painter.borderWidth(2), corners);
        } else if (m_pressed || isHovered()) {
            painter.fillRoundedRect(bounds, kCardRadius, theme.text.withAlpha(m_pressed ? 0.08 : 0.04), corners);
        }
        if (m_badge) {
            const RectF b = m_badge->geometry();
            painter.fillRoundedRect({b.x - 2, b.y, b.width + 4, b.height}, 8, theme.highlight, {});
            m_badge->setColor(theme.highlightedText);
        }
        m_detail->setColor(theme.disabledText);
        m_check->setColor(theme.highlight);
    }

    void hoverChanged() override { requestPaint(); }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left) {
            m_pressed = true;
            requestPaint();
        }
    }
    void pointerRelease(const PointerEvent& event) override
    {
        const bool inside = m_pressed && event.button == MouseButton::Left && localRect().contains(event.position);
        m_pressed = false;
        requestPaint();
        if (inside && onClicked)
            onClicked();
    }

private:
    Picture* m_logo;
    Label* m_title;
    Label* m_detail;
    Label* m_badge = nullptr;
    Icon* m_check;
    bool m_featured = false;
    bool m_selected = false;
    bool m_pressed = false;
};

BrowserPage::BrowserPage()
{
    setThemeIcon("web-browser");
    setTitle(tr("Choose your browser"));
    setSubtitle(tr("Pick one or more. The first you pick becomes the default. Ask, nexiloop's built-in browser, is already on the computer."));
    m_options = {
            {"zen", "Zen", tr("Private, Firefox-based, a calm daily browser"), "zen"},
            {"firefox", "Firefox", tr("Independent, from Mozilla"), "firefox"},
            {"chromium", "Chromium", tr("The open-source base of Chrome"), "chromium"},
            {"brave", "Brave", tr("Blocks ads and trackers by default"), "brave"},
            {"chrome", "Google Chrome", tr("Google's browser, with your Google account"), "chrome"},
            {"vivaldi", "Vivaldi", tr("A highly customisable desktop browser"), "vivaldi"},
            {"librewolf", "LibreWolf", tr("Firefox with tighter privacy defaults"), "librewolf"},
    };
    for (size_t i = 0; i < m_options.size(); ++i) {
        Tile* tile = content()->addChild<Tile>(m_options[i], i == 0);
        tile->onClicked = [this, i] { toggle(i); };
        m_tiles.push_back(tile);
    }
    m_offlineCallout = content()->addChild<Callout>();
    m_offlineCallout->setText(tr("You're offline. The browsers will install once the computer is online."), false);
    m_offlineCallout->setVisible(false);
    m_warning = content()->addChild<Card>();
    m_warning->setVisible(false);
    m_warningText = addLabel(m_warning, tr("You won't have a web browser. You can install one later from the App Store."), 15, 600);
    m_warningText->setWrap(true);
    m_warningText->setTextAlignment(Label::TextAlignment::Center);
    m_warningDetail = addLabel(m_warning, tr("Ask, nexiloop's built-in browser, will still be available. Go back to pick a browser, or continue without one."), 13);
    m_warningDetail->setWrap(true);
    m_warningDetail->setTextAlignment(Label::TextAlignment::Center);
}

void BrowserPage::toggle(size_t index)
{
    const auto it = std::find(m_order.begin(), m_order.end(), index);
    if (it != m_order.end()) {
        m_order.erase(it);
        m_tiles[index]->setSelected(false);
    } else {
        m_order.push_back(index);
        m_tiles[index]->setSelected(true);
    }
    if (onChanged)
        onChanged();
}

std::vector<std::string> BrowserPage::selected() const
{
    std::vector<std::string> ids;
    ids.reserve(m_order.size());
    for (size_t i : m_order)
        ids.push_back(m_options[i].id);
    return ids;
}

void BrowserPage::setWarningVisible(bool visible)
{
    if (m_warningVisible == visible)
        return;
    m_warningVisible = visible;
    requestLayout();
}

void BrowserPage::setOffline(bool offline)
{
    if (m_offline == offline)
        return;
    m_offline = offline;
    requestLayout();
}

double BrowserPage::contentWidth() const
{
    return kBrowserWidth;
}

double BrowserPage::contentHeight() const
{
    if (m_warningVisible)
        return 168;
    const double grid = kFeaturedHeight + kTileGap + kGridHeight + kTileGap + kGridHeight;
    return grid + (m_offline ? 12 + 36 : 0);
}

void BrowserPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_warning->setVisible(m_warningVisible);
    m_offlineCallout->setVisible(!m_warningVisible && m_offline);
    for (Tile* tile : m_tiles)
        tile->setVisible(!m_warningVisible);
    if (m_warningVisible) {
        m_warning->setGeometry({0, 0, bounds.width, 168});
        const double pad = kCardPadding;
        const double textW = bounds.width - 2 * pad;
        const double titleH = m_warningText->heightForWidth(textW);
        const double detailH = m_warningDetail->heightForWidth(textW);
        m_warningText->setGeometry({pad, 28, textW, titleH});
        m_warningDetail->setColor(Theme::current().disabledText);
        m_warningDetail->setGeometry({pad, 28 + titleH + 10, textW, detailH});
        return;
    }
    const double col = (bounds.width - 2 * kTileGap) / 3;
    m_tiles[0]->setGeometry({0, 0, bounds.width, kFeaturedHeight});
    for (size_t i = 1; i < m_tiles.size(); ++i) {
        const size_t slot = i - 1;
        const double x = double(slot % 3) * (col + kTileGap);
        const double y = kFeaturedHeight + kTileGap + double(slot / 3) * (kGridHeight + kTileGap);
        m_tiles[i]->setGeometry({x, y, col, kGridHeight});
    }
    if (m_offline) {
        const double y = kFeaturedHeight + kTileGap + kGridHeight + kTileGap + kGridHeight + 12;
        m_offlineCallout->setGeometry({0, y, bounds.width, 36});
    }
}

std::vector<std::string> GreetingPage::greetings()
{
    // greetings.json: {"final": 0, "greetings": [{"text": "hello", ...}, ...]}. A small reader of
    // the "text" values is enough for the file nexiloop-branding ships.
    std::vector<std::string> out;
    std::ifstream in("/usr/share/nexiloop/greetings.json");
    std::stringstream buffer;
    buffer << in.rdbuf();
    const std::string json = buffer.str();
    size_t at = 0;
    while ((at = json.find("\"text\"", at)) != std::string::npos) {
        const size_t open = json.find('"', json.find(':', at) + 1);
        const size_t close = json.find('"', open + 1);
        if (open == std::string::npos || close == std::string::npos)
            break;
        out.push_back(json.substr(open + 1, close - open - 1));
        at = close + 1;
    }
    if (out.empty())
        out.push_back("hello");
    return out;
}

GreetingPage::GreetingPage(bool rotate, std::string subtitle)
    : Page(Kind::Hero)
{
    setThemeIcon("nexiloop");
    m_greetings = greetings();
    setSubtitle(std::move(subtitle));
    if (rotate && m_greetings.size() > 1) {
        // Every greeting once, 1.6 s each, then greeting 0 stays.
        m_index = 1;
        setTitle(m_greetings[m_index]);
        m_timer.onTimeout = [this] { next(); };
        m_timer.start(std::chrono::milliseconds(1600));
    } else {
        setTitle(m_greetings.front());
    }
}

GreetingPage::~GreetingPage()
{
    m_timer.stop();
}

void GreetingPage::next()
{
    m_index = m_index + 1;
    if (m_index >= m_greetings.size()) {
        setTitle(m_greetings.front());
        m_timer.stop();
        return;
    }
    setTitle(m_greetings[m_index]);
}

TermsPage::TermsPage()
{
    setThemeIcon("text-x-generic");
    setTitle(tr("Terms and Conditions"));
    setSubtitle(tr("nexiloopOS is free software built from open-source components."));
    m_card = content()->addChild<Card>();
    m_text = addLabel(m_card,
                      tr("nexiloopOS is made of free software. Each component keeps its own licence: system packages "
                         "retain their published licences, the desktop is BSD-3-Clause (with APSL-2.0 and Apache-2.0 "
                         "parts), Cupertino Settings is GPL-3.0, and the nexiloop tools are GPL-3.0 and MIT. They "
                         "come with no warranty. Apps you add from other sources, Mac apps through Reef or Darling "
                         "and Windows apps through Wine, stay under their own terms. Continue to agree."),
                      13);
    m_text->setWrap(true);
}

double TermsPage::contentHeight() const
{
    return m_text->heightForWidth(kContentWidth - 2 * kCardPadding) + 2 * kCardPadding;
}

void TermsPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setGeometry({0, 0, bounds.width, contentHeight()});
    m_text->setGeometry({kCardPadding, kCardPadding, bounds.width - 2 * kCardPadding,
                         m_text->heightForWidth(bounds.width - 2 * kCardPadding)});
}

SetupAccountPage::SetupAccountPage()
{
    setThemeIcon("preferences-desktop-user");
    setTitle(tr("Your Account"));
    setSubtitle(tr("The account made when nexiloopOS was installed. Change it any time in Settings."));
    std::string full, user;
    if (const passwd* entry = getpwuid(getuid())) {
        user = entry->pw_name;
        full = entry->pw_gecos ? std::string(entry->pw_gecos) : std::string();
        full = full.substr(0, full.find(','));
    }
    if (full.empty())
        full = user;
    std::string picture = "/var/lib/AccountsService/icons/" + user;
    if (access(picture.c_str(), R_OK) != 0)
        picture.clear();
    m_picture = content()->addChild<AccountPicture>(picture);
    m_name = addLabel(content(), full, 17, 600);
    m_user = addLabel(content(), user + " · " + [] {
        char host[256] = {};
        gethostname(host, sizeof host - 1);
        return std::string(host);
    }(), 13);
    m_name->setTextAlignment(Label::TextAlignment::Center);
    m_user->setTextAlignment(Label::TextAlignment::Center);
}

double SetupAccountPage::contentHeight() const
{
    return 96 + kGap + 24 + 4 + 20;
}

void SetupAccountPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_picture->setGeometry({(bounds.width - 96) / 2, 0, 96, 96});
    m_name->setGeometry({0, 96 + kGap, bounds.width, 24});
    m_user->setGeometry({0, 96 + kGap + 28, bounds.width, 20});
}

FinishPage::FinishPage()
{
    setThemeIcon("emblem-default");
    setTitle(tr("Almost Done"));
    setSubtitle(tr("These are applied when you continue."));
    m_card = content()->addChild<Card>();
}

void FinishPage::setItems(const std::vector<std::pair<std::string, std::string>>& items)
{
    for (SummaryItem* item : m_items)
        m_card->takeChild(item);
    m_items.clear();
    for (size_t i = 0; i < items.size(); ++i) {
        SummaryItem* item = m_card->addChild<SummaryItem>();
        item->setText(items[i].first, items[i].second);
        item->setSeparatorVisible(i + 1 < items.size());
        m_items.push_back(item);
    }
    requestLayout();
}

double FinishPage::contentHeight() const
{
    // Two columns of rows: the summary is long, the window is not.
    return double((m_items.size() + 1) / 2) * 48;
}

void FinishPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setGeometry({0, 0, bounds.width, contentHeight()});
    const double column = bounds.width / 2;
    for (size_t i = 0; i < m_items.size(); ++i)
        m_items[i]->setGeometry({double(i % 2) * column, double(i / 2) * 48, column, 48});
}
