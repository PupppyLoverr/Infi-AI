// nexiloop Ask: bookmarks and downloads.
//   Bookmarks: ~/.local/share/nexiloop/ask/bookmarks.tsv (seconds, URL, title; oldest first).
//   Downloads: files go to the XDG download folder (~/Downloads unless user-dirs.dirs says
//   otherwise), which the Dock's Downloads stack shows; each finished one is listed in
//   ~/.local/share/nexiloop/ask/downloads.tsv (seconds, path, source URL; newest last).
#pragma once
#include <cstdint>
#include "history.h"

namespace ask {

class Bookmarks
{
public:
    explicit Bookmarks(std::string path = {});
    static std::string defaultPath();
    bool contains(const std::string& url) const;
    // Adds the page, or removes it when it is already there; true when it is now bookmarked.
    bool toggle(const std::string& url, const std::string& title, int64_t time);
    void remove(const std::string& url);
    // Newest first.
    std::vector<Visit> list() const;

private:
    void save() const;
    std::string m_path;
    std::vector<Visit> m_items;
};

// The download folder: XDG_DOWNLOAD_DIR from ~/.config/user-dirs.dirs, else ~/Downloads.
std::string downloadDir();
// A safe file name from the server's suggestion (no path parts, no control characters, not
// hidden); "download" when nothing is left.
std::string safeFileName(const std::string& suggested);
// dir/name, or dir/"name (2).ext" ... when that file exists.
std::string uniquePath(const std::string& dir, const std::string& name);

class Downloads
{
public:
    explicit Downloads(std::string path = {});
    static std::string defaultPath();
    void record(const std::string& file, const std::string& source, int64_t time);
    // Newest first; `title` is the file name, `url` the file's path.
    std::vector<Visit> recent(size_t limit = 100) const;
    void clear();

private:
    std::string m_path;
    std::vector<Visit> m_items; // time, path, source (in title until listed)
};

} // namespace ask
