// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: the notch, lock screen, desktop widgets and Mac and Windows apps are set in their
// own panes; this page is the way to them from Settings, so there is one Settings to look in.

#include <memory>
#include <string>
#include <vector>

#include "base/i18n.h"
#include "base/process.h"
#include "widgets/card.h"
#include "widgets/listrow.h"
#include "widgets/rowicon.h"
#include "window/page.h"
#include "window/pagelist.h"
#include "window/settingswindow.h"

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace settings::extras {

namespace {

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
        const std::vector<std::vector<Entry>> groups = {
            {{"Notch", "notch", "menubar.svg", 0x1C1C1E},
             {"Lock Screen", "lock-screen", "lock", 0x1C1C1E},
             {"Desktop Widgets", "desktop-dock", "extras.svg", 0x8585FC}},
            {{"Mac Apps", "mac-apps", "display.svg", 0x8E8E93}, {"Windows Apps", "windows-apps", "display.svg", 0x0087ED}},
        };
        for (const std::vector<Entry>& group : groups) {
            Card* card = content()->addChild<Card>(Card::Style::List);
            for (const Entry& entry : group) {
                NavigationItem* item = card->addChild<NavigationItem>(tr(entry.title));
                item->setName(std::string("extras:") + entry.pane);
                item->setLeading<RowIcon>(entry.icon, Color::rgb(entry.color));
                const std::string pane = entry.pane;
                item->onClicked = [pane] {
                    cutefish::base::Process::startDetached("cupertino-settings", {"--pane", pane});
                };
            }
        }
    }
};

} // namespace

static const PageRegistration registration("extras", [](SettingsWindow& window) -> std::unique_ptr<Page> {
    return std::make_unique<ExtrasPage>(window);
});

} // namespace settings::extras
