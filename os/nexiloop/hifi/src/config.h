// Hi-Fi: its settings, ~/.config/nexiloop/hifi.conf ("key = value" lines; ask.conf is read when
// hifi.conf is absent, so an Ask setup carries over).
#pragma once
#include <map>
#include <string>

namespace hifi {

struct Settings
{
    bool ai = true;               // the master switch: off hides and refuses every AI feature
    bool aiPanel = true;          // the agent side panel
    bool aiSummaries = true;      // "Summarise this page"
    bool aiAgentTabs = true;      // agents may open Spaces and tabs (the hifi-browser command)
    bool agentIsolated = true;    // a new agent Space gets a cookie jar of its own
    std::string theme = "auto";   // auto | light | dark
    std::string density = "regular";  // compact | regular | comfortable
    std::string sidebar = "expanded"; // expanded | compact
    std::string accent = "blue";  // blue | purple | pink | orange | green | graphite
    bool grain = false;           // a faint dither over the chrome
    bool memorySaver = false;     // tabs that share a store share one web process
    int sleepAfter = 30;          // seconds a background tab stays live; 0 never sleeps
    int liveTabs = 1;             // tabs kept live besides sleeping (the current one counts)
    std::string search;           // https://…%s…
    std::string agent;            // COMMAND ARGS…
    std::map<std::string, std::string> other;  // keys Hi-Fi does not know, kept on save
};

std::string configPath();
Settings loadSettings(const std::string& path = {});
bool saveSettings(const Settings& settings, const std::string& path = {});
// One key of the file ("" when unset); hifi.conf, else ask.conf.
std::string configValue(const std::string& key);
std::string dataDir();     // ~/.local/share/nexiloop/hifi
std::string runtimeDir();  // $XDG_RUNTIME_DIR, else /tmp
bool makeDirs(const std::string& path);

} // namespace hifi
