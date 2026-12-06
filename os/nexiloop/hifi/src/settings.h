// Hi-Fi: its settings, kept as "key = value" lines in ~/.config/hi-fi/hi-fi.conf. Lines it does
// not know, and comments, are kept as they are when a value is changed. Every key and its
// default is listed in kSettings; the Settings page (hifi://settings) is built from that list.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace hifi {

struct SettingInfo
{
    const char* key;
    const char* fallback;
    const char* section;   // "General", "Tabs", "Privacy", "Appearance", "AI", "Safeguards", "Agents"
    const char* label;
    const char* choices;   // "a|b|c" for a choice, "on|off" for a switch, "" for free text, "#lo-hi" for a number
};
const std::vector<SettingInfo>& settingList();
const SettingInfo* settingInfo(const std::string& key);

class Settings
{
public:
    explicit Settings(std::string path = {});
    const std::string& path() const { return m_path; }

    // Read again from disk (another Hi-Fi window, or the user's editor, changed it).
    void reload();
    // The value, else the default from the list, else `fallback`.
    std::string value(const std::string& key, const std::string& fallback = {}) const;
    bool flag(const std::string& key) const;
    int number(const std::string& key) const;
    // Checks the value against the setting's choices or range; false and nothing changes when
    // it does not fit. The file is written at once.
    bool set(const std::string& key, const std::string& value);
    // Everything set in the file, defaults left out.
    std::map<std::string, std::string> values() const { return m_values; }

    // One for the whole process, read from configFile().
    static Settings& shared();

private:
    void save() const;
    std::string m_path;
    std::vector<std::string> m_lines;  // the file as read, for writing it back
    std::map<std::string, std::string> m_values;
};

bool validSetting(const SettingInfo& info, const std::string& value);

} // namespace hifi
