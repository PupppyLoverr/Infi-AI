#include "settings.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "paths.h"

namespace hifi {

const std::vector<SettingInfo>& settingList()
{
    static const std::vector<SettingInfo> list = {
        {"search", "https://duckduckgo.com/html/?q=%s", "General", "Search address (%s is the question)", ""},
        {"homepage", "hifi://newtab", "General", "New tabs open", ""},
        {"shortcuts", "hi-fi", "General", "Keyboard shortcuts", "hi-fi|chrome|firefox|arc|vim"},
        {"restore_session", "on", "General", "Reopen the last session", "on|off"},
        {"sidebar", "pinned", "Tabs", "Sidebar", "pinned|hover|hidden"},
        {"sleep_after", "10", "Tabs", "Put background tabs to sleep after (minutes, 0 never)", "#0-1440"},
        {"archive_after", "12", "Tabs", "Archive unpinned tabs not opened for (hours, 0 never)", "#0-720"},
        {"memory_budget", "250", "Tabs", "Memory for all live tabs (MB)", "#80-4096"},
        {"max_live_tabs", "6", "Tabs", "Tabs kept awake at most", "#1-64"},
        {"page_processes", "auto", "Tabs", "Page processes, after a restart (auto: shared under 8 GB of memory)",
         "auto|shared|site"},
        {"hover_previews", "on", "Tabs", "Preview a tab on hover", "on|off"},
        {"peek", "on", "Tabs", "Open links from pinned tabs and Shift-click in Peek", "on|off"},
        {"blockers", "on", "Privacy", "Block ads and trackers", "on|off"},
        {"blockers_allow", "", "Privacy", "Sites where blocking is off (space-separated)", ""},
        {"cache", "small", "Privacy", "Cache", "small|normal|large"},
        {"https_only", "off", "Privacy", "Use secure connections only", "on|off"},
        {"theme", "auto", "Appearance", "Theme", "auto|light|dark"},
        {"accent", "violet", "Appearance", "Accent", "violet|blue|teal|green|amber|rose|graphite"},
        {"density", "cozy", "Appearance", "Density", "compact|cozy|roomy"},
        {"font", "system", "Appearance", "Interface type", "system|serif|mono|rounded"},
        {"font_size", "13", "Appearance", "Type size", "#10-20"},
        {"dither", "off", "Appearance", "Dither the sidebar", "on|off"},
        {"grain", "0", "Appearance", "Grain (percent)", "#0-100"},
        {"ai", "on", "AI", "AI features (master switch)", "on|off"},
        {"agent", "", "AI", "Agent program (empty: nL Intelligence, then claude, codex, opencode, llm)", ""},
        {"dictation", "on", "AI", "Dictation in the ask field", "on|off"},
        {"memory", "on", "AI", "Remember things I tell it to", "on|off"},
        {"safeguard_payments", "on", "Safeguards", "Ask before paying (shows the amount and card)", "on|off"},
        {"safeguard_deletions", "on", "Safeguards", "Ask before deleting (counts, sets important items aside)", "on|off"},
        {"safeguard_messages", "on", "Safeguards", "Ask before sending (shows the text and recipient)", "on|off"},
        {"safeguard_unclear", "on", "Safeguards", "Ask when a click is unclear (shows the target)", "on|off"},
        {"safeguard_submit", "on", "Safeguards", "Ask before submitting forms with personal details", "on|off"},
        {"undo_days", "30", "Safeguards", "Keep deleted items in the undo bin (days)", "#1-365"},
        {"agent_profile", "isolated", "Agents", "Agent spaces use", "isolated|shared"},
        {"agent_share_logins", "ask", "Agents", "Share a site's login with an agent space", "ask|always|never"},
        {"agent_notch", "on", "Agents", "Show agent spaces in the notch", "on|off"},
    };
    return list;
}

const SettingInfo* settingInfo(const std::string& key)
{
    for (const SettingInfo& s : settingList())
        if (key == s.key)
            return &s;
    return nullptr;
}

static std::string trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos)
        return {};
    const size_t b = s.find_last_not_of(" \t\r");
    return s.substr(a, b - a + 1);
}

bool validSetting(const SettingInfo& info, const std::string& value)
{
    if (value.find('\n') != std::string::npos)
        return false;
    const std::string choices = info.choices;
    if (choices.empty())
        return true;
    if (choices[0] == '#') {
        const size_t dash = choices.find('-');
        const long lo = std::strtol(choices.c_str() + 1, nullptr, 10);
        const long hi = std::strtol(choices.c_str() + dash + 1, nullptr, 10);
        if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos || value.size() > 9)
            return false;
        const long v = std::strtol(value.c_str(), nullptr, 10);
        return v >= lo && v <= hi;
    }
    std::stringstream ss(choices);
    std::string c;
    while (std::getline(ss, c, '|'))
        if (c == value)
            return true;
    return false;
}

Settings::Settings(std::string path)
    : m_path(path.empty() ? configFile() : std::move(path))
{
    reload();
}

void Settings::reload()
{
    m_lines.clear();
    m_values.clear();
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        m_lines.push_back(line);
        const std::string t = trimmed(line);
        if (t.empty() || t[0] == '#')
            continue;
        const size_t eq = t.find('=');
        if (eq == std::string::npos)
            continue;
        m_values[trimmed(t.substr(0, eq))] = trimmed(t.substr(eq + 1));
    }
}

std::string Settings::value(const std::string& key, const std::string& fallback) const
{
    if (auto it = m_values.find(key); it != m_values.end()) {
        const SettingInfo* info = settingInfo(key);
        if (!info || validSetting(*info, it->second))
            return it->second;
    }
    if (const SettingInfo* info = settingInfo(key))
        return info->fallback;
    return fallback;
}

bool Settings::flag(const std::string& key) const
{
    const std::string v = value(key);
    return v == "on" || v == "true" || v == "yes" || v == "1";
}

int Settings::number(const std::string& key) const { return std::atoi(value(key).c_str()); }

bool Settings::set(const std::string& key, const std::string& value)
{
    const SettingInfo* info = settingInfo(key);
    if (!info || !validSetting(*info, value))
        return false;
    m_values[key] = value;
    bool replaced = false;
    for (std::string& line : m_lines) {
        const std::string t = trimmed(line);
        if (t.empty() || t[0] == '#')
            continue;
        const size_t eq = t.find('=');
        if (eq != std::string::npos && trimmed(t.substr(0, eq)) == key) {
            line = key + " = " + value;
            replaced = true;
        }
    }
    if (!replaced)
        m_lines.push_back(key + " = " + value);
    save();
    return true;
}

void Settings::save() const
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(m_path).parent_path(), ec);
    const std::string tmp = m_path + ".new";
    {
        std::ofstream out(tmp);
        for (const std::string& line : m_lines)
            out << line << '\n';
    }
    std::filesystem::rename(tmp, m_path, ec);
}

Settings& Settings::shared()
{
    static Settings settings;
    return settings;
}

} // namespace hifi
