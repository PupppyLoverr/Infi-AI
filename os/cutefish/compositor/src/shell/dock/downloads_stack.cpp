// nexiloop: the Dock's Downloads stack (see downloads_stack.h).

#include "shell/dock/downloads_stack.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace cutefish::shell {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

std::string DownloadsStack::defaultFolder()
{
    const char *homeEnv = getenv("HOME");
    const std::string home = homeEnv && *homeEnv ? homeEnv : "/";
    const char *configEnv = getenv("XDG_CONFIG_HOME");
    const std::string config = configEnv && *configEnv ? configEnv : home + "/.config";
    std::ifstream dirs(config + "/user-dirs.dirs");
    for (std::string line; std::getline(dirs, line);) {
        if (!line.starts_with("XDG_DOWNLOAD_DIR="))
            continue;
        std::string value = line.substr(17);
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = value.substr(1, value.size() - 2);
        if (value.starts_with("$HOME"))
            value = home + value.substr(5);
        // "$HOME/" alone means the home folder: no Downloads folder of its own.
        if (!value.empty() && value.front() == '/' && fs::path(value).lexically_normal() != fs::path(home + "/").lexically_normal())
            return value;
    }
    return home + "/Downloads";
}

static std::string lower(std::string s)
{
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<DownloadsStack::Item> DownloadsStack::scan(const std::string &folder, size_t limit)
{
    std::vector<Item> items;
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        Item item;
        item.name = it->path().filename().string();
        const std::string name = lower(item.name);
        if (name.starts_with('.') || name.ends_with(".part") || name.ends_with(".crdownload")
            || name.ends_with(".download") || name.ends_with(".tmp"))
            continue;
        std::error_code statError;
        const auto status = it->symlink_status(statError);
        if (statError)
            continue;
        item.isDir = fs::is_directory(status);
        const auto time = fs::last_write_time(it->path(), statError);
        if (statError)
            continue;
        item.modified = std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count();
        item.path = it->path().string();
        items.push_back(std::move(item));
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.name < b.name;
    });
    if (items.size() > limit)
        items.resize(limit);
    return items;
}

std::string DownloadsStack::iconFor(const std::vector<Item> &items)
{
    if (items.empty())
        return "folder-download";
    const Item &newest = items.front();
    if (newest.isDir)
        return "folder";
    const std::string name = lower(newest.name);
    const size_t dot = name.find_last_of('.');
    const std::string ext = dot == std::string::npos ? std::string() : name.substr(dot + 1);
    static const std::vector<std::pair<std::vector<std::string>, std::string>> kinds = {
            {{"png", "jpg", "jpeg", "gif", "webp", "svg", "heic", "bmp", "tif", "tiff"}, "image-x-generic"},
            {{"pdf"}, "application-pdf"},
            {{"zip", "tar", "gz", "xz", "bz2", "zst", "7z", "rar", "tgz"}, "package-x-generic"},
            {{"deb"}, "application-x-deb"},
            {{"iso", "img", "dmg"}, "application-x-cd-image"},
            {{"mp3", "flac", "ogg", "wav", "m4a", "opus"}, "audio-x-generic"},
            {{"mp4", "mkv", "webm", "mov", "avi"}, "video-x-generic"},
            {{"txt", "md", "log", "csv"}, "text-x-generic"},
            {{"doc", "docx", "odt", "rtf"}, "x-office-document"},
            {{"xls", "xlsx", "ods"}, "x-office-spreadsheet"},
            {{"ppt", "pptx", "odp"}, "x-office-presentation"},
            {{"exe", "msi"}, "application-x-ms-dos-executable"},
            {{"html", "htm"}, "text-html"},
            {{"sh", "py", "js", "json", "c", "cpp", "rs"}, "text-x-script"},
    };
    for (const auto &[extensions, icon] : kinds)
        if (std::find(extensions.begin(), extensions.end(), ext) != extensions.end())
            return icon;
    return "unknown";
}

DownloadsStack::DownloadsStack(std::string folder)
    : m_folder(std::move(folder))
{
    m_settle.setSingleShot(true);
    m_settle.setInterval(400ms);
    m_settle.onTimeout = [this] { refresh(); };
    m_lookAgain.setInterval(30s);
    m_lookAgain.onTimeout = [this] {
        if (!m_watch.isActive())
            refresh();
    };
    m_lookAgain.start();
    refresh();
}

void DownloadsStack::watch()
{
    if (m_watch.isActive() || !m_available)
        return;
    m_watch = base::FileWatch::directory(
            m_folder,
            [this](const std::string &name) {
                if (name.empty())
                    m_watch.reset();  // the folder went: look again
                m_settle.start();
            },
            [this] { m_settle.start(); });
}

void DownloadsStack::refresh()
{
    std::error_code error;
    const bool available = fs::is_directory(m_folder, error);
    std::vector<Item> items = available ? scan(m_folder) : std::vector<Item>();
    std::string icon = iconFor(items);
    const auto same = [](const std::vector<Item> &a, const std::vector<Item> &b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Item &x, const Item &y) {
                   return x.path == y.path && x.modified == y.modified && x.isDir == y.isDir;
               });
    };
    const bool differs = available != m_available || icon != m_iconName || !same(items, m_items);
    m_available = available;
    m_items = std::move(items);
    m_iconName = std::move(icon);
    if (!available)
        m_watch.reset();
    watch();
    if (differs)
        changed();
}

} // namespace cutefish::shell
