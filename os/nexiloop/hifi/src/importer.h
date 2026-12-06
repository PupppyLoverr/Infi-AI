// Hi-Fi: bookmarks, and bringing bookmarks and history over from Firefox and Chromium-family
// browsers. Saved passwords are not read: both browsers keep them encrypted with a key Hi-Fi
// has no business asking for.
#pragma once
#include <string>
#include <vector>

#include "history.h"

namespace hifi {

struct Bookmark
{
    std::string title;
    std::string url;
    std::string folder;
};

// ~/.local/share/nexiloop/hifi/bookmarks.json
class BookmarkStore
{
public:
    explicit BookmarkStore(std::string path = {});
    const std::vector<Bookmark>& all() const { return m_bookmarks; }
    bool has(const std::string& url) const;
    // False when the address is already kept.
    bool add(const Bookmark& bookmark);
    bool remove(const std::string& url);
    void save() const;

private:
    std::string m_path;
    std::vector<Bookmark> m_bookmarks;
};

struct ImportSource
{
    std::string browser;    // "Firefox", "Chromium", "Google Chrome", "Brave", "Microsoft Edge", "Vivaldi"
    std::string profile;    // the profile directory
    bool firefox = false;
};

std::vector<ImportSource> findImportSources(const std::string& home);
std::vector<Bookmark> readBookmarks(const ImportSource& source);
std::vector<Visit> readHistory(const ImportSource& source, size_t limit = 2000);
// Chromium's "Bookmarks" file.
std::vector<Bookmark> parseChromiumBookmarks(const std::string& json);

struct ImportResult
{
    size_t bookmarks = 0;
    size_t visits = 0;
};
ImportResult importFrom(const ImportSource& source, BookmarkStore& bookmarks, History& history);

} // namespace hifi
