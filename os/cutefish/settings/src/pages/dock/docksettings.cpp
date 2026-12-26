// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "pages/dock/docksettings.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>

#include "base/paths.h"
#include "base/settings.h"

using namespace cutefish::base;

namespace settings {

namespace {

std::string notchKey(const std::string& layout)
{
    return layout == "windows" ? "ShowWindows" : layout == "unified" ? "ShowUnified" : "ShowMacos";
}

// Sets key=value in one section of an INI file, keeping every other line; written atomically.
bool writeIni(const std::string& path, const std::string& section, const std::string& key, const std::string& value)
{
    std::vector<std::string> lines;
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
    }
    const std::string header = "[" + section + "]";
    int start = -1, end = -1;
    bool done = false;
    for (size_t i = 0; i < lines.size() && !done; ++i) {
        if (!lines[i].empty() && lines[i].front() == '[') {
            if (start >= 0)
                break;
            if (lines[i] == header)
                start = end = int(i);
            continue;
        }
        if (start < 0)
            continue;
        end = int(i);
        if (lines[i].rfind(key + "=", 0) == 0) {
            lines[i] = key + "=" + value;
            done = true;
        }
    }
    if (!done) {
        if (start < 0) {
            lines.push_back(header);
            lines.push_back(key + "=" + value);
        } else {
            lines.insert(lines.begin() + end + 1, key + "=" + value);
        }
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    {
        std::ofstream out(path + ".part");
        for (const std::string& l : lines)
            out << l << "\n";
        if (!out)
            return false;
    }
    std::filesystem::rename(path + ".part", path, ec);
    return !ec;
}

} // namespace

DockSettings::DockSettings()
    : m_dock(dbus::Connection::session(), "org.cutefish.Dock", "/Dock", "org.cutefish.Dock")
{
    const Settings shell(paths::cutefishConfig("shell"));
    m_iconSize = int(shell.intValue("Dock/IconSize"));
    m_direction = int(shell.intValue("Dock/Direction"));
    m_visibility = int(shell.intValue("Dock/Visibility", 2));
    m_style = shell.intValue("Dock/Style", 0) == 1 ? 1 : 0;
    m_glassTint = std::clamp(shell.doubleValue("Dock/GlassTint", 0.5), 0.0, 1.0);
    m_minimizedArea = shell.boolValue("Dock/MinimizedArea", true);
    m_magnifiedIconSize = int(shell.intValue("Dock/MagnifiedIconSize", 0));
    // shell.conf of nexiloop is a plain INI the shell reads itself.
    const char* config = getenv("XDG_CONFIG_HOME");
    const char* home = getenv("HOME");
    const std::string path = (config && *config ? std::string(config) : std::string(home ? home : "/tmp") + "/.config")
            + "/nexiloop/shell.conf";
    m_shellPath = path;
    std::ifstream in(path);
    std::string line, section;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (!line.empty() && line.front() == '[') {
            section = line;
            continue;
        }
        if (section == "[Dock]" && line.rfind("Layout=", 0) == 0) {
            const std::string v = line.substr(7);
            m_layout = v == "windows" ? "windows" : (v == "unified" || v == "taskbar") ? "unified" : "macos";
        }
        if (section == "[Island]") {
            for (const char* id : {"macos", "windows", "unified"}) {
                const std::string key = notchKey(id) + "=";
                if (line.rfind(key, 0) == 0)
                    m_notch[id] = line.substr(key.size()) != "false";
            }
        }
    }
}

void DockSettings::setLayout(const std::string& layout)
{
    if (layout == m_layout)
        return;
    m_dock.send("setLayout", layout);
    m_layout = layout;
}

bool DockSettings::notchShown(const std::string& layout) const
{
    const auto it = m_notch.find(layout);
    return it == m_notch.end() || it->second;
}

void DockSettings::setNotchShown(const std::string& layout, bool shown)
{
    if (shown == notchShown(layout))
        return;
    if (writeIni(m_shellPath, "Island", notchKey(layout), shown ? "true" : "false"))
        m_notch[layout] = shown;
}

// Called on every slider move; none of these waits for the dock.
void DockSettings::setIconSize(int size)
{
    if (size == m_iconSize)
        return;
    m_dock.send("setIconSize", int32_t(size));
    m_iconSize = size;
}

void DockSettings::setDirection(int direction)
{
    if (direction == m_direction)
        return;
    m_dock.send("setDirection", int32_t(direction));
    m_direction = direction;
}

void DockSettings::setVisibility(int visibility)
{
    if (visibility == m_visibility)
        return;
    m_dock.send("setVisibility", int32_t(visibility));
    m_visibility = visibility;
}

void DockSettings::setStyle(int style)
{
    style = style == 1 ? 1 : 0;
    if (style == m_style)
        return;
    m_dock.send("setStyle", int32_t(style));
    m_style = style;
}

void DockSettings::setGlassTint(double tint)
{
    tint = std::clamp(tint, 0.0, 1.0);
    if (tint == m_glassTint)
        return;
    m_dock.send("setGlassTint", tint);
    m_glassTint = tint;
}

void DockSettings::setMinimizedArea(bool enabled)
{
    if (enabled == m_minimizedArea)
        return;
    m_dock.send("setMinimizedArea", enabled);
    m_minimizedArea = enabled;
}

void DockSettings::setMagnifiedIconSize(int size)
{
    if (size == m_magnifiedIconSize)
        return;
    m_dock.send("setMagnifiedIconSize", int32_t(size));
    m_magnifiedIconSize = size;
}

} // namespace settings
