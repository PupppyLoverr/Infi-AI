#include "library.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace ask {

static std::string dataFile(const char* name)
{
    const char* data = getenv("XDG_DATA_HOME");
    const char* home = getenv("HOME");
    const std::string base = data && *data ? std::string(data) : std::string(home ? home : "/tmp") + "/.local/share";
    return base + "/nexiloop/ask/" + name;
}

static std::string clean(std::string s)
{
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    return s;
}

static std::vector<Visit> readTsv(const std::string& path)
{
    std::vector<Visit> out;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        std::istringstream f(line);
        Visit v;
        std::string time;
        if (!std::getline(f, time, '\t') || !std::getline(f, v.url, '\t'))
            continue;
        std::getline(f, v.title);
        v.time = std::atoll(time.c_str());
        if (!v.url.empty())
            out.push_back(std::move(v));
    }
    return out;
}

static void writeTsv(const std::string& path, const std::vector<Visit>& items, std::ios::openmode mode = std::ios::trunc)
{
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    std::ofstream out(path, mode);
    for (const Visit& v : items)
        out << v.time << '\t' << v.url << '\t' << v.title << '\n';
}

// ---- Bookmarks ----

std::string Bookmarks::defaultPath() { return dataFile("bookmarks.tsv"); }

Bookmarks::Bookmarks(std::string path)
    : m_path(path.empty() ? defaultPath() : std::move(path))
    , m_items(readTsv(m_path))
{
}

bool Bookmarks::contains(const std::string& url) const
{
    return std::any_of(m_items.begin(), m_items.end(), [&](const Visit& v) { return v.url == url; });
}

bool Bookmarks::toggle(const std::string& url, const std::string& title, int64_t time)
{
    if (url.empty() || url.rfind("about:", 0) == 0)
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
    std::erase_if(m_items, [&](const Visit& v) { return v.url == url; });
    save();
}

std::vector<Visit> Bookmarks::list() const { return {m_items.rbegin(), m_items.rend()}; }

void Bookmarks::save() const { writeTsv(m_path, m_items); }

// ---- Downloads ----

std::string downloadDir()
{
    const char* home = getenv("HOME");
    const std::string h = home ? home : "/tmp";
    const char* config = getenv("XDG_CONFIG_HOME");
    std::ifstream in((config && *config ? std::string(config) : h + "/.config") + "/user-dirs.dirs");
    for (std::string line; std::getline(in, line);) {
        const std::string key = "XDG_DOWNLOAD_DIR=\"";
        if (line.rfind(key, 0) != 0 || line.back() != '"')
            continue;
        std::string v = line.substr(key.size(), line.size() - key.size() - 1);
        if (v.rfind("$HOME", 0) == 0)
            v = h + v.substr(5);
        if (!v.empty() && v[0] == '/' && v != h && v != h + "/")
            return v;
    }
    return h + "/Downloads";
}

std::string safeFileName(const std::string& suggested)
{
    std::string name = suggested;
    if (const auto slash = name.find_last_of("/\\"); slash != std::string::npos)
        name = name.substr(slash + 1);
    std::string out;
    for (unsigned char c : name)
        if (c >= 0x20 && c != 0x7f)
            out += char(c);
    while (!out.empty() && (out.front() == '.' || out.front() == ' '))
        out.erase(out.begin());
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    if (out.size() > 200)
        out.resize(200);
    return out.empty() ? "download" : out;
}

std::string uniquePath(const std::string& dir, const std::string& name)
{
    fs::path p = fs::path(dir) / name;
    if (!fs::exists(p))
        return p.string();
    const fs::path stem = fs::path(name).stem(), ext = fs::path(name).extension();
    for (int i = 2;; ++i) {
        p = fs::path(dir) / (stem.string() + " (" + std::to_string(i) + ")" + ext.string());
        if (!fs::exists(p))
            return p.string();
    }
}

std::string Downloads::defaultPath() { return dataFile("downloads.tsv"); }

Downloads::Downloads(std::string path)
    : m_path(path.empty() ? defaultPath() : std::move(path))
    , m_items(readTsv(m_path))
{
}

void Downloads::record(const std::string& file, const std::string& source, int64_t time)
{
    Visit v {time, clean(file), clean(source)};
    m_items.push_back(v);
    writeTsv(m_path, {v}, std::ios::app);
}

std::vector<Visit> Downloads::recent(size_t limit) const
{
    std::vector<Visit> out;
    for (auto it = m_items.rbegin(); it != m_items.rend() && out.size() < limit; ++it)
        out.push_back({it->time, it->url, fs::path(it->url).filename().string()});
    return out;
}

void Downloads::clear()
{
    m_items.clear();
    std::error_code ec;
    fs::remove(m_path, ec);
}

} // namespace ask
