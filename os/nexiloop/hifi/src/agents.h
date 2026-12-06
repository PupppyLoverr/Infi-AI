// Hi-Fi: agent spaces. An agent (a coding agent, a script, nL Intelligence) gets a space of its
// own in Hi-Fi and drives it with `hi-fi agent …` (or the same requests over D-Bus): it reads the
// page as a snapshot of numbered elements and clicks, fills, waits and captures.
//
// Who may act: an agent may act only in a space the agent owns and the user has not taken over.
// The user's own spaces and private windows refuse every command. While the user has control
// ("user"), commands wait or fail with "user has control" until it is handed back.
//
// What is shown: $XDG_RUNTIME_DIR/hi-fi/agents.json lists the spaces for the notch, and every
// command is recorded in ~/.local/share/hi-fi/agents/<space>/audit.jsonl.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "base/json.h"

namespace hifi {

struct AgentSpace
{
    std::string id;
    std::string name;
    std::string owner = "agent";   // "agent" or "user"
    std::string state = "idle";    // running, paused, user, done, failed, idle
    std::string task;
    std::string url;
    std::string title;
    std::string lastAction;
    int step = 0;
    int steps = 0;
    bool needsYou = false;         // an approval or a question waits for the user
    bool locked = false;           // a private space: never for agents
};

// The file the notch reads: {"spaces":[{id,name,owner,state,task,url,title,lastAction,step,steps,needsYou}]}.
std::string agentsJson(const std::vector<AgentSpace>& spaces);
std::vector<AgentSpace> parseAgentsJson(const std::string& text);
bool writeAgentsFile(const std::vector<AgentSpace>& spaces, const std::string& path = {});
std::string agentsFilePath();

// Commands. Requests are one JSON object per line: {"cmd":"click","space":"agent3","target":"e4"}.
struct CommandInfo
{
    const char* name;
    bool acts;        // changes the page: needs control of the space
    bool needsSpace;  // names a space
    const char* usage;
};
const std::vector<CommandInfo>& commands();
const CommandInfo* command(const std::string& name);
// `hi-fi agent ARGS…` as a request; nullopt with the reason in *error.
std::optional<cutefish::base::json::Value> parseAgentArgs(const std::vector<std::string>& args, std::string* error);
std::string agentUsage();

// Whether `cmd` may run in `space` now: empty when it may, else the reason.
std::string agentGate(const AgentSpace* space, const std::string& cmd);

// The audit log.
struct AuditEntry
{
    int64_t time = 0;  // ms
    std::string space, cmd, detail, outcome;
};
void appendAudit(const AuditEntry& entry, const std::string& dir = {});
std::vector<AuditEntry> readAudit(const std::string& space, size_t limit = 200, const std::string& dir = {});

// The socket the commands go to, and a client that sends one request and reads its answer.
std::string agentSocketPath();
// One request, one answer (a JSON object); {"ok":false,"error":…} when Hi-Fi is not running.
std::string sendAgentRequest(const std::string& requestJson, int timeoutMs = 120000, const std::string& path = {});

// ---- the snapshot: what an agent sees of a page
// The script that numbers the page's interactive and text elements (data-hifi-ref) and returns
// {"url","title","elements":[{ref,role,name,value,checked,disabled,x,y,w,h}], "text"}.
const std::string& snapshotScript();
// Finds an element by ref or by visible text; returns its box and a description, or an error.
std::string locateScript(const std::string& target);
// Fills a field (input, textarea, contenteditable) as a person typing would, with events.
std::string fillScript(const std::string& ref, const std::string& value);
std::string selectScript(const std::string& ref, const std::string& value);
std::string scrollScript(const std::string& direction);
// The snapshot as text for a person or an agent's prompt: "e4 button "Sign in"".
std::string snapshotText(const cutefish::base::json::Value& snapshot, size_t maxElements = 400);

} // namespace hifi
