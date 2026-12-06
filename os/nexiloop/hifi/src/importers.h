// Hi-Fi: bringing things over from another browser.
//
//   Chrome, Chromium, Brave, Edge, Vivaldi: Bookmarks (JSON) and History (SQLite)
//   Firefox, Zen, LibreWolf, Floorp: places.sqlite (bookmarks and history)
//   Arc: StorableSidebar.json (spaces, pinned tabs in folders, open tabs)
//
// The browser's own files are copied first and read from the copy, so a running browser is
// not disturbed and its lock does not stop us.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hifi {

struct ImportedBookmark
{
    std::string url, title, folder;  // folder: "Bookmarks bar / Work"
};
struct ImportedVisit
{
    std::string url, title;
    int64_t time = 0;  // seconds since the epoch
};
struct ImportedItem
{
    std::string title, url;          // a tab; a folder has no url
    std::vector<ImportedItem> children;
    bool folder() const { return url.empty(); }
};
struct ImportedSpace
{
    std::string name, icon;
    std::vector<ImportedItem> pinned;
    std::vector<ImportedItem> tabs;
};
struct ImportResult
{
    std::vector<ImportedBookmark> bookmarks;
    std::vector<ImportedVisit> history;
    std::vector<ImportedSpace> spaces;
    std::string error;
};

struct ImportSource
{
    std::string browser;   // "chrome", "firefox", "zen", "arc", …
    std::string label;     // "Google Chrome — Default"
    std::string kind;      // "chromium", "places", "arc"
    std::string path;      // the profile folder, or the Arc file
};

// Profiles found under the home folder (and Arc files in Downloads or ~/.config/Arc).
std::vector<ImportSource> findImportSources(const std::string& home = {});

ImportResult importChromium(const std::string& profileDir, size_t maxHistory = 5000);
ImportResult importPlaces(const std::string& profileDir, size_t maxHistory = 5000);
ImportResult importArc(const std::string& sidebarJson);
ImportResult importFrom(const ImportSource& source, size_t maxHistory = 5000);

// Chromium's times: microseconds since 1601-01-01.
int64_t chromeTimeToUnix(int64_t micros);

} // namespace hifi
