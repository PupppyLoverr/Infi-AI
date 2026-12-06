#include "ai.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>

#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;
namespace fs = std::filesystem;

namespace {
std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string readFile(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const std::string& path, const std::string& text)
{
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string tmp = path + ".new";
    {
        std::ofstream out(tmp);
        if (!out)
            return false;
        out << text;
    }
    fs::rename(tmp, path, ec);
    return !ec;
}

// "9", "9:30", "9am", "6.15pm", "18:15" -> hour, minute.
bool parseTime(const std::string& t, int* hour, int* minute)
{
    std::smatch m;
    if (!std::regex_match(t, m, std::regex("(\\d{1,2})(?:[:.](\\d{2}))?\\s*(am|pm)?")))
        return false;
    int h = std::stoi(m[1].str());
    const int min = m[2].matched ? std::stoi(m[2].str()) : 0;
    if (m[3].matched) {
        if (h < 1 || h > 12)
            return false;
        h = h % 12 + (m[3].str() == "pm" ? 12 : 0);
    }
    if (h > 23 || min > 59)
        return false;
    *hour = h;
    *minute = min;
    return true;
}

int weekdayOf(const std::string& w)
{
    static const char* names[] = {"sun", "mon", "tue", "wed", "thu", "fri", "sat"};
    for (int i = 0; i < 7; ++i)
        if (w.compare(0, 3, names[i]) == 0)
            return i;
    return -1;
}
} // namespace

// ---- automations -------------------------------------------------------------------------------

std::optional<Schedule> parseSchedule(const std::string& raw)
{
    const std::string t = lower(trimmed(raw));
    Schedule s;
    std::smatch m;
    if (t == "hourly" || t == "every hour") {
        s.kind = Schedule::Every;
        s.minutes = 60;
        return s;
    }
    if (std::regex_match(t, m, std::regex("every\\s+(\\d+)\\s*(m|min|mins|minute|minutes|h|hr|hrs|hour|hours)"))) {
        const int n = std::stoi(m[1].str());
        s.kind = Schedule::Every;
        s.minutes = m[2].str()[0] == 'h' ? n * 60 : n;
        if (s.minutes < 5 || s.minutes > 7 * 24 * 60)
            return std::nullopt;
        return s;
    }
    if (std::regex_match(t, m, std::regex("(?:daily|every day|each day)(?:\\s+at)?\\s+(.+)"))) {
        s.kind = Schedule::Daily;
        if (!parseTime(m[1].str(), &s.hour, &s.minute))
            return std::nullopt;
        return s;
    }
    if (std::regex_match(t, m, std::regex("(?:weekdays|every weekday|on weekdays)(?:\\s+at)?\\s+(.+)"))) {
        s.kind = Schedule::Weekdays;
        if (!parseTime(m[1].str(), &s.hour, &s.minute))
            return std::nullopt;
        return s;
    }
    if (std::regex_match(t, m, std::regex("(?:weekly\\s+|every\\s+)?(sun|mon|tue|wed|thu|fri|sat)[a-z]*(?:\\s+at)?\\s+(.+)"))) {
        s.kind = Schedule::Weekly;
        s.weekday = weekdayOf(m[1].str());
        if (!parseTime(m[2].str(), &s.hour, &s.minute))
            return std::nullopt;
        return s;
    }
    return std::nullopt;
}

std::string describeSchedule(const Schedule& s)
{
    char hm[16];
    std::snprintf(hm, sizeof hm, "%02d:%02d", s.hour, s.minute);
    static const char* days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    switch (s.kind) {
    case Schedule::Never: return "never";
    case Schedule::Every:
        if (s.minutes % 60 == 0)
            return s.minutes == 60 ? "every hour" : "every " + std::to_string(s.minutes / 60) + " hours";
        return "every " + std::to_string(s.minutes) + " minutes";
    case Schedule::Daily: return std::string("every day at ") + hm;
    case Schedule::Weekdays: return std::string("weekdays at ") + hm;
    case Schedule::Weekly: return std::string(days[s.weekday]) + "s at " + hm;
    }
    return "never";
}

time_t nextRun(const Schedule& s, time_t after)
{
    if (s.kind == Schedule::Never)
        return 0;
    if (s.kind == Schedule::Every)
        return after + time_t(s.minutes) * 60;
    tm local {};
    localtime_r(&after, &local);
    for (int day = 0; day <= 8; ++day) {
        tm t = local;
        t.tm_mday += day;
        t.tm_hour = s.hour;
        t.tm_min = s.minute;
        t.tm_sec = 0;
        t.tm_isdst = -1;
        const time_t when = mktime(&t);
        if (when <= after)
            continue;
        tm check {};
        localtime_r(&when, &check);
        if (s.kind == Schedule::Weekdays && (check.tm_wday == 0 || check.tm_wday == 6))
            continue;
        if (s.kind == Schedule::Weekly && check.tm_wday != s.weekday)
            continue;
        return when;
    }
    return 0;
}

Automations::Automations(std::string path)
    : m_path(path.empty() ? dataFile("automations.json") : std::move(path))
{
    const std::optional<Value> v = Value::parse(readFile(m_path));
    if (!v)
        return;
    for (const Value& a : (*v)["automations"].toArray()) {
        Automation x;
        x.id = a["id"].toString();
        x.name = a["name"].toString();
        x.prompt = a["prompt"].toString();
        x.url = a["url"].toString();
        x.schedule = a["schedule"].toString();
        x.enabled = a["enabled"].toBool(true);
        x.notify = a["notify"].toBool(true);
        x.lastRun = a["lastRun"].toInt();
        x.lastResult = a["lastResult"].toString();
        x.lastStatus = a["lastStatus"].toString();
        if (!x.id.empty())
            m_items.push_back(x);
    }
}

void Automations::save() const
{
    Value list = Value(Value::Array {});
    for (const Automation& a : m_items) {
        Value v = Value::object();
        v.insert("id", a.id);
        v.insert("name", a.name);
        v.insert("prompt", a.prompt);
        v.insert("url", a.url);
        v.insert("schedule", a.schedule);
        v.insert("enabled", a.enabled);
        v.insert("notify", a.notify);
        v.insert("lastRun", a.lastRun);
        v.insert("lastResult", a.lastResult);
        v.insert("lastStatus", a.lastStatus);
        list.append(v);
    }
    Value root = Value::object();
    root.insert("automations", list);
    writeFile(m_path, root.serialize(false) + "\n");
}

std::string Automations::add(Automation a)
{
    if (!parseSchedule(a.schedule) || trimmed(a.prompt).empty())
        return {};
    int n = 1;
    for (;;) {
        const std::string id = "auto" + std::to_string(n++);
        if (!find(id)) {
            a.id = id;
            break;
        }
    }
    if (a.name.empty())
        a.name = a.prompt.substr(0, 40);
    m_items.push_back(a);
    save();
    return a.id;
}

bool Automations::update(const Automation& a)
{
    if (!parseSchedule(a.schedule))
        return false;
    for (Automation& x : m_items)
        if (x.id == a.id) {
            x = a;
            save();
            return true;
        }
    return false;
}

bool Automations::remove(const std::string& id)
{
    const size_t before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&](const Automation& a) { return a.id == id; }),
                  m_items.end());
    if (m_items.size() == before)
        return false;
    save();
    return true;
}

Automation* Automations::find(const std::string& id)
{
    for (Automation& a : m_items)
        if (a.id == id)
            return &a;
    return nullptr;
}

std::vector<std::string> Automations::due(time_t now, time_t since) const
{
    std::vector<std::string> out;
    for (const Automation& a : m_items) {
        if (!a.enabled)
            continue;
        const std::optional<Schedule> s = parseSchedule(a.schedule);
        if (!s)
            continue;
        const time_t from = a.lastRun > 0 ? time_t(a.lastRun) : since;
        const time_t next = nextRun(*s, from);
        if (next && next <= now)
            out.push_back(a.id);
    }
    return out;
}

void Automations::recordRun(const std::string& id, time_t when, const std::string& status, const std::string& result)
{
    if (Automation* a = find(id)) {
        a->lastRun = when;
        a->lastStatus = status;
        a->lastResult = result.substr(0, 20000);
        save();
    }
}

// ---- projects and conversations ----------------------------------------------------------------

Library::Library(std::string path)
    : m_path(path.empty() ? dataFile("ai/library.json") : std::move(path))
{
    const std::optional<Value> v = Value::parse(readFile(m_path));
    if (!v)
        return;
    m_next = int(std::max<int64_t>(1, (*v)["next"].toInt(1)));
    for (const Value& p : (*v)["projects"].toArray())
        projects.push_back({p["id"].toString(), p["name"].toString(), p["instructions"].toString(), p["created"].toInt()});
    for (const Value& c : (*v)["conversations"].toArray()) {
        Conversation x;
        x.id = c["id"].toString();
        x.project = c["project"].toString();
        x.title = c["title"].toString();
        x.updated = c["updated"].toInt();
        for (const Value& m : c["messages"].toArray()) {
            Message msg {m["role"].toString(), m["text"].toString(), m["time"].toInt(), {}};
            for (const Value& s : m["sources"].toArray())
                msg.sources.push_back(s.toString());
            x.messages.push_back(msg);
        }
        conversations.push_back(x);
    }
}

void Library::save() const
{
    Value root = Value::object();
    root.insert("next", m_next);
    Value ps = Value(Value::Array {});
    for (const Project& p : projects) {
        Value v = Value::object();
        v.insert("id", p.id);
        v.insert("name", p.name);
        v.insert("instructions", p.instructions);
        v.insert("created", p.created);
        ps.append(v);
    }
    root.insert("projects", ps);
    Value cs = Value(Value::Array {});
    for (const Conversation& c : conversations) {
        Value v = Value::object();
        v.insert("id", c.id);
        v.insert("project", c.project);
        v.insert("title", c.title);
        v.insert("updated", c.updated);
        Value ms = Value(Value::Array {});
        for (const Message& m : c.messages) {
            Value mv = Value::object();
            mv.insert("role", m.role);
            mv.insert("text", m.text);
            mv.insert("time", m.time);
            Value src = Value(Value::Array {});
            for (const std::string& s : m.sources)
                src.append(s);
            mv.insert("sources", src);
            ms.append(mv);
        }
        v.insert("messages", ms);
        cs.append(v);
    }
    root.insert("conversations", cs);
    writeFile(m_path, root.serialize(false) + "\n");
}

std::string Library::addProject(const std::string& name, const std::string& instructions)
{
    Project p {"project" + std::to_string(m_next++), name.empty() ? "Project" : name, instructions, int64_t(time(nullptr))};
    projects.push_back(p);
    save();
    return p.id;
}

bool Library::removeProject(const std::string& id)
{
    const size_t before = projects.size();
    projects.erase(std::remove_if(projects.begin(), projects.end(), [&](const Project& p) { return p.id == id; }),
                   projects.end());
    for (Conversation& c : conversations)
        if (c.project == id)
            c.project.clear();
    save();
    return projects.size() != before;
}

std::string Library::startConversation(const std::string& projectId, const std::string& title)
{
    Conversation c;
    c.id = "chat" + std::to_string(m_next++);
    c.project = project(projectId) ? projectId : std::string();
    c.title = title.empty() ? "New conversation" : title.substr(0, 80);
    c.updated = time(nullptr);
    conversations.push_back(c);
    save();
    return c.id;
}

Conversation* Library::conversation(const std::string& id)
{
    for (Conversation& c : conversations)
        if (c.id == id)
            return &c;
    return nullptr;
}

const Project* Library::project(const std::string& id) const
{
    for (const Project& p : projects)
        if (p.id == id)
            return &p;
    return nullptr;
}

void Library::append(const std::string& id, Message m)
{
    if (Conversation* c = conversation(id)) {
        if (m.time == 0)
            m.time = time(nullptr);
        c->messages.push_back(std::move(m));
        c->updated = time(nullptr);
        save();
    }
}

bool Library::removeConversation(const std::string& id)
{
    const size_t before = conversations.size();
    conversations.erase(std::remove_if(conversations.begin(), conversations.end(),
                                       [&](const Conversation& c) { return c.id == id; }),
                        conversations.end());
    save();
    return conversations.size() != before;
}

// ---- memory ------------------------------------------------------------------------------------

LocalMemory::LocalMemory(std::string path)
    : m_path(path.empty() ? dataFile("memory.json") : std::move(path))
{
    m_items = parseMemories(readFile(m_path));
}

std::vector<Memory> parseMemories(const std::string& json)
{
    std::vector<Memory> out;
    const std::optional<Value> v = Value::parse(json);
    if (!v)
        return out;
    const Value& list = v->isArray() ? *v : (*v)["memories"];
    for (const Value& m : list.toArray())
        if (m["id"].toInt() > 0)
            out.push_back({m["id"].toInt(), m["text"].toString(), m["created"].toInt()});
    return out;
}

void LocalMemory::save() const
{
    Value list = Value(Value::Array {});
    for (const Memory& m : m_items) {
        Value v = Value::object();
        v.insert("id", m.id);
        v.insert("text", m.text);
        v.insert("created", m.created);
        list.append(v);
    }
    writeFile(m_path, list.serialize(false) + "\n");
}

int64_t LocalMemory::add(const std::string& text, int64_t now)
{
    const std::string t = trimmed(text);
    if (t.empty())
        return 0;
    int64_t id = 1;
    for (const Memory& m : m_items)
        id = std::max(id, m.id + 1);
    m_items.push_back({id, t, now});
    save();
    return id;
}

bool LocalMemory::edit(int64_t id, const std::string& text)
{
    for (Memory& m : m_items)
        if (m.id == id && !trimmed(text).empty()) {
            m.text = trimmed(text);
            save();
            return true;
        }
    return false;
}

bool LocalMemory::remove(int64_t id)
{
    const size_t before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&](const Memory& m) { return m.id == id; }),
                  m_items.end());
    if (m_items.size() == before)
        return false;
    save();
    return true;
}

// ---- MCP servers and skills --------------------------------------------------------------------

std::string mcpConfigPath() { return configDir() + "/mcp.json"; }

std::vector<McpServer> loadMcpServers(const std::string& path)
{
    std::vector<McpServer> out;
    const std::optional<Value> v = Value::parse(readFile(path.empty() ? mcpConfigPath() : path));
    if (!v)
        return out;
    for (const Value& s : (*v)["servers"].toArray()) {
        McpServer m;
        m.name = s["name"].toString();
        m.command = s["command"].toString();
        m.url = s["url"].toString();
        m.enabled = s["enabled"].toBool(true);
        for (const Value& a : s["args"].toArray())
            m.args.push_back(a.toString());
        for (const auto& [k, val] : s["env"].toObject())
            m.env.push_back({k, val.toString()});
        if (!m.name.empty() && (!m.command.empty() || !m.url.empty()))
            out.push_back(m);
    }
    return out;
}

bool saveMcpServers(const std::vector<McpServer>& servers, const std::string& path)
{
    Value list = Value(Value::Array {});
    for (const McpServer& m : servers) {
        Value v = Value::object();
        v.insert("name", m.name);
        if (!m.command.empty())
            v.insert("command", m.command);
        if (!m.url.empty())
            v.insert("url", m.url);
        Value args = Value(Value::Array {});
        for (const std::string& a : m.args)
            args.append(a);
        v.insert("args", args);
        Value env = Value::object();
        for (const auto& [k, val] : m.env)
            env.insert(k, val);
        v.insert("env", env);
        v.insert("enabled", m.enabled);
        list.append(v);
    }
    Value root = Value::object();
    root.insert("servers", list);
    return writeFile(path.empty() ? mcpConfigPath() : path, root.serialize(false) + "\n");
}

std::string mcpClientConfig(const std::vector<McpServer>& servers)
{
    Value all = Value::object();
    for (const McpServer& m : servers) {
        if (!m.enabled)
            continue;
        Value v = Value::object();
        if (!m.url.empty()) {
            v.insert("url", m.url);
        } else {
            v.insert("command", m.command);
            Value args = Value(Value::Array {});
            for (const std::string& a : m.args)
                args.append(a);
            v.insert("args", args);
            Value env = Value::object();
            for (const auto& [k, val] : m.env)
                env.insert(k, val);
            v.insert("env", env);
        }
        all.insert(m.name, v);
    }
    Value root = Value::object();
    root.insert("mcpServers", all);
    return root.serialize(false);
}

Skill parseSkill(const std::string& text, const std::string& path)
{
    Skill s;
    s.path = path;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || trimmed(line) != "---")
        return s;
    while (std::getline(in, line) && trimmed(line) != "---") {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string key = trimmed(line.substr(0, colon));
        std::string value = trimmed(line.substr(colon + 1));
        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front())
            value = value.substr(1, value.size() - 2);
        if (key == "name")
            s.name = value;
        else if (key == "description")
            s.description = value;
    }
    return s;
}

std::vector<Skill> findSkills(const std::vector<std::string>& dirs)
{
    std::vector<std::pair<std::string, bool>> roots;
    if (dirs.empty()) {
        roots = {{dataDir() + "/skills", false}, {"/usr/share/hi-fi/skills", true}};
    } else {
        for (const std::string& d : dirs)
            roots.push_back({d, false});
    }
    std::vector<Skill> out;
    for (const auto& [root, builtIn] : roots) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(root, ec)) {
            const std::string file = e.path().string() + "/SKILL.md";
            if (!fs::exists(file, ec))
                continue;
            Skill s = parseSkill(readFile(file), file);
            if (s.name.empty())
                s.name = e.path().filename().string();
            s.builtIn = builtIn;
            if (std::none_of(out.begin(), out.end(), [&](const Skill& x) { return x.name == s.name; }))
                out.push_back(s);
        }
    }
    std::sort(out.begin(), out.end(), [](const Skill& a, const Skill& b) { return a.name < b.name; });
    return out;
}

// ---- prompts -----------------------------------------------------------------------------------

static std::string cut(const std::string& text, size_t max)
{
    if (text.size() <= max)
        return text;
    size_t at = max;
    while (at > 0 && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80)
        --at;
    return text.substr(0, at) + "\n[…cut…]";
}

std::string answerPrompt(const std::string& question, const std::vector<PageContext>& pages,
                         const std::vector<std::string>& memories, const std::string& instructions,
                         const std::vector<Message>& history, size_t maxChars)
{
    std::string out =
            "You are the assistant in Hi-Fi, the web browser on this computer. Answer the user's question. "
            "Use the pages below when they are relevant and cite them as [1], [2] by their number. "
            "Write Markdown: short paragraphs, lists and tables where they help. If the pages do not say, "
            "say so rather than guess. If the user asks you to remember something, add a line "
            "\"remember: <what>\" at the end.\n\n";
    if (!instructions.empty())
        out += "Project instructions:\n" + instructions + "\n\n";
    if (!memories.empty()) {
        out += "What the user has asked you to remember:\n";
        for (const std::string& m : memories)
            out += "- " + m + "\n";
        out += "\n";
    }
    const size_t each = pages.empty() ? 0 : maxChars / pages.size();
    for (size_t i = 0; i < pages.size(); ++i)
        out += "[" + std::to_string(i + 1) + "] " + pages[i].title + "\n" + pages[i].url + "\n" + cut(pages[i].text, each) + "\n\n";
    if (!history.empty()) {
        out += "The conversation so far:\n";
        const size_t from = history.size() > 12 ? history.size() - 12 : 0;
        for (size_t i = from; i < history.size(); ++i)
            out += (history[i].role == "user" ? "User: " : "Assistant: ") + cut(history[i].text, 2000) + "\n";
        out += "\n";
    }
    out += "Question: " + question + "\n";
    return out;
}

std::string tidyPrompt(const std::vector<std::pair<std::string, std::string>>& tabs)
{
    std::string out = "Group these browser tabs by topic into 2 to 6 groups with short names (one or two words). "
                      "Answer only with lines \"Name: numbers\", for example \"Travel: 1, 4\". Leave out tabs "
                      "that fit no group.\n\n";
    for (size_t i = 0; i < tabs.size(); ++i)
        out += std::to_string(i + 1) + ". " + tabs[i].first + " — " + tabs[i].second + "\n";
    return out;
}

std::vector<std::pair<std::string, std::vector<int>>> parseTidyAnswer(const std::string& answer, size_t count)
{
    std::vector<std::pair<std::string, std::vector<int>>> out;
    std::vector<bool> used(count + 1, false);
    std::istringstream in(answer);
    std::string line;
    while (std::getline(in, line)) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = trimmed(line.substr(0, colon));
        while (!name.empty() && (name[0] == '-' || name[0] == '*' || name[0] == ' '))
            name.erase(0, 1);
        if (name.empty() || name.size() > 40)
            continue;
        std::vector<int> ids;
        const std::string rest = line.substr(colon + 1);
        static const std::regex digits("\\d+");
        for (auto it = std::sregex_iterator(rest.begin(), rest.end(), digits); it != std::sregex_iterator(); ++it) {
            const int n = std::stoi(it->str());
            if (n >= 1 && size_t(n) <= count && !used[size_t(n)]) {
                ids.push_back(n);
                used[size_t(n)] = true;
            }
        }
        if (!ids.empty())
            out.push_back({name, ids});
    }
    return out;
}

std::string expeditionPrompt(const std::string& question, const std::vector<PageContext>& sources, size_t maxChars)
{
    std::string out = "Research question: " + question + "\n\n"
                      "Below are pages found for it. Write a well-organised report in Markdown: a short answer first, "
                      "then the details under headings, a table if things are being compared, and say where sources "
                      "disagree. Cite every claim with [n], the number of its source. Do not use anything not in the "
                      "sources; say what is still unknown.\n\n";
    const size_t each = sources.empty() ? 0 : maxChars / sources.size();
    for (size_t i = 0; i < sources.size(); ++i)
        out += "[" + std::to_string(i + 1) + "] " + sources[i].title + "\n" + sources[i].url + "\n" + cut(sources[i].text, each) + "\n\n";
    return out;
}

std::vector<std::string> resultLinks(const Value& links, const std::string& searchHost, size_t max)
{
    std::vector<std::string> out;
    for (const Value& l : links.toArray()) {
        std::string href = l.toString();
        // DuckDuckGo's HTML results go through /l/?uddg=<the address>.
        const size_t uddg = href.find("uddg=");
        if (uddg != std::string::npos) {
            std::string enc = href.substr(uddg + 5);
            enc = enc.substr(0, enc.find('&'));
            std::string dec;
            for (size_t i = 0; i < enc.size(); ++i) {
                if (enc[i] == '%' && i + 2 < enc.size()) {
                    dec += char(std::stoi(enc.substr(i + 1, 2), nullptr, 16));
                    i += 2;
                } else {
                    dec += enc[i] == '+' ? ' ' : enc[i];
                }
            }
            href = dec;
        }
        if (href.rfind("http://", 0) != 0 && href.rfind("https://", 0) != 0)
            continue;
        std::string host = href.substr(href.find("://") + 3);
        host = host.substr(0, host.find_first_of("/?#"));
        if (host.find(searchHost) != std::string::npos || host.find("duckduckgo.com") != std::string::npos)
            continue;
        const std::string bare = href.substr(0, href.find('#'));
        if (std::find(out.begin(), out.end(), bare) != out.end())
            continue;
        out.push_back(bare);
        if (out.size() >= max)
            break;
    }
    return out;
}

std::vector<std::string> memoryRequests(const std::string& answer)
{
    std::vector<std::string> out;
    std::istringstream in(answer);
    std::string line;
    while (std::getline(in, line)) {
        const std::string t = trimmed(line);
        if (lower(t).rfind("remember:", 0) == 0 && t.size() > 9)
            out.push_back(trimmed(t.substr(9)));
    }
    return out;
}

// ---- Markdown ----------------------------------------------------------------------------------

std::string htmlEscape(const std::string& t)
{
    std::string o;
    for (char c : t) {
        switch (c) {
        case '&': o += "&amp;"; break;
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '"': o += "&quot;"; break;
        case '\'': o += "&#39;"; break;
        default: o += c;
        }
    }
    return o;
}

static std::string inlineMd(const std::string& raw)
{
    std::string t = htmlEscape(raw);
    // Code first, so nothing inside it is touched.
    std::vector<std::string> code;
    t = std::regex_replace(t, std::regex("`([^`]+)`"), "\x01$1\x02");
    std::string o;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '\x01') {
            const size_t end = t.find('\x02', i);
            code.push_back(t.substr(i + 1, end - i - 1));
            o += "\x03" + std::to_string(code.size() - 1) + "\x04";
            i = end;
        } else {
            o += t[i];
        }
    }
    t = o;
    t = std::regex_replace(t, std::regex("\\*\\*([^*]+)\\*\\*"), "<strong>$1</strong>");
    t = std::regex_replace(t, std::regex("(^|[^*])\\*([^*\\s][^*]*)\\*"), "$1<em>$2</em>");
    t = std::regex_replace(t, std::regex("\\[([^\\]]+)\\]\\((https?://[^)\\s]+)\\)"), "<a href=\"$2\">$1</a>");
    // Citations [1] become links to the source list.
    t = std::regex_replace(t, std::regex("\\[(\\d{1,2})\\](?!\\()"), "<a class=\"cite\" href=\"#src$1\">$1</a>");
    t = std::regex_replace(t, std::regex("(^|[\\s(])(https?://[^\\s<)]+)"), "$1<a href=\"$2\">$2</a>");
    o.clear();
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '\x03') {
            const size_t end = t.find('\x04', i);
            o += "<code>" + code[size_t(std::stoi(t.substr(i + 1, end - i - 1)))] + "</code>";
            i = end;
        } else {
            o += t[i];
        }
    }
    return o;
}

std::string markdownToHtml(const std::string& md)
{
    std::istringstream in(md);
    std::string line, html, para;
    bool inCode = false, inUl = false, inOl = false, inTable = false, inQuote = false;
    const auto flushPara = [&] {
        if (!para.empty())
            html += "<p>" + inlineMd(para) + "</p>\n";
        para.clear();
    };
    const auto closeLists = [&] {
        if (inUl)
            html += "</ul>\n";
        if (inOl)
            html += "</ol>\n";
        if (inTable)
            html += "</tbody></table>\n";
        if (inQuote)
            html += "</blockquote>\n";
        inUl = inOl = inTable = inQuote = false;
    };
    const auto cells = [](const std::string& row) {
        std::vector<std::string> c;
        std::string r = trimmed(row);
        if (!r.empty() && r.front() == '|')
            r.erase(0, 1);
        if (!r.empty() && r.back() == '|')
            r.pop_back();
        std::stringstream ss(r);
        std::string cell;
        while (std::getline(ss, cell, '|'))
            c.push_back(trimmed(cell));
        return c;
    };
    std::vector<std::string> pending;
    while (std::getline(in, line)) {
        if (trimmed(line).rfind("```", 0) == 0) {
            flushPara();
            closeLists();
            html += inCode ? "</code></pre>\n" : "<pre><code>";
            inCode = !inCode;
            continue;
        }
        if (inCode) {
            html += htmlEscape(line) + "\n";
            continue;
        }
        const std::string t = trimmed(line);
        std::smatch m;
        if (t.empty()) {
            flushPara();
            closeLists();
            continue;
        }
        if (std::regex_match(t, m, std::regex("(#{1,6})\\s+(.*)"))) {
            flushPara();
            closeLists();
            const std::string n = std::to_string(std::min<size_t>(m[1].length() + 1, 6));
            html += "<h" + n + ">" + inlineMd(m[2].str()) + "</h" + n + ">\n";
            continue;
        }
        if (t.front() == '|' && t.find('|', 1) != std::string::npos) {
            flushPara();
            if (!inTable) {
                pending.push_back(t);
                // The header comes with its separator line next.
                std::string next;
                const std::streampos at = in.tellg();
                if (std::getline(in, next) && std::regex_match(trimmed(next), std::regex("\\|?\\s*:?-{2,}.*"))) {
                    closeLists();
                    html += "<table><thead><tr>";
                    for (const std::string& c : cells(t))
                        html += "<th>" + inlineMd(c) + "</th>";
                    html += "</tr></thead><tbody>\n";
                    inTable = true;
                } else {
                    in.clear();
                    in.seekg(at);
                    para += (para.empty() ? "" : " ") + t;
                }
                pending.clear();
                continue;
            }
            html += "<tr>";
            for (const std::string& c : cells(t))
                html += "<td>" + inlineMd(c) + "</td>";
            html += "</tr>\n";
            continue;
        }
        if (std::regex_match(t, m, std::regex("[-*+]\\s+(.*)"))) {
            flushPara();
            if (!inUl) {
                closeLists();
                html += "<ul>\n";
                inUl = true;
            }
            html += "<li>" + inlineMd(m[1].str()) + "</li>\n";
            continue;
        }
        if (std::regex_match(t, m, std::regex("\\d+[.)]\\s+(.*)"))) {
            flushPara();
            if (!inOl) {
                closeLists();
                html += "<ol>\n";
                inOl = true;
            }
            html += "<li>" + inlineMd(m[1].str()) + "</li>\n";
            continue;
        }
        if (t.front() == '>') {
            flushPara();
            if (!inQuote) {
                closeLists();
                html += "<blockquote>";
                inQuote = true;
            }
            html += inlineMd(trimmed(t.substr(1))) + " ";
            continue;
        }
        if (inUl || inOl || inTable || inQuote)
            closeLists();
        para += (para.empty() ? "" : " ") + t;
    }
    flushPara();
    closeLists();
    if (inCode)
        html += "</code></pre>\n";
    return html;
}

} // namespace hifi
