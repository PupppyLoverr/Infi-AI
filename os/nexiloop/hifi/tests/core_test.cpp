// Hi-Fi's core without the engine: settings, the session (spaces, pins, folders, groups, Tidy,
// splits, recently used, archive), the sleep policy and the content blocker.
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <tuple>
#include <fstream>

#include "blocker.h"
#include "check.h"
#include "memory_policy.h"
#include "paths.h"
#include "session.h"
#include "settings.h"
#include "base/json.h"

namespace fs = std::filesystem;
using namespace hifi;

static void settings(const std::string& dir)
{
    const std::string path = dir + "/hi-fi.conf";
    std::ofstream(path) << "# mine\nsearch = https://example.org/?q=%s\nsleep_after = 999999\ncustom = kept\n";
    Settings s(path);
    EQ(s.value("search"), "https://example.org/?q=%s");
    EQ(s.number("sleep_after"), 10);  // out of range: the default
    EQ(s.value("theme"), "auto");
    CHECK(s.flag("blockers"));
    CHECK(!s.set("theme", "neon"));
    CHECK(s.set("theme", "dark"));
    CHECK(s.set("sleep_after", "30"));
    CHECK(!s.set("sleep_after", "-1"));
    CHECK(!s.set("nonsense", "1"));
    Settings again(path);
    EQ(again.value("theme"), "dark");
    EQ(again.number("sleep_after"), 30);
    std::ifstream in(path);
    std::string all((std::istreambuf_iterator<char>(in)), {});
    CHECK(all.find("# mine") == 0);
    CHECK(all.find("custom = kept") != std::string::npos);
    for (const SettingInfo& i : settingList())
        CHECK(validSetting(i, i.fallback));
}

static void migration(const std::string& dir)
{
    setenv("XDG_DATA_HOME", (dir + "/data").c_str(), 1);
    setenv("XDG_CONFIG_HOME", (dir + "/config").c_str(), 1);
    fs::create_directories(dir + "/data/nexiloop/ask");
    std::ofstream(dir + "/data/nexiloop/ask/history.tsv") << "1\thttps://a.example/\tA\n";
    fs::create_directories(dir + "/config/nexiloop");
    std::ofstream(dir + "/config/nexiloop/ask.conf") << "theme = light\n";
    EQ(dataFile("history.tsv"), dir + "/data/hi-fi/history.tsv");
    CHECK(fs::exists(dir + "/data/hi-fi/history.tsv"));
    CHECK(fs::exists(dir + "/data/nexiloop/ask/history.tsv"));  // the old copy stays
    EQ(Settings(configFile()).value("theme"), "light");
}

static void sites()
{
    EQ(hostOf("https://User@News.BBC.co.uk:443/x?y"), "news.bbc.co.uk");
    EQ(siteOf("https://news.bbc.co.uk/x"), "bbc.co.uk");
    EQ(siteOf("https://www.github.com/a"), "github.com");
    EQ(siteOf("http://127.0.0.1:8080/"), "127.0.0.1");
    EQ(siteName("github.com"), "Github");
}

static void session()
{
    Session s;
    EQ(s.spaces().size(), size_t(1));
    const std::string home = s.currentSpace();
    const int64_t a = s.addTab(home, "https://github.com/a", 1000);
    const int64_t b = s.addTab(home, "https://news.example.com/1", 2000);
    const int64_t c = s.addTab(home, "https://github.com/b", 3000);
    const int64_t d = s.addTab(home, "https://example.com/2", 4000);
    CHECK(s.activate(a, 5000));
    CHECK(s.activate(c, 6000));
    CHECK(s.activate(b, 7000));
    // Recently used: b, c, a, then the never-shown d.
    std::vector<int64_t> mru = s.recentlyUsed(home);
    EQ(mru.size(), size_t(4));
    EQ(mru[0], b);
    EQ(mru[1], c);
    EQ(mru[2], a);
    EQ(mru[3], d);

    // Pinned tabs in nested folders come first.
    const std::string work = s.addFolder(home, "Work");
    const std::string reading = s.addFolder(home, "Reading", work);
    CHECK(!reading.empty());
    EQ(s.folderPath(reading), "Work / Reading");
    CHECK(s.pin(d, reading));
    std::vector<int64_t> order = s.tabsIn(home);
    EQ(order.front(), d);
    s.setPage(d, "https://example.com/elsewhere", "Else");
    CHECK(s.resetPinned(d));
    EQ(s.tab(d)->url, "https://example.com/2");
    CHECK(s.removeFolder(work));
    EQ(s.tab(d)->folder, reading);  // it was in Reading, not in Work
    EQ(s.folder(reading)->parent, "");

    // Tidy groups the two GitHub tabs, and the two example.com tabs are one pinned and one not.
    EQ(s.tidy(home), 1);
    EQ(s.tab(a)->group, s.tab(c)->group);
    EQ(s.group(s.tab(a)->group)->name, "Github");
    // Grouped tabs sit together.
    order = s.tabsIn(home);
    auto ia = std::find(order.begin(), order.end(), a), ic = std::find(order.begin(), order.end(), c);
    EQ(std::abs(int(ia - ic)), 1);

    // Split view: up to four.
    const int64_t e = s.addTab(home, "https://e.example/", 8000);
    const int64_t f = s.addTab(home, "https://f.example/", 8000);
    CHECK(s.split(a, b));
    CHECK(s.split(a, c));
    CHECK(s.split(a, e));
    CHECK(!s.split(a, f));
    EQ(s.splitOf(b)->tabs.size(), size_t(4));
    EQ(s.splitOf(b)->layout, "grid");
    CHECK(s.unsplit(e));
    CHECK(s.unsplit(c));
    CHECK(s.unsplit(b));
    CHECK(s.splitOf(a) == nullptr);

    // Archive: unpinned, idle, not active.
    s.activate(f, 9000);
    const int64_t hour = 3600LL * 1000;
    std::vector<int64_t> gone = s.autoArchive(9000 + 13 * hour, 12);
    CHECK(std::find(gone.begin(), gone.end(), f) == gone.end());  // active
    CHECK(std::find(gone.begin(), gone.end(), d) == gone.end());  // pinned
    CHECK(std::find(gone.begin(), gone.end(), a) != gone.end());
    CHECK(s.tab(a)->archived);
    {
        const std::vector<int64_t> shown = s.tabsIn(home);
        CHECK(std::find(shown.begin(), shown.end(), a) == shown.end());
    }
    CHECK(s.restore(a, 10 * hour));
    CHECK(!s.tab(a)->archived);
    s.autoArchive(100 * hour, 12);
    EQ(s.purgeArchive(100 * hour + 31 * 24 * hour, 30) > 0, true);

    // Close and reopen.
    CHECK(s.closeTab(f));
    const int64_t back = s.reopenClosed(200 * hour);
    CHECK(back != 0);
    EQ(s.tab(back)->url, "https://f.example/");

    // Spaces: an agent's has a profile of its own; the last user space stays.
    const std::string agent = s.addSpace("Research", "teal", "agent");
    EQ(s.space(agent)->owner, "agent");
    EQ(s.space(agent)->profile, "agent-" + agent);
    const int64_t g = s.addTab(agent, "https://g.example/", 1);
    CHECK(s.removeSpace(agent));
    CHECK(s.tab(g) == nullptr);
    CHECK(!s.removeSpace(home));

    // Round trip.
    const std::string text = s.serialize();
    std::optional<Session> again = Session::parse(text);
    CHECK(again.has_value());
    EQ(again->serialize(), text);
    CHECK(again->tab(d)->pinned);
    CHECK(again->tab(d)->sleeping);  // nothing loads until shown
    CHECK(!Session::parse("{nope").has_value());
}

static void sleeping()
{
    SleepPolicy p;
    p.sleepAfterMinutes = 10;
    p.maxLive = 3;
    p.budgetKb = 1000;
    const int64_t min = 60 * 1000;
    std::vector<LiveTab> tabs = {
        {1, 100 * min, true, false, false, false, 200},   // shown
        {2, 99 * min, false, true, false, false, 200},    // audible
        {3, 98 * min, false, false, true, false, 200},    // an agent is in it
        {4, 97 * min, false, false, false, false, 200},
        {5, 80 * min, false, false, false, true, 200},    // idle 20 minutes
    };
    // Idle 5 and too many live: 5 (oldest) then 4.
    std::vector<int64_t> s = chooseSleepers(tabs, 100 * min, p, 1000);
    EQ(s.size(), size_t(2));
    EQ(s[0], 5);
    EQ(s[1], 4);
    // Under budget, few tabs, nobody idle: none.
    p.maxLive = 10;
    EQ(chooseSleepers(tabs, 81 * min, p, 500).size(), size_t(0));
    // Over budget: the least recently used goes first, then enough to fit.
    EQ(chooseSleepers(tabs, 81 * min, p, 1300).size(), size_t(2));
    p.underPressure = true;
    EQ(chooseSleepers(tabs, 81 * min, p, 10).size(), size_t(2));
}

static void proc(const std::string& dir)
{
    const std::string root = dir + "/proc";
    for (auto [pid, ppid, pss] : std::vector<std::tuple<int, int, int>> {{10, 1, 1000}, {11, 10, 300}, {12, 11, 50}, {13, 1, 7}}) {
        fs::create_directories(root + "/" + std::to_string(pid));
        std::ofstream(root + "/" + std::to_string(pid) + "/stat")
                << pid << " (web (process)) S " << ppid << " 1 1 0\n";
        std::ofstream(root + "/" + std::to_string(pid) + "/smaps_rollup") << "Rss: 9999 kB\nPss: " << pss << " kB\n";
        std::ofstream(root + "/" + std::to_string(pid) + "/status") << "VmRSS:\t" << pss * 2 << " kB\n";
    }
    EQ(processTree(10, root).size(), size_t(3));
    EQ(treePssKb(10, root), uint64_t(1350));
    EQ(processRssKb(11, root), uint64_t(600));
    std::ofstream(dir + "/pressure") << "some avg10=12.50 avg60=1.00 avg300=0.00 total=1\nfull avg10=0.00\n";
    EQ(memoryPressure(dir + "/pressure"), 12.5);
    std::ofstream(dir + "/meminfo") << "MemTotal: 100 kB\nMemAvailable:  4242 kB\n";
    EQ(memAvailableKb(dir + "/meminfo"), uint64_t(4242));
    EQ(memTotalKb(dir + "/meminfo"), uint64_t(100));

    const uint64_t MiB = 1024 * 1024;
    EQ(anonymousKind(0x7f0000000000, 0x7f0000001000, "r-xp"), std::string("[anon jit]"));
    EQ(anonymousKind(0x200000000, 0x200000000 + 32768 * MiB, "rw-p"), std::string("[anon reserved]"));
    EQ(anonymousKind(64 * MiB * 1000, 64 * MiB * 1000 + 3 * MiB, "rw-p"), std::string("[anon malloc arena]"));
    EQ(anonymousKind(5 * MiB, 13 * MiB, "rw-p"), std::string("[anon stack]"));
    EQ(anonymousKind(5 * MiB, 5 * MiB + 4096, "rw-p"), std::string("[anon]"));
    EQ(anonymousKind(5 * MiB, 25 * MiB, "rw-p"), std::string("[anon 1-64 MiB]"));
    EQ(anonymousKind(5 * MiB, 205 * MiB, "rw-p"), std::string("[anon 64 MiB-1 GiB]"));
    // smaps: anonymous mappings are counted by kind, files by path.
    std::ofstream(root + "/10/smaps") << "7f0000000000-7f0000001000 r-xp 00000000 00:00 0 \n"
                                         "Pss:                 12 kB\n"
                                         "7c000000-7c500000 rw-p 00000000 00:00 0 \n"
                                         "Pss:                300 kB\n"
                                         "55550000-55560000 r--p 00000000 08:01 42   /usr/lib/libx.so\n"
                                         "Pss:                 40 kB\n"
                                         "3e800000-3e801000 rw-p 00000000 00:00 0   [heap]\n"
                                         "Pss:                  8 kB\n";
    const auto maps = pssByMapping(10, 8, root);
    EQ(maps.size(), size_t(4));
    EQ(maps[0].first, std::string("[anon malloc arena]"));
    EQ(maps[0].second, uint64_t(300));
    EQ(maps[1].first, std::string("/usr/lib/libx.so"));
    EQ(maps[2].first, std::string("[anon jit]"));
    std::ofstream(root + "/10/status") << "Name:\tweb\nThreads:\t17\nVmRSS:\t2000 kB\n";
    EQ(processThreads(10, root), 17);
}

static void pageProcesses()
{
    const uint64_t gib = 1024 * 1024;
    CHECK(sharesPageProcesses("shared", 64 * gib));
    CHECK(!sharesPageProcesses("site", 2 * gib));
    // auto: an "8 GB" machine reports a little under 8 GiB and shares; 16 GB does not.
    CHECK(sharesPageProcesses("auto", 7800 * 1024));
    CHECK(!sharesPageProcesses("auto", 16 * gib));
    CHECK(!sharesPageProcesses("auto", 8 * gib));
    // Unknown memory, or a mode this version does not know, is auto.
    CHECK(sharesPageProcesses("auto", 0));
    CHECK(sharesPageProcesses("", 4 * gib));
    CHECK(!sharesPageProcesses("bogus", 32 * gib));
}

static void pictures()
{
    // 5x3: one 2x2 block of opaque colours, one where a transparent pixel adds no colour; the odd
    // column and row go.
    const uint32_t in[15] = {
        0xFF000000, 0xFF0000FF, 0xFFFF0000, 0x00FFFFFF, 0xFF123456,
        0xFF00FF00, 0xFFFFFFFF, 0xFFFF0000, 0xFFFF0000, 0xFF123456,
        0xFF123456, 0xFF123456, 0xFF123456, 0xFF123456, 0xFF123456,
    };
    const Pixels half = halvePicture(in, 5, 3);
    EQ(half.width, 2);
    EQ(half.height, 1);
    EQ(half.argb.size(), size_t(2));
    // (0+0+0+255)/4 = 64 red, (0+0+255+255)/4 = 128 green, (0+255+0+255)/4 = 128 blue.
    EQ(half.argb[0], uint32_t(0xFF408080));
    // Three red pixels and one transparent white: red, at three quarters alpha.
    EQ(half.argb[1], uint32_t(0xBFFF0000));
    const uint32_t one[1] = {0x80ABCDEF};
    const Pixels same = halvePicture(one, 1, 1);
    EQ(same.width, 1);
    EQ(same.argb[0], uint32_t(0x80ABCDEF));
}

static void blocking()
{
    BlockRule r;
    CHECK(parseFilterLine("||ads.example.com^$third-party", &r));
    EQ(r.host, "ads.example.com");
    CHECK(r.thirdPartyOnly);
    CHECK(parseFilterLine("example.org##.promo", &r));
    EQ(int(r.kind), int(BlockRule::HideElements));
    EQ(r.onSite, "example.org");
    CHECK(parseFilterLine("@@||good.example^", &r));
    EQ(int(r.kind), int(BlockRule::AllowHost));
    CHECK(!parseFilterLine("! comment", &r));
    CHECK(!parseFilterLine("||bad host^", &r));
    CHECK(!parseFilterLine("x.org##a{color:red}", &r));
    EQ(parseFilterList("||a.example^\n\n! x\n##.ad\n").size(), size_t(2));
    EQ(hostPattern("a.b"), "^[a-z]+://([^/:]+\\.)?a\\.b[:/]");
    const std::vector<std::string> sites = splitSites("https://News.Example.com/x  example.org bad!host");
    EQ(sites.size(), size_t(2));
    EQ(sites[0], "news.example.com");
    const std::string json = contentRules(parseFilterList("||x.example^\n@@||y.example^"), sites);
    auto v = cutefish::base::json::Value::parse(json);
    CHECK(v && v->isArray());
    CHECK(v->size() > blockedHosts().size());
    // The last rule lets the allowed sites be.
    EQ((*v)[v->size() - 1]["action"]["type"].toString(), "ignore-previous-rules");
    EQ((*v)[v->size() - 1]["trigger"]["if-domain"][0].toString(), "*news.example.com");
    CHECK(rulesIdentifier(json) == rulesIdentifier(json));
    CHECK(rulesIdentifier(json) != rulesIdentifier(json + " "));
}

int main()
{
    const std::string dir = fs::temp_directory_path() / ("hifi-core-" + std::to_string(getpid()));
    fs::create_directories(dir);
    settings(dir);
    migration(dir);
    sites();
    session();
    sleeping();
    pageProcesses();
    pictures();
    proc(dir);
    blocking();
    fs::remove_all(dir);
    return check::finish("core_test");
}
