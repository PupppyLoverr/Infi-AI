// SPDX-License-Identifier: BSD-3-Clause
// Open companion-owned controls without changing either application launcher.

#include <filesystem>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

#include "base/i18n.h"
#include "base/process.h"
#include "ui/window.h"
#include "widgets/card.h"
#include "widgets/listrow.h"
#include "widgets/rowicon.h"
#include "widgets/sections.h"
#include "window/page.h"
#include "window/pagelist.h"
#include "window/settingswindow.h"

using namespace cutefish::ui;
using cutefish::i18n::tr;
using cutefish::i18n::trNoop;

namespace settings::extras {

namespace {

constexpr char kCompanion[] = "/usr/bin/cupertino-settings";

bool companionAvailable()
{
    std::error_code error;
    return std::filesystem::is_regular_file(kCompanion, error) && ::access(kCompanion, X_OK) == 0;
}

struct Entry
{
    const char* title;
    const char* pane;
    const char* icon;
    uint32_t color;
};

class ExtrasPage : public Page
{
public:
    explicit ExtrasPage(SettingsWindow& window)
        : Page(window, tr("Notch, Lock Screen & Apps"))
    {
        const bool installed = companionAvailable();
        auto* status = content()->addChild<Footnote>(installed
            ? tr("These controls open in a separate Settings window.")
            : tr("Advanced controls are unavailable. Install the cupertino-settings package and reopen Settings. Other settings still work."));
        status->setName("extras:status");
        const std::vector<std::vector<Entry>> groups = {
            {{trNoop("Notch"), "notch", "menubar.svg", 0x1C1C1E},
             {trNoop("Lock Screen"), "lock-screen", "lock", 0x1C1C1E},
             {trNoop("Desktop Widgets"), "desktop-dock", "extras.svg", 0x8585FC}},
            {{trNoop("Accessibility"), "accessibility", "general.svg", 0x0087ED},
             {trNoop("Control Panel"), "control-panel", "menubar.svg", 0x999999},
             {trNoop("Focus"), "focus", "notifications.svg", 0xF16884},
             {trNoop("Search"), "search", "general.svg", 0x8585FC}},
            {{trNoop("Account & Login Options"), "account", "accounts.svg", 0x0087ED},
             {trNoop("Login Items, Storage & nL Intelligence"), "general", "general.svg", 0x8E8E93},
             {trNoop("Mac Apps"), "mac-apps", "display.svg", 0x8E8E93},
             {trNoop("Windows Apps"), "windows-apps", "display.svg", 0x0087ED}},
        };
        for (const std::vector<Entry>& group : groups) {
            Card* card = content()->addChild<Card>(Card::Style::List);
            for (const Entry& entry : group) {
                NavigationItem* item = card->addChild<NavigationItem>(tr(entry.title));
                item->setName(std::string("extras:") + entry.pane);
                item->setLeading<RowIcon>(entry.icon, Color::rgb(entry.color));
                item->setEnabled(installed);
                const std::string pane = entry.pane;
                item->onClicked = [pane, status, &window, alive = std::weak_ptr(m_alive)] {
                    window.window().requestActivationToken([pane, status, alive](const std::string& token) {
                        if (alive.expired())
                            return;
                        if (!companionAvailable()
                            || cutefish::base::Process::startDetached(
                                kCompanion, {"--pane", pane}, {}, {"XDG_ACTIVATION_TOKEN=" + token}) < 0)
                            status->setText(tr("Could not open these controls. Check that the cupertino-settings package is installed."));
                    });
                };
            }
        }
    }

private:
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace

static const PageRegistration registration("extras", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<ExtrasPage>(window);
});

} // namespace settings::extras
