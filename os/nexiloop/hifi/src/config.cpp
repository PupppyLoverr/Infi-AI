#include "config.h"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace hifi {
namespace {
std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    const size_t b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string home()
{
    const char* h = getenv("HOME");
    return h ? h : "";
}

std::string configDir()
{
    const char* config = getenv("XDG_CONFIG_HOME");
    return (config && *config ? std::string(config) : home() + "/.config") + "/nexiloop";
}

std::map<std::string, std::string> readFile(const std::string& path)
{
    std::map<std::string, std::string> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const std::string t = trimmed(line);
        const size_t eq = t.find('=');
        if (t.empty() || t[0] == '#' || eq == std::string::npos)
            continue;
        out[trimmed(t.substr(0, eq))] = trimmed(t.substr(eq + 1));
    }
    return out;
}

bool truthy(const std::string& v, bool fallback)
{
    if (v == "true" || v == "1" || v == "on" || v == "yes")
        return true;
    if (v == "false" || v == "0" || v == "off" || v == "no")
        return false;
    return fallback;
}

std::string oneOf(const std::string& v, std::initializer_list<const char*> allowed, const std::string& fallback)
{
    for (const char* a : allowed)
        if (v == a)
            return v;
    return fallback;
}
} // namespace

std::string configPath()
{
    return configDir() + "/hifi.conf";
}

std::string dataDir()
{
    const char* data = getenv("XDG_DATA_HOME");
    return (data && *data ? std::string(data) : home() + "/.local/share") + "/nexiloop/hifi";
}

std::string runtimeDir()
{
    const char* run = getenv("XDG_RUNTIME_DIR");
    return run && *run ? run : "/tmp";
}

bool makeDirs(const std::string& path)
{
    for (size_t i = 1; i <= path.size(); ++i) {
        if (i == path.size() || path[i] == '/') {
            const std::string part = path.substr(0, i);
            if (mkdir(part.c_str(), 0700) != 0 && errno != EEXIST)
                return false;
        }
    }
    return true;
}

Settings loadSettings(const std::string& path)
{
    std::string file = path.empty() ? configPath() : path;
    if (path.empty() && access(file.c_str(), R_OK) != 0)
        file = configDir() + "/ask.conf";
    Settings s;
    for (const auto& [key, value] : readFile(file)) {
        if (key == "ai") s.ai = truthy(value, s.ai);
        else if (key == "ai.panel") s.aiPanel = truthy(value, s.aiPanel);
        else if (key == "ai.summaries") s.aiSummaries = truthy(value, s.aiSummaries);
        else if (key == "ai.agent_tabs") s.aiAgentTabs = truthy(value, s.aiAgentTabs);
        else if (key == "agent.isolated") s.agentIsolated = truthy(value, s.agentIsolated);
        else if (key == "theme") s.theme = oneOf(value, {"auto", "light", "dark"}, s.theme);
        else if (key == "density") s.density = oneOf(value, {"compact", "regular", "comfortable"}, s.density);
        else if (key == "sidebar") s.sidebar = oneOf(value, {"expanded", "compact"}, s.sidebar);
        else if (key == "accent")
            s.accent = oneOf(value, {"blue", "purple", "pink", "orange", "green", "graphite"}, s.accent);
        else if (key == "grain") s.grain = truthy(value, s.grain);
        else if (key == "memory_saver") s.memorySaver = truthy(value, s.memorySaver);
        else if (key == "sleep_after") s.sleepAfter = std::max(0, atoi(value.c_str()));
        else if (key == "live_tabs") s.liveTabs = std::max(1, atoi(value.c_str()));
        else if (key == "search") s.search = value;
        else if (key == "agent") s.agent = value;
        else s.other[key] = value;
    }
    return s;
}

bool saveSettings(const Settings& s, const std::string& path)
{
    const std::string file = path.empty() ? configPath() : path;
    makeDirs(file.substr(0, file.find_last_of('/')));
    std::ostringstream out;
    const auto b = [](bool v) { return v ? "true" : "false"; };
    out << "# Hi-Fi settings\n";
    out << "ai = " << b(s.ai) << "\nai.panel = " << b(s.aiPanel) << "\nai.summaries = " << b(s.aiSummaries)
        << "\nai.agent_tabs = " << b(s.aiAgentTabs) << "\nagent.isolated = " << b(s.agentIsolated) << "\n";
    out << "theme = " << s.theme << "\ndensity = " << s.density << "\nsidebar = " << s.sidebar
        << "\naccent = " << s.accent << "\ngrain = " << b(s.grain) << "\n";
    out << "memory_saver = " << b(s.memorySaver) << "\n";
    out << "sleep_after = " << s.sleepAfter << "\nlive_tabs = " << s.liveTabs << "\n";
    if (!s.search.empty()) out << "search = " << s.search << "\n";
    if (!s.agent.empty()) out << "agent = " << s.agent << "\n";
    for (const auto& [key, value] : s.other)
        out << key << " = " << value << "\n";
    const std::string tmp = file + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        f << out.str();
        if (!f)
            return false;
    }
    return rename(tmp.c_str(), file.c_str()) == 0;
}

std::string configValue(const std::string& key)
{
    std::string file = configPath();
    if (access(file.c_str(), R_OK) != 0)
        file = configDir() + "/ask.conf";
    const auto values = readFile(file);
    const auto it = values.find(key);
    return it == values.end() ? std::string() : it->second;
}

} // namespace hifi
