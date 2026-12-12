// SPDX-License-Identifier: BSD-3-Clause
// nexiloop: "Copy Path" of Files: the full path, the name alone or a file:// URI of one or more
// items onto the clipboard (one per line when several).
#pragma once

#include "base/i18n.h"
#include "base/url.h"
#include "ui/clipboard.h"

#include <string>
#include <vector>

namespace fm::pathcopy {

enum class Kind { Path, Name, Uri };

// A file: URL or a plain path, as the absolute path on disk; empty for a URL of another scheme.
inline std::string localPath(const std::string& urlOrPath)
{
    if (urlOrPath.starts_with("file://")) {
        const auto path = cutefish::base::url::toLocalFile(urlOrPath);
        return path ? *path : std::string {};
    }
    if (urlOrPath.starts_with("/"))
        return urlOrPath;
    return {};
}

inline std::string text(const std::vector<std::string>& urlsOrPaths, Kind kind)
{
    std::string out;
    for (const std::string& item : urlsOrPaths) {
        std::string line;
        const std::string path = localPath(item);
        if (path.empty()) {
            line = item;
        } else if (kind == Kind::Path) {
            line = path;
        } else if (kind == Kind::Uri) {
            line = cutefish::base::url::fromLocalFile(path);
        } else {
            std::string trimmed = path;
            while (trimmed.size() > 1 && trimmed.back() == '/')
                trimmed.pop_back();
            const size_t slash = trimmed.find_last_of('/');
            line = trimmed == "/" ? trimmed : (slash == std::string::npos ? trimmed : trimmed.substr(slash + 1));
        }
        if (!out.empty())
            out += '\n';
        out += line;
    }
    return out;
}

inline void copy(const std::vector<std::string>& urlsOrPaths, Kind kind)
{
    const std::string value = text(urlsOrPaths, kind);
    if (!value.empty())
        cutefish::ui::Clipboard::setText(value);
}

} // namespace fm::pathcopy
