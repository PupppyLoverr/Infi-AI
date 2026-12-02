// nexiloop: the Dock's Downloads stack: the newest files in the Downloads folder, beside
// the Trash. Its icon is the newest file's kind (a folder of downloads when it is empty).

#ifndef CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_
#define CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_

#include <cstdint>
#include <string>
#include <vector>

#include "base/file_watcher.h"
#include "base/signal.h"
#include "base/timer.h"

namespace cutefish::shell {

class DownloadsStack
{
public:
    struct Item
    {
        std::string name;
        std::string path;
        int64_t modified = 0;  // ns since the epoch
        bool isDir = false;
    };

    // The XDG download directory (~/.config/user-dirs.dirs), else ~/Downloads.
    static std::string defaultFolder();
    // Newest first, without hidden files or downloads still being written
    // (.part, .crdownload, .download, .tmp), at most `limit`.
    static std::vector<Item> scan(const std::string &folder, size_t limit = kLimit);
    // A theme icon for the newest item: its kind, or the folder's for none.
    static std::string iconFor(const std::vector<Item> &items);

    explicit DownloadsStack(std::string folder = defaultFolder());

    const std::string &folder() const { return m_folder; }
    // The folder is there: the Dock shows the stack only then.
    bool isAvailable() const { return m_available; }
    const std::vector<Item> &items() const { return m_items; }
    const std::string &iconName() const { return m_iconName; }
    void refresh();

    base::Signal<> changed;

    static constexpr size_t kLimit = 12;

private:
    void watch();

    std::string m_folder;
    bool m_available = false;
    std::vector<Item> m_items;
    std::string m_iconName = "folder-download";
    base::FileWatch m_watch;
    // Changes come in bursts while a download is written: read once they settle.
    base::Timer m_settle;
    // A folder made later (or remade) is looked for again now and then.
    base::Timer m_lookAgain;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_DOCK_DOWNLOADS_STACK_H_
