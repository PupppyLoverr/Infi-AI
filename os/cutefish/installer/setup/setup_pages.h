// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// nexiloop Setup Assistant: the sixteen first-run pages, built from the installer's
// components (Page, Card, ChoiceRow, SummaryItem) so they look like the rest of Cutefish.
#pragma once

#include "components.h"

#include "base/timer.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

// One row a page offers: what it is called, its line, its icon, and the key it is saved under.
struct SetupOption
{
    std::string id;
    std::string title;
    std::string detail;
    std::string icon;
};

// A card of choices, one or many. Most of the Setup Assistant's pages are one.
class OptionsPage : public Page
{
public:
    OptionsPage(std::string title, std::string subtitle, std::string icon, std::vector<SetupOption> options,
                bool multiple, std::vector<std::string> initial = {});

    void setOptions(std::vector<SetupOption> options, std::vector<std::string> initial = {});
    std::vector<std::string> selected() const;
    const std::vector<SetupOption>& options() const { return m_options; }

    std::function<void()> onChanged;

    double contentHeight() const override;

protected:
    void layoutContent() override;

private:
    void toggle(size_t index);

    Card* m_card;
    std::vector<ChoiceRow*> m_rows;
    std::vector<SetupOption> m_options;
    bool m_multiple;
};

// A grid of browsers, each with its logo and a line of description. Zen is
// highlighted. Several may be chosen; the first chosen is the default.
class BrowserPage : public Page
{
public:
    BrowserPage();

    std::vector<std::string> selected() const;
    const std::vector<SetupOption>& options() const { return m_options; }

    // The skip warning covers the grid until it is dismissed.
    bool isWarningVisible() const { return m_warningVisible; }
    void setWarningVisible(bool visible);
    // A line under the grid when the computer is offline.
    void setOffline(bool offline);

    std::function<void()> onChanged;

    double contentWidth() const override;
    double contentHeight() const override;

protected:
    void layoutContent() override;

private:
    class Tile;

    void toggle(size_t index);

    std::vector<SetupOption> m_options;
    std::vector<Tile*> m_tiles;
    std::vector<size_t> m_order;
    Callout* m_offlineCallout = nullptr;
    Card* m_warning = nullptr;
    cutefish::ui::Label* m_warningText = nullptr;
    cutefish::ui::Label* m_warningDetail = nullptr;
    bool m_warningVisible = false;
    bool m_offline = false;
};

// "hello" in the nineteen languages of greetings.json, one after another, ending on greeting 0.
class GreetingPage : public Page
{
public:
    // `rotate`: cycle the greetings (the first page); otherwise show greeting 0, the last word.
    GreetingPage(bool rotate, std::string subtitle);
    ~GreetingPage() override;

    static std::vector<std::string> greetings();

private:
    void next();

    cutefish::base::Timer m_timer;
    std::vector<std::string> m_greetings;
    size_t m_index = 0;
};

// Text on a card, then agreeing to it.
class TermsPage : public Page
{
public:
    TermsPage();
    double contentHeight() const override;

protected:
    void layoutContent() override;

private:
    Card* m_card;
    cutefish::ui::Label* m_text;
};

// The account made at install: its picture, name and user name.
class SetupAccountPage : public Page
{
public:
    SetupAccountPage();
    double contentHeight() const override;

protected:
    void layoutContent() override;

private:
    AccountPicture* m_picture;
    cutefish::ui::Label* m_name;
    cutefish::ui::Label* m_user;
};

// What will be applied, one row each.
class FinishPage : public Page
{
public:
    FinishPage();
    void setItems(const std::vector<std::pair<std::string, std::string>>& items);
    double contentHeight() const override;

protected:
    void layoutContent() override;

private:
    Card* m_card;
    std::vector<SummaryItem*> m_items;
};
