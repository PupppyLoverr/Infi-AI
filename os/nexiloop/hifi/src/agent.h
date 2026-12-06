// Hi-Fi: the agent side panel's backend. The panel's question, with the page's title,
// address and text, goes to an agent program on its standard input; what it prints is the answer.
// The program is ~/.config/nexiloop/hifi.conf "agent = COMMAND ARGS…", else the first found of
// `claude -p`, `codex exec -`, `opencode run`, `llm` (the agent CLIs the Terminal's agents use).
#pragma once
#include <string>
#include <vector>

namespace hifi {

struct AgentCommand
{
    std::string program;
    std::vector<std::string> arguments;
    bool empty() const { return program.empty(); }
    std::string display() const;
};

// Shell-like words: spaces separate, '…' and "…" group, \ escapes.
std::vector<std::string> splitCommand(const std::string& text);
// From hifi.conf, or found on PATH; empty when there is none.
AgentCommand configuredAgent();
// What the agent gets: instructions, the page (text cut to maxChars) and the question.
std::string agentPrompt(const std::string& question, const std::string& title, const std::string& url,
                        const std::string& pageText, size_t maxChars = 12000);

// A task the agent carries out in a page: it gets the task, the steps taken so far and the page's
// snapshot (page_script.h), and answers with one action or with its final words.
std::string agentTaskPrompt(const std::string& task, const std::string& snapshotJson,
                            const std::vector<std::string>& steps, size_t maxChars = 12000);
struct AgentStep
{
    std::string action;  // click | type | submit | navigate | scroll; empty when `answer` is the end
    std::string ref, text, url;
    double dy = 0;
    std::string answer;
};
AgentStep parseAgentStep(const std::string& output);

} // namespace hifi
