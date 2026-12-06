// Hi-Fi: shortcut presets, Boosts, internal pages and importers.
#include <sqlite3.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>

#include "boosts.h"
#include "check.h"
#include "importers.h"
#include "pages.h"
#include "shortcuts.h"
#include "base/json.h"

namespace fs = std::filesystem;
using namespace hifi;
using cutefish::base::json::Value;

static void shortcuts()
{
    for (const std::string& p : shortcutPresets()) {
        const auto b = shortcutsFor(p);
        CHECK(!b.empty());
        // Every bound action is a known one.
        for (const Binding& x : b) {
            bool known = false;
            for (const ActionInfo& a : shortcutActions())
                known = known || x.action == a.id;
            CHECK(known);
        }
    }
    const auto hifi = shortcutsFor("hi-fi");
    EQ(actionFor(hifi, kCtrl, 't'), "new-tab");
    EQ(actionFor(hifi, kCtrl, 'T'), "new-tab");
    EQ(actionFor(hifi, kCtrl | kShift, 't'), "reopen-tab");
    EQ(actionFor(hifi, kCtrl, '1'), "space-1");
    EQ(actionFor(hifi, kCtrl, 0xff09), "switcher");
    EQ(actionFor(hifi, kCtrl, 'd'), "pin");
    EQ(actionFor(shortcutsFor("chrome"), kCtrl, '1'), "tab-1");
    EQ(actionFor(shortcutsFor("chrome"), kCtrl, 'd'), "bookmark");
    EQ(actionFor(shortcutsFor("arc"), kCtrl, 't'), "new-tab");  // the first binding wins
    EQ(actionFor(hifi, 0, 'q'), "");
    EQ(describeBinding({"x", kCtrl | kShift, 't'}), "Ctrl+Shift+T");
    EQ(describeBinding({"x", kCtrl, 0xff09}), "Ctrl+Tab");
    EQ(vimAction("gg"), "scroll-top");
    EQ(vimAction("J"), "prev-tab");
    EQ(vimAction("z"), "");
    CHECK(vimScript().find("messageHandlers.hifi") != std::string::npos);
}

static void boosts(const std::string& dir)
{
    {
        Boosts b(dir + "/boosts.json");
        CHECK(b.script().empty());
        b.set({"example.com", true, "body{color:red}", "console.log(1)", {}, "", false});
        CHECK(b.zap("example.com", "#ad"));
        CHECK(!b.zap("example.com", "#ad"));
        CHECK(b.zap("news.test", ".banner"));
    }
    Boosts b(dir + "/boosts.json");
    EQ(b.list().size(), 2u);
    EQ(b.find("example.com")->zapped.size(), 1u);
    const std::string s = b.script();
    CHECK(s.find("#ad{display:none !important}") != std::string::npos);
    CHECK(s.find("news.test") != std::string::npos);
    Boost evil {"x.test", true, "</script><script>alert(1)", "", {}, "", true};
    b.set(evil);
    CHECK(b.script().find("</script>") == std::string::npos);
    CHECK(b.unzap("example.com", "#ad"));
    CHECK(b.remove("news.test"));
    EQ(b.list().size(), 2u);
    CHECK(mediaCommandScript("seek:42.5").find("currentTime=42.5") != std::string::npos);
    CHECK(mediaCommandScript("pip").find("requestPictureInPicture") != std::string::npos);
    CHECK(zapPickerScript().find("kind:'zap'") != std::string::npos);
}

static void pages()
{
    EQ(pageName("hifi://settings/ai"), "settings");
    EQ(pageName("hifi://newtab"), "newtab");
    EQ(pageName("https://x"), "");
    EQ(pageArgument("hifi://settings/ai"), "ai");
    EQ(pageArgument("hifi://answer?c=chat3#x"), "c=chat3");
    EQ(queryValue("c=chat3&q=a+b%21", "q"), "a b!");
    EQ(queryValue("c=chat3", "x"), "");
    EQ(tintColor("teal"), "#14b8a6");
    EQ(tintColor("#123456"), "#123456");
    CHECK(pageLook("auto", true, "rose", "compact", "mono", 14).dark);
    CHECK(!pageLook("light", true, "rose", "compact", "mono", 14).dark);
    Value d = Value::object();
    d.insert("items", Value(Value::Array {}));
    d.insert("evil", std::string("</script><script>alert(1)</script>"));
    PageLook look;
    for (const auto& [url, label] : pageList()) {
        const std::string html = renderPage(pageName(url), d, look);
        CHECK(html.find("const PAGE=\"" + pageName(url) + "\"") != std::string::npos);
        CHECK(html.find("<script>alert(1)") == std::string::npos);
    }
    const std::string missing = renderPage("nope", d, look);
    CHECK(missing.find("notfound") != std::string::npos);
    CHECK(missing.find("hifi://settings") != std::string::npos);
}

static void sql(sqlite3* db, const char* q)
{
    char* err = nullptr;
    if (sqlite3_exec(db, q, nullptr, nullptr, &err) != SQLITE_OK) {
        std::fprintf(stderr, "sql: %s\n", err);
        sqlite3_free(err);
    }
}

static void importers(const std::string& dir)
{
    EQ(chromeTimeToUnix(13300000000000000LL), 13300000000LL - 11644473600LL);
    // Chrome.
    const std::string chrome = dir + "/home/.config/google-chrome/Default";
    fs::create_directories(chrome);
    std::ofstream(chrome + "/Bookmarks") << R"J({"roots":{"bookmark_bar":{"type":"folder","name":"Bookmarks bar","children":[
        {"type":"url","name":"Hi","url":"https://hi.test/"},
        {"type":"folder","name":"Work","children":[{"type":"url","name":"Docs","url":"https://docs.test/"},{"type":"url","name":"JS","url":"javascript:alert(1)"}]}]},
        "other":{"type":"folder","name":"Other","children":[]}}})J";
    {
        sqlite3* db = nullptr;
        sqlite3_open((chrome + "/History").c_str(), &db);
        sql(db, "CREATE TABLE urls(id INTEGER PRIMARY KEY, url TEXT, title TEXT, last_visit_time INTEGER, hidden INTEGER DEFAULT 0);"
                "INSERT INTO urls(url,title,last_visit_time) VALUES('https://a.test/','A',13300000000000000),('chrome://settings','S',1);");
        sqlite3_close(db);
    }
    // Firefox.
    const std::string ff = dir + "/home/.mozilla/firefox/abcd.default-release";
    fs::create_directories(ff);
    {
        sqlite3* db = nullptr;
        sqlite3_open((ff + "/places.sqlite").c_str(), &db);
        sql(db, "CREATE TABLE moz_places(id INTEGER PRIMARY KEY, url TEXT, title TEXT, last_visit_date INTEGER, hidden INTEGER DEFAULT 0);"
                "CREATE TABLE moz_bookmarks(id INTEGER PRIMARY KEY, type INTEGER, fk INTEGER, parent INTEGER, position INTEGER, title TEXT);"
                "INSERT INTO moz_places VALUES(1,'https://fx.test/','Fx',1700000000000000,0),(2,'https://b.test/','B',NULL,0);"
                "INSERT INTO moz_bookmarks VALUES(1,2,NULL,0,0,''),(2,2,NULL,1,0,'toolbar'),(3,2,NULL,2,0,'News'),(4,1,2,3,0,'Bee');");
        sqlite3_close(db);
    }
    // Arc.
    fs::create_directories(dir + "/home/Downloads");
    std::ofstream(dir + "/home/Downloads/StorableSidebar.json") << R"J({"sidebar":{"containers":[{"global":{}},{
      "spaces":["s1",{"id":"s1","title":"Work","customInfo":{"iconType":{"emoji_v2":"💼"}},"containerIDs":["pinned","p1","unpinned","u1"]}],
      "items":["p1",{"id":"p1","childrenIds":["f1","t1"],"data":{"itemContainer":{}}},
        "f1",{"id":"f1","title":"Reading","childrenIds":["t2"],"data":{"list":{}}},
        "t1",{"id":"t1","title":null,"data":{"tab":{"savedURL":"https://pin.test/","savedTitle":"Pin"}}},
        "t2",{"id":"t2","title":"Deep","data":{"tab":{"savedURL":"https://deep.test/","savedTitle":"D"}}},
        "u1",{"id":"u1","childrenIds":["t3"],"data":{"itemContainer":{}}},
        "t3",{"id":"t3","title":"Open","data":{"tab":{"savedURL":"https://open.test/","savedTitle":"O"}}}]}]}})J";

    const auto sources = findImportSources(dir + "/home");
    EQ(sources.size(), 3u);
    for (const ImportSource& s : sources) {
        const ImportResult r = importFrom(s);
        EQ(r.error, "");
        if (s.browser == "chrome") {
            EQ(r.bookmarks.size(), 2u);
            EQ(r.bookmarks[1].folder, "Bookmarks bar / Work");
            EQ(r.history.size(), 1u);
            EQ(r.history[0].time, 13300000000LL - 11644473600LL);
        } else if (s.browser == "firefox") {
            EQ(r.bookmarks.size(), 1u);
            EQ(r.bookmarks[0].title, "Bee");
            EQ(r.bookmarks[0].folder, "toolbar / News");
            EQ(r.history.size(), 1u);
            EQ(r.history[0].time, 1700000000);
        } else if (s.browser == "arc") {
            EQ(r.spaces.size(), 1u);
            EQ(r.spaces[0].name, "Work");
            EQ(r.spaces[0].icon, "💼");
            EQ(r.spaces[0].pinned.size(), 2u);
            CHECK(r.spaces[0].pinned[0].folder());
            EQ(r.spaces[0].pinned[0].children[0].url, "https://deep.test/");
            EQ(r.spaces[0].pinned[1].title, "Pin");
            EQ(r.spaces[0].tabs.size(), 1u);
        }
    }
    CHECK(!importArc(dir + "/missing.json").error.empty());
}

int main()
{
    const std::string dir = fs::temp_directory_path().string() + "/hifi-browser-test-" + std::to_string(getpid());
    fs::create_directories(dir);
    setenv("HOME", dir.c_str(), 1);
    shortcuts();
    boosts(dir);
    pages();
    importers(dir);
    fs::remove_all(dir);
    return check::finish("browser_core_test");
}
