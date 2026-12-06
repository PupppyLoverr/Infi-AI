// Hi-Fi: the AI side, behind one switch (settings "ai"). With it off, nothing here runs and no
// AI control is shown.
//
// Answers come from nL Intelligence (on this computer first, then the agent CLIs it knows), or
// from the agent program in settings. Hi-Fi adds what it knows: the page, the open tabs, the
// project's instructions and the memory the user keeps (shown and editable on hifi://memory).
// Automations (hifi://automations) run a prompt on a schedule, optionally on a page, in an agent
// space of their own. MCP servers and skills are listed on hifi://settings and offered to the
// agent CLIs that take them.
#pragma once
#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "base/json.h"

namespace hifi {

// ---- automations
struct Schedule
{
    enum Kind { Never, Every, Daily, Weekdays, Weekly } kind = Never;
    int minutes = 0;     // Every: the interval
    int hour = 9, minute = 0;
    int weekday = 1;     // Weekly: 0 Sunday … 6 Saturday
};
// "every 30 minutes", "every 2 hours", "hourly", "daily 09:00", "every day at 7am",
// "weekdays 8:30", "weekly mon 9:00", "mondays at 18:15"; nullopt when not understood.
std::optional<Schedule> parseSchedule(const std::string& text);
std::string describeSchedule(const Schedule& s);
// The first run strictly after `after` (local time).
time_t nextRun(const Schedule& s, time_t after);

struct Automation
{
    std::string id;
    std::string name;
    std::string prompt;
    std::string url;        // opened first, read into the prompt; may be empty
    std::string schedule;   // as typed, see parseSchedule
    bool enabled = true;
    bool notify = true;     // a notification when it finishes
    int64_t lastRun = 0;    // seconds
    std::string lastResult;
    std::string lastStatus; // "ok", "failed", ""
};

class Automations
{
public:
    explicit Automations(std::string path = {});
    const std::vector<Automation>& list() const { return m_items; }
    std::string add(Automation a);   // returns the id; "" when the schedule is not understood
    bool update(const Automation& a);
    bool remove(const std::string& id);
    Automation* find(const std::string& id);
    // Those whose next run (after their last run, or after `since`) is at or before `now`.
    std::vector<std::string> due(time_t now, time_t since) const;
    void recordRun(const std::string& id, time_t when, const std::string& status, const std::string& result);
    void save() const;
private:
    std::string m_path;
    std::vector<Automation> m_items;
};

// ---- projects and conversations
struct Message
{
    std::string role;   // "user", "assistant", "system"
    std::string text;
    int64_t time = 0;
    std::vector<std::string> sources;  // addresses the answer used
};
struct Conversation
{
    std::string id;
    std::string project;   // "" for none
    std::string title;
    std::vector<Message> messages;
    int64_t updated = 0;
};
struct Project
{
    std::string id;
    std::string name;
    std::string instructions;
    int64_t created = 0;
};

class Library
{
public:
    explicit Library(std::string path = {});
    std::vector<Project> projects;
    std::vector<Conversation> conversations;
    std::string addProject(const std::string& name, const std::string& instructions);
    bool removeProject(const std::string& id);  // its conversations stay, without a project
    std::string startConversation(const std::string& project, const std::string& title);
    Conversation* conversation(const std::string& id);
    const Project* project(const std::string& id) const;
    void append(const std::string& conversation, Message m);
    bool removeConversation(const std::string& id);
    void save() const;
private:
    std::string m_path;
    int m_next = 1;
};

// ---- memory kept here when nL Intelligence is not installed
struct Memory
{
    int64_t id = 0;
    std::string text;
    int64_t created = 0;
};
class LocalMemory
{
public:
    explicit LocalMemory(std::string path = {});
    const std::vector<Memory>& list() const { return m_items; }
    int64_t add(const std::string& text, int64_t now);
    bool edit(int64_t id, const std::string& text);
    bool remove(int64_t id);
private:
    void save() const;
    std::string m_path;
    std::vector<Memory> m_items;
};
std::vector<Memory> parseMemories(const std::string& json);  // nL Intelligence's Memories()

// ---- MCP servers and skills
struct McpServer
{
    std::string name;
    std::string command;
    std::vector<std::string> args;
    std::vector<std::pair<std::string, std::string>> env;
    std::string url;      // a remote server, instead of a command
    bool enabled = true;
};
std::vector<McpServer> loadMcpServers(const std::string& path = {});
bool saveMcpServers(const std::vector<McpServer>& servers, const std::string& path = {});
std::string mcpConfigPath();
// The servers as the agent CLIs read them: {"mcpServers":{name:{command,args,env}|{url}}}.
std::string mcpClientConfig(const std::vector<McpServer>& servers);

struct Skill
{
    std::string name;
    std::string description;
    std::string path;   // the SKILL.md
    bool builtIn = false;
};
// SKILL.md files under ~/.local/share/hi-fi/skills/*/ and /usr/share/hi-fi/skills/*/.
std::vector<Skill> findSkills(const std::vector<std::string>& dirs = {});
// "---\nname: x\ndescription: y\n---" at the top of a SKILL.md.
Skill parseSkill(const std::string& text, const std::string& path);

// ---- prompts
struct PageContext
{
    std::string title, url, text;
};
std::string answerPrompt(const std::string& question, const std::vector<PageContext>& pages,
                         const std::vector<std::string>& memories, const std::string& projectInstructions,
                         const std::vector<Message>& history, size_t maxChars = 24000);
// Tidy by topic: the tabs' titles and addresses, numbered; the answer is lines "Name: 1, 4, 5".
std::string tidyPrompt(const std::vector<std::pair<std::string, std::string>>& tabs);
std::vector<std::pair<std::string, std::vector<int>>> parseTidyAnswer(const std::string& answer, size_t tabCount);
// Expeditions: a question researched across several pages, the answer citing them as [1], [2].
std::string expeditionPrompt(const std::string& question, const std::vector<PageContext>& sources, size_t maxChars = 40000);
// The addresses a search result page links to, in order, without the search engine's own.
std::vector<std::string> resultLinks(const cutefish::base::json::Value& links, const std::string& searchHost, size_t max = 6);
// Lines "remember: …" an answer asks to keep.
std::vector<std::string> memoryRequests(const std::string& answer);

// ---- answers as pages
// Markdown (headings, lists, bold, italics, code, links, tables, quotes) as safe HTML.
std::string markdownToHtml(const std::string& markdown);
std::string htmlEscape(const std::string& text);

} // namespace hifi
