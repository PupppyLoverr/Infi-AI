// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/nexiloop/nexiloop_config.h"

#include <sys/stat.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace cutefish::shell::nexiloop {

static std::string trim(const std::string &s)
{
    const auto b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos)
        return {};
    const auto e = s.find_last_not_of(" \t\r");
    return s.substr(b, e - b + 1);
}

Config &Config::instance()
{
    static Config config;
    return config;
}

std::string Config::path()
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    std::string base = xdg && *xdg ? xdg : std::string(home ? home : "/tmp") + "/.config";
    return base + "/nexiloop/shell.conf";
}

void Config::setPathForTesting(std::string path)
{
    m_path = std::move(path);
    m_mtime = -1;
}

void Config::reload()
{
    if (m_path.empty())
        m_path = path();
    struct stat info {};
    const long long mtime = stat(m_path.c_str(), &info) == 0
            ? (long long)info.st_mtim.tv_sec * 1000000000LL + info.st_mtim.tv_nsec
            : 0;
    if (mtime == m_mtime)
        return;
    m_mtime = mtime;
    m_values.clear();
    std::ifstream in(m_path);
    std::string line, section;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        m_values[section + "/" + trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
}

std::string Config::value(const std::string &key, const std::string &fallback)
{
    reload();
    const auto it = m_values.find(key);
    return it == m_values.end() ? fallback : it->second;
}

double Config::number(const std::string &key, double fallback)
{
    const std::string v = value(key);
    if (v.empty())
        return fallback;
    char *end = nullptr;
    const double d = strtod(v.c_str(), &end);
    return end && *end == 0 ? d : fallback;
}

bool Config::flag(const std::string &key, bool fallback)
{
    const std::string v = value(key);
    if (v.empty())
        return fallback;
    return v == "true" || v == "1" || v == "yes" || v == "on";
}

long long Config::revision()
{
    reload();
    return m_mtime;
}

bool writeCupertino(const std::string &file, const std::string &key, const std::string &value)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    const std::string dir = config && *config ? std::string(config) + "/cupertino"
                                              : std::string(home ? home : "") + "/.config/cupertino";
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    const std::string path = dir + "/" + file;
    std::vector<std::string> lines;
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
            lines.push_back(line);
    }
    bool found = false;
    for (std::string &line : lines) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos || line.rfind('#', 0) == 0)
            continue;
        std::string name = line.substr(0, eq);
        name.erase(name.find_last_not_of(" \t") + 1);
        name.erase(0, name.find_first_not_of(" \t"));
        if (name == key) {
            line = key + " = " + value;
            found = true;
        }
    }
    if (!found)
        lines.push_back(key + " = " + value);
    const std::string temporary = path + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        for (const std::string &line : lines)
            out << line << "\n";
        if (!out)
            return false;
    }
    std::filesystem::rename(temporary, path, error);
    return !error;
}

} // namespace cutefish::shell::nexiloop
