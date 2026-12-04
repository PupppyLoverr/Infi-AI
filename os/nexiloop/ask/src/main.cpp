// nexiloop Ask: the browser on WPE WebKit (cutefish-webkit). One field at the top takes an
// address or a question (questions go to the Ask search); tabs; a history; and an agent side
// panel that answers questions about the page through an agent program (see agent.h).

#include <WebKit/WKMainRunLoop.h>
#include <WebKit/WKRunLoop.h>

#include <sys/epoll.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#include "agent.h"
#include "ask_query.h"
#include "base/event_loop.h"
#include "base/process.h"
#include "history.h"
#include "library.h"
#include "single_instance.h"
#include "ui/application.h"
#include "ui/event.h"
#include "ui/header_button.h"
#include "ui/label.h"
#include "ui/list_view.h"
#include "ui/navigation_buttons.h"
#include "ui/painter.h"
#include "ui/text_area.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"
#include "ui/window_tab_bar.h"
#include "web_area.h"

using namespace cutefish;

namespace {
constexpr double kHeader = 44;
constexpr double kTabBar = 36;
constexpr double kPanel = 340;

int64_t epochNow()
{
    return int64_t(::time(nullptr));
}

// Back, forward, the field, reload, and the buttons for a new tab, the history and the agent.
class HeaderRow : public ui::View
{
public:
    HeaderRow()
        : nav(addChild<ui::NavigationButtons>())
        , field(addChild<ui::TextField>())
        , reload(addChild<ui::HeaderButton>())
        , newTab(addChild<ui::HeaderButton>("add"))
        , history(addChild<ui::HeaderButton>())
        , bookmarks(addChild<ui::HeaderButton>())
        , downloads(addChild<ui::HeaderButton>())
        , agent(addChild<ui::HeaderButton>())
    {
        bookmarks->setGlyph("bookmark");
        downloads->setGlyph("download");
        field->setPlaceholder("Search, ask, or enter an address");
        reload->setGlyph("refresh");
        history->setGlyph("list");
        agent->setGlyph("sidebar");
    }

    void layout() override
    {
        const ui::RectF r = localRect();
        const double b = 32;
        const double y = (r.height - b) / 2;
        const ui::SizeF navSize = nav->sizeHint();
        nav->setGeometry({0, (r.height - navSize.height) / 2, navSize.width, navSize.height});
        double right = r.width;
        for (ui::HeaderButton* button : {agent, history, downloads, bookmarks, newTab, reload}) {
            right -= b + 2;
            button->setGeometry({right, y, b, b});
        }
        const double left = navSize.width + 8;
        field->setGeometry({left, y, std::max(0.0, right - 8 - left), b});
    }

    ui::NavigationButtons* nav;
    ui::TextField* field;
    ui::HeaderButton* reload;
    ui::HeaderButton* newTab;
    ui::HeaderButton* history;
    ui::HeaderButton* bookmarks;
    ui::HeaderButton* downloads;
    ui::HeaderButton* agent;
};

// One row of the history list: the page's title over its address.
class HistoryRow : public ui::View
{
public:
    HistoryRow()
        : title(addChild<ui::Label>())
        , url(addChild<ui::Label>())
    {
        title->setElide(ui::Label::Elide::Right);
        url->setElide(ui::Label::Elide::Middle);
        url->setFontSize(11);
        url->setColor(ui::Theme::current().disabledText);
    }
    bool acceptsPointer() const override { return true; }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left && onOpen)
            onOpen(address);
    }
    void layout() override
    {
        const ui::RectF r = localRect();
        title->setGeometry({12, 4, r.width - 24, 20});
        url->setGeometry({12, 24, r.width - 24, 16});
    }
    void paint(ui::Painter& painter) override
    {
        painter.fillRect({12, localRect().height - 1, localRect().width - 24, 1},
                         ui::Color {128, 128, 128, 40});
    }
    ui::Label* title;
    ui::Label* url;
    std::string address;
    std::function<void(const std::string&)> onOpen;
};

// The side panel: the agent's conversation about the page, or the history.
class SidePanel : public ui::View
{
public:
    enum class Mode { Agent, History, Bookmarks, Downloads };

    SidePanel()
        : heading(addChild<ui::Label>())
        , transcript(addChild<ui::TextArea>())
        , input(addChild<ui::TextField>())
        , list(addChild<ui::ListView>())
        , clear(addChild<ui::HeaderButton>())
        , mark(addChild<ui::HeaderButton>("add"))
    {
        heading->setWeight(700);
        transcript->setReadOnly(true);
        transcript->setWrapMode(ui::TextArea::WrapMode::WordWrap);
        transcript->setFrameVisible(false);
        input->setPlaceholder("Ask about this page");
        clear->setGlyph("clear");
        list->setRowHeight(46);
        list->createItem = [this] {
            auto row = std::make_unique<HistoryRow>();
            row->onOpen = [this](const std::string& url) {
                if (onOpen)
                    onOpen(url);
            };
            return row;
        };
        list->bindItem = [this](ui::View* item, size_t row) {
            auto* r = static_cast<HistoryRow*>(item);
            if (row >= visits.size())
                return;
            r->title->setText(visits[row].title.empty() ? visits[row].url : visits[row].title);
            r->url->setText(visits[row].url);
            r->address = visits[row].url;
        };
        setMode(Mode::Agent);
    }

    void setMode(Mode m)
    {
        mode = m;
        const bool agent = m == Mode::Agent;
        heading->setText(m == Mode::Agent ? "Agent" : m == Mode::History ? "History"
                                                 : m == Mode::Bookmarks ? "Bookmarks" : "Downloads");
        transcript->setVisible(agent);
        input->setVisible(agent);
        list->setVisible(!agent);
        clear->setVisible(m == Mode::History || m == Mode::Downloads);
        // Bookmarks: the button adds the page shown (or removes it when it is there).
        mark->setVisible(m == Mode::Bookmarks);
        requestLayout();
        requestPaint();
    }

    void setVisits(std::vector<ask::Visit> v)
    {
        visits = std::move(v);
        list->setRowCount(visits.size());
        list->reload();
    }

    void append(const std::string& text)
    {
        conversation += text;
        transcript->setText(conversation);
    }

    void layout() override
    {
        const ui::RectF r = localRect();
        heading->setGeometry({14, 10, r.width - 60, 24});
        clear->setGeometry({r.width - 44, 6, 32, 32});
        mark->setGeometry({r.width - 44, 6, 32, 32});
        transcript->setGeometry({8, 40, r.width - 16, std::max(0.0, r.height - 40 - 52)});
        input->setGeometry({10, r.height - 44, r.width - 20, 32});
        list->setGeometry({0, 40, r.width, std::max(0.0, r.height - 40)});
    }

    void paint(ui::Painter& painter) override
    {
        const ui::RectF r = localRect();
        painter.fillRect(r, ui::Theme::current().secondBackground);
        painter.fillRect({0, 0, 1, r.height}, ui::Color {128, 128, 128, 60});
    }

    Mode mode = Mode::Agent;
    ui::Label* heading;
    ui::TextArea* transcript;
    ui::TextField* input;
    ui::ListView* list;
    ui::HeaderButton* clear;
    ui::HeaderButton* mark;
    std::vector<ask::Visit> visits;
    std::string conversation;
    std::function<void(const std::string&)> onOpen;
};

class Root : public ui::View
{
public:
    explicit Root(ui::Window& window)
        : m_window(window)
        , header(addChild<ui::WindowHeader>(kHeader))
        , tabs(addChild<ui::WindowTabBar>())
        , panel(addChild<SidePanel>())
    {
        row = header->setContent<HeaderRow>();
        tabs->setTabWidthRange(140, 240);
        panel->setVisible(false);

        row->field->onAccepted = [this] {
            open(ask::urlForInput(row->field->text(), ask::configuredSearch()));
        };
        row->nav->back()->onClicked = [this] { current()->back(); };
        row->nav->forward()->onClicked = [this] { current()->forward(); };
        row->reload->onClicked = [this] { current()->reload(); };
        row->newTab->onClicked = [this] {
            addTab();
            row->field->setText({});
            row->field->setFocus();
        };
        row->history->onClicked = [this] { togglePanel(SidePanel::Mode::History); };
        row->bookmarks->onClicked = [this] { togglePanel(SidePanel::Mode::Bookmarks); };
        row->downloads->onClicked = [this] { togglePanel(SidePanel::Mode::Downloads); };
        panel->mark->onClicked = [this] {
            const std::string url = current()->url();
            m_bookmarks.toggle(url, current()->title(), epochNow());
            panel->mark->setChecked(m_bookmarks.contains(url));
            panel->setVisits(m_bookmarks.list());
        };
        row->agent->onClicked = [this] { togglePanel(SidePanel::Mode::Agent); };
        tabs->onCurrentChanged = [this](int index) { select(index); };
        tabs->onCloseRequested = [this](int index) { closeTab(index); };
        panel->onOpen = [this](const std::string& url) {
            if (panel->mode == SidePanel::Mode::Downloads) {
                // A downloaded file opens in its default app.
                auto opener = std::make_shared<base::Process>();
                opener->onFinished = [opener](int, bool) { base::EventLoop::current()->post([opener] {}); };
                opener->start("xdg-open", {url});
                return;
            }
            open(url);
        };
        panel->clear->onClicked = [this] {
            if (panel->mode == SidePanel::Mode::Downloads)
                m_downloads.clear(); // the list only; the files stay in Downloads
            else
                m_history.clear();
            panel->setVisits({});
        };
        panel->input->onAccepted = [this] { askAgent(panel->input->text()); };
        addTab();
        // Tabs in the background draw no frames, so their titles are read on a timer.
        m_titleTimer = base::EventLoop::current()->startTimer(std::chrono::seconds(1), true, [this] {
            for (size_t i = 0; i < m_pages.size(); ++i)
                if (int(i) != m_current)
                    pageChanged(m_pages[i]);
        });
    }

    ~Root() override
    {
        if (m_titleTimer >= 0)
            base::EventLoop::current()->stopTimer(m_titleTimer);
    }

    WebArea* current() const { return m_pages[size_t(m_current)]; }

    void open(const std::string& url)
    {
        row->field->setText(url);
        current()->opened = true;
        current()->load(url);
        current()->setFocus();
    }

    // Another `nexiloop-ask` handed its links over: each opens in a new tab, or in the
    // current tab while that is still empty.
    void takeHandoff(const ask::Handoff& handoff)
    {
        bool first = true;
        for (const std::string& url : handoff.addresses) {
            if (!(first && !current()->opened && current()->lastUrl.empty()))
                addTab();
            first = false;
            open(url);
        }
        if (handoff.addresses.empty() && handoff.newWindowOnly) {
            addTab();
            row->field->setText({});
            row->field->setFocus();
        }
        if (!handoff.question.empty())
            pendingQuestion = handoff.question;
    }

    void addTab()
    {
        WebArea* web = addChild<WebArea>();
        m_pages.push_back(web);
        const int index = int(m_pages.size()) - 1;
        tabs->insertTab(index, "New Tab");
        web->onFrame = [this, web] { pageChanged(web); };
        web->onDownloadFinished = [this](const std::string&) {
            m_downloads = ask::Downloads();
            if (panel->isVisible() && panel->mode == SidePanel::Mode::Downloads)
                panel->setVisits(m_downloads.recent());
            else if (!(panel->isVisible()))
                togglePanel(SidePanel::Mode::Downloads);
        };
        select(index);
    }

    void closeTab(int index)
    {
        if (m_pages.size() <= 1) {
            ui::Application::instance()->quit();
            return;
        }
        WebArea* web = m_pages[size_t(index)];
        m_pages.erase(m_pages.begin() + index);
        tabs->removeTab(index);
        std::shared_ptr<View> gone = takeChild(web);
        base::EventLoop::current()->post([gone] {});
        select(std::min(index, int(m_pages.size()) - 1));
    }

    void select(int index)
    {
        m_current = index;
        for (size_t i = 0; i < m_pages.size(); ++i) {
            m_pages[i]->setVisible(int(i) == index);
            m_pages[i]->setShown(int(i) == index);
        }
        tabs->setCurrentIndex(index);
        const std::string url = current()->url();
        row->field->setText(url == "about:blank" ? std::string() : url);
        updateTitle();
        requestLayout();
    }

    void pageChanged(WebArea* web)
    {
        const auto it = std::find(m_pages.begin(), m_pages.end(), web);
        if (it == m_pages.end())
            return;
        const int index = int(it - m_pages.begin());
        const std::string title = web->title();
        const std::string url = web->url();
        if (web->lastTitle == title && web->lastUrl == url && index != m_current)
            return;
        web->lastTitle = title;
        web->lastUrl = url;
        tabs->setTabTitle(index, title.empty() ? (url.empty() || url == "about:blank" ? "New Tab" : url) : title);
        m_history.record(url, title, epochNow());
        if (index == m_current && !pendingQuestion.empty() && !title.empty() && url != "about:blank") {
            const std::string question = pendingQuestion;
            pendingQuestion.clear();
            // Not from inside the frame callback: the panel changes the layout.
            base::EventLoop::current()->post([this, question] {
                if (!(panel->isVisible() && panel->mode == SidePanel::Mode::Agent))
                    togglePanel(SidePanel::Mode::Agent);
                askAgent(question);
            });
        }
        if (index == m_current) {
            if (!row->field->hasFocus() && !url.empty() && url != "about:blank")
                row->field->setText(url);
            updateTitle();
            if (panel->isVisible() && panel->mode == SidePanel::Mode::History)
                panel->setVisits(m_history.recent());
        }
    }

    void updateTitle()
    {
        const std::string title = current()->title();
        m_window.setTitle(title.empty() ? "Ask" : title + " — Ask");
    }

    void togglePanel(SidePanel::Mode mode)
    {
        const bool show = !(panel->isVisible() && panel->mode == mode);
        panel->setVisible(show);
        panel->setMode(mode);
        row->history->setChecked(show && mode == SidePanel::Mode::History);
        row->agent->setChecked(show && mode == SidePanel::Mode::Agent);
        row->bookmarks->setChecked(show && mode == SidePanel::Mode::Bookmarks);
        row->downloads->setChecked(show && mode == SidePanel::Mode::Downloads);
        if (show && mode == SidePanel::Mode::History)
            panel->setVisits(m_history.recent());
        if (show && mode == SidePanel::Mode::Bookmarks) {
            panel->mark->setChecked(m_bookmarks.contains(current()->url()));
            panel->setVisits(m_bookmarks.list());
        }
        if (show && mode == SidePanel::Mode::Downloads)
            panel->setVisits(m_downloads.recent());
        if (show && mode == SidePanel::Mode::Agent) {
            if (panel->conversation.empty()) {
                const ask::AgentCommand agent = ask::configuredAgent();
                panel->append(agent.empty()
                                      ? "No agent is set up. Install an agent CLI (claude, codex, opencode or llm) "
                                        "or set \"agent = COMMAND\" in ~/.config/nexiloop/ask.conf.\n\n"
                                      : "Ask about the page. Answers come from: " + agent.display() + "\n\n");
            }
            panel->input->setFocus();
        }
        requestLayout();
    }

    void askAgent(const std::string& question)
    {
        if (question.empty() || m_agentRun)
            return;
        panel->input->setText({});
        panel->append("You: " + question + "\n");
        const ask::AgentCommand agent = ask::configuredAgent();
        if (agent.empty()) {
            panel->append("Agent: no agent program is set up (see above).\n\n");
            return;
        }
        panel->append("…reading the page\n");
        WebArea* web = current();
        const std::string title = web->title(), url = web->url();
        web->pageText([this, agent, question, title, url](std::string text) {
            m_agentRun = std::make_unique<base::Process>();
            m_agentRun->setStandardInput(ask::agentPrompt(question, title, url, text));
            m_agentRun->onFinished = [this](int code, bool crashed) {
                std::string answer = m_agentRun->standardOutput();
                while (!answer.empty() && (answer.back() == '\n' || answer.back() == ' '))
                    answer.pop_back();
                if (code != 0 || crashed)
                    answer += (answer.empty() ? "" : "\n") + std::string("[the agent exited with ") +
                              std::to_string(code) + "] " + m_agentRun->standardError();
                panel->append("Agent: " + answer + "\n\n");
                base::EventLoop::current()->post([this] { m_agentRun.reset(); });
            };
            if (!m_agentRun->start(agent.program, agent.arguments)) {
                panel->append("Agent: could not start " + agent.program + "\n\n");
                m_agentRun.reset();
            }
        });
    }

    void layout() override
    {
        const ui::RectF r = localRect();
        header->setGeometry({0, 0, r.width, kHeader});
        tabs->setGeometry({0, kHeader, r.width, kTabBar});
        const double top = kHeader + kTabBar;
        const double panelWidth = panel->isVisible() ? std::min(kPanel, r.width / 2) : 0;
        for (WebArea* web : m_pages)
            web->setGeometry({0, top, std::max(0.0, r.width - panelWidth), std::max(0.0, r.height - top)});
        panel->setGeometry({r.width - panelWidth, top, panelWidth, std::max(0.0, r.height - top)});
    }

    ui::Window& m_window;
    ui::WindowHeader* header;
    HeaderRow* row = nullptr;
    ui::WindowTabBar* tabs;
    SidePanel* panel;
    std::vector<WebArea*> m_pages;
    int m_current = 0;
    ask::History m_history;
    ask::Bookmarks m_bookmarks;
    ask::Downloads m_downloads;
    std::unique_ptr<base::Process> m_agentRun;
    int m_titleTimer = -1;
    std::string pendingQuestion;  // --ask: put to the agent once the page has loaded
};

// WebKit's main run loop, driven from the toolkit's: its descriptor wakes us, and each
// iteration says when it next wants to run.
void driveWebKit(base::EventLoop& loop)
{
    static int timer = -1;
    static std::function<void()> iterate;
    iterate = [&loop] {
        const double next = WKMainRunLoopIterate();
        if (timer >= 0)
            loop.stopTimer(timer);
        timer = -1;
        if (next >= 0 && std::isfinite(next))
            timer = loop.startTimer(std::chrono::nanoseconds(int64_t(std::max(next, 0.001) * 1e9)), false,
                                    [] { iterate(); });
    };
    loop.watch(WKMainRunLoopGetDescriptor(), EPOLLIN, [](uint32_t) { iterate(); });
    loop.post([] { iterate(); });
}
} // namespace

// WebKit allocates its page buffers with GBM; virtual and display-only DRM drivers cannot,
// so there the web process draws into shared memory instead.
static void chooseRenderer()
{
    if (getenv("WEBKIT_WEB_RENDER_DEVICE_FILE"))
        return;
    char target[256] = {};
    const ssize_t n = readlink("/sys/class/drm/renderD128/device/driver", target, sizeof target - 1);
    const std::string driver = n > 0 ? std::string(target, size_t(n)) : std::string();
    const std::string name = driver.substr(driver.find_last_of('/') + 1);
    if (n <= 0 || name == "virtio_gpu" || name == "virtio-pci" || name == "bochs-drm" || name == "cirrus" ||
        name == "simpledrm" || name == "vkms" || name == "qxl") {
        setenv("WEBKIT_WEB_RENDER_DEVICE_FILE", "/dev/null", 1);
        setenv("ASK_SOFTWARE", "1", 0);
    }
}

int main(int argc, char** argv)
{
    chooseRenderer();
    std::vector<std::string> start;
    std::string question;
    bool newInstance = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--ask" && i + 1 < argc)
            question = argv[++i];
        else if (arg == "--help") {
            std::printf("usage: nexiloop-ask [--ask QUESTION] [ADDRESS-OR-SEARCH...]\n"
                        "  --ask QUESTION  ask the agent about the first page once it has loaded\n"
                        "  --new-instance  open a window of its own instead of a tab in the running Ask\n");
            return 0;
        } else if (arg == "--new-instance")
            newInstance = true;
        else
            start.push_back(arg);
    }
    // One Ask per session: a link opened elsewhere goes to the running Ask as a new tab.
    if (!newInstance && !getenv("ASK_NEW_INSTANCE")) {
        ask::Handoff handoff;
        if (const char* token = getenv("XDG_ACTIVATION_TOKEN"))
            handoff.token = token;
        for (const std::string& s : start)
            handoff.addresses.push_back(ask::urlForInput(s, ask::configuredSearch()));
        handoff.question = question;
        handoff.newWindowOnly = start.empty();
        if (ask::sendToRunning(handoff))
            return 0;
    }
    ui::Application app(argc, argv);
    app.setApplicationId("nexiloop-ask");
    WKRunLoopInitializeMain();
    driveWebKit(*base::EventLoop::current());

    ui::Window window;
    window.setTitle("Ask");
    window.resize({1180, 740});
    window.setMinimumSize({560, 360});
    auto root = std::make_unique<Root>(window);
    Root* view = root.get();
    window.setContentView(std::move(root));
    window.show();
    // Each argument opens in a tab of its own.
    for (size_t i = 0; i < start.size(); ++i) {
        if (i > 0)
            view->addTab();
        view->open(ask::urlForInput(start[i], ask::configuredSearch()));
    }
    if (start.empty())
        view->row->field->setFocus();
    if (!question.empty()) {
        view->select(0);
        view->pendingQuestion = question;
    }
    if (const char* panel = getenv("ASK_PANEL")) {
        if (std::string(panel) == "history")
            view->togglePanel(SidePanel::Mode::History);
        else if (std::string(panel) == "agent")
            view->togglePanel(SidePanel::Mode::Agent);
        else if (std::string(panel) == "bookmarks")
            view->togglePanel(SidePanel::Mode::Bookmarks);
        else if (std::string(panel) == "downloads")
            view->togglePanel(SidePanel::Mode::Downloads);
    }
    int handoffFd = -1;
    if (!newInstance && !getenv("ASK_NEW_INSTANCE"))
        handoffFd = ask::listenForHandoffs();
    if (handoffFd >= 0) {
        base::EventLoop::current()->watch(handoffFd, EPOLLIN, [&window, view, handoffFd](uint32_t) {
            ask::Handoff handoff;
            while (ask::acceptHandoff(handoffFd, &handoff)) {
                view->takeHandoff(handoff);
                window.activate(handoff.token);
                handoff = {};
            }
        });
    }
    const int status = app.run();
    if (handoffFd >= 0) {
        ::close(handoffFd);
        ::unlink(ask::socketPath().c_str());
    }
    return status;
}
