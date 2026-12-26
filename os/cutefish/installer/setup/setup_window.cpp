// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "setup_window.h"

#include "components.h"
#include "pages.h"
#include "setup_pages.h"

#include "base/dbus.h"
#include "base/i18n.h"
#include "ui/animation.h"
#include "ui/application.h"
#include "ui/color_provider.h"
#include "ui/dialog_window.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace cutefish::ui;
using cutefish::i18n::tr;
namespace dbus = cutefish::base::dbus;
namespace fs = std::filesystem;

static constexpr double kButtonMinimumWidth = 112;
static constexpr double kButtonSpacing = 12;
static constexpr double kSlide = 40;

class SetupWindow::Root : public View
{
public:
    Root()
    {
        pages = addChild<View>();
        other = addChild<DialogButton>();
        back = addChild<DialogButton>();
        primary = addChild<DialogButton>(std::string(), true);
        dots = addChild<Label>(std::string());
        dots->setFontSize(11);
    }
    View* pages;
    DialogButton* other;
    DialogButton* back;
    DialogButton* primary;
    Label* dots;
    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left && window())
            window()->startMove();
    }
    void layout() override
    {
        const RectF inside = localRect();
        pages->setGeometry(inside);
        for (const auto& page : pages->children())
            page->setGeometry(pages->localRect());
        const auto widthOf = [](const DialogButton* b) { return std::max(kButtonMinimumWidth, b->sizeHint().width); };
        const double y = inside.height - kWindowMargin - kButtonHeight;
        double right = inside.width - kWindowMargin;
        for (DialogButton* button : {primary, back}) {
            if (!button->isVisible())
                continue;
            const double width = widthOf(button);
            button->setGeometry({right - width, y, width, kButtonHeight});
            right -= width + kButtonSpacing;
        }
        other->setGeometry({kWindowMargin, y, widthOf(other), kButtonHeight});
        const SizeF d = dots->sizeHint();
        dots->setGeometry({(inside.width - d.width) / 2, y + (kButtonHeight - d.height) / 2, d.width, d.height});
    }
};

static std::vector<SetupOption> wifiNetworks()
{
    std::vector<SetupOption> out;
    if (FILE* p = popen("nmcli -t -f SSID,SIGNAL,SECURITY dev wifi list 2>/dev/null", "r")) {
        char line[512];
        while (fgets(line, sizeof line, p) && out.size() < 4) {
            std::string l(line);
            if (!l.empty() && l.back() == '\n')
                l.pop_back();
            const size_t a = l.find(':'), b = l.find(':', a + 1);
            if (a == std::string::npos || a == 0)
                continue;
            const std::string ssid = l.substr(0, a), signal = l.substr(a + 1, b - a - 1);
            out.push_back({"wifi:" + ssid, ssid, signal + "% · " + (b != std::string::npos && b + 1 < l.size() ? l.substr(b + 1) : std::string("open")),
                           "network-wireless"});
        }
        pclose(p);
    }
    // A wired link (as in a VM) is offered as connected.
    if (FILE* p = popen("nmcli -t -f TYPE,STATE,CONNECTION dev 2>/dev/null", "r")) {
        char line[512];
        while (fgets(line, sizeof line, p)) {
            std::string l(line);
            if (l.rfind("ethernet:connected:", 0) == 0) {
                std::string name = l.substr(19);
                if (!name.empty() && name.back() == '\n')
                    name.pop_back();
                out.insert(out.begin(), SetupOption {"wired", tr("Wired Network"), std::string(tr("Connected")) + " · " + name, "network-wired"});
                break;
            }
        }
        pclose(p);
    }
    out.push_back({"later", tr("Set Up Later"), tr("Connect from Control Center or Settings"), "network-offline"});
    return out;
}

SetupWindow::SetupWindow()
{
    m_window.setTitle(tr("Setup Assistant"));
    m_window.setBackgroundColor(ColorId::SecondBackground);
    m_window.setMinimumSize({kWindowWidth, kWindowHeight});
    m_window.setMaximumSize({kWindowWidth, kWindowHeight});
    m_window.resize({kWindowWidth, kWindowHeight});
    m_window.setUserResizable(false);

    auto root = std::make_unique<Root>();
    m_root = root.get();
    View* p = m_root->pages;
    m_pages.resize(StepCount);
    m_pages[Hello] = p->addChild<GreetingPage>(true, tr("Welcome! Let's set up nexiloopOS."));
    m_pages[Language] = m_language = p->addChild<LanguagePage>();
    m_pages[Accessibility] = m_accessibility = p->addChild<OptionsPage>(
            tr("Accessibility"), tr("Turn on what helps now; every option is in Settings later."), "preferences-desktop-accessibility",
            std::vector<SetupOption> {{"vision", tr("Vision"), tr("Reduce transparency, larger text, higher contrast"), "preferences-desktop-display"},
                                      {"motor", tr("Motor"), tr("Sticky keys, slower pointer"), "input-mouse"},
                                      {"hearing", tr("Hearing"), tr("Flash the screen for alerts"), "audio-headphones"},
                                      {"cognitive", tr("Cognitive"), tr("Reduce motion, simpler Dock"), "preferences-system"}},
            true);
    // A wired link already online is chosen for you, so Continue works without a Wi-Fi network.
    std::vector<SetupOption> networks = wifiNetworks();
    const bool wired = !networks.empty() && networks.front().id == "wired";
    m_pages[WiFi] = m_wifi = p->addChild<OptionsPage>(tr("Wi-Fi"), tr("Choose a network to get online."), "network-wireless",
                                                      std::move(networks), false,
                                                      wired ? std::vector<std::string> {"wired"} : std::vector<std::string> {});
    m_pages[Migrate] = m_migrate = p->addChild<OptionsPage>(
            tr("Transfer Your Data"), tr("Bring files and settings from another computer."), "document-send",
            std::vector<SetupOption> {{"mac", tr("From a Mac"), tr("Over the network or a Time Machine disk"), "computer"},
                                      {"windows", tr("From a Windows PC"), tr("Documents, pictures and browser data"), "computer"},
                                      {"nexiloop", tr("From another nexiloopOS"), tr("Your home folder and settings"), "nexiloop"},
                                      {"none", tr("Not Now"), tr("Start fresh"), "edit-clear"}},
            false, std::vector<std::string> {"none"});
    m_pages[Terms] = p->addChild<TermsPage>();
    m_pages[Account] = p->addChild<SetupAccountPage>();
    m_pages[AiTools] = m_aiTools = p->addChild<OptionsPage>(
            tr("AI Development Environments"), tr("Installed from each vendor's official source, after setup."), "applications-development",
            std::vector<SetupOption> {{"cursor", "Cursor", tr("cursor.com · official .deb"), "applications-development"},
                                      {"vscode", "Visual Studio Code", tr("packages.microsoft.com APT repository"), "applications-development"},
                                      {"zed", "Zed", tr("zed.dev/install.sh"), "applications-development"},
                                      {"jetbrains", "JetBrains Toolbox", tr("jetbrains.com · official tarball"), "applications-development"}},
            true);
    m_pages[Agents] = m_agents = p->addChild<OptionsPage>(
            tr("Terminal Agents"), tr("Coding agents for nexiloop Terminal's Agent mode, from official sources."), "utilities-terminal",
            std::vector<SetupOption> {{"vouy", "vouy", tr("vo.uy/install · your own models or keys"), "utilities-terminal"},
                                      {"claude", "Claude Code", tr("claude.ai/install.sh"), "utilities-terminal"},
                                      {"codex", "Codex CLI", tr("npm · @openai/codex"), "utilities-terminal"},
                                      {"gemini", "Gemini CLI", tr("npm · @google/gemini-cli"), "utilities-terminal"},
                                      {"cursor-agent", "Cursor Agent", tr("cursor.com/install"), "utilities-terminal"}},
            true);
    // vouy, deeper than on other systems, and only with what is ticked here; each can be
    // taken back in Settings > Privacy > vouy (nexiloop-vouy keeps the grants and an audit log).
    m_pages[Vouy] = m_vouy = p->addChild<OptionsPage>(
            tr("vouy on nexiloopOS"), tr("Choose what vouy may do. Nothing runs until you ask it, and Settings > Privacy > vouy changes this later."),
            "utilities-terminal",
            std::vector<SetupOption> {{"terminal", tr("Terminal Agent Mode"), tr("Chat with vouy beside your terminals"), "utilities-terminal"},
                                      {"spotlight", tr("Spotlight"), tr("\"Ask vouy\" from Super+Space"), "system-search"},
                                      {"shortcut", tr("Global Shortcut"), tr("Super+Shift+Ctrl+A opens vouy"), "preferences-desktop-keyboard"},
                                      {"agent-desktop", tr("Agent Desktop"), tr("Work in its own isolated desktop, never yours"), "computer"},
                                      {"notifications", tr("Notifications"), tr("Tell you when a long task finishes"), "notification-active"},
                                      {"files", tr("Files You Choose"), tr("Read only what you hand it"), "folder"},
                                      {"browser", tr("Hi-Fi"), tr("Answer questions about the page you are on"), "web-browser"}},
            true);
    // Kept off the image (2 GB budget); installed from Debian and Cutefish after setup.
    m_pages[Extras] = m_extras = p->addChild<OptionsPage>(
            tr("Optional Components"), tr("Not on the install disk, to keep it small. Installed after setup."), "system-software-install",
            std::vector<SetupOption> {{"firmware-extra", tr("More Wi-Fi and Graphics Firmware"), tr("Atheros, Broadcom, MediaTek and NVIDIA · about 230 MB"), "network-wireless"},
                                      {"cjk-fonts", tr("Chinese, Japanese and Korean Fonts"), tr("Noto CJK · about 90 MB"), "preferences-desktop-font"},
                                      {"mac-apps", tr("Mac App Support"), tr("Reef runtime · about 140 MB, or later on first use"), "nexiloop"},
                                      {"notes", tr("nexiloop Notes"), tr("Markdown notes, with Vulkan drivers · about 60 MB"), "accessories-text-editor"},
                                      {"dev-tools", tr("Developer Tools"), tr("git · about 50 MB"), "applications-development"},
                                      {"printing", tr("Printers"), tr("CUPS and printer settings · about 60 MB"), "printer"},
                                      {"gaming", tr("Gaming Pack"), tr("Steam, GameMode and MangoHud; Controller Mode · about 400 MB"), "input-gaming"},
                                      {"android", tr("Android Phone Pairing"), tr("KDE Connect · about 150 MB"), "phone"},
                                      {"windows-apps", tr("Windows App Support"), tr("Wine · about 600 MB, or later on first use"), "wine"},
                                      {"nvidia", tr("NVIDIA Graphics Driver"), tr("Only on computers with an NVIDIA GPU"), "video-display"}},
            true);
    m_pages[TimeZone] = m_timeZone = p->addChild<TimeZonePage>();
    m_pages[Analytics] = m_analytics = p->addChild<OptionsPage>(
            tr("Analytics"), tr("Help improve nexiloopOS. Nothing is sent without your choice."), "security-high",
            std::vector<SetupOption> {{"share", tr("Share Crash Reports"), tr("Anonymous; reviewable in Settings > Privacy"), "dialog-information"},
                                      {"none", tr("Don't Share"), tr("Nothing leaves this computer"), "security-high"}},
            false, std::vector<std::string> {"none"});
    m_pages[Focus] = m_focus = p->addChild<OptionsPage>(
            tr("Focus"), tr("Silence notifications when you need to."), "notification-disabled",
            std::vector<SetupOption> {{"off", tr("Off"), tr("Notifications as they come"), "notification-active"},
                                      {"night", tr("Sleep"), tr("Do Not Disturb from 22:00 to 07:00"), "weather-clear-night"},
                                      {"work", tr("Work"), tr("Only people and apps you allow, 09:00 to 17:00"), "office-calendar"}},
            false, std::vector<std::string> {"off"});
    m_pages[Look] = m_look = p->addChild<OptionsPage>(
            tr("Choose Your Look"), tr("Light, Dark or Auto. Liquid Glass in all three."), "preferences-desktop-theme",
            std::vector<SetupOption> {{"light", tr("Light"), tr("Bright glass over the wallpaper"), "weather-clear"},
                                      {"dark", tr("Dark"), tr("Easier on the eyes at night"), "weather-clear-night"},
                                      {"auto", tr("Auto"), tr("Light by day, dark from sunset"), "preferences-desktop-theme"}},
            false, std::vector<std::string> {"light"});
    m_pages[Browser] = m_browser = p->addChild<BrowserPage>();
    m_pages[Finish] = m_finish = p->addChild<FinishPage>();
    m_pages[Done] = p->addChild<GreetingPage>(false, tr("You're all set. Enjoy nexiloopOS."));
    m_window.setContentView(std::move(root));

    for (OptionsPage* page : {m_accessibility, m_wifi, m_migrate, m_aiTools, m_agents, m_vouy, m_extras, m_analytics, m_focus, m_look})
        page->onChanged = [this] { updateButtons(); };
    m_browser->onChanged = [this] { updateButtons(); };
    m_timeZone->onSelectionChanged = [this] { updateButtons(); };
    m_root->primary->onClicked = [this] {
        if (m_step == Browser) {
            if (m_browser->isWarningVisible()) {
                go(m_step + 1);
                return;
            }
            if (m_browser->selected().empty()) {
                m_browser->setWarningVisible(true);
                updateButtons();
                return;
            }
        }
        if (m_step == Finish)
            apply();
        if (m_step == Done) {
            Application::instance()->quit();
            return;
        }
        go(m_step + 1);
    };
    m_root->back->onClicked = [this] {
        if (m_step == Browser && m_browser->isWarningVisible()) {
            m_browser->setWarningVisible(false);
            updateButtons();
            return;
        }
        go(m_step - 1);
    };
    m_root->other->onClicked = [this] {
        if (m_step == Browser) {
            if (m_browser->isWarningVisible()) {
                m_browser->setWarningVisible(false);
                updateButtons();
                return;
            }
            m_browser->setWarningVisible(true);
            updateButtons();
            return;
        }
        go(m_step + 1);
    };
    m_window.onCloseRequested = [] { Application::instance()->quit(); };

    m_transition = std::make_unique<Animation>(&m_window);
    m_transition->setDuration(std::chrono::milliseconds(300));
    m_transition->setEasing(Animation::Easing::OutCubic);
    // Set by the installer (anything but UTC, which is also the unset default).
    const std::string current = currentTimeZone();
    m_timeZoneSet = !current.empty() && current != "UTC" && current != "Etc/UTC";
    showStep(Hello);
}

SetupWindow::~SetupWindow() = default;

// The zone to set: none when the installer set one (its page was skipped) or when the choice
// is the zone already in effect, so finishing asks for a password only for real system work.
const ::TimeZone* SetupWindow::chosenZone() const
{
    if (m_timeZoneSet)
        return nullptr;
    const ::TimeZone* zone = m_timeZone->selectedZone();
    if (zone && currentTimeZone() == zone->id)
        return nullptr;
    return zone;
}

std::string SetupWindow::currentTimeZone()
{
    std::error_code error;
    const fs::path target = fs::read_symlink("/etc/localtime", error);
    if (error)
        return {};
    const std::string path = target.string();
    const size_t at = path.find("zoneinfo/");
    return at == std::string::npos ? std::string() : path.substr(at + 9);
}

static bool networkIsOnline()
{
    if (FILE* pipe = popen("nmcli -t -f CONNECTIVITY general 2>/dev/null", "r")) {
        char line[64] = {};
        if (fgets(line, sizeof line, pipe)) {
            std::string state(line);
            pclose(pipe);
            return state.find("full") != std::string::npos || state.find("limited") != std::string::npos
                    || state.find("portal") != std::string::npos;
        }
        pclose(pipe);
    }
    return false;
}

void SetupWindow::showStep(int step)
{
    m_transition->stop();
    m_step = std::clamp(step, 0, int(StepCount) - 1);
    if (m_step == Browser)
        m_browser->setOffline(!networkIsOnline());
    if (m_step == Finish)
        fillFinish();
    for (size_t i = 0; i < m_pages.size(); ++i) {
        m_pages[i]->setVisible(int(i) == m_step);
        m_pages[i]->setOpacity(1);
        m_pages[i]->setTransform({});
    }
    updateButtons();
}

void SetupWindow::go(int step)
{
    // The installer already asked for the time zone: its page is passed over (both ways).
    if (step == TimeZone && m_timeZoneSet)
        step += step > m_step ? 1 : -1;
    if (step < 0 || step >= StepCount || step == m_step)
        return;
    if (m_transition->isRunning())
        showStep(m_step);
    if (m_step == Browser && step != Browser)
        m_browser->setWarningVisible(false);
    if (step == Browser)
        m_browser->setOffline(!networkIsOnline());
    if (step == Finish)
        fillFinish();
    const double direction = step > m_step ? 1 : -1;
    Page* leaving = m_pages[m_step];
    Page* entering = m_pages[step];
    m_step = step;
    entering->setVisible(true);
    entering->setOpacity(0);
    updateButtons();
    m_transition->onUpdate = [leaving, entering, direction](double value) {
        leaving->setOpacity(1 - value);
        leaving->setTransform({{-direction * kSlide * value, 0}, 1});
        entering->setOpacity(value);
        entering->setTransform({{direction * kSlide * (1 - value), 0}, 1});
    };
    m_transition->onFinished = [leaving, entering] {
        leaving->setVisible(false);
        leaving->setOpacity(1);
        leaving->setTransform({});
        entering->setOpacity(1);
        entering->setTransform({});
    };
    m_transition->start();
    if (step == TimeZone)
        m_timeZone->scrollToSelection();
}

void SetupWindow::updateButtons()
{
    DialogButton* primary = m_root->primary;
    primary->setVisible(true);
    primary->setEnabled(true);
    primary->setText(tr("Continue"));
    m_root->back->setVisible(m_step != Hello && m_step != Done);
    m_root->back->setText(tr("Back"));
    m_root->other->setVisible(false);
    switch (m_step) {
    case Hello:
        primary->setText(tr("Get Started"));
        break;
    case Accessibility:
    case Migrate:
    case AiTools:
    case Agents:
    case Vouy:
    case Extras:
        m_root->other->setVisible(true);
        m_root->other->setText(tr("Not Now"));
        break;
    case WiFi:
        // Nothing chosen is the same as Set Up Later.
        break;
    case Terms:
        primary->setText(tr("Agree"));
        break;
    case TimeZone:
        primary->setEnabled(m_timeZone->selectedZone());
        break;
    case Browser:
        if (m_browser->isWarningVisible()) {
            m_root->back->setVisible(false);
            m_root->other->setVisible(true);
            m_root->other->setText(tr("Go Back"));
            primary->setText(tr("Continue Anyway"));
        } else {
            m_root->other->setVisible(true);
            m_root->other->setText(tr("Skip"));
        }
        break;
    case Finish:
        primary->setText(tr("Set Up"));
        break;
    case Done:
        primary->setText(tr("Start Using nexiloopOS"));
        break;
    default:
        break;
    }
    // Where you are: ● for this page, ○ for the others.
    std::string dots;
    for (int i = 0; i < StepCount; ++i)
        dots += i == m_step ? "●" : "○";
    m_root->dots->setText(dots);
    m_root->requestLayout();
}

static std::string titlesOf(const std::vector<std::string>& ids, const std::vector<SetupOption>& options)
{
    std::string out;
    for (const std::string& id : ids)
        for (const SetupOption& option : options)
            if (option.id == id)
                out += (out.empty() ? "" : ", ") + option.title;
    return out.empty() ? tr("None") : out;
}

static std::string titlesOf(const OptionsPage* page)
{
    return titlesOf(page->selected(), page->options());
}

void SetupWindow::fillFinish()
{
    const ::TimeZone* zone = chosenZone();
    m_finish->setItems({{tr("Language"), m_language->selectedLanguage().name},
                        {tr("Accessibility"), titlesOf(m_accessibility)},
                        {tr("Network"), titlesOf(m_wifi)},
                        {tr("Transfer"), titlesOf(m_migrate)},
                        {tr("Developer apps"), titlesOf(m_aiTools)},
                        {tr("Terminal agents"), titlesOf(m_agents)},
                        {tr("vouy"), titlesOf(m_vouy)},
                        {tr("Optional components"), titlesOf(m_extras)},
                        {tr("Time zone"), zone ? zone->city : tr("Unchanged")},
                        {tr("Analytics"), titlesOf(m_analytics)},
                        {tr("Focus"), titlesOf(m_focus)},
                        {tr("Look"), titlesOf(m_look)},
                        {tr("Browser"), titlesOf(m_browser->selected(), m_browser->options())}});
}

static void writeConf(const fs::path& path, const std::vector<std::pair<std::string, std::string>>& values)
{
    // The Cupertino Settings files nexiloop-settingsd watches: the choices reach Cutefish the
    // same way a Settings change does.
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::app);
    for (const auto& [key, value] : values)
        out << key << " = " << value << "\n";
}

static std::string join(const std::vector<std::string>& ids)
{
    std::string out;
    for (const std::string& id : ids)
        out += (out.empty() ? "" : ",") + id;
    return out;
}

void SetupWindow::apply()
{
    const char* home = getenv("HOME");
    if (!home)
        return;
    const fs::path cupertino = fs::path(home) / ".config/cupertino";
    const fs::path nexiloop = fs::path(home) / ".config/nexiloop";
    fs::create_directories(nexiloop);

    const std::vector<std::string> look = m_look->selected();
    if (!look.empty())
        writeConf(cupertino / "appearance.conf",
                  look.front() == "auto" ? std::vector<std::pair<std::string, std::string>> {{"auto", "true"}}
                                         : std::vector<std::pair<std::string, std::string>> {{"auto", "false"}, {"mode", look.front()}});
    const std::vector<std::string> access = m_accessibility->selected();
    for (const std::string& id : access)
        if (id == "vision")
            writeConf(cupertino / "accessibility.conf", {{"reduce_transparency", "true"}});
    const std::vector<std::string> focus = m_focus->selected();
    writeConf(cupertino / "notifications.conf",
              {{"do_not_disturb", "false"}, {"focus_schedule", focus.empty() ? "off" : focus.front()}});

    // Every choice, for Settings and for the agent tools to read.
    {
        std::ofstream out(nexiloop / "setup.json");
        const ::TimeZone* zone = chosenZone();
        out << "{\n  \"language\": \"" << m_language->selectedLanguage().code << "\",\n"
            << "  \"accessibility\": \"" << join(access) << "\",\n"
            << "  \"network\": \"" << join(m_wifi->selected()) << "\",\n"
            << "  \"migrate\": \"" << join(m_migrate->selected()) << "\",\n"
            << "  \"ai_tools\": \"" << join(m_aiTools->selected()) << "\",\n"
            << "  \"agents\": \"" << join(m_agents->selected()) << "\",\n"
            << "  \"vouy\": \"" << join(m_vouy->selected()) << "\",\n"
            << "  \"extras\": \"" << join(m_extras->selected()) << "\",\n"
            << "  \"timezone\": \"" << (zone ? zone->id : std::string()) << "\",\n"
            << "  \"analytics\": \"" << join(m_analytics->selected()) << "\",\n"
            << "  \"focus\": \"" << join(focus) << "\",\n"
            << "  \"look\": \"" << join(look) << "\",\n"
            << "  \"browser\": \"" << join(m_browser->selected()) << "\"\n}\n";
    }
    std::ofstream(nexiloop / "setup-done") << "1\n";

    // Root work (time zone, system packages) through the helper with polkit; per-user installs
    // (the terminal agents) as the user. Both log to ~/.local/state/nexiloop/setup.log and run
    // after the window is gone, so a slow download never holds the first run.
    const ::TimeZone* zone = chosenZone();
    std::string command = "mkdir -p ~/.local/state/nexiloop; (";
    // Browsers are not preinstalled (Ask is the built-in exception). Chosen ones
    // are installed in the background from Flathub or the vendor, and the first
    // choice is set as the default and pinned to the Dock.
    const std::vector<std::string> browser = m_browser->selected();
    const bool installBrowser = !browser.empty();
    if (zone || !m_aiTools->selected().empty() || !m_extras->selected().empty() || installBrowser)
        command += "pkexec /usr/libexec/nexiloop-setup-helper" + (zone ? " --timezone '" + zone->id + "'" : std::string())
                + (m_extras->selected().empty() ? std::string() : " --install " + join(m_extras->selected()))
                + (m_aiTools->selected().empty() ? std::string() : " --install " + join(m_aiTools->selected()))
                + (installBrowser ? " --install-browsers " + join(browser) + " --default " + browser.front() : std::string())
                + "; ";
    if (!m_agents->selected().empty())
        command += "/usr/libexec/nexiloop-setup-helper --user-install " + join(m_agents->selected()) + "; ";
    // vouy's grants: each option ticked on, the rest off.
    for (const SetupOption& option : m_vouy->options()) {
        const std::vector<std::string> granted = m_vouy->selected();
        const bool on = std::find(granted.begin(), granted.end(), option.id) != granted.end();
        command += "nexiloop-vouy grant " + option.id + (on ? " true; " : " false; ");
    }
    command += "true) >> ~/.local/state/nexiloop/setup.log 2>&1 &";
    std::system(command.c_str());
}
