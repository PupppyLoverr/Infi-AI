// nexiloop Ask: the agent side panel's backend. The panel's question, with the page's title,
// address and text, goes to an agent program on its standard input; what it prints is the answer.
// The program is ~/.config/nexiloop/ask.conf "agent = COMMAND ARGS…", else the first found of
// `claude -p`, `codex exec -`, `opencode run`, `llm` (the agent CLIs the Terminal's agents use).
#pragma once
#include <string>
#include <vector>

namespace ask {

struct AgentCommand
{
    std::string program;
    std::vector<std::string> arguments;
    bool empty() const { return program.empty(); }
    std::string display() const;
};

// Shell-like words: spaces separate, '…' and "…" group, \ escapes.
std::vector<std::string> splitCommand(const std::string& text);
// From ask.conf, or found on PATH; empty when there is none.
AgentCommand configuredAgent();
// What the agent gets: instructions, the page (text cut to maxChars) and the question.
std::string agentPrompt(const std::string& question, const std::string& title, const std::string& url,
                        const std::string& pageText, size_t maxChars = 12000);

} // namespace ask
