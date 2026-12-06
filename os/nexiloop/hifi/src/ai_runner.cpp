#include "ai_runner.h"

#include <algorithm>
#include <chrono>
#include <ctime>

#include "agent.h"
#include "app.h"
#include "ask_query.h"
#include "base/event_loop.h"
#include "base/json.h"
#include "base/process.h"
#include "browser.h"
#include "settings.h"
#include "web_area.h"

namespace hifi {

namespace base = cutefish::base;
namespace dbus = cutefish::base::dbus;
using base::json::Value;

namespace {
constexpr const char* kService = "org.nexiloop.Intelligence";
constexpr const char* kPath = "/Intelligence";

std::string clip(const std::string& s, size_t n)
{
    if (s.size() <= n)
        return s;
    size_t cut = n;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80)
        --cut;
    return s.substr(0, cut) + "…";
}

std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// The answer without its "Remember:" lines (they go to memory instead).
std::string withoutMemoryLines(const std::string& text)
{
    std::string out, line;
    size_t i = 0;
    while (i <= text.size()) {
        const size_t j = text.find('\n', i);
        line = text.substr(i, j == std::string::npos ? std::string::npos : j - i);
        std::string low = trimmed(line);
        for (char& c : low)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        if (low.rfind("remember:", 0) != 0)
            out += line + "\n";
        if (j == std::string::npos)
            break;
        i = j + 1;
    }
    return trimmed(out);
}

bool alive(Browser* b)
{
    const auto& w = App::get().windows;
    return b && std::find(w.begin(), w.end(), b) != w.end();
}

// Calls `then` once `web` has finished loading (or after `timeoutMs`).
void whenLoaded(WebArea* web, int timeoutMs, std::function<void()> then)
{
    struct Wait
    {
        int timer = -1;
        int elapsed = 0;
        std::function<void()> then;
    };
    auto w = std::make_shared<Wait>();
    w->then = std::move(then);
    base::EventLoop* loop = base::EventLoop::current();
    w->timer = loop->startTimer(std::chrono::milliseconds(300), true, [w, web, timeoutMs, loop] {
        w->elapsed += 300;
        const std::string url = web->url();
        const bool done = web->progress() >= 1.0 && !url.empty() && url != "about:blank";
        if (!done && w->elapsed < timeoutMs)
            return;
        loop->stopTimer(w->timer);
        // A moment for scripts that fill the page after load.
        loop->startTimer(std::chrono::milliseconds(done ? 600 : 0), false, [w] { w->then(); });
    });
}
} // namespace

AiRunner::AiRunner() = default;

AiRunner::~AiRunner()
{
    for (auto& job : m_agentJobs)
        if (job->process)
            job->process->terminate();
}

void AiRunner::connect()
{
    if (m_proxy)
        return;
    dbus::Connection* bus = App::get().bus();
    if (!bus)
        return;
    m_proxy = std::make_unique<dbus::Proxy>(bus, kService, kPath, kService);
    m_proxy->setTimeout(std::chrono::milliseconds(1500));
    m_signals.push_back(m_proxy->onSignal("Delta", [this](const dbus::Message& m) {
        uint32_t task = 0;
        std::string text;
        if (!m.read(task, text) || m_jobs.empty())
            return;
        Job& job = *m_jobs.front();
        if (job.task == task && !job.cancelled && job.onDelta)
            job.onDelta(text);
    }));
    m_signals.push_back(m_proxy->onSignal("Finished", [this](const dbus::Message& m) {
        uint32_t task = 0;
        std::string status, text;
        if (!m.read(task, status, text) || m_jobs.empty())
            return;
        Job& job = *m_jobs.front();
        if (job.task != task)
            return;
        if (job.cancelled)
            finishJob(job.key, false, "Stopped");
        else if (status == "done")
            finishJob(job.key, true, text);
        else
            finishJob(job.key, false, text.empty() ? "nL Intelligence could not answer (" + status + ")" : text);
    }));
    m_signals.push_back(m_proxy->onSignal("Transcript", [this](const dbus::Message& m) {
        std::string text;
        m.read(text);
        Browser* b = m_dictating;
        m_dictating = nullptr;
        if (!alive(b))
            return;
        if (trimmed(text).empty())
            b->showToast("Nothing was heard");
        else
            b->openCommandBar(false, trimmed(text));
    }));
}

bool AiRunner::intelligenceRunning()
{
    const int64_t now = App::get().now();
    if (m_checked && now - m_checked < 5000)
        return m_running;
    m_checked = now;
    connect();
    m_running = false;
    if (!m_proxy)
        return false;
    dbus::Proxy quick(m_proxy->connection(), kService, kPath, kService);
    quick.setTimeout(std::chrono::milliseconds(400));
    const dbus::Reply r = quick.call("Status");
    if (r.isError())
        return false;
    const auto status = Value::parse(r.value<std::string>().value_or("{}"));
    m_running = status && (*status)["enabled"].toBool(true);
    return m_running;
}

// ---- generations --------------------------------------------------------------------------------

void AiRunner::generate(const std::string& prompt, std::function<void(const std::string&)> onDelta,
                        std::function<void(bool, const std::string&)> done)
{
    auto job = std::make_unique<Job>();
    job->key = m_nextJob++;
    job->prompt = prompt;
    job->onDelta = std::move(onDelta);
    job->done = std::move(done);
    if (intelligenceRunning()) {
        m_jobs.push_back(std::move(job));
        if (m_jobs.size() == 1)
            startNext();
        return;
    }
    Job& j = *job;
    m_agentJobs.push_back(std::move(job));
    runWithAgent(j);
}

void AiRunner::startNext()
{
    while (!m_jobs.empty()) {
        Job& job = *m_jobs.front();
        if (job.task)
            return;
        if (m_proxy && intelligenceRunning()) {
            const dbus::Reply r = m_proxy->call("Ask", job.prompt);
            if (!r.isError()) {
                job.task = r.value<uint32_t>().value_or(0);
                if (job.task)
                    return;
            }
        }
        // nL Intelligence refused (off, or gone): the agent program instead.
        m_running = false;
        std::unique_ptr<Job> moved = std::move(m_jobs.front());
        m_jobs.pop_front();
        Job& j = *moved;
        m_agentJobs.push_back(std::move(moved));
        runWithAgent(j);
    }
}

void AiRunner::runWithAgent(Job& job)
{
    AgentCommand cmd;
    const std::string configured = Settings::shared().value("agent");
    if (!trimmed(configured).empty()) {
        const auto words = splitCommand(configured);
        if (!words.empty()) {
            cmd.program = words.front();
            cmd.arguments.assign(words.begin() + 1, words.end());
        }
    }
    if (cmd.empty())
        cmd = configuredAgent();
    const uint64_t key = job.key;
    if (cmd.empty()) {
        base::EventLoop::current()->post([this, key] {
            finishJob(key, false,
                      "No AI is available. Start nL Intelligence (Settings › nL Intelligence) or install an agent "
                      "program (claude, codex, opencode or llm), or set one in Settings › AI.");
        });
        return;
    }
    job.process = std::make_unique<base::Process>();
    job.process->setStandardInput(job.prompt);
    job.process->onStandardOutput = [this, key](std::string_view data) {
        for (auto& j : m_agentJobs)
            if (j->key == key && j->onDelta && !j->cancelled)
                j->onDelta(std::string(data));
    };
    job.process->onFinished = [this, key](int code, bool crashed) {
        std::string out, err;
        for (auto& j : m_agentJobs)
            if (j->key == key && j->process) {
                out = j->process->standardOutput();
                err = j->process->standardError();
                if (j->cancelled) {
                    code = -1;
                    err = "Stopped";
                }
            }
        // Finishing destroys the process whose callback this is: later, on the loop.
        base::EventLoop::current()->post([this, key, code, crashed, out, err] {
            if (code == 0 && !crashed)
                finishJob(key, true, trimmed(out));
            else
                finishJob(key, false, trimmed(err).empty() ? "The agent program failed" : clip(trimmed(err), 400));
        });
    };
    if (!job.process->start(cmd.program, cmd.arguments)) {
        const std::string name = cmd.program;
        base::EventLoop::current()->post([this, key, name] { finishJob(key, false, "Could not start " + name); });
    }
}

void AiRunner::finishJob(uint64_t key, bool ok, const std::string& text)
{
    std::function<void(bool, const std::string&)> done;
    bool front = false;
    for (size_t i = 0; i < m_jobs.size(); ++i)
        if (m_jobs[i]->key == key) {
            done = std::move(m_jobs[i]->done);
            front = i == 0;
            m_jobs.erase(m_jobs.begin() + long(i));
            break;
        }
    for (size_t i = 0; i < m_agentJobs.size(); ++i)
        if (m_agentJobs[i]->key == key) {
            done = std::move(m_agentJobs[i]->done);
            m_agentJobs.erase(m_agentJobs.begin() + long(i));
            break;
        }
    for (auto it = m_jobOf.begin(); it != m_jobOf.end();)
        it = it->second == key ? m_jobOf.erase(it) : std::next(it);
    if (done)
        done(ok, text);
    if (front)
        startNext();
}

// ---- conversations ---------------------------------------------------------------------------------

std::string AiRunner::newConversation(const std::string& question, const std::string& project, const std::string& kind)
{
    Library& lib = App::get().library;
    const std::string id = lib.startConversation(project, clip(trimmed(question), 80));
    State& s = m_states[id];
    s = {};
    s.kind = kind;
    return id;
}

const AiRunner::State* AiRunner::state(const std::string& conversation) const
{
    const auto it = m_states.find(conversation);
    return it == m_states.end() ? nullptr : &it->second;
}

void AiRunner::answerConversation(const std::string& conversation, const std::string& prompt,
                                  const std::vector<std::string>& sources)
{
    State& s = m_states[conversation];
    s.busy = true;
    s.streaming.clear();
    s.error.clear();
    generate(
            prompt,
            [this, conversation](const std::string& delta) { m_states[conversation].streaming += delta; },
            [this, conversation, sources](bool ok, const std::string& text) {
                State& st = m_states[conversation];
                st.busy = false;
                App& app = App::get();
                if (!ok) {
                    st.error = text;
                    return;
                }
                const std::string answer = text.empty() ? st.streaming : text;
                if (Settings::shared().flag("memory"))
                    for (const std::string& m : memoryRequests(answer))
                        remember(m);
                Message m;
                m.role = "assistant";
                m.text = withoutMemoryLines(answer);
                m.time = app.now() / 1000;
                m.sources = sources;
                app.library.append(conversation, m);
                app.library.save();
                st.streaming.clear();
            });
    // The job runs for this conversation (for Stop).
    m_jobOf[conversation] = m_nextJob - 1;
}

std::string AiRunner::ask(const std::string& question, Browser* from, int64_t pageTab, const std::string& conversation,
                          const std::string& project)
{
    App& app = App::get();
    if (!app.aiOn() || trimmed(question).empty())
        return {};
    std::string id = conversation;
    if (id.empty() || !app.library.conversation(id))
        id = newConversation(question, project, "ask");
    Conversation* c = app.library.conversation(id);
    std::vector<Message> history = c ? c->messages : std::vector<Message> {};
    Message user;
    user.role = "user";
    user.text = trimmed(question);
    user.time = app.now() / 1000;
    app.library.append(id, user);
    app.library.save();
    State& s = m_states[id];
    s.busy = true;
    s.error.clear();
    s.streaming.clear();
    if (s.kind.empty())
        s.kind = "ask";

    std::string instructions;
    if (c && !c->project.empty())
        if (const Project* p = app.library.project(c->project))
            instructions = p->instructions;
    std::vector<std::string> memoryTexts;
    if (Settings::shared().flag("memory"))
        for (const Memory& m : memories())
            memoryTexts.push_back(m.text);

    auto build = [this, id, question, memoryTexts, instructions, history](std::vector<PageContext> pages) {
        std::vector<std::string> sources;
        for (const PageContext& p : pages) {
            sources.push_back(p.url);
            m_states[id].titles[p.url] = p.title;
        }
        answerConversation(id, answerPrompt(question, pages, memoryTexts, instructions, history), sources);
    };
    WebArea* web = from && pageTab ? from->pageFor(pageTab) : nullptr;
    // Private pages and agent pages are never read.
    if (web && web->isAwake() && web->url().rfind("http", 0) == 0 && !from->isPrivate() && !app.isAgentTab(pageTab)) {
        const std::string title = web->title(), url = web->url();
        web->pageText([build, title, url](std::string text) { build({{title, url, text}}); });
    } else {
        build({});
    }
    return id;
}

std::string AiRunner::expedition(const std::string& question, const std::string& project)
{
    App& app = App::get();
    if (!app.aiOn() || trimmed(question).empty())
        return {};
    const std::string id = newConversation(question, project, "expedition");
    Message user;
    user.role = "user";
    user.text = trimmed(question);
    user.time = app.now() / 1000;
    app.library.append(id, user);
    app.library.save();
    State& s = m_states[id];
    s.busy = true;
    s.streaming = "Searching…";
    std::string search = Settings::shared().value("search", configuredSearch());
    if (const size_t at = search.find("%s"); at != std::string::npos)
        search.replace(at, 2, percentEncode(trimmed(question)));
    std::string searchHost = search.substr(search.find("://") + 3);
    searchHost = searchHost.substr(0, searchHost.find_first_of("/?#"));

    auto reader = std::make_unique<WebArea>(WebArea::Options {"expedition"});
    reader->setGeometry({0, 0, 1280, 900});
    WebArea* r = reader.get();
    m_readers.push_back(std::move(reader));
    r->load(search);
    whenLoaded(r, 15000, [this, r, id, question, searchHost] {
        r->evaluate("[...document.querySelectorAll('a[href]')].map(a=>a.href)", [this, r, id, question, searchHost](bool ok,
                                                                                                                std::string json) {
            std::vector<std::string> urls;
            if (ok)
                if (auto v = Value::parse(json))
                    urls = resultLinks(*v, searchHost, 5);
            base::EventLoop::current()->post([this, r] {
                m_readers.erase(std::remove_if(m_readers.begin(), m_readers.end(), [r](const auto& p) { return p.get() == r; }),
                                m_readers.end());
            });
            if (urls.empty()) {
                State& st = m_states[id];
                st.busy = false;
                st.error = "The search found no pages to read";
                return;
            }
            m_states[id].streaming = "Reading " + std::to_string(urls.size()) + " pages…";
            readPages(urls, {}, [this, id, question](std::vector<PageContext> pages) {
                State& st = m_states[id];
                st.sourceCount = int(pages.size());
                std::vector<std::string> sources;
                for (const PageContext& p : pages) {
                    sources.push_back(p.url);
                    st.titles[p.url] = p.title;
                }
                answerConversation(id, expeditionPrompt(question, pages), sources);
            });
        });
    });
    return id;
}

void AiRunner::readPages(std::vector<std::string> urls, std::vector<PageContext> got,
                         std::function<void(std::vector<PageContext>)> done)
{
    if (urls.empty())
        return done(std::move(got));
    const std::string url = urls.front();
    urls.erase(urls.begin());
    auto reader = std::make_unique<WebArea>(WebArea::Options {"expedition"});
    reader->setGeometry({0, 0, 1280, 900});
    WebArea* r = reader.get();
    m_readers.push_back(std::move(reader));
    r->load(url);
    whenLoaded(r, 12000, [this, r, url, urls, got, done]() mutable {
        r->pageText([this, r, url, urls, got, done](std::string text) mutable {
            if (!trimmed(text).empty())
                got.push_back({r->title(), r->url().empty() ? url : r->url(), clip(text, 9000)});
            base::EventLoop::current()->post([this, r, urls, got, done]() mutable {
                m_readers.erase(std::remove_if(m_readers.begin(), m_readers.end(), [r](const auto& p) { return p.get() == r; }),
                                m_readers.end());
                readPages(std::move(urls), std::move(got), std::move(done));
            });
        });
    });
}

void AiRunner::cancel(const std::string& conversation)
{
    const auto it = m_jobOf.find(conversation);
    State& s = m_states[conversation];
    s.busy = false;
    s.error = "Stopped";
    if (it == m_jobOf.end())
        return;
    const uint64_t key = it->second;
    for (auto& j : m_jobs)
        if (j->key == key) {
            j->cancelled = true;
            if (j->task && m_proxy)
                m_proxy->call("Cancel");
            else
                base::EventLoop::current()->post([this, key] { finishJob(key, false, "Stopped"); });
        }
    for (auto& j : m_agentJobs)
        if (j->key == key) {
            j->cancelled = true;
            if (j->process)
                j->process->terminate();
        }
}

// ---- tidy ---------------------------------------------------------------------------------------------

void AiRunner::tidy(Browser* browser, const std::string& space)
{
    Session& s = browser->session();
    std::vector<int64_t> ids;
    std::vector<std::pair<std::string, std::string>> tabs;
    for (int64_t id : s.tabsIn(space)) {
        const Tab* t = s.tab(id);
        if (!t || t->pinned || !t->group.empty())
            continue;
        ids.push_back(id);
        tabs.push_back({t->title.empty() ? hostOf(t->url) : t->title, t->url});
    }
    if (tabs.size() < 3) {
        browser->runAction("tidy-site");
        return;
    }
    browser->showToast("Tidying " + std::to_string(tabs.size()) + " tabs by topic…");
    generate(tidyPrompt(tabs), nullptr, [browser, space, ids](bool ok, const std::string& text) {
        if (!alive(browser))
            return;
        const auto plan = ok ? parseTidyAnswer(text, ids.size()) : decltype(parseTidyAnswer(text, 0)) {};
        if (plan.empty()) {
            browser->showToast(ok ? "The AI found no groups; tidied by site instead" : "The AI is unavailable; tidied by site");
            browser->runAction("tidy-site");
            return;
        }
        std::vector<std::pair<std::string, std::vector<int64_t>>> groups;
        for (const auto& [name, indexes] : plan) {
            std::vector<int64_t> members;
            for (int i : indexes)
                if (i >= 0 && size_t(i) < ids.size())
                    members.push_back(ids[size_t(i)]);
            if (members.size() >= 2)
                groups.push_back({name, members});
        }
        const int n = browser->session().tidyWith(space, groups);
        if (!browser->isPrivate())
            App::get().saveSession();
        browser->refresh();
        browser->showToast(n ? "Tidied into " + std::to_string(n) + (n == 1 ? " group" : " groups") : "Nothing to tidy");
    });
}

// ---- automations ------------------------------------------------------------------------------------------

void AiRunner::runAutomation(const std::string& id, std::function<void(bool, const std::string&)> done)
{
    App& app = App::get();
    Automation* a = app.automations.find(id);
    if (!a) {
        if (done)
            done(false, "No such automation");
        return;
    }
    if (!app.aiOn()) {
        app.automations.recordRun(id, time(nullptr), "failed", "The AI is off");
        app.automations.save();
        if (done)
            done(false, "The AI is off");
        return;
    }
    std::vector<std::string> memoryTexts;
    if (Settings::shared().flag("memory"))
        for (const Memory& m : memories())
            memoryTexts.push_back(m.text);
    const std::string name = a->name, prompt = a->prompt, url = a->url;
    const bool notify = a->notify;
    auto run = [this, id, name, prompt, memoryTexts, notify, done](std::vector<PageContext> pages) {
        const std::string full = answerPrompt(prompt, pages, memoryTexts, "This runs on a schedule; answer briefly.", {});
        generate(full, nullptr, [id, name, notify, done](bool ok, const std::string& text) {
            App& app = App::get();
            app.automations.recordRun(id, time(nullptr), ok ? "ok" : "failed", withoutMemoryLines(text));
            app.automations.save();
            if (notify)
                app.notify(name, ok ? clip(withoutMemoryLines(text), 240) : "Failed: " + clip(text, 200));
            if (done)
                done(ok, text);
        });
    };
    if (url.empty())
        return run({});
    readPages({url}, {}, run);
}

// ---- dictation and memory -----------------------------------------------------------------------------------

void AiRunner::dictate(Browser* browser)
{
    if (!Settings::shared().flag("dictation")) {
        browser->showToast("Dictation is off (Settings › AI)");
        return;
    }
    if (!intelligenceRunning() || !m_proxy) {
        browser->showToast("Dictation needs nL Intelligence");
        return;
    }
    const dbus::Reply r = m_proxy->call("Listen");
    if (r.isError()) {
        browser->showToast("Could not listen: " + r.error().message);
        return;
    }
    m_dictating = browser;
    browser->showToast("Listening… speak, then pause");
}

std::vector<Memory> AiRunner::memories()
{
    if (intelligenceRunning() && m_proxy) {
        const dbus::Reply r = m_proxy->call("Memories");
        if (!r.isError())
            return parseMemories(r.value<std::string>().value_or("[]"));
    }
    return App::get().memory.list();
}

bool AiRunner::remember(const std::string& text)
{
    if (trimmed(text).empty())
        return false;
    if (intelligenceRunning() && m_proxy) {
        const dbus::Reply r = m_proxy->call("Remember", trimmed(text));
        if (!r.isError())
            return true;
    }
    App::get().memory.add(trimmed(text), App::get().now() / 1000);
    return true;
}

bool AiRunner::editMemory(int64_t id, const std::string& text)
{
    if (intelligenceRunning() && m_proxy) {
        const dbus::Reply r = m_proxy->call("EditMemory", id, text);
        if (!r.isError())
            return r.value<bool>().value_or(false);
    }
    return App::get().memory.edit(id, text);
}

bool AiRunner::forget(int64_t id)
{
    if (intelligenceRunning() && m_proxy) {
        const dbus::Reply r = m_proxy->call("Forget", id);
        if (!r.isError())
            return r.value<bool>().value_or(false);
    }
    return App::get().memory.remove(id);
}

} // namespace hifi
