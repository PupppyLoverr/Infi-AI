// Hi-Fi, the nexiloop browser, on WPE WebKit (cutefish-webkit). This starts it: one Hi-Fi per
// session (a second start hands its addresses to the first), the windows, WebKit's run loop
// inside the toolkit's, and `hi-fi agent …`, the command agents drive their spaces with.
//
//   hi-fi [ADDRESS-OR-SEARCH…]     open each in a tab
//   hi-fi --private                a private window
//   hi-fi --new-window             a new window in the running Hi-Fi
//   hi-fi --ask QUESTION           ask, with the answer in a tab
//   hi-fi --background             start without a window (D-Bus activation, agents)
//   hi-fi --budget [--live] [--report SECONDS] ADDRESS…
//                                  a measured run for the memory budget (no session, no services)
//   hi-fi agent COMMAND …          drive an agent space (hi-fi agent --help)

#include <WebKit/WKMainRunLoop.h>
#include <WebKit/WKRunLoop.h>

#include <malloc.h>
#include <sys/epoll.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "agents.h"
#include "app.h"
#include "ask_query.h"
#include "base/event_loop.h"
#include "base/json.h"
#include "browser.h"
#include "memory_policy.h"
#include "settings.h"
#include "single_instance.h"
#include "ui/application.h"
#include "ui/window.h"
#include "web_area.h"

using namespace cutefish;
using base::json::Value;

namespace {

// An address that is not one: a handed-off request for a private window.
constexpr const char* kPrivateWindow = "hifi://private-window";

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

// WebKit allocates its page buffers with GBM; virtual and display-only DRM drivers cannot,
// so there the web process draws into shared memory instead.
void chooseRenderer(bool headless)
{
    if (getenv("WEBKIT_WEB_RENDER_DEVICE_FILE"))
        return;
    // The toolkit draws Hi-Fi's own windows with the CPU where the machine has no GPU that draws
    // in hardware (no render node, or a virtual display without 3D): llvmpipe would cost over 70 MB
    // in Hi-Fi's process alone. The pages follow the same choice.
    if (headless || ui::Application::softwareRendering()) {
        setenv("WEBKIT_WEB_RENDER_DEVICE_FILE", "/dev/null", 1);
        // Pages are then drawn and composited with the CPU (web_area.cpp): no GL in the web
        // processes, so none of them loads a software GL driver (llvmpipe) of its own.
        setenv("HIFI_SOFTWARE", "1", 0);
    }
}

void usage()
{
    std::printf("usage: hi-fi [OPTION…] [ADDRESS-OR-SEARCH…]\n"
                "  --private            open a private window (no history, no agents, nothing kept)\n"
                "  --new-window         open a new window in the running Hi-Fi\n"
                "  --ask QUESTION       ask the AI (or search, when the AI is off)\n"
                "  --background         start without a window, for D-Bus activation and agents\n"
                "  --new-instance       a Hi-Fi of its own instead of a tab in the running one\n"
                "  --budget             a measured run: no session, no services, nothing saved\n"
                "    --live             with --budget: load every address (otherwise only the first)\n"
                "    --report SECONDS   with --budget: print the memory used after SECONDS, then quit\n"
                "    --headless         with --budget: no compositor needed\n"
                "  agent COMMAND …      drive an agent space; hi-fi agent --help lists the commands\n"
                "\nPages: hifi://newtab settings history bookmarks downloads archive agents automations\n"
                "       memory projects undo import boosts shortcuts\n");
}

// `hi-fi agent …`: one request to the running Hi-Fi (started in the background when it is not).
int agentClient(const std::vector<std::string>& args, const char* self)
{
    if (args.empty() || args[0] == "--help" || args[0] == "-h" || args[0] == "help") {
        std::printf("%s", hifi::agentUsage().c_str());
        return 0;
    }
    std::string error;
    const auto request = hifi::parseAgentArgs(args, &error);
    if (!request) {
        std::fprintf(stderr, "hi-fi agent: %s\n\n%s", error.c_str(), hifi::agentUsage().c_str());
        return 2;
    }
    const std::string json = request->serialize(true);
    std::string reply = hifi::sendAgentRequest(json);
    auto parsed = Value::parse(reply);
    if (parsed && !(*parsed)["ok"].toBool() && (*parsed)["error"].toString() == "Hi-Fi is not running") {
        // Start Hi-Fi without a window, then ask again while it comes up.
        const pid_t pid = fork();
        if (pid == 0) {
            setsid();
            if (fork() != 0)
                _exit(0);
            execl(self, self, "--background", static_cast<char*>(nullptr));
            execlp("hi-fi", "hi-fi", "--background", static_cast<char*>(nullptr));
            _exit(127);
        }
        if (pid > 0) {
            int status = 0;
            waitpid(pid, &status, 0);
        }
        for (int i = 0; i < 60; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            reply = hifi::sendAgentRequest(json);
            parsed = Value::parse(reply);
            if (!parsed || (*parsed)["error"].toString() != "Hi-Fi is not running")
                break;
        }
    }
    std::printf("%s\n", reply.c_str());
    return parsed && (*parsed)["ok"].toBool() ? 0 : 1;
}

void takeHandoff(const hifi::Handoff& h)
{
    hifi::App& app = hifi::App::get();
    hifi::Browser* w = nullptr;
    std::vector<std::string> addresses;
    for (const std::string& a : h.addresses) {
        if (a == kPrivateWindow)
            w = app.newWindow(true);
        else
            addresses.push_back(a);
    }
    if (!w) {
        if (h.newWindowOnly && addresses.empty() && h.question.empty())
            w = app.newWindow(false);
        else if (!(w = app.mainWindow()))
            w = app.newWindow(false);
    }
    for (const std::string& a : addresses)
        w->openTab(a);
    if (!h.question.empty())
        w->ask(h.question, false);
    if (h.newWindowOnly && addresses.empty() && h.question.empty() && !w->current())
        w->openTab({});
    w->window().activate(h.token);
}

std::string budgetReport()
{
    const pid_t self = getpid();
    uint64_t pss = 0, rss = 0;
    // Each process with its own PSS, and where the larger ones keep it (by mapping), so a run
    // that misses its budget says what to cut.
    Value detail = Value(Value::Array {});
    for (pid_t p : hifi::processTree(self)) {
        const uint64_t kb = hifi::processPssKb(p);
        pss += kb;
        rss += hifi::processRssKb(p);
        Value one = Value::object();
        one.insert("pid", int64_t(p));
        one.insert("name", hifi::processName(p));
        one.insert("pss_kb", int64_t(kb));
        one.insert("threads", int64_t(hifi::processThreads(p)));
        if (kb >= 8 * 1024) {
            Value maps = Value(Value::Array {});
            for (const auto& [name, mapKb] : hifi::pssByMapping(p, 10)) {
                Value m = Value::object();
                m.insert("name", name);
                m.insert("pss_kb", int64_t(mapKb));
                maps.append(m);
            }
            one.insert("maps", maps);
        }
        detail.append(one);
    }
    int tabs = 0;
    for (const hifi::Tab& t : hifi::App::get().session.tabs())
        if (!t.archived)
            ++tabs;
    Value v = Value::object();
    v.insert("pss_kb", int64_t(pss));
    v.insert("rss_kb", int64_t(rss));
    v.insert("processes", int64_t(hifi::processTree(self).size()));
    v.insert("live_tabs", hifi::App::get().liveTabs());
    v.insert("tabs", tabs);
    v.insert("page_processes", WebArea::sharedPageProcesses() ? "shared" : "site");
    v.insert("detail", detail);
    return v.serialize(true);
}

} // namespace

int main(int argc, char** argv)
{
    // Pictures of pages are megabytes each and come and go with tabs and window sizes. With a
    // fixed threshold glibc maps every block from 256 KiB up on its own and gives it back when it
    // is freed; its default raises the threshold after the first such free, after which these
    // blocks stay in the heap.
    mallopt(M_MMAP_THRESHOLD, 256 * 1024);
    std::vector<std::string> args(argv + 1, argv + argc);
    if (!args.empty() && args[0] == "agent")
        return agentClient(std::vector<std::string>(args.begin() + 1, args.end()), argv[0]);

    std::vector<std::string> start;
    std::string question;
    bool isPrivate = false, newWindow = false, background = false, newInstance = false;
    bool budget = false, live = false, headless = false;
    int reportAfter = 0;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--help" || a == "-h") {
            usage();
            return 0;
        } else if (a == "--version") {
            std::printf("Hi-Fi 2.0\n");
            return 0;
        } else if (a == "--ask" && i + 1 < args.size()) {
            question = args[++i];
        } else if (a == "--private" || a == "--incognito") {
            isPrivate = true;
        } else if (a == "--new-window") {
            newWindow = true;
        } else if (a == "--background") {
            background = true;
        } else if (a == "--new-instance") {
            newInstance = true;
        } else if (a == "--budget") {
            budget = true;
        } else if (a == "--live") {
            live = true;
        } else if (a == "--headless") {
            headless = true;
        } else if (a == "--report" && i + 1 < args.size()) {
            reportAfter = std::max(1, std::atoi(args[++i].c_str()));
        } else if (a.rfind("--", 0) == 0) {
            std::fprintf(stderr, "hi-fi: unknown option %s\n", a.c_str());
            usage();
            return 2;
        } else {
            start.push_back(a);
        }
    }
    if (const char* page = getenv("HIFI_PAGE"); page && *page)
        start.push_back(std::string("hifi://") + page);
    if (getenv("HIFI_NEW_INSTANCE") || getenv("ASK_NEW_INSTANCE") || budget)
        newInstance = true;
    const std::string search = hifi::Settings::shared().value("search", hifi::configuredSearch());
    std::vector<std::string> urls;
    for (const std::string& s : start)
        urls.push_back(hifi::urlForInput(s, search));

    // One Hi-Fi per session: what was asked goes to the running one.
    if (!newInstance) {
        hifi::Handoff handoff;
        if (const char* token = getenv("XDG_ACTIVATION_TOKEN"))
            handoff.token = token;
        handoff.addresses = urls;
        if (isPrivate)
            handoff.addresses.insert(handoff.addresses.begin(), kPrivateWindow);
        handoff.question = question;
        handoff.newWindowOnly = urls.empty() && !isPrivate && question.empty() && (newWindow || !background);
        if (background && urls.empty() && !isPrivate && question.empty()) {
            // Already running: D-Bus activation found it, nothing to bring up.
            if (hifi::sendToRunning(hifi::Handoff {}))
                return 0;
        } else if (hifi::sendToRunning(handoff)) {
            return 0;
        }
    }

    headless = budget && (headless || !getenv("WAYLAND_DISPLAY"));
    chooseRenderer(headless);
    ui::Application app(argc, argv, headless ? ui::Application::Platform::Headless : ui::Application::Platform::Wayland);
    app.setApplicationId("hi-fi");
    WKRunLoopInitializeMain();
    driveWebKit(*base::EventLoop::current());

    hifi::App& hifiApp = hifi::App::get();
    hifiApp.budgetMode = budget;
    hifiApp.start(!budget, !budget);

    hifi::Browser* window = nullptr;
    if (isPrivate) {
        window = hifiApp.newWindow(true);
        for (const std::string& u : urls)
            window->openTab(u);
    } else if (budget) {
        // The measured run: the first address shown, the others asleep unless --live.
        window = hifiApp.newWindow(false);
        for (size_t i = 0; i < urls.size(); ++i) {
            if (i == 0)
                window->openTab(urls[i]);
            else if (live)
                window->openTab(urls[i], true);
            else
                hifiApp.session.addTab(window->currentSpace(), urls[i], hifiApp.now());
        }
        window->refresh();
    } else if (!background || !urls.empty() || !question.empty()) {
        window = hifiApp.newWindow(false);
        for (const std::string& u : urls)
            window->openTab(u);
        if (urls.empty() && !window->current())
            window->openTab({});
    }
    if (window && !question.empty())
        window->ask(question, false);

    if (budget && reportAfter > 0)
        base::EventLoop::current()->startTimer(std::chrono::seconds(reportAfter), false, [] {
            std::printf("%s\n", budgetReport().c_str());
            std::fflush(stdout);
            hifi::App::get().quit();
        });

    int handoffFd = -1;
    if (!newInstance)
        handoffFd = hifi::listenForHandoffs();
    if (handoffFd >= 0)
        base::EventLoop::current()->watch(handoffFd, EPOLLIN, [handoffFd](uint32_t) {
            hifi::Handoff handoff;
            while (hifi::acceptHandoff(handoffFd, &handoff)) {
                // An empty handoff is a check that Hi-Fi runs.
                if (!handoff.addresses.empty() || !handoff.question.empty() || handoff.newWindowOnly)
                    takeHandoff(handoff);
                handoff = {};
            }
        });

    const int status = app.run();
    if (handoffFd >= 0) {
        ::close(handoffFd);
        ::unlink(hifi::socketPath().c_str());
    }
    return status;
}
