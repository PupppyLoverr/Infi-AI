#include "importers.h"

#include <sqlite3.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

#include "base/json.h"
#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;
namespace fs = std::filesystem;

namespace {
std::string readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool usableUrl(const std::string& url)
{
    return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0 || url.rfind("file://", 0) == 0;
}

// A database is copied (with its write-ahead log) and opened read-only from the copy.
class Db
{
public:
    explicit Db(const std::string& path)
    {
        std::error_code ec;
        if (!fs::exists(path, ec))
            return;
        m_dir = fs::temp_directory_path(ec).string() + "/hifi-import-" + std::to_string(getpid()) + "-" +
                std::to_string(++counter());
        fs::create_directories(m_dir, ec);
        const std::string copy = m_dir + "/db";
        fs::copy_file(path, copy, fs::copy_options::overwrite_existing, ec);
        if (ec)
            return;
        for (const char* side : {"-wal", "-shm"})
            if (fs::exists(path + side, ec))
                fs::copy_file(path + side, copy + side, fs::copy_options::overwrite_existing, ec);
        if (sqlite3_open_v2(copy.c_str(), &m_db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK) {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
    }
    ~Db()
    {
        if (m_db)
            sqlite3_close(m_db);
        std::error_code ec;
        if (!m_dir.empty())
            fs::remove_all(m_dir, ec);
    }
    bool ok() const { return m_db != nullptr; }
    // Each row's columns as text.
    bool query(const std::string& sql, const std::function<void(const std::vector<std::string>&)>& row)
    {
        sqlite3_stmt* st = nullptr;
        if (!m_db || sqlite3_prepare_v2(m_db, sql.c_str(), -1, &st, nullptr) != SQLITE_OK)
            return false;
        const int n = sqlite3_column_count(st);
        while (sqlite3_step(st) == SQLITE_ROW) {
            std::vector<std::string> cols;
            for (int i = 0; i < n; ++i) {
                const unsigned char* t = sqlite3_column_text(st, i);
                cols.push_back(t ? reinterpret_cast<const char*>(t) : "");
            }
            row(cols);
        }
        sqlite3_finalize(st);
        return true;
    }
    std::string error() const { return m_db ? sqlite3_errmsg(m_db) : "cannot open the database"; }
private:
    static int& counter()
    {
        static int n = 0;
        return n;
    }
    sqlite3* m_db = nullptr;
    std::string m_dir;
};

int64_t toInt(const std::string& s)
{
    try {
        return s.empty() ? 0 : std::stoll(s);
    } catch (...) {
        return 0;
    }
}

void chromeFolder(const Value& node, const std::string& path, std::vector<ImportedBookmark>& out)
{
    const std::string type = node["type"].toString();
    if (type == "url") {
        const std::string url = node["url"].toString();
        if (usableUrl(url))
            out.push_back({url, node["name"].toString(), path});
        return;
    }
    const std::string name = node["name"].toString();
    const std::string here = path.empty() ? name : (name.empty() ? path : path + " / " + name);
    for (const Value& c : node["children"].toArray())
        chromeFolder(c, here, out);
}
} // namespace

int64_t chromeTimeToUnix(int64_t micros)
{
    if (micros <= 0)
        return 0;
    return micros / 1000000 - 11644473600LL;
}

ImportResult importChromium(const std::string& profileDir, size_t maxHistory)
{
    ImportResult r;
    const auto bookmarks = Value::parse(readFile(profileDir + "/Bookmarks"));
    if (bookmarks) {
        const Value& roots = (*bookmarks)["roots"];
        for (const char* root : {"bookmark_bar", "other", "synced"})
            if (roots.contains(root))
                chromeFolder(roots[root], {}, r.bookmarks);
    }
    Db db(profileDir + "/History");
    if (db.ok()) {
        db.query("SELECT url, title, last_visit_time FROM urls WHERE hidden = 0 ORDER BY last_visit_time DESC LIMIT " +
                         std::to_string(maxHistory),
                 [&](const std::vector<std::string>& c) {
                     if (usableUrl(c[0]))
                         r.history.push_back({c[0], c[1], chromeTimeToUnix(toInt(c[2]))});
                 });
    }
    if (!bookmarks && !db.ok())
        r.error = "Nothing to import in " + profileDir;
    return r;
}

ImportResult importPlaces(const std::string& profileDir, size_t maxHistory)
{
    ImportResult r;
    Db db(profileDir + "/places.sqlite");
    if (!db.ok()) {
        r.error = "Cannot read " + profileDir + "/places.sqlite";
        return r;
    }
    // Folders: id -> (parent, title); the roots (menu, toolbar, unfiled, mobile) keep their names.
    std::map<int64_t, std::pair<int64_t, std::string>> folders;
    db.query("SELECT id, parent, COALESCE(title,'') FROM moz_bookmarks WHERE type = 2",
             [&](const std::vector<std::string>& c) { folders[toInt(c[0])] = {toInt(c[1]), c[2]}; });
    const auto pathOf = [&](int64_t id) {
        std::vector<std::string> parts;
        for (int guard = 0; guard < 32 && folders.count(id); ++guard) {
            const auto& [parent, title] = folders[id];
            if (!title.empty() && parent != 0)
                parts.insert(parts.begin(), title);
            if (parent == id)
                break;
            id = parent;
        }
        std::string out;
        for (const std::string& p : parts)
            out += (out.empty() ? "" : " / ") + p;
        return out;
    };
    db.query("SELECT p.url, COALESCE(b.title, p.title, ''), b.parent FROM moz_bookmarks b JOIN moz_places p ON p.id = b.fk "
             "WHERE b.type = 1 ORDER BY b.parent, b.position",
             [&](const std::vector<std::string>& c) {
                 if (usableUrl(c[0]))
                     r.bookmarks.push_back({c[0], c[1], pathOf(toInt(c[2]))});
             });
    db.query("SELECT url, COALESCE(title,''), last_visit_date FROM moz_places WHERE last_visit_date IS NOT NULL "
             "AND hidden = 0 ORDER BY last_visit_date DESC LIMIT " + std::to_string(maxHistory),
             [&](const std::vector<std::string>& c) {
                 if (usableUrl(c[0]))
                     r.history.push_back({c[0], c[1], toInt(c[2]) / 1000000});
             });
    return r;
}

ImportResult importArc(const std::string& sidebarJson)
{
    ImportResult r;
    const auto root = Value::parse(readFile(sidebarJson));
    if (!root) {
        r.error = "Cannot read " + sidebarJson;
        return r;
    }
    // sidebar.containers[] holds one with "spaces" and "items"; both are flat lists where an id
    // string is followed by the object it names (older files hold objects only).
    const Value* container = nullptr;
    for (const Value& c : (*root)["sidebar"]["containers"].toArray())
        if (c.contains("spaces") && c.contains("items"))
            container = &c;
    if (!container) {
        r.error = "No spaces in " + sidebarJson;
        return r;
    }
    std::map<std::string, const Value*> items;
    for (const Value& i : (*container)["items"].toArray())
        if (i.isObject() && i.contains("id"))
            items[i["id"].toString()] = &i;
    std::function<ImportedItem(const Value&, int)> item = [&](const Value& v, int depth) {
        ImportedItem out;
        const Value& data = v["data"];
        if (data.contains("tab")) {
            out.url = data["tab"]["savedURL"].toString();
            out.title = v["title"].isString() && !v["title"].toString().empty() ? v["title"].toString()
                                                                                 : data["tab"]["savedTitle"].toString();
        } else {
            out.title = v["title"].toString();
            if (out.title.empty())
                out.title = "Folder";
            if (depth < 12)
                for (const Value& child : v["childrenIds"].toArray())
                    if (auto it = items.find(child.toString()); it != items.end()) {
                        ImportedItem c = item(*it->second, depth + 1);
                        if (!c.url.empty() ? usableUrl(c.url) : !c.children.empty())
                            out.children.push_back(c);
                    }
        }
        return out;
    };
    const auto children = [&](const std::string& containerId) {
        std::vector<ImportedItem> out;
        auto it = items.find(containerId);
        if (it == items.end())
            return out;
        for (const Value& child : (*it->second)["childrenIds"].toArray())
            if (auto c = items.find(child.toString()); c != items.end()) {
                ImportedItem x = item(*c->second, 0);
                if (!x.url.empty() ? usableUrl(x.url) : !x.children.empty())
                    out.push_back(x);
            }
        return out;
    };
    for (const Value& s : (*container)["spaces"].toArray()) {
        if (!s.isObject())
            continue;
        ImportedSpace space;
        space.name = s["title"].toString();
        if (space.name.empty())
            space.name = "Space";
        space.icon = s["customInfo"]["iconType"]["emoji_v2"].toString();
        if (space.icon.empty())
            space.icon = s["customInfo"]["iconType"]["emoji"].toString();
        // containerIDs: ["pinned", "<id>", "unpinned", "<id>"]
        const auto& ids = s["containerIDs"].toArray();
        for (size_t i = 0; i + 1 < ids.size(); ++i) {
            if (ids[i].toString() == "pinned")
                space.pinned = children(ids[i + 1].toString());
            else if (ids[i].toString() == "unpinned")
                space.tabs = children(ids[i + 1].toString());
        }
        r.spaces.push_back(space);
    }
    // Arc's top bar favourites belong to every space: they go into the first.
    for (const Value& c : (*root)["sidebar"]["containers"].toArray())
        if (c.contains("topAppsContainerIDs") && !r.spaces.empty()) {
            const auto& ids = c["topAppsContainerIDs"].toArray();
            for (size_t i = 0; i < ids.size(); ++i)
                if (ids[i].isString() && ids[i].toString() != "default") {
                    std::vector<ImportedItem> top = children(ids[i].toString());
                    if (!top.empty()) {
                        ImportedItem folder;
                        folder.title = "Favourites";
                        folder.children = top;
                        r.spaces[0].pinned.insert(r.spaces[0].pinned.begin(), folder);
                        break;
                    }
                }
        }
    if (r.spaces.empty())
        r.error = "No spaces in " + sidebarJson;
    return r;
}

ImportResult importFrom(const ImportSource& source, size_t maxHistory)
{
    if (source.kind == "chromium")
        return importChromium(source.path, maxHistory);
    if (source.kind == "places")
        return importPlaces(source.path, maxHistory);
    if (source.kind == "arc")
        return importArc(source.path);
    ImportResult r;
    r.error = "Unknown source";
    return r;
}

std::vector<ImportSource> findImportSources(const std::string& homeArg)
{
    const std::string home = homeArg.empty() ? homeDir() : homeArg;
    std::vector<ImportSource> out;
    std::error_code ec;
    const std::vector<std::tuple<std::string, std::string, std::string>> chromium = {
            {"chrome", "Google Chrome", ".config/google-chrome"},
            {"chromium", "Chromium", ".config/chromium"},
            {"brave", "Brave", ".config/BraveSoftware/Brave-Browser"},
            {"edge", "Microsoft Edge", ".config/microsoft-edge"},
            {"vivaldi", "Vivaldi", ".config/vivaldi"},
            {"chrome", "Google Chrome (Flatpak)", ".var/app/com.google.Chrome/config/google-chrome"},
            {"chromium", "Chromium (Flatpak)", ".var/app/org.chromium.Chromium/config/chromium"},
            {"brave", "Brave (Flatpak)", ".var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser"},
    };
    for (const auto& [id, label, dir] : chromium) {
        const fs::path base = fs::path(home) / dir;
        if (!fs::is_directory(base, ec))
            continue;
        std::vector<fs::path> profiles;
        for (const auto& e : fs::directory_iterator(base, ec)) {
            const std::string name = e.path().filename().string();
            if ((name == "Default" || name.rfind("Profile ", 0) == 0) &&
                (fs::exists(e.path() / "Bookmarks", ec) || fs::exists(e.path() / "History", ec)))
                profiles.push_back(e.path());
        }
        std::sort(profiles.begin(), profiles.end());
        for (const fs::path& p : profiles)
            out.push_back({id, label + " — " + p.filename().string(), "chromium", p.string()});
    }
    const std::vector<std::tuple<std::string, std::string, std::string>> places = {
            {"firefox", "Firefox", ".mozilla/firefox"},
            {"firefox", "Firefox (Flatpak)", ".var/app/org.mozilla.firefox/.mozilla/firefox"},
            {"zen", "Zen", ".zen"},
            {"zen", "Zen (Flatpak)", ".var/app/app.zen_browser.zen/.zen"},
            {"librewolf", "LibreWolf", ".librewolf"},
            {"floorp", "Floorp", ".floorp"},
    };
    for (const auto& [id, label, dir] : places) {
        const fs::path base = fs::path(home) / dir;
        if (!fs::is_directory(base, ec))
            continue;
        std::vector<fs::path> profiles;
        for (const auto& e : fs::directory_iterator(base, ec))
            if (fs::exists(e.path() / "places.sqlite", ec))
                profiles.push_back(e.path());
        std::sort(profiles.begin(), profiles.end());
        for (const fs::path& p : profiles) {
            std::string name = p.filename().string();
            if (const size_t dot = name.find('.'); dot != std::string::npos)
                name = name.substr(dot + 1);
            out.push_back({id, label + " — " + name, "places", p.string()});
        }
    }
    for (const std::string& candidate :
         {home + "/.config/Arc/StorableSidebar.json", home + "/Downloads/StorableSidebar.json",
          home + "/Library/Application Support/Arc/StorableSidebar.json"})
        if (fs::exists(candidate, ec))
            out.push_back({"arc", "Arc — " + candidate.substr(home.size() + 1), "arc", candidate});
    return out;
}

} // namespace hifi
