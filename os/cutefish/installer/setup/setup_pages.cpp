// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "setup_pages.h"

#include "base/i18n.h"
#include "ui/icon.h"

#include <chrono>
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
    setSubtitle(tr("nexiloopOS is free software built on Debian and Cutefish."));
    m_card = content()->addChild<Card>();
    m_text = addLabel(m_card,
                      tr("nexiloopOS is made of free software. Each part keeps its own licence: Debian's packages "
                         "their DFSG-free licences, Cutefish BSD-3-Clause (with APSL-2.0 and Apache-2.0 parts), "
                         "Cupertino Settings GPL-3.0, the nexiloop tools GPL-3.0 and MIT. They come with no "
                         "warranty. Apps you add from other sources, Mac apps through Reef or Darling and Windows "
                         "apps through Wine, stay under their own terms. Continue to agree."),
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
