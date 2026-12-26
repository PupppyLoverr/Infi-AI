// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdlib>
#include <fstream>
#include <unistd.h>
#include <map>
#include <memory>
#include <sys/wait.h>
#include <thread>
#include <string>
#include <vector>

#include "base/application_registry.h"
#include "base/event_loop.h"
#include "base/desktop_entry.h"
#include "base/i18n.h"
#include "base/signal.h"
#include "pages/privacy/computercontrol.h"
#include "ui/button.h"
#include "ui/cell_layout.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/theme.h"
#include "widgets/card.h"
#include "widgets/listrow.h"
#include "widgets/metrics.h"
#include "widgets/sections.h"
#include "window/page.h"
#include "window/pagelist.h"

using namespace cutefish::ui;
using cutefish::base::ApplicationRegistry;
using cutefish::i18n::tr;

namespace settings {

namespace {

// nexiloop: the firewall (/usr/local/sbin/nexiloop-firewall). On unless its
// state file says Enabled=false; changing it asks for an administrator (Polkit).
constexpr const char* kFirewallState = "/etc/nexiloop/firewall.conf";
constexpr const char* kFirewallTool = "/usr/local/sbin/nexiloop-firewall";

bool firewallOn()
{
    std::ifstream in(kFirewallState);
    std::string line;
    while (std::getline(in, line))
        if (line == "Enabled=false")
            return false;
    return true;
}

// nexiloop: vouy's grants (nexiloop-vouy status), each "name=true|false".
struct VouyGrant
{
    const char* id;
    const char* title;
};

const VouyGrant kVouyGrants[] = {
        {"terminal", "Terminal Agent Mode"},
        {"spotlight", "Ask vouy in Spotlight"},
        {"shortcut", "Super+Shift+Ctrl+A opens vouy"},
        {"agent-desktop", "Work in the isolated Agent Desktop"},
        {"notifications", "Notify when a task finishes"},
        {"files", "Read files you hand it"},
        {"browser", "Help with pages in Hi-Fi"},
        {"offline", "Offline: local models only"},
};

std::map<std::string, bool> vouyGrants()
{
    std::map<std::string, bool> grants;
    if (FILE* pipe = popen("nexiloop-vouy status 2>/dev/null", "r")) {
        char line[256];
        while (fgets(line, sizeof line, pipe)) {
            std::string text(line);
            const size_t eq = text.find('=');
            if (eq != std::string::npos)
                grants[text.substr(0, eq)] = text.compare(eq + 1, 4, "true") == 0;
        }
        pclose(pipe);
    }
    return grants;
}

bool firewallAvailable()
{
    return access(kFirewallTool, X_OK) == 0;
}

// A label in the theme's secondary text colour.
class SecondaryLabel : public Label
{
public:
    using Label::Label;

protected:
    void layout() override
    {
        setColor(Theme::current().disabledText);
        Label::layout();
    }
};

// An app allowed to control the computer: its name and icon over the program
// trusted, and Remove.
class AllowedAppRow : public ListRow
{
public:
    AllowedAppRow(const ComputerControl::App& app, std::function<void()> remove)
    {
        setInteractive(false);
        const auto entry = app.appId.empty() ? nullptr : ApplicationRegistry::instance().byId(app.appId);
        std::string title = entry && !entry->name.empty() ? entry->name : app.name;
        if (title.empty())
            title = app.path;
        setLeading<ThemeIcon>(entry && !entry->icon.empty() ? entry->icon : std::string("computer"), 24);
        ColumnLayout* texts = addContent<ColumnLayout>();
        texts->setSpacing(metrics::textSpacing);
        texts->setLayoutHints({.fillWidth = true, .verticalAlignment = Alignment::Center});
        Label* name = texts->addChild<Label>(title);
        name->setElide(Label::Elide::Right);
        name->setLayoutHints({.fillWidth = true});
        SecondaryLabel* path = texts->addChild<SecondaryLabel>(app.path);
        path->setElide(Label::Elide::Middle);
        path->setLayoutHints({.fillWidth = true});
        path->setVisible(title != app.path);
        Button* button = addContent<Button>(tr("Remove"));
        button->onClicked = std::move(remove);
    }
};

class ActionRow : public ListRow
{
public:
    ActionRow(const std::string& title, const std::string& action, std::function<void()> run)
    {
        setInteractive(false);
        Label* label = addContent<Label>(title);
        label->setLayoutHints({.fillWidth = true, .verticalAlignment = Alignment::Center});
        m_button = addContent<Button>(action);
        m_button->onClicked = std::move(run);
    }

    Button* button() const { return m_button; }

private:
    Button* m_button = nullptr;
};

class PrivacyPage : public Page
{
public:
    explicit PrivacyPage(SettingsWindow& window)
        : Page(window, tr("Privacy"))
    {
        Section* section = content()->addChild<Section>(tr("Computer control"));
        m_unavailable = section->addChild<Card>();
        m_unavailableLabel = m_unavailable->addChild<Label>(
                tr("Computer control is managed by the nexiloopOS compositor, which is not running."));
        m_unavailableLabel->setWrap(true);
        m_unavailableLabel->setLayoutHints({.fillWidth = true});

        m_empty = section->addChild<Card>();
        m_emptyLabel = m_empty->addChild<Label>(tr("No apps are allowed to control this computer without asking."));
        m_emptyLabel->setWrap(true);
        m_emptyLabel->setLayoutHints({.fillWidth = true});

        m_list = section->addChild<Card>(Card::Style::List);

        m_note = content()->addChild<Footnote>(
                tr("An app you always allow can let its agent see the screen and use the pointer and keyboard "
                   "without asking first. The Stop button in the menu bar still shows while it is in control."));
        Section* firewall = content()->addChild<Section>(tr("Firewall"));
        Card* firewallCard = firewall->addChild<Card>(Card::Style::List);
        m_firewall = firewallCard->addChild<SwitchRow>(tr("Block incoming connections"));
        m_firewall->setName("privacy:firewall");
        m_firewall->setChecked(firewallOn());
        m_firewall->setEnabled(firewallAvailable());
        m_firewall->onToggled = [this](bool on) { setFirewall(on); };
        content()->addChild<Footnote>(
                tr("On by default. Replies to connections this computer makes, and devices finding each other on "
                   "the local network, still get through. Rules other apps add, such as VPNs, containers and "
                   "agent desktops, are left as they are."));
        Section* vouy = content()->addChild<Section>(tr("vouy"));
        Card* vouyCard = vouy->addChild<Card>(Card::Style::List);
        const std::map<std::string, bool> grants = vouyGrants();
        const bool vouyAvailable = !grants.empty();
        for (const VouyGrant& grant : kVouyGrants) {
            SwitchRow* row = vouyCard->addChild<SwitchRow>(tr(grant.title));
            row->setName(std::string("privacy:vouy:") + grant.id);
            const auto found = grants.find(grant.id);
            row->setChecked(found != grants.end() && found->second);
            row->setEnabled(vouyAvailable);
            const std::string id = grant.id;
            row->onToggled = [id](bool on) {
                const std::string command = "nexiloop-vouy grant " + id + (on ? " true" : " false") + " >/dev/null 2>&1";
                std::system(command.c_str());
            };
        }
        ActionRow* stop = vouyCard->addChild<ActionRow>(
                tr("Stop everything vouy is doing"), tr("Stop"),
                [] { std::system("nexiloop-vouy stop >/dev/null 2>&1 &"); });
        stop->button()->setName("privacy:vouy:stop");
        stop->button()->setEnabled(vouyAvailable);
        content()->addChild<Footnote>(
                tr("vouy never gets your own shell or administrator rights. Everything it was allowed and asked "
                   "is logged in ~/.local/state/nexiloop/vouy-audit.log."));
        m_subscription = m_control.changed.connect([this] { update(); });
        // Names and icons come once the registry has read the desktop entries.
        m_registry = ApplicationRegistry::instance().changed.connect([this] { update(); });
        update();
    }

protected:
    void layout() override
    {
        m_unavailableLabel->setColor(Theme::current().disabledText);
        m_emptyLabel->setColor(Theme::current().disabledText);
        Page::layout();
    }

private:
    void setFirewall(bool on)
    {
        const cutefish::base::LoopHandle loop = cutefish::base::EventLoop::current()->handle();
        std::weak_ptr<bool> alive = m_alive;
        std::thread([this, on, loop, alive] {
            const std::string command = std::string("pkexec ") + kFirewallTool + (on ? " enable" : " disable");
            const int status = std::system(command.c_str());
            loop.post([this, status, alive] {
                if (status != 0 && alive.lock())
                    m_firewall->setChecked(firewallOn());
            });
        }).detach();
    }

    void update()
    {
        const bool available = m_control.isAvailable();
        const std::vector<ComputerControl::App>& apps = m_control.allowedApps();
        m_unavailable->setVisible(!available);
        m_empty->setVisible(available && apps.empty());
        m_list->setVisible(available && !apps.empty());
        m_note->setVisible(available);

        // The rows go only once the list changed, after a Remove returned.
        for (ListRow* row : m_rows)
            m_list->takeChild(row);
        m_rows.clear();
        for (const ComputerControl::App& app : apps) {
            const std::string path = app.path;
            m_rows.push_back(m_list->addChild<AllowedAppRow>(app, [this, path] { m_control.forget(path); }));
        }
    }

    ComputerControl m_control;
    cutefish::base::Subscription m_subscription;
    cutefish::base::Subscription m_registry;
    Card* m_unavailable;
    Label* m_unavailableLabel;
    Card* m_empty;
    Label* m_emptyLabel;
    Card* m_list;
    Footnote* m_note;
    std::vector<ListRow*> m_rows;
    SwitchRow* m_firewall;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace

static const PageRegistration registration("privacy", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<PrivacyPage>(window);
});

} // namespace settings
