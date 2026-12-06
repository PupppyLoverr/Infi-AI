#include "paths.h"
#include "history.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace hifi {

static std::string clean(std::string s)
{
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    return s;
}

static std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

std::string History::defaultPath()
{
    return dataFile("history.tsv");
}

History::History(std::string path)
    : m_path(path.empty() ? defaultPath() : std::move(path))
{
    load();
}

void History::load()
{
    m_visits.clear();
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        Visit v;
        std::string time;
        if (!std::getline(fields, time, '\t') || !std::getline(fields, v.url, '\t'))
            continue;
        std::getline(fields, v.title);
        v.time = std::atoll(time.c_str());
        if (!v.url.empty())
            m_visits.push_back(std::move(v));
    }
}

void History::save() const
{
    std::filesystem::create_directories(std::filesystem::path(m_path).parent_path());
    std::ofstream out(m_path, std::ios::trunc);
    for (const Visit& v : m_visits)
        out << v.time << '\t' << v.url << '\t' << v.title << '\n';
}

void History::record(const std::string& url, const std::string& title, int64_t time)
{
    if (url.empty() || url.rfind("about:", 0) == 0 || url.rfind("data:", 0) == 0)
        return;
    const std::string u = clean(url), t = clean(title);
    if (!m_visits.empty() && m_visits.back().url == u) {
        if (t.empty() || m_visits.back().title == t)
            return;
        m_visits.back().title = t;
    } else {
        m_visits.push_back({time, u, t});
        // Keep the file small: the newest 5000 visits.
        if (m_visits.size() > 5000)
            m_visits.erase(m_visits.begin(), m_visits.begin() + long(m_visits.size() - 5000));
    }
    save();
}

std::vector<Visit> History::recent(size_t limit) const
{
    return search({}, limit);
}

std::vector<Visit> History::search(const std::string& text, size_t limit) const
{
    std::vector<Visit> out;
    std::set<std::string> seen;
    const std::string key = lower(text);
    for (auto it = m_visits.rbegin(); it != m_visits.rend() && out.size() < limit; ++it) {
        if (!seen.insert(it->url).second)
            continue;
        if (!key.empty() && lower(it->url).find(key) == std::string::npos
            && lower(it->title).find(key) == std::string::npos)
            continue;
        out.push_back(*it);
    }
    return out;
}

void History::remove(const std::string& url)
{
    const size_t before = m_visits.size();
    m_visits.erase(std::remove_if(m_visits.begin(), m_visits.end(), [&](const Visit& v) { return v.url == url; }), m_visits.end());
    if (m_visits.size() != before)
        save();
}

void History::clear()
{
    m_visits.clear();
    std::error_code ec;
    std::filesystem::remove(m_path, ec);
}

} // namespace hifi
