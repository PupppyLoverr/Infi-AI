// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/dock/downloads_stack.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

#include <sys/stat.h>

#include "base/paths.h"
#include "base/process.h"

namespace cutefish::shell::downloads_stack {

namespace fs = std::filesystem;

std::string directory()
{
    return base::paths::userDirectory(base::paths::UserDirectory::Downloads);
}

static bool partial(const std::string &name)
{
    for (const char *suffix : {".part", ".crdownload", ".download", ".tmp"}) {
        const std::string s(suffix);
        if (name.size() > s.size() && name.compare(name.size() - s.size(), s.size(), s) == 0)
            return true;
    }
    return false;
}

std::vector<Item> newest(const std::string &dir, size_t limit)
{
    std::vector<Item> items;
    std::error_code error;
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, error), end;
         !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (name.empty() || name[0] == '.' || partial(name))
            continue;
        struct stat st = {};
        if (::stat(it->path().c_str(), &st) != 0)
            continue;
        items.push_back({it->path().string(), name, (long long)st.st_mtim.tv_sec});
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.name < b.name;
    });
    if (items.size() > limit)
        items.resize(limit);
    return items;
}

bool isEmpty(const std::string &dir)
{
    return newest(dir, 1).empty();
}

void open(const std::string &path)
{
    base::Process::startDetached("xdg-open", {path});
}

} // namespace cutefish::shell::downloads_stack
