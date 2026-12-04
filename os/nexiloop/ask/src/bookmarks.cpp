#include "bookmarks.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ask {

static std::string clean(std::string s)
{
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    return s;
}

std::string Bookmarks::defaultPath()
{
    const char* data = getenv("XDG_DATA_HOME");
    const char* home = getenv("HOME");
    const std::string base = data && *data ? std::string(data) : std::string(home ? home : "/tmp") + "/.local/share";
    return base + "/nexiloop/ask/bookmarks.tsv";
}

Bookmarks::Bookmarks(std::string path)
    : m_path(path.empty() ? defaultPath() : std::move(path))
{
    load();
}

void Bookmarks::load()
{
    m_items.clear();
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        Bookmark b;
        std::string time;
        if (!std::getline(fields, time, '\t') || !std::getline(fields, b.url, '\t'))
            continue;
        std::getline(fields, b.title);
        b.time = std::atoll(time.c_str());
        if (!b.url.empty() && !contains(b.url))
            m_items.push_back(std::move(b));
    }
}

void Bookmarks::save() const
{
    std::filesystem::create_directories(std::filesystem::path(m_path).parent_path());
    const std::string tmp = m_path + ".new";
    {
        std::ofstream out(tmp, std::ios::trunc);
        for (const Bookmark& b : m_items)
            out << b.time << '\t' << b.url << '\t' << b.title << '\n';
    }
    std::error_code ec;
    std::filesystem::rename(tmp, m_path, ec);
}

bool Bookmarks::contains(const std::string& url) const
{
    const std::string u = clean(url);
    return std::any_of(m_items.begin(), m_items.end(), [&](const Bookmark& b) { return b.url == u; });
}

bool Bookmarks::toggle(const std::string& url, const std::string& title, int64_t time)
{
    if (url.empty() || url.rfind("about:", 0) == 0 || url.rfind("data:", 0) == 0)
        return false;
    if (contains(url)) {
        remove(url);
        return false;
    }
    m_items.push_back({time, clean(url), clean(title)});
    save();
    return true;
}

void Bookmarks::remove(const std::string& url)
{
    const std::string u = clean(url);
    const auto before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&](const Bookmark& b) { return b.url == u; }),
                  m_items.end());
    if (m_items.size() != before)
        save();
}

std::vector<Bookmark> Bookmarks::list() const
{
    return {m_items.rbegin(), m_items.rend()};
}

} // namespace ask
