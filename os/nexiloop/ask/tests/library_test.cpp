// Bookmarks and downloads (plan P5: Ask downloads and bookmarks).
#include "library.h"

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

int main()
{
    namespace fs = std::filesystem;
    const std::string dir = fs::temp_directory_path() / ("ask-lib-" + std::to_string(getpid()));
    fs::create_directories(dir);
    {
        ask::Bookmarks b(dir + "/bookmarks.tsv");
        EXPECT(b.toggle("https://example.com/", "Example", 1));
        EXPECT(b.toggle("https://debian.org/", "Debian\tProject", 2));
        EXPECT(!b.toggle("about:blank", "", 3));
        EXPECT(b.contains("https://example.com/"));
        ask::Bookmarks again(dir + "/bookmarks.tsv"); // persisted
        EXPECT(again.list().size() == 2);
        EXPECT(again.list().front().url == "https://debian.org/");
        EXPECT(again.list().front().title == "Debian Project");
        EXPECT(!again.toggle("https://example.com/", "Example", 4)); // second press removes it
        EXPECT(ask::Bookmarks(dir + "/bookmarks.tsv").list().size() == 1);
    }
    {
        EXPECT(ask::safeFileName("../../etc/passwd") == "passwd");
        EXPECT(ask::safeFileName(".bashrc") == "bashrc");
        EXPECT(ask::safeFileName("a\nb.pdf") == "ab.pdf");
        EXPECT(ask::safeFileName("") == "download");
        EXPECT(ask::safeFileName("C:\\x\\report.pdf") == "report.pdf");
        std::ofstream(dir + "/report.pdf") << "x";
        EXPECT(ask::uniquePath(dir, "report.pdf") == dir + "/report (2).pdf");
        EXPECT(ask::uniquePath(dir, "new.txt") == dir + "/new.txt");

        setenv("HOME", dir.c_str(), 1);
        setenv("XDG_CONFIG_HOME", (dir + "/cfg").c_str(), 1);
        EXPECT(ask::downloadDir() == dir + "/Downloads");
        fs::create_directories(dir + "/cfg");
        std::ofstream(dir + "/cfg/user-dirs.dirs") << "XDG_DOWNLOAD_DIR=\"$HOME/Telechargements\"\n";
        EXPECT(ask::downloadDir() == dir + "/Telechargements");

        ask::Downloads d(dir + "/downloads.tsv");
        d.record(dir + "/report.pdf", "https://example.com/report.pdf", 10);
        d.record(dir + "/b.zip", "https://example.com/b.zip", 11);
        auto r = ask::Downloads(dir + "/downloads.tsv").recent();
        EXPECT(r.size() == 2);
        EXPECT(r.front().title == "b.zip");
        d.clear();
        EXPECT(ask::Downloads(dir + "/downloads.tsv").recent().empty());
    }
    fs::remove_all(dir);
    std::printf("%d passed, %d failed\n", passed, failures);
    return failures ? 1 : 0;
}
