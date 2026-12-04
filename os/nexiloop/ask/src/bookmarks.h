// nexiloop Ask: saved pages, kept in ~/.local/share/nexiloop/ask/bookmarks.tsv
// (seconds since the epoch, URL, title; one bookmark per line, oldest first).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ask {

struct Bookmark
{
    int64_t time = 0;
    std::string url;
    std::string title;
};

class Bookmarks
{
public:
    explicit Bookmarks(std::string path = {});
    static std::string defaultPath();

    bool contains(const std::string& url) const;
    // Adds the page, or removes it when it is already saved. Returns true when it is now saved.
    // about:, data: and empty URLs cannot be saved.
    bool toggle(const std::string& url, const std::string& title, int64_t time);
    void remove(const std::string& url);
    // Newest first.
    std::vector<Bookmark> list() const;
    const std::string& path() const { return m_path; }

private:
    void load();
    void save() const;
    std::string m_path;
    std::vector<Bookmark> m_items;
};

} // namespace ask
