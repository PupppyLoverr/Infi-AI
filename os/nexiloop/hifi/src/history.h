// Hi-Fi: the pages visited, kept in ~/.local/share/hi-fi/history.tsv
// (seconds since the epoch, URL, title; one visit per line, newest last).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

struct Visit
{
    int64_t time = 0;
    std::string url;
    std::string title;
};

class History
{
public:
    // The default file when path is empty.
    explicit History(std::string path = {});
    static std::string defaultPath();

    // A page shown: a new line, or the last line's title updated when it is the same page.
    // about:, data: and empty URLs are not kept.
    void record(const std::string& url, const std::string& title, int64_t time);
    // Newest first, one entry per URL, at most `limit`.
    std::vector<Visit> recent(size_t limit = 200) const;
    // Entries whose URL or title holds `text` (case-insensitive), newest first.
    std::vector<Visit> search(const std::string& text, size_t limit = 50) const;
    void clear();
    // Forgets every visit to `url`.
    void remove(const std::string& url);
    const std::string& path() const { return m_path; }

private:
    void load();
    void save() const;
    std::string m_path;
    std::vector<Visit> m_visits;
};

} // namespace hifi
