// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/spotlight/spotlight.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

#include "base/dbus.h"
#include "base/desktop_entry.h"
#include "base/logging.h"
#include "shell/common/app_launcher.h"
#include "shell/common/applications.h"
#include "shell/nexiloop/liquid_glass.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"
#include "ui/event.h"
#include "shell/common/file_theme_icon.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "wm/window.h"

namespace cutefish::shell {

namespace dbus = base::dbus;
namespace fs = std::filesystem;
using nexiloop::Align;
using nexiloop::TextDrawer;

static const base::LogCategory cfSpotlight("nexiloop.shell.spotlight");

static constexpr int kWidth = 680;
static constexpr int kFieldHeight = 56;
static constexpr int kChipsHeight = 36;
static constexpr int kRowHeight = 46;
static constexpr int kMaxRows = 8;
static constexpr double kRadius = 26;

static std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

static std::string homeDirectory()
{
    const char *h = getenv("HOME");
    return h ? h : "/tmp";
}

struct ActionDef {
    const char *id;
    const char *title;
    const char *subtitle;
    const char *icon;
    std::vector<std::string> command;
};

static const std::vector<ActionDef> &actions()
{
    static const std::vector<ActionDef> list = {
            {"lock", "Lock Screen", "Action", "system-lock-screen", {"loginctl", "lock-session"}},
            {"logout", "Log Out", "Action", "system-log-out",
             {"busctl", "--user", "call", "org.cutefish.Session", "/Session", "org.cutefish.Session", "logout"}},
            {"restart", "Restart", "Action", "system-reboot", {"systemctl", "reboot"}},
            {"shutdown", "Shut Down", "Action", "system-shutdown", {"systemctl", "poweroff"}},
            {"sleep", "Sleep", "Action", "system-suspend", {"systemctl", "suspend"}},
            {"screenshot", "Take Screenshot", "Action", "applets-screenshooter",
             {"busctl", "--user", "call", "org.cutefish.Screenshot", "/Screenshot", "org.cutefish.Screenshot",
              "startCaptureMode"}},
            {"settings", "Open Settings", "Action", "preferences-system", {"cupertino-settings"}},
            {"appearance", "Appearance Settings", "Settings pane", "preferences-desktop-theme",
             {"cupertino-settings", "--pane", "appearance"}},
            {"wifi", "Wi-Fi Settings", "Settings pane", "network-wireless", {"cupertino-settings", "--pane", "wifi"}},
            {"terminal", "New Terminal Window", "Action", "utilities-terminal", {"nexiloop-terminal"}},
            {"launchpad", "Show Launchpad", "Action", "view-app-grid",
             {"busctl", "--user", "call", "org.cutefish.Launchpad", "/Launchpad", "org.cutefish.Launchpad", "show"}},
            {"island", "Open Dynamic Island", "Action", "view-grid",
             {"busctl", "--user", "call", "org.nexiloop.Island", "/Island", "org.nexiloop.Island", "expand", "s",
              "tools"}},
            {"trash", "Empty Trash", "Action", "user-trash", {"sh", "-c", "rm -rf ~/.local/share/Trash/files/* ~/.local/share/Trash/info/*"}},
    };
    return list;
}

int Spotlight::match(const std::string &queryIn, const std::string &textIn)
{
    if (queryIn.empty())
        return 1;
    const std::string query = lower(queryIn), text = lower(textIn);
    if (text.rfind(query, 0) == 0)
        return 1000 - int(text.size());
    const auto pos = text.find(query);
    if (pos != std::string::npos) {
        const bool wordStart = pos > 0 && (text[pos - 1] == ' ' || text[pos - 1] == '-' || text[pos - 1] == '_' ||
                                           text[pos - 1] == '.');
        return (wordStart ? 700 : 400) - int(pos);
    }
    size_t i = 0;
    for (char c : text)
        if (i < query.size() && c == query[i])
            ++i;
    return i == query.size() ? 100 - int(text.size() / 4) : 0;
}

const std::vector<std::string> &Spotlight::filterNames()
{
    static const std::vector<std::string> names = {"All", "Apps", "Files", "Actions", "Clipboard", "Ask"};
    return names;
}

// ---------------------------------------------------------------------------

class SpotlightField : public ui::TextField
{
public:
    explicit SpotlightField(Spotlight *spotlight)
        : m_spotlight(spotlight)
    {
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        const bool ctrl = event.modifiers & ui::ControlModifier;
        if (event.key == ui::key::Escape) {
            m_spotlight->hide();
            return true;
        }
        if (event.key == ui::key::Down) {
            m_spotlight->moveSelection(1);
            return true;
        }
        if (event.key == ui::key::Up) {
            m_spotlight->moveSelection(-1);
            return true;
        }
        if (event.key == ui::key::Tab) {
            m_spotlight->cycleFilter(event.modifiers & ui::ShiftModifier ? -1 : 1);
            return true;
        }
        if ((ctrl || (event.modifiers & ui::SuperModifier)) && event.key >= '1' && event.key <= '6') {
            m_spotlight->setFilter(Spotlight::Filter(event.key - '1'));
            return true;
        }
        if (event.key == ui::key::Return || event.key == ui::key::KeypadEnter) {
            m_spotlight->activate();
            return true;
        }
        return ui::TextField::keyPress(event);
    }

private:
    Spotlight *m_spotlight;
};

class SpotlightView : public ui::View
{
public:
    explicit SpotlightView(Spotlight *spotlight)
        : m_spotlight(spotlight)
    {
        m_field = addChild<SpotlightField>(spotlight);
        m_field->setPlaceholder("Search or Ask");
        m_field->setFrameVisible(false);
        m_field->setFontSize(17);
        m_field->onTextChanged = [this] { m_spotlight->setQuery(m_field->text()); };
    }

    SpotlightField *field() const { return m_field; }

    void updateIcons()
    {
        const auto &results = m_spotlight->results();
        while (m_icons.size() < size_t(kMaxRows))
            m_icons.push_back(addChild<FileThemeIcon>(std::string(), 32));
        double y = kFieldHeight + kChipsHeight + 4;
        for (size_t i = 0; i < m_icons.size(); ++i) {
            const bool shown = i < results.size() && !results[i].icon.empty();
            if (shown) {
                m_icons[i]->setIconName(results[i].icon);
                m_icons[i]->setGeometry({20, y + 7, 32, 32});
            }
            m_icons[i]->setVisible(shown);
            y += kRowHeight;
        }
    }

    bool acceptsPointer() const override { return true; }

    void layout() override { m_field->setGeometry({56, 10, double(kWidth - 80), double(kFieldHeight - 20)}); }

    void pointerPress(const ui::PointerEvent &event) override
    {
        for (size_t i = 0; i < m_chips.size(); ++i)
            if (m_chips[i].contains(event.position)) {
                m_spotlight->setFilter(Spotlight::Filter(i));
                return;
            }
        for (size_t i = 0; i < m_rows.size(); ++i)
            if (m_rows[i].contains(event.position)) {
                m_spotlight->activate(int(i));
                return;
            }
    }

    void paint(ui::Painter &p) override
    {
        const bool dark = ui::Theme::current().darkMode;
        const ui::Color text = dark ? ui::Color::rgb(0xFFFFFF) : ui::Color::rgb(0x111827);
        const ui::Color dim = text.withAlpha(0.55);
        const ui::RectF r = localRect();
        // The rim the glass draws is 1.4 px; inside, a faint lit edge.
        p.strokeRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, ui::Color::rgb(0xFFFFFF).withAlpha(0.35), 1);
        // Magnifier.
        p.strokeRoundedRect({22, 19, 16, 16}, 8, dim, 2);
        p.drawLine({35, 32}, {41, 38}, dim, 2);
        // Filter chips.
        m_chips.clear();
        double x = 18;
        const double cy = kFieldHeight;
        for (size_t i = 0; i < Spotlight::filterNames().size(); ++i) {
            const std::string label = Spotlight::filterNames()[i];
            const double w = TextDrawer::width(label, 9, true, p.scale()) + 22;
            const ui::RectF chip {x, cy + 4, w, 26};
            const bool on = int(m_spotlight->filter()) == int(i);
            p.fillRoundedRect(chip, 13, on ? ui::Color::rgb(0x2563EB) : text.withAlpha(0.08));
            TextDrawer::draw(p, label, chip, 9, true, on ? ui::Color::rgb(0xFFFFFF) : text.withAlpha(0.75),
                             Align::Center);
            m_chips.push_back(chip);
            x += w + 6;
        }
        TextDrawer::draw(p, "Ctrl 1–6 · Tab", {x + 8, cy + 4, r.width - x - 26, 26}, 8.5, false, dim, Align::Right);
        // Results.
        m_rows.clear();
        const auto &results = m_spotlight->results();
        double y = kFieldHeight + kChipsHeight + 4;
        if (results.empty() && !m_spotlight->query().empty())
            TextDrawer::draw(p, "No results", {0, y, r.width, 40}, 10, false, dim, Align::Center);
        static const char *kinds[] = {"Application", "File", "Action", "Clipboard", "Ask"};
        for (size_t i = 0; i < results.size() && i < size_t(kMaxRows); ++i) {
            const auto &res = results[i];
            const ui::RectF row {8, y, r.width - 16, double(kRowHeight)};
            if (int(i) == m_spotlight->selection())
                p.fillRoundedRect(row, 14, ui::Color::rgb(0x2563EB).withAlpha(dark ? 0.85 : 0.9));
            const bool sel = int(i) == m_spotlight->selection();
            const ui::Color t = sel ? ui::Color::rgb(0xFFFFFF) : text;
            const ui::RectF iconRect {row.x + 12, row.y + 7, 32, 32};
            if (res.icon.empty()) {
                p.fillRoundedRect(iconRect, 8, (sel ? ui::Color::rgb(0xFFFFFF) : text).withAlpha(0.12));
                TextDrawer::draw(p, res.kind == Spotlight::Kind::Ask ? "✦" : res.title.substr(0, 1), iconRect, 12, true,
                                 t, Align::Center);
            }
            TextDrawer::draw(p, res.title, {row.x + 56, row.y + 4, row.width - 200, 22}, 11, true, t);
            TextDrawer::draw(p, res.subtitle, {row.x + 56, row.y + 24, row.width - 200, 18}, 8.5, false,
                             t.withAlpha(0.65));
            TextDrawer::draw(p, kinds[int(res.kind)], {row.x + row.width - 140, row.y, 128, row.height}, 8.5, false,
                             t.withAlpha(0.6), Align::Right);
            m_rows.push_back(row);
            y += kRowHeight;
        }
    }

private:
    Spotlight *m_spotlight;
    SpotlightField *m_field = nullptr;
    std::vector<ui::RectF> m_chips, m_rows;
    std::vector<FileThemeIcon *> m_icons;
};

// ---------------------------------------------------------------------------

Spotlight::Spotlight(Shell *shell, Sources sources)
    : m_shell(shell)
    , m_sources(std::move(sources))
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    auto view = std::make_unique<SpotlightView>(this);
    m_view = view.get();
    m_window->setContentView(std::move(view));
    m_window->onKeyboardFocusChanged = [this](bool focused) {
        if (focused) {
            m_hadKeyboard = true;
            m_view->field()->setFocus();
        } else if (m_hadKeyboard && isShown()) {
            m_hadKeyboard = false;
            hide();
        }
    };
    m_window->onCloseRequested = [this] { hide(); };
    resize();
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] {
        if (isShown())
            place();
    }));
}

Spotlight::~Spotlight()
{
    m_subscriptions.clear();
    if (m_service && m_shell->bus())
        m_shell->bus()->releaseName("org.nexiloop.Spotlight");
    m_service.reset();
    m_window.reset();
}

bool Spotlight::registerService()
{
    if (m_service)
        return true;
    dbus::Connection *bus = m_shell->bus();
    if (!bus)
        return false;
    auto object = std::make_unique<dbus::Object>(bus, "/Spotlight", "org.nexiloop.Spotlight");
    object->addMethod("show", [this] { show(); });
    object->addMethod("hide", [this] { hide(); });
    object->addMethod("toggle", [this] { toggle(); });
    // Read-only, for checks that a key binding opened it (the CI probe's Super+Space).
    object->addMethod("isShown", [this] { return isShown(); });
    object->addMethod("search",
                      [this](const std::string &query) {
                          show();
                          m_view->field()->setText(query);
                          setQuery(query);
                      },
                      dbus::ArgumentNames {{"query"}, {}});
    object->addMethod("setFilter",
                      [this](const std::string &name) {
                          const auto &names = filterNames();
                          for (size_t i = 0; i < names.size(); ++i)
                              if (lower(names[i]) == lower(name))
                                  setFilter(Filter(i));
                      },
                      dbus::ArgumentNames {{"filter"}, {}});
    object->addMethod("results", [this] {
        std::string out;
        for (const Result &r : m_results)
            out += std::to_string(int(r.kind)) + "\t" + r.title + "\t" + r.target + "\n";
        return out;
    });
    object->addMethod("activate", [this](int32_t index) { activate(index); }, dbus::ArgumentNames {{"index"}, {}});
    if (!object->publish() || !bus->requestName("org.nexiloop.Spotlight", dbus::Connection::DoNotQueue)) {
        CF_WARNING(cfSpotlight) << "Cannot own org.nexiloop.Spotlight";
        return false;
    }
    m_service = std::move(object);
    return true;
}

bool Spotlight::isShown() const
{
    return m_window->isShown();
}

void Spotlight::show()
{
    if (isShown())
        return;
    m_hadKeyboard = false;
    indexFiles();
    search();
    place();
    applyGlass();
    m_window->show();
}

void Spotlight::hide()
{
    m_hadKeyboard = false;
    m_window->hide();
}

void Spotlight::toggle()
{
    isShown() ? hide() : show();
}

void Spotlight::resize()
{
    const int rows = std::min<int>(kMaxRows, int(m_results.size()) + (m_results.empty() && !m_query.empty()));
    m_window->setSize(base::Size(kWidth, kFieldHeight + kChipsHeight + 12 + rows * kRowHeight));
}

void Spotlight::place()
{
    resize();
    const Shell::Output *output = m_shell->output({});
    const base::Rect area = output ? m_shell->workArea(*output) : base::Rect(0, 0, 1920, 1080);
    m_window->setPosition(base::Point(area.x() + (area.width() - kWidth) / 2, area.y() + area.height() / 5));
    applyGlass();
}

void Spotlight::applyGlass()
{
    const bool dark = ui::Theme::current().darkMode;
    const base::Size size = m_window->size();
    const render::GlassParams glass = dark ? popupGlass(0.12, 0.12, 0.14, 0.78) : popupGlass(0.94, 0.94, 0.96, 0.72);
    m_window->setBackgroundBlur(base::Rect(0, 0, size.width(), size.height()), int(kRadius), glass);
}

void Spotlight::indexFiles()
{
    m_files.clear();
    const std::string home = homeDirectory();
    std::error_code ec;
    int budget = 20000;
    for (auto it = fs::recursive_directory_iterator(home, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator() && budget-- > 0; it.increment(ec)) {
        if (ec)
            break;
        const std::string name = it->path().filename().string();
        if (!name.empty() && name[0] == '.') {
            if (it->is_directory(ec))
                it.disable_recursion_pending();
            continue;
        }
        if (it.depth() >= 4)
            it.disable_recursion_pending();
        m_files.push_back(it->path().string());
    }
}

void Spotlight::setQuery(const std::string &query)
{
    m_query = query;
    m_selection = 0;
    search();
}

void Spotlight::setFilter(Filter filter)
{
    m_filter = filter;
    m_selection = 0;
    search();
}

void Spotlight::cycleFilter(int step)
{
    const int n = int(filterNames().size());
    setFilter(Filter(((int(m_filter) + step) % n + n) % n));
}

void Spotlight::moveSelection(int step)
{
    if (m_results.empty())
        return;
    const int n = std::min<int>(kMaxRows, int(m_results.size()));
    m_selection = ((m_selection + step) % n + n) % n;
    m_view->requestPaint();
}

void Spotlight::search()
{
    m_results.clear();
    const bool all = m_filter == Filter::All;
    if (all || m_filter == Filter::Apps) {
        for (const DesktopEntryPtr &entry : m_shell->applications().applications()) {
            if (!entry || entry->noDisplay || entry->hidden)
                continue;
            int score = match(m_query, entry->name);
            for (const std::string &k : entry->keywords)
                score = std::max(score, match(m_query, k) / 2);
            score = std::max(score, match(m_query, entry->genericName) / 2);
            if (score > 0 && (!m_query.empty() || m_filter == Filter::Apps))
                m_results.push_back({Kind::App, entry->name,
                                     entry->genericName.empty() ? entry->comment : entry->genericName, entry->icon,
                                     entry->id, score + 50});
        }
    }
    if ((all && !m_query.empty()) || m_filter == Filter::Files) {
        for (const std::string &path : m_files) {
            const std::string name = fs::path(path).filename().string();
            const int score = match(m_query, name);
            if (score > 0 && (!m_query.empty() || m_filter == Filter::Files))
                m_results.push_back({Kind::File, name, path.substr(0, path.size() - name.size()),
                                     fs::is_directory(path) ? "folder" : "text-x-generic", path, score});
        }
    }
    if ((all && !m_query.empty()) || m_filter == Filter::Actions) {
        for (const ActionDef &a : actions()) {
            const int score = match(m_query, a.title);
            if (score > 0)
                m_results.push_back({Kind::Action, a.title, a.subtitle, a.icon, a.id, score + 20});
        }
    }
    if ((all && !m_query.empty()) || m_filter == Filter::Clipboard) {
        const auto items = m_sources.clipboard ? m_sources.clipboard() : std::vector<std::string> {};
        for (size_t i = 0; i < items.size(); ++i) {
            const int score = match(m_query, items[i]);
            if (score > 0) {
                std::string title = items[i];
                std::replace(title.begin(), title.end(), '\n', ' ');
                m_results.push_back({Kind::Clipboard, title, "Copied text", "edit-paste", std::to_string(i),
                                     score - 10 - int(i)});
            }
        }
    }
    std::stable_sort(m_results.begin(), m_results.end(),
                     [](const Result &a, const Result &b) { return a.score > b.score; });
    if (m_results.size() > size_t(kMaxRows - 1))
        m_results.resize(kMaxRows - 1);
    if ((all || m_filter == Filter::Ask) && !m_query.empty())
        m_results.push_back({Kind::Ask, "Ask “" + m_query + "”", "Hand off to the Ask browser and agent", "",
                             m_query, 0});
    m_view->updateIcons();
    if (isShown()) {
        place();
    } else {
        resize();
    }
    m_view->requestPaint();
}

void Spotlight::activate(int index)
{
    if (index < 0)
        index = m_selection;
    if (index < 0 || index >= int(m_results.size()))
        return;
    const Result result = m_results[index];
    hide();
    switch (result.kind) {
    case Kind::App:
        if (DesktopEntryPtr entry = m_shell->applications().byId(result.target))
            m_shell->launcher().launch(*entry);
        break;
    case Kind::File:
        if (m_sources.run)
            m_sources.run({"xdg-open", result.target});
        break;
    case Kind::Action:
        for (const ActionDef &a : actions())
            if (result.target == a.id && m_sources.run)
                m_sources.run(a.command);
        break;
    case Kind::Clipboard:
        if (m_sources.copyClipboard)
            m_sources.copyClipboard(std::stoi(result.target));
        break;
    case Kind::Ask:
        if (m_sources.run)
            m_sources.run({"nexiloop-ask", result.target});
        break;
    }
}

} // namespace cutefish::shell
