#include "importer.h"

#include <dirent.h>
#include <sqlite3.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>

#include "base/json.h"
#include "config.h"

namespace hifi {
using cutefish::base::json::Value;

namespace {
std::string slurp(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

bool exists(const std::string& path)
{
    return access(path.c_str(), R_OK) == 0;
}

bool webAddress(const std::string& url)
{
    return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
}

// The browser may be running and hold the database locked: a copy is read instead.
void query(const std::string& database, const std::string& sql,
           const std::function<void(sqlite3_stmt*)>& row)
{
    if (!exists(database))
        return;
    char name[] = "/tmp/hifi-import-XXXXXX";
    const int fd = mkstemp(name);
    if (fd < 0)
        return;
    {
        std::ifstream in(database, std::ios::binary);
        std::ofstream out(name, std::ios::binary | std::ios::trunc);
        out << in.rdbuf();
    }
    ::close(fd);
    // The write-ahead log holds what was not checkpointed yet.
    if (exists(database + "-wal")) {
        std::ifstream in(database + "-wal", std::ios::binary);
        std::ofstream out(std::string(name) + "-wal", std::ios::binary | std::ios::trunc);
        out << in.rdbuf();
    }
    sqlite3* db = nullptr;
    if (sqlite3_open_v2(name, &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK) {
        sqlite3_stmt* statement = nullptr;
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &statement, nullptr) == SQLITE_OK) {
            while (sqlite3_step(statement) == SQLITE_ROW)
                row(statement);
        }
        sqlite3_finalize(statement);
    }
    sqlite3_close(db);
    for (const char* suffix : {"", "-wal", "-shm", "-journal"})
        ::unlink((std::string(name) + suffix).c_str());
}

std::string column(sqlite3_stmt* s, int i)
{
    const unsigned char* text = sqlite3_column_text(s, i);
    return text ? reinterpret_cast<const char*>(text) : "";
}

void walkChromium(const Value& node, const std::string& folder, std::vector<Bookmark>* out)
{
    if (node["type"].toString() == "url") {
        const std::string url = node["url"].toString();
        if (webAddress(url))
            out->push_back({node["name"].toString(), url, folder});
        return;
    }
    const std::string name = node["name"].toString();
    const std::string inner = folder.empty() ? name : (name.empty() ? folder : folder + " / " + name);
    for (const Value& child : node["children"].toArray())
        walkChromium(child, inner, out);
}

std::vector<std::string> subdirectories(const std::string& dir)
{
    std::vector<std::string> out;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string name = e->d_name;
            struct stat st {};
            if (name != "." && name != ".." && stat((dir + "/" + name).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
                out.push_back(name);
        }
        closedir(d);
    }
    return out;
}
} // namespace

BookmarkStore::BookmarkStore(std::string path)
    : m_path(path.empty() ? dataDir() + "/bookmarks.json" : std::move(path))
{
    if (const auto root = Value::parse(slurp(m_path)); root && root->isObject())
        for (const Value& b : (*root)["bookmarks"].toArray())
            if (!b["url"].toString().empty())
                m_bookmarks.push_back({b["title"].toString(), b["url"].toString(), b["folder"].toString()});
}

bool BookmarkStore::has(const std::string& url) const
{
    for (const Bookmark& b : m_bookmarks)
        if (b.url == url)
            return true;
    return false;
}

bool BookmarkStore::add(const Bookmark& bookmark)
{
    if (bookmark.url.empty() || has(bookmark.url))
        return false;
    m_bookmarks.push_back(bookmark);
    return true;
}

bool BookmarkStore::remove(const std::string& url)
{
    for (size_t i = 0; i < m_bookmarks.size(); ++i) {
        if (m_bookmarks[i].url == url) {
            m_bookmarks.erase(m_bookmarks.begin() + long(i));
            return true;
        }
    }
    return false;
}

void BookmarkStore::save() const
{
    Value::Array list;
    for (const Bookmark& b : m_bookmarks)
        list.push_back(Value::object({{"title", b.title}, {"url", b.url}, {"folder", b.folder}}));
    makeDirs(m_path.substr(0, m_path.find_last_of('/')));
    const std::string tmp = m_path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        out << Value::object({{"version", 1}, {"bookmarks", Value(std::move(list))}}).serialize(false);
    }
    rename(tmp.c_str(), m_path.c_str());
}

std::vector<Bookmark> parseChromiumBookmarks(const std::string& json)
{
    std::vector<Bookmark> out;
    const auto root = Value::parse(json);
    if (!root || !root->isObject())
        return out;
    for (const auto& [name, node] : (*root)["roots"].toObject())
        if (node.isObject())
            walkChromium(node, {}, &out);
    return out;
}

std::vector<ImportSource> findImportSources(const std::string& home)
{
    std::vector<ImportSource> out;
    for (const char* base : {"/.mozilla/firefox", "/snap/firefox/common/.mozilla/firefox",
                             "/.var/app/org.mozilla.firefox/.mozilla/firefox"}) {
        for (const std::string& dir : subdirectories(home + base))
            if (exists(home + base + "/" + dir + "/places.sqlite"))
                out.push_back({"Firefox", home + base + "/" + dir, true});
    }
    const std::pair<const char*, const char*> chromium[] = {
        {"Chromium", "/.config/chromium"},
        {"Google Chrome", "/.config/google-chrome"},
        {"Brave", "/.config/BraveSoftware/Brave-Browser"},
        {"Microsoft Edge", "/.config/microsoft-edge"},
        {"Vivaldi", "/.config/vivaldi"},
    };
    for (const auto& [name, base] : chromium) {
        for (const std::string& dir : subdirectories(home + base))
            if (exists(home + base + "/" + dir + "/Bookmarks") || exists(home + base + "/" + dir + "/History"))
                out.push_back({name, home + base + "/" + dir, false});
    }
    return out;
}

std::vector<Bookmark> readBookmarks(const ImportSource& source)
{
    if (!source.firefox)
        return parseChromiumBookmarks(slurp(source.profile + "/Bookmarks"));
    std::vector<Bookmark> out;
    query(source.profile + "/places.sqlite",
          "SELECT b.title, p.url, f.title FROM moz_bookmarks b JOIN moz_places p ON p.id = b.fk "
          "LEFT JOIN moz_bookmarks f ON f.id = b.parent WHERE b.type = 1 ORDER BY b.dateAdded",
          [&out](sqlite3_stmt* s) {
              const std::string url = column(s, 1);
              if (webAddress(url))
                  out.push_back({column(s, 0), url, column(s, 2)});
          });
    return out;
}

std::vector<Visit> readHistory(const ImportSource& source, size_t limit)
{
    std::vector<Visit> out;
    const std::string cap = std::to_string(limit);
    if (source.firefox) {
        // Microseconds since 1970.
        query(source.profile + "/places.sqlite",
              "SELECT url, title, last_visit_date / 1000000 FROM moz_places WHERE last_visit_date IS NOT NULL "
              "ORDER BY last_visit_date DESC LIMIT " + cap,
              [&out](sqlite3_stmt* s) {
                  if (webAddress(column(s, 0)))
                      out.push_back({sqlite3_column_int64(s, 2), column(s, 0), column(s, 1)});
              });
    } else {
        // Microseconds since 1601.
        query(source.profile + "/History",
              "SELECT url, title, last_visit_time / 1000000 - 11644473600 FROM urls WHERE last_visit_time > 0 "
              "ORDER BY last_visit_time DESC LIMIT " + cap,
              [&out](sqlite3_stmt* s) {
                  if (webAddress(column(s, 0)))
                      out.push_back({sqlite3_column_int64(s, 2), column(s, 0), column(s, 1)});
              });
    }
    return out;
}

ImportResult importFrom(const ImportSource& source, BookmarkStore& bookmarks, History& history)
{
    ImportResult result;
    for (const Bookmark& b : readBookmarks(source))
        result.bookmarks += bookmarks.add(b) ? 1 : 0;
    bookmarks.save();
    std::vector<Visit> visits = readHistory(source);
    // Oldest first, so the newest stays newest in Hi-Fi's history.
    for (auto it = visits.rbegin(); it != visits.rend(); ++it) {
        history.record(it->url, it->title, it->time);
        ++result.visits;
    }
    return result;
}

} // namespace hifi
