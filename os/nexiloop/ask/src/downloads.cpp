#include "downloads.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace ask {

static std::string home()
{
    const char* h = getenv("HOME");
    return h && *h ? h : "/tmp";
}

std::string downloadDir()
{
    // user-dirs.dirs: XDG_DOWNLOAD_DIR="$HOME/Downloads"
    const char* config = getenv("XDG_CONFIG_HOME");
    const std::string file = (config && *config ? std::string(config) : home() + "/.config") + "/user-dirs.dirs";
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        const std::string key = "XDG_DOWNLOAD_DIR=";
        if (line.rfind(key, 0) != 0)
            continue;
        std::string value = line.substr(key.size());
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = value.substr(1, value.size() - 2);
        if (value.rfind("$HOME", 0) == 0)
            value = home() + value.substr(5);
        if (!value.empty() && value.front() == '/' && value != home() && value != home() + "/")
            return value;
    }
    return home() + "/Downloads";
}

static std::string percentDecode(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && std::isxdigit((unsigned char)s[i + 1]) && std::isxdigit((unsigned char)s[i + 2])) {
            out += char(std::stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

std::string safeFileName(const std::string& suggested, const std::string& url)
{
    std::string name = suggested;
    if (name.empty()) {
        std::string path = url;
        if (auto q = path.find_first_of("?#"); q != std::string::npos)
            path.resize(q);
        if (auto scheme = path.find("://"); scheme != std::string::npos) {
            path = path.substr(scheme + 3);
            auto slash = path.find('/');
            path = slash == std::string::npos ? std::string() : path.substr(slash);
        }
        if (auto slash = path.rfind('/'); slash != std::string::npos)
            path = path.substr(slash + 1);
        name = percentDecode(path);
    }
    std::string out;
    for (unsigned char c : name) {
        if (c == '/' || c == '\\' || c < 0x20 || c == 0x7f)
            out += '_';
        else
            out += char(c);
    }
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
    fs::path first = fs::path(dir) / name;
    std::error_code ec;
    if (!fs::exists(first, ec))
        return first.string();
    // "archive.tar.gz" keeps its double extension: "archive (1).tar.gz".
    std::string stem = name, ext;
    for (const char* known : {".tar.gz", ".tar.xz", ".tar.bz2", ".tar.zst"}) {
        const std::string k = known;
        if (name.size() > k.size() && name.compare(name.size() - k.size(), k.size(), k) == 0) {
            stem = name.substr(0, name.size() - k.size());
            ext = k;
            break;
        }
    }
    if (ext.empty()) {
        if (auto dot = name.rfind('.'); dot != std::string::npos && dot > 0) {
            stem = name.substr(0, dot);
            ext = name.substr(dot);
        }
    }
    for (int i = 1;; ++i) {
        fs::path p = fs::path(dir) / (stem + " (" + std::to_string(i) + ")" + ext);
        if (!fs::exists(p, ec))
            return p.string();
    }
}

static const char* stateName(DownloadState s)
{
    switch (s) {
    case DownloadState::Running: return "running";
    case DownloadState::Done: return "done";
    case DownloadState::Failed: return "failed";
    }
    return "failed";
}

std::string Downloads::defaultPath()
{
    const char* data = getenv("XDG_DATA_HOME");
    return (data && *data ? std::string(data) : home() + "/.local/share") + "/nexiloop/ask/downloads.tsv";
}

Downloads::Downloads(std::string path)
    : m_path(path.empty() ? defaultPath() : std::move(path))
{
    load();
}

void Downloads::load()
{
    m_items.clear();
    std::ifstream in(m_path);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream f(line);
        std::string id, state, bytes, total;
        Download d;
        if (!std::getline(f, id, '\t') || !std::getline(f, state, '\t') || !std::getline(f, bytes, '\t')
            || !std::getline(f, total, '\t') || !std::getline(f, d.path, '\t'))
            continue;
        std::getline(f, d.url);
        d.id = std::atoll(id.c_str());
        d.bytes = std::atoll(bytes.c_str());
        d.total = std::atoll(total.c_str());
        // A download still "running" in the file was cut off when Ask last closed.
        d.state = state == "done" ? DownloadState::Done : DownloadState::Failed;
        m_items.push_back(std::move(d));
    }
}

void Downloads::save() const
{
    fs::create_directories(fs::path(m_path).parent_path());
    const std::string tmp = m_path + ".new";
    {
        std::ofstream out(tmp, std::ios::trunc);
        for (const Download& d : m_items)
            out << d.id << '\t' << stateName(d.state) << '\t' << d.bytes << '\t' << d.total << '\t' << d.path << '\t'
                << d.url << '\n';
    }
    std::error_code ec;
    fs::rename(tmp, m_path, ec);
}

int64_t Downloads::start(const std::string& url, const std::string& path, int64_t idMs)
{
    int64_t id = idMs;
    while (find(id))
        ++id;
    Download d;
    d.id = id;
    d.path = path;
    d.url = url;
    for (char& c : d.url)
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    m_items.push_back(std::move(d));
    if (m_items.size() > 500)
        m_items.erase(m_items.begin(), m_items.begin() + long(m_items.size() - 500));
    save();
    return id;
}

void Downloads::progress(int64_t id, int64_t bytes, int64_t total)
{
    for (Download& d : m_items)
        if (d.id == id) {
            d.bytes = bytes;
            d.total = total > 0 ? total : d.total;
        }
    // Not saved on every chunk; the state line is written when the download ends.
}

void Downloads::finish(int64_t id, bool ok)
{
    for (Download& d : m_items)
        if (d.id == id) {
            d.state = ok ? DownloadState::Done : DownloadState::Failed;
            std::error_code ec;
            if (ok) {
                if (auto size = fs::file_size(d.path, ec); !ec)
                    d.bytes = int64_t(size);
                if (d.total <= 0)
                    d.total = d.bytes;
            }
        }
    save();
}

const Download* Downloads::find(int64_t id) const
{
    for (const Download& d : m_items)
        if (d.id == id)
            return &d;
    return nullptr;
}

std::vector<Download> Downloads::list() const
{
    return {m_items.rbegin(), m_items.rend()};
}

void Downloads::clearFinished()
{
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
                                 [](const Download& d) { return d.state != DownloadState::Running; }),
                  m_items.end());
    save();
}

} // namespace ask
