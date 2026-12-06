// Hi-Fi: the AI, all of it behind Settings › AI "ai". Answers come from nL Intelligence
// (org.nexiloop.Intelligence on the session bus: Ask, then Delta and Finished signals), and when
// it is not running, from the agent program (agent.h: claude, codex, opencode, llm). One answer
// is generated at a time through nL Intelligence; others wait their turn.
//
//  ask         a question, with the page it was asked on (and the user's memories, the project's
//              instructions and the conversation so far); the answer streams into the library.
//  expedition  a question researched: the search is read, its first pages opened and read, and
//              the answer cites them.
//  tidy        the space's loose tabs named and grouped by topic.
//  automations prompts on a schedule (ai.h), optionally reading a page first.
//  dictation   nL Intelligence listens; what was said goes to the command bar.
#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ai.h"
#include "base/dbus.h"

class WebArea;
namespace cutefish::base {
class Process;
}

namespace hifi {

class Browser;

class AiRunner
{
public:
    AiRunner();
    ~AiRunner();

    struct State
    {
        bool busy = false;
        std::string streaming;  // the answer so far
        std::string error;
        std::string kind;       // "ask", "expedition"
        int sourceCount = 0;
        std::map<std::string, std::string> titles;  // source url -> title
    };
    // Returns the conversation's id ("" when the AI is off).
    std::string ask(const std::string& question, Browser* from, int64_t pageTab, const std::string& conversation = {},
                    const std::string& project = {});
    std::string expedition(const std::string& question, const std::string& project = {});
    void cancel(const std::string& conversation);
    const State* state(const std::string& conversation) const;

    void tidy(Browser* browser, const std::string& space);
    // Runs an automation now; `done` gets the outcome.
    void runAutomation(const std::string& id, std::function<void(bool ok, const std::string& result)> done = {});
    void dictate(Browser* browser);

    bool intelligenceRunning();
    std::vector<Memory> memories();
    bool remember(const std::string& text);
    bool editMemory(int64_t id, const std::string& text);
    bool forget(int64_t id);

    // One generation, from nL Intelligence or the agent program.
    void generate(const std::string& prompt, std::function<void(const std::string& delta)> onDelta,
                  std::function<void(bool ok, const std::string& text)> done);

private:
    struct Job
    {
        uint64_t key = 0;
        std::string prompt;
        std::function<void(const std::string&)> onDelta;
        std::function<void(bool, const std::string&)> done;
        uint32_t task = 0;                      // nL Intelligence's id, while it runs there
        std::unique_ptr<cutefish::base::Process> process;  // the agent program, otherwise
        bool cancelled = false;
    };
    void connect();
    void startNext();
    void runWithAgent(Job& job);
    void finishJob(uint64_t key, bool ok, const std::string& text);
    void answerConversation(const std::string& conversation, const std::string& prompt, const std::vector<std::string>& sources);
    std::string newConversation(const std::string& question, const std::string& project, const std::string& kind);
    void readPages(std::vector<std::string> urls, std::vector<PageContext> got,
                   std::function<void(std::vector<PageContext>)> done);

    std::unique_ptr<cutefish::base::dbus::Proxy> m_proxy;
    std::vector<cutefish::base::dbus::Match> m_signals;
    std::deque<std::unique_ptr<Job>> m_jobs;  // the front one runs on nL Intelligence
    std::vector<std::unique_ptr<Job>> m_agentJobs;
    std::map<std::string, State> m_states;
    std::map<std::string, uint64_t> m_jobOf;  // conversation -> job
    uint64_t m_nextJob = 1;
    int64_t m_checked = 0;
    bool m_running = false;
    std::vector<std::unique_ptr<WebArea>> m_readers;  // pages opened for expeditions and automations
    Browser* m_dictating = nullptr;
};

} // namespace hifi
