// SPDX-License-Identifier: BSD-3-Clause

#include "core/tags.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace fm::tags {

static constexpr char kAttribute[] = "user.xdg.tags";

static std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

const std::vector<TagColor>& colors()
{
    static const std::vector<TagColor> list = {
        {"Red", 0xff, 0x45, 0x3a},    {"Orange", 0xff, 0x9f, 0x0a}, {"Yellow", 0xff, 0xd6, 0x0a},
        {"Green", 0x30, 0xd1, 0x58},  {"Blue", 0x0a, 0x84, 0xff},   {"Purple", 0xbf, 0x5a, 0xf2},
        {"Gray", 0x98, 0x98, 0x9d},
    };
    return list;
}

// The named tags Files offers by default (ref-27), each with its colour.
static const std::vector<TagColor>& namedColors()
{
    static const std::vector<TagColor> list = {
        {"Work", 0xff, 0x6b, 0x6b},    {"Important", 0xff, 0x2d, 0x95}, {"Project", 0xff, 0x9f, 0x0a},
        {"Design", 0xbf, 0x5a, 0xf2},  {"Family", 0x30, 0xd1, 0xb0},    {"Trips", 0xff, 0x45, 0x3a},
        {"Finance", 0x32, 0xad, 0xe6},
    };
    return list;
}

TagColor colorOf(const std::string& tag)
{
    const std::string key = lower(tag);
    for (const TagColor& color : namedColors()) {
        if (lower(color.name) == key)
            return color;
    }
    for (const TagColor& color : colors()) {
        if (lower(color.name) == key)
            return color;
    }
    return {tag.c_str(), 0x98, 0x98, 0x9d};
}

bool isTagUrl(const std::string& url)
{
    return url.rfind(kScheme, 0) == 0;
}

std::string tagOfUrl(const std::string& url)
{
    if (!isTagUrl(url))
        return {};
    std::string tag = url.substr(sizeof(kScheme) - 1);
    while (!tag.empty() && tag.front() == '/')
        tag.erase(tag.begin());
    return tag;
}

std::string urlOfTag(const std::string& tag)
{
    return std::string(kScheme) + tag;
}

std::vector<std::string> parse(const std::string& value)
{
    std::vector<std::string> result;
    size_t start = 0;
    while (start <= value.size()) {
        size_t end = value.find(',', start);
        if (end == std::string::npos)
            end = value.size();
        std::string part = value.substr(start, end - start);
        const size_t first = part.find_first_not_of(" \t\n");
        const size_t last = part.find_last_not_of(" \t\n");
        part = first == std::string::npos ? std::string() : part.substr(first, last - first + 1);
        if (!part.empty() && !has(result, part))
            result.push_back(part);
        start = end + 1;
    }
    return result;
}

std::string format(const std::vector<std::string>& tags)
{
    std::string out;
    for (const std::string& tag : tags) {
        if (!out.empty())
            out += ',';
        out += tag;
    }
    return out;
}

std::vector<std::string> read(const std::string& path)
{
    char buffer[1024];
    const ssize_t size = ::lgetxattr(path.c_str(), kAttribute, buffer, sizeof buffer);
    if (size <= 0)
        return {};
    return parse(std::string(buffer, size_t(size)));
}

bool write(const std::string& path, const std::vector<std::string>& tags)
{
    if (tags.empty())
        return ::lremovexattr(path.c_str(), kAttribute) == 0 || errno == ENODATA;
    const std::string value = format(tags);
    return ::lsetxattr(path.c_str(), kAttribute, value.data(), value.size(), 0) == 0;
}

bool has(const std::vector<std::string>& tags, const std::string& tag)
{
    const std::string key = lower(tag);
    return std::any_of(tags.begin(), tags.end(), [&](const std::string& t) { return lower(t) == key; });
}

bool toggle(const std::string& path, const std::string& tag)
{
    std::vector<std::string> current = read(path);
    if (has(current, tag)) {
        const std::string key = lower(tag);
        current.erase(std::remove_if(current.begin(), current.end(),
                                     [&](const std::string& t) { return lower(t) == key; }),
                      current.end());
    } else {
        current.push_back(tag);
        // A new name joins the sidebar's named tags (colours are always there).
        if (write(path, current)) {
            remember(tag);
            return true;
        }
        return false;
    }
    return write(path, current);
}

std::string namedFile()
{
    const char* data = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    const std::string base = data && *data ? std::string(data) : std::string(home ? home : "/tmp") + "/.local/share";
    return base + "/nexiloop/files/tags";
}

bool isColor(const std::string& tag)
{
    const std::string key = lower(tag);
    return std::any_of(colors().begin(), colors().end(), [&](const TagColor& c) { return lower(c.name) == key; });
}

static std::vector<std::string> readNamed(bool* exists)
{
    std::ifstream in(namedFile());
    *exists = bool(in);
    std::vector<std::string> list;
    std::string line;
    while (std::getline(in, line)) {
        const std::vector<std::string> one = parse(line);  // trimmed; a line is one tag
        if (one.size() == 1 && !isColor(one.front()) && !has(list, one.front()))
            list.push_back(one.front());
    }
    return list;
}

static bool writeNamed(const std::vector<std::string>& list)
{
    const std::filesystem::path file = namedFile();
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    const std::filesystem::path tmp = file.string() + ".new";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out)
            return false;
        for (const std::string& tag : list)
            out << tag << '\n';
        if (!out.flush())
            return false;
    }
    std::filesystem::rename(tmp, file, ec);
    return !ec;
}

std::vector<std::string> named()
{
    bool exists = false;
    std::vector<std::string> list = readNamed(&exists);
    if (exists)
        return list;
    for (const TagColor& c : namedColors())
        list.push_back(c.name);
    return list;
}

bool remember(const std::string& tag)
{
    const std::vector<std::string> one = parse(tag);
    if (one.size() != 1 || one.front() != tag || isColor(tag) || tag.find('\n') != std::string::npos)
        return false;
    std::vector<std::string> list = named();
    if (has(list, tag))
        return false;
    list.push_back(tag);
    if (!writeNamed(list))
        return false;
    namedChanged().emit();
    return true;
}

bool forget(const std::string& tag)
{
    std::vector<std::string> list = named();
    const std::string key = lower(tag);
    const auto before = list.size();
    list.erase(std::remove_if(list.begin(), list.end(), [&](const std::string& t) { return lower(t) == key; }),
               list.end());
    if (list.size() == before || !writeNamed(list))
        return false;
    namedChanged().emit();
    return true;
}

cutefish::base::Signal<>& namedChanged()
{
    static cutefish::base::Signal<> signal;
    return signal;
}

std::vector<std::string> find(const std::string& root, const std::string& tag, int maxDepth, size_t maxFound)
{
    std::vector<std::string> found;
    std::deque<std::pair<std::string, int>> folders {{root, 0}};
    while (!folders.empty() && found.size() < maxFound) {
        const auto [folder, depth] = folders.front();
        folders.pop_front();
        DIR* dir = ::opendir(folder.c_str());
        if (!dir)
            continue;
        while (dirent* entry = ::readdir(dir)) {
            const std::string name = entry->d_name;
            if (name.empty() || name[0] == '.')
                continue;
            const std::string path = folder + (folder.ends_with('/') ? "" : "/") + name;
            bool isDir = entry->d_type == DT_DIR;
            if (entry->d_type == DT_UNKNOWN) {
                struct stat st;
                isDir = ::lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
            }
            if (has(read(path), tag)) {
                found.push_back(path);
                if (found.size() >= maxFound)
                    break;
            }
            if (isDir && depth + 1 < maxDepth)
                folders.emplace_back(path, depth + 1);
        }
        ::closedir(dir);
    }
    std::sort(found.begin(), found.end());
    return found;
}

} // namespace fm::tags
