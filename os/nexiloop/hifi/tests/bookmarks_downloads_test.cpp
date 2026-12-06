#include "bookmarks.h"
#include "downloads.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

static int failures = 0, passed = 0;
#define EXPECT(c)                                                                                                     \
    do {                                                                                                               \
        if (c)                                                                                                         \
            ++passed;                                                                                                  \
        else {                                                                                                         \
            ++failures;                                                                                                \
            std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                           \
        }                                                                                                              \
    } while (0)

namespace fs = std::filesystem;

int main()
{
    const std::string dir = fs::temp_directory_path() / ("ask-bd-test-" + std::to_string(getpid()));
    fs::create_directories(dir);

    // Bookmarks: toggle on, toggle off, kept across restarts, newest first, nothing for about:.
    {
        hifi::Bookmarks b(dir + "/bookmarks.tsv");
        EXPECT(b.toggle("https://example.com/", "Example\tDomain", 10));
        EXPECT(b.toggle("https://debian.org/", "Debian", 11));
        EXPECT(!b.toggle("about:blank", "", 12));
        EXPECT(b.contains("https://example.com/"));
        EXPECT(b.list().size() == 2 && b.list().front().url == "https://debian.org/");
        EXPECT(b.list().back().title == "Example Domain");
    }
    {
        hifi::Bookmarks b(dir + "/bookmarks.tsv");
        EXPECT(b.list().size() == 2);
        EXPECT(!b.toggle("https://example.com/", "", 13));  // saved, so this removes it
        EXPECT(!b.contains("https://example.com/"));
        b.remove("https://debian.org/");
        EXPECT(b.list().empty());
    }
    EXPECT(hifi::Bookmarks(dir + "/bookmarks.tsv").list().empty());

    // File names: the server's name, else the URL's, never a path or a hidden file.
    EXPECT(hifi::safeFileName("report.pdf", "https://x/y") == "report.pdf");
    EXPECT(hifi::safeFileName("", "https://cdn.example.com/files/HexFiend%202.18.dmg?sig=1") == "HexFiend 2.18.dmg");
    EXPECT(hifi::safeFileName("../../.bashrc", "") == "_.._.bashrc");
    EXPECT(hifi::safeFileName(".hidden", "") == "hidden");
    EXPECT(hifi::safeFileName("", "https://example.com/") == "download");
    EXPECT(hifi::safeFileName("", "https://example.com") == "download");

    // Unique paths: "name (1).ext", and double extensions kept whole.
    const std::string dl = dir + "/Downloads";
    fs::create_directories(dl);
    EXPECT(hifi::uniquePath(dl, "a.zip") == dl + "/a.zip");
    std::ofstream(dl + "/a.zip") << "x";
    EXPECT(hifi::uniquePath(dl, "a.zip") == dl + "/a (1).zip");
    std::ofstream(dl + "/a (1).zip") << "x";
    EXPECT(hifi::uniquePath(dl, "a.zip") == dl + "/a (2).zip");
    std::ofstream(dl + "/src.tar.gz") << "x";
    EXPECT(hifi::uniquePath(dl, "src.tar.gz") == dl + "/src (1).tar.gz");
    std::ofstream(dl + "/README") << "x";
    EXPECT(hifi::uniquePath(dl, "README") == dl + "/README (1)");

    // The download folder: user-dirs.dirs when set, ~/Downloads otherwise.
    setenv("HOME", dir.c_str(), 1);
    setenv("XDG_CONFIG_HOME", (dir + "/config").c_str(), 1);
    EXPECT(hifi::downloadDir() == dir + "/Downloads");
    fs::create_directories(dir + "/config");
    std::ofstream(dir + "/config/user-dirs.dirs") << "# comment\nXDG_DOWNLOAD_DIR=\"$HOME/Téléchargements\"\n";
    EXPECT(hifi::downloadDir() == dir + "/Téléchargements");
    std::ofstream(dir + "/config/user-dirs.dirs", std::ios::trunc) << "XDG_DOWNLOAD_DIR=\"$HOME/\"\n";
    EXPECT(hifi::downloadDir() == dir + "/Downloads");  // the home folder itself is not used

    // The record: start, progress, finish; an unfinished one reads back as failed.
    {
        hifi::Downloads d(dir + "/downloads.tsv");
        const int64_t a = d.start("https://x/a.zip", dl + "/a.zip", 1000);
        const int64_t b = d.start("https://x/b.iso", dl + "/b.iso", 1000);  // same millisecond: still unique
        EXPECT(a != b);
        d.progress(b, 50, 100);
        EXPECT(d.find(b)->bytes == 50 && d.find(b)->total == 100);
        d.finish(a, true);
        EXPECT(d.find(a)->state == hifi::DownloadState::Done && d.find(a)->bytes == 1);  // the real file size
        EXPECT(d.list().front().id == b);
    }
    {
        hifi::Downloads d(dir + "/downloads.tsv");
        EXPECT(d.list().size() == 2);
        EXPECT(d.list().front().state == hifi::DownloadState::Failed);
        EXPECT(d.list().back().state == hifi::DownloadState::Done);
        d.clearFinished();
        EXPECT(d.list().empty());
    }

    fs::remove_all(dir);
    std::printf("%d passed, %d failed\n", passed, failures);
    return failures ? 1 : 0;
}
