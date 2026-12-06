// Hi-Fi: where downloads go (~/Downloads, or XDG_DOWNLOAD_DIR) and the record of them,
// kept in ~/.local/share/hi-fi/downloads.tsv (start time, state, bytes, path, URL).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

enum class DownloadState { Running, Done, Failed };

struct Download
{
    int64_t id = 0;     // start time in milliseconds; unique within the file
    DownloadState state = DownloadState::Running;
    int64_t bytes = 0;  // written so far
    int64_t total = 0;  // expected size, 0 when unknown
    std::string path;
    std::string url;
};

// The folder downloads go to: XDG_DOWNLOAD_DIR from user-dirs.dirs, else ~/Downloads.
std::string downloadDir();
// A safe file name from the server's suggestion, or the last part of the URL, or "download".
// Path separators, control characters and leading dots are removed.
std::string safeFileName(const std::string& suggested, const std::string& url);
// `dir`/`name`, or "name (1).ext", "name (2).ext", … when that file exists already.
std::string uniquePath(const std::string& dir, const std::string& name);

class Downloads
{
public:
    explicit Downloads(std::string path = {});
    static std::string defaultPath();

    int64_t start(const std::string& url, const std::string& path, int64_t idMs);
    void progress(int64_t id, int64_t bytes, int64_t total);
    void finish(int64_t id, bool ok);
    const Download* find(int64_t id) const;
    // Newest first.
    std::vector<Download> list() const;
    // Forget finished and failed downloads (the files stay).
    void clearFinished();
    void save() const;  // progress is kept in memory until this

private:
    void load();
    std::string m_path;
    std::vector<Download> m_items;
};

} // namespace hifi
