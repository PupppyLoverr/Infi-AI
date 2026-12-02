// Copyright 2026 nexiloop
// BSD-3-Clause

#include "shell/nexiloop/spotlight.h"

#include "shell/clipboard/clipboard_history.h"
#include "shell/common/applications.h"
#include "shell/shell_data.h"
#include "shell/shell_window.h"

#include "base/desktop_entry.h"
#include "base/paths.h"
#include "ui/button.h"
#include "ui/label.h"
#include "ui/theme.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace cutefish::shell {

namespace {

const char *filterName(Spotlight::Filter filter)
{
    switch (filter) {
    case Spotlight::Filter::All: return "All";
    case Spotlight::Filter::Apps: return "Apps";
    case Spotlight::Filter::Files: return "Files";
    case Spotlight::Filter::Actions: return "Actions";
    case Spotlight::Filter::Clipboard: return "Clipboard";
    case Spotlight::Filter::Ask: return "Ask";
    }
    return "All";
}

bool containsFold(const std::string &hay, const std::string &needle)
{
    if (needle.empty())
        return true;
    auto lower = [](unsigned char c) { return char(std::tolower(c)); };
    std::string h(hay.size(), '\0');
    std::string n(needle.size(), '\0');
    std::transform(hay.begin(), hay.end(), h.begin(), lower);
    std::transform(needle.begin(), needle.end(), n.begin(), lower);
    return h.find(n) != std::string::npos;
}

} // namespace

class Spotlight::Field : public ui::View
{
public:
    explicit Field(Spotlight *spotlight)
        : m_spotlight(spotlight)
    {
        setName("spotlight-field");
        m_label = addChild<ui::Label>("Search or Ask");
        m_label->setFontSize(16);
        m_label->setColor(ui::Color {30, 30, 36, 255});
    }

    void sync()
    {
        m_label->setText(m_spotlight->query().empty() ? "Search or Ask" : m_spotlight->query());
    }

    bool acceptsFocus() const override { return true; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        m_label->setGeometry({8, 6, std::max(0.0, geometry().width - 16), std::max(0.0, geometry().height - 12)});
    }

    void pointerPress(const ui::PointerEvent &) override
    {
        setFocus(ui::FocusReason::Mouse);
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        if (event.key == XKB_KEY_BackSpace) {
            std::string text = m_spotlight->m_query;
            if (!text.empty()) {
                while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xc0) == 0x80)
                    text.pop_back();
                if (!text.empty())
                    text.pop_back();
            }
            m_spotlight->m_query = std::move(text);
            m_spotlight->refresh();
            return true;
        }
        if (event.key == XKB_KEY_Return || event.key == XKB_KEY_KP_Enter) {
            if (m_spotlight->filter() == Spotlight::Filter::Ask && !m_spotlight->query().empty()) {
                const std::string url = "https://duckduckgo.com/?q=" + m_spotlight->query();
                const pid_t pid = fork();
                if (pid == 0) {
                    if (fork() == 0) {
                        execlp("cutefish-webkit", "cutefish-webkit", url.c_str(), nullptr);
                        execlp("xdg-open", "xdg-open", url.c_str(), nullptr);
                        _exit(127);
                    }
                    _exit(0);
                }
                if (pid > 0)
                    waitpid(pid, nullptr, 0);
            }
            return true;
        }
        if (event.key == XKB_KEY_Tab) {
            const int next = (int(m_spotlight->m_filter) + 1) % 6;
            m_spotlight->setFilter(Spotlight::Filter(next));
            return true;
        }
        if (event.text.size() == 1 && event.text[0] >= '1' && event.text[0] <= '6') {
            m_spotlight->setFilter(Spotlight::Filter(event.text[0] - '1'));
            return true;
        }
        if (!event.text.empty() && event.text[0] >= ' ') {
            m_spotlight->m_query += event.text;
            m_spotlight->refresh();
            return true;
        }
        return false;
    }

private:
    Spotlight *m_spotlight;
    ui::Label *m_label;
};

Spotlight::Spotlight(Shell *shell, ClipboardHistory *clipboard)
    : m_shell(shell)
    , m_clipboard(clipboard)
{
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Picker);
    m_window->setFocusPolicy(wm::FocusPolicy::Normal);
    auto root = std::make_unique<ui::View>();
    root->setName("spotlight");
    m_filterLabel = root->addChild<ui::Label>("All");
    m_filterLabel->setFontSize(12);
    m_filterLabel->setColor(ui::Color {60, 60, 70, 255});
    m_field = root->addChild<Field>(this);
    m_results = root->addChild<ui::Label>("");
    m_results->setFontSize(13);
    m_results->setColor(ui::Color {20, 20, 24, 255});
    const Filter filters[] = {Filter::All, Filter::Apps, Filter::Files, Filter::Actions, Filter::Clipboard, Filter::Ask};
    double x = 16;
    for (Filter filter : filters) {
        auto *button = root->addChild<ui::Button>(filterName(filter));
        button->setGeometry({x, 96, 64, 26});
        button->onClicked = [this, filter] { setFilter(filter); };
        x += 68;
    }
    m_filterLabel->setGeometry({16, 14, 400, 18});
    m_field->setGeometry({16, 36, 400, 44});
    m_results->setGeometry({16, 132, 400, 200});
    m_window->setContentView(std::move(root));
    m_window->setSize({432, 340});
    render::GlassParams glass = popupGlass(0.97, 0.97, 0.98, 0.7);
    glass.rim = glassFixed(ui::Theme::current().rimWidth);
    m_window->setBackgroundBlur(base::Rect(0, 0, 432, 340), 18, glass);
    m_outputs = shell->outputsChanged.connect([this] {
        if (isShown())
            place();
    });
}

Spotlight::~Spotlight()
{
    m_outputs.reset();
    m_window.reset();
}

void Spotlight::toggle()
{
    if (isShown())
        hide();
    else
        show();
}

void Spotlight::show()
{
    refresh();
    place();
    m_window->show();
    if (m_field)
        m_field->setFocus(ui::FocusReason::Other);
}

void Spotlight::hide()
{
    m_window->hide();
}

bool Spotlight::isShown() const
{
    return m_window && m_window->isShown();
}

void Spotlight::setFilter(Filter filter)
{
    m_filter = filter;
    refresh();
}

void Spotlight::refresh()
{
    if (m_filterLabel)
        m_filterLabel->setText(filterName(m_filter));
    if (m_field)
        m_field->sync();
    if (m_results)
        m_results->setText(results());
}

void Spotlight::place()
{
    const Shell::Output *output = m_shell->output({});
    if (!output) {
        m_window->setPosition({80, 48});
        return;
    }
    const int x = output->bounds.x() + std::max(0, (output->bounds.width() - 432) / 2);
    m_window->setPosition({x, output->bounds.y() + 48});
}

std::string Spotlight::results() const
{
    std::string text;
    auto add = [&text](const std::string &line) {
        if (!text.empty())
            text.push_back('\n');
        text += line;
    };
    const bool all = m_filter == Filter::All;
    if (all || m_filter == Filter::Apps) {
        int found = 0;
        for (const DesktopEntryPtr &entry : m_shell->applications().applications()) {
            if (!entry)
                continue;
            if (!containsFold(entry->name, m_query) && !containsFold(entry->id, m_query))
                continue;
            add(entry->name);
            if (++found == 6)
                break;
        }
        if (found == 0 && m_filter == Filter::Apps)
            add("No matching apps");
    }
    if (all || m_filter == Filter::Files) {
        const std::string home = base::paths::home();
                int found = 0;
        int walked = 0;
        if (!home.empty()) {
            std::error_code error;
            const std::filesystem::path root = home;
            for (auto it = std::filesystem::recursive_directory_iterator(
                         root, std::filesystem::directory_options::skip_permission_denied, error);
                 !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
                if (++walked > 400)
                    break;
                if (it.depth() > 2) {
                    it.disable_recursion_pending();
                    continue;
                }
                if (!it->is_regular_file(error))
                    continue;
                const std::string name = it->path().filename().string();
                if (!containsFold(name, m_query))
                    continue;
                add(it->path().string());
                if (++found == 5)
                    break;
            }
        }
        if (found == 0 && m_filter == Filter::Files)
            add(m_query.empty() ? "Type to search files" : "No matching files");
    }
    if (all || m_filter == Filter::Actions) {
        const char *actions[] = {"Lock screen", "Take screenshot", "Open Settings", "Show launchpad", "Sleep"};
        for (const char *action : actions) {
            if (containsFold(action, m_query))
                add(action);
        }
    }
    if (all || m_filter == Filter::Clipboard) {
        if (!m_clipboard || m_clipboard->model().count() == 0) {
            if (m_filter == Filter::Clipboard)
                add("Clipboard is empty");
        } else {
            const int n = std::min(m_clipboard->model().count(), 5);
            for (int row = 0; row < n; ++row) {
                const std::string title = m_clipboard->model().title(row);
                if (containsFold(title, m_query))
                    add(title);
            }
        }
    }
    if (all || m_filter == Filter::Ask) {
        if (m_query.empty())
            add("Ask hands off to the browser");
        else
            add("Ask: " + m_query);
    }
    if (text.empty())
        return "No results";
    return text;
}

} // namespace cutefish::shell
