// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/json.h"
#include "base/logging.h"
#include "base/process.h"
#include "base/url.h"
#include "core/main_loop.h"
#include "shell/island/island.h"
#include "shell/island/island_pages.h"
#include "shell/menubar/mpris.h"
#include "shell/nexiloop/nexiloop_config.h"

namespace cutefish::shell::island {

namespace fs = std::filesystem;
namespace json = base::json;

static const base::LogCategory cfIslandData("nexiloop.shell.island.services");

std::string home()
{
    const char *h = getenv("HOME");
    return h ? h : "/tmp";
}

std::string readFile(const std::string &path, size_t max)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    std::string data;
    data.resize(max);
    in.read(data.data(), std::streamsize(max));
    data.resize(size_t(in.gcount()));
    return data;
}

bool writeFileAtomic(const std::string &path, const std::string &data)
{
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp" + std::to_string(getpid());
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        out << data;
        if (!out)
            return false;
    }
    return rename(tmp.c_str(), path.c_str()) == 0;
}

static long long mtimeOf(const std::string &path)
{
    struct stat st {};
    return stat(path.c_str(), &st) == 0 ? (long long)st.st_mtim.tv_sec * 1000 + st.st_mtim.tv_nsec / 1000000 : -1;
}

static bool exists(const std::string &path)
{
    return access(path.c_str(), F_OK) == 0;
}

static bool onPath(const std::string &program)
{
    for (const char *dir : {"/usr/bin/", "/usr/local/bin/", "/bin/", "/usr/sbin/"})
        if (access((std::string(dir) + program).c_str(), X_OK) == 0)
            return true;
    return false;
}

// ---- Background commands -------------------------------------------------------

namespace {
struct Running {
    std::unique_ptr<base::Process> process;
    bool done = false;
};
std::vector<std::unique_ptr<Running>> &running()
{
    static std::vector<std::unique_ptr<Running>> list;
    return list;
}
} // namespace

void runAsync(const std::vector<std::string> &command, std::function<void(int, std::string)> done,
              const std::string &input)
{
    auto &list = running();
    std::erase_if(list, [](const std::unique_ptr<Running> &r) { return r->done; });
    if (command.empty())
        return;
    auto r = std::make_unique<Running>();
    r->process = std::make_unique<base::Process>(core::mainLoop());
    Running *raw = r.get();
    if (!input.empty())
        r->process->setStandardInput(input);
    r->process->onFinished = [raw, done](int code, bool crashed) {
        raw->done = true;
        if (done)
            done(crashed ? -1 : code, raw->process->standardOutput());
    };
    const std::vector<std::string> args(command.begin() + 1, command.end());
    if (!r->process->start(command.front(), args)) {
        if (done)
            done(-1, {});
        return;
    }
    list.push_back(std::move(r));
}

static std::string urlEncode(const std::string &s)
{
    std::string out;
    char buf[4];
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += char(c);
        } else {
            snprintf(buf, sizeof buf, "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

static std::string slug(const std::string &s)
{
    std::string out;
    for (unsigned char c : s)
        out += isalnum(c) ? char(tolower(c)) : '-';
    return out.substr(0, 120);
}

Services::Services(Island *owner)
    : island(owner)
{
    pomodoro.focusMinutes = int(nexiloop::Config::instance().number("Island/Pomodoro.Focus", 25));
    pomodoro.breakMinutes = int(nexiloop::Config::instance().number("Island/Pomodoro.Break", 5));
    pomodoro.autoBreak = nexiloop::Config::instance().flag("Island/Pomodoro.AutoBreak", true);
    pomodoro.sound = nexiloop::Config::instance().flag("Island/Pomodoro.Sound", true);
    noteText = readFile(notePath(), 64 << 10);
}

Services::~Services() = default;

// ---- Media ------------------------------------------------------------------

std::string Services::artPath()
{
    MprisPlayer *player = island->player();
    if (!player)
        return {};
    const std::string art = player->artUrl();
    if (!art.empty()) {
        if (art.starts_with("/"))
            return art;
        if (auto local = base::url::toLocalFile(art))
            return *local;
        if (art.starts_with("https://") || art.starts_with("http://")) {
            const std::string cache = home() + "/.cache/nexiloop/art/" + std::to_string(std::hash<std::string>()(art));
            if (exists(cache))
                return cache;
            if (!artFetched.count(art)) {
                artFetched[art] = cache;
                fs::create_directories(home() + "/.cache/nexiloop/art");
                runAsync({"curl", "-fsSL", "--max-time", "15", "--max-filesize", "8000000", "-o", cache + ".part", art},
                         [cache, this](int code, std::string) {
                             if (code == 0)
                                 rename((cache + ".part").c_str(), cache.c_str());
                             island->refresh();
                         });
            }
            return {};
        }
    }
    // No art from the player: the picture beside the file, as music folders keep it.
    const auto file = base::url::toLocalFile(player->url());
    if (!file)
        return {};
    const fs::path f(*file);
    for (const std::string &name : {f.stem().string() + ".jpg", f.stem().string() + ".png", std::string("cover.jpg"),
                                    std::string("Cover.jpg"), std::string("folder.jpg"), std::string("cover.png")}) {
        const std::string candidate = (f.parent_path() / name).string();
        if (exists(candidate))
            return candidate;
    }
    return {};
}

QueueList Services::queue()
{
    // G3: drawn every frame while the drawer is open; asked of the player (two D-Bus calls) or
    // read from the folder no more than every 2 s, for the same track.
    MprisPlayer *pl = island->player();
    const std::string key = pl ? pl->url() + "\n" + pl->trackId() + "\n" + (pl->hasTrackList() ? "t" : "f") : "";
    const auto now = std::chrono::steady_clock::now();
    if (key == queueKey && now - queueAt < std::chrono::seconds(2)) {
        // The current row follows the track at once.
        return queueCache;
    }
    queueKey = key;
    queueAt = now;
    queueCache = loadQueue();
    return queueCache;
}

QueueList Services::loadQueue()
{
    QueueList list;
    MprisPlayer *pl = island->player();
    if (pl && pl->hasTrackList()) {
        pl->loadQueue();
        for (const auto &q : pl->queue())
            list.rows.push_back({q.title, q.artist, base::url::toLocalFile(q.artUrl).value_or(""), q.id, q.id == pl->trackId()});
        return list;
    }
    if (!pl)
        return list;
    const std::string file = base::url::toLocalFile(pl->url()).value_or("");
    if (file.empty())
        return list;
    std::error_code ec;
    const fs::path dir = fs::path(file).parent_path();
    std::vector<fs::path> tracks;
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        const std::string ext = e.path().extension().string();
        if (ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".m4a" || ext == ".opus" || ext == ".wav")
            tracks.push_back(e.path());
    }
    std::sort(tracks.begin(), tracks.end());
    list.heading = "From " + dir.filename().string();
    for (const auto &t : tracks) {
        fs::path art = t;
        art.replace_extension(".jpg");
        std::string name = t.stem().string();
        // "01 Harbour Lights" -> "Harbour Lights"
        size_t k = 0;
        while (k < name.size() && (isdigit(static_cast<unsigned char>(name[k])) || name[k] == ' ' || name[k] == '-' ||
                                   name[k] == '.'))
            ++k;
        if (k < name.size())
            name = name.substr(k);
        list.rows.push_back({name, "", fs::exists(art, ec) ? art.string() : "", t.string(), t == fs::path(file)});
    }
    return list;
}

std::vector<LyricLine> &Services::lyrics()
{
    MprisPlayer *player = island->player();
    const std::string title = player ? player->title() : "", artist = player ? player->artist() : "";
    const std::string key = artist + "\n" + title + "\n" + (player ? player->url() : "");
    if (key == lyricsTrack)
        return lyricLines;
    lyricsTrack = key;
    lyricLines.clear();
    lyricsSource = "none";
    if (!player || title.empty())
        return lyricLines;
    const int64_t lengthMs = player->lengthUs() / 1000;
    // 1. Beside the track.
    if (const auto file = base::url::toLocalFile(player->url())) {
        const fs::path lrc = fs::path(*file).replace_extension(".lrc");
        if (exists(lrc.string())) {
            lyricLines = parseLrc(readFile(lrc.string()));
            lyricsSource = "file";
            return lyricLines;
        }
    }
    // 2. The user's lyrics folder, 3. the cache.
    for (const std::string &path : {home() + "/.local/share/nexiloop/lyrics/" + lyricFileName(artist, title),
                                    home() + "/.cache/nexiloop/lyrics/" + slug(artist + "-" + title) + ".lrc"}) {
        if (exists(path)) {
            const std::string text = readFile(path);
            lyricLines = text.find('[') != std::string::npos ? parseLrc(text) : spacePlainLyrics(text, lengthMs);
            lyricsSource = "cache";
            return lyricLines;
        }
    }
    // 4. LRCLIB, when allowed. Never invented: nothing found stays nothing.
    if (nexiloop::Config::instance().flag("Island/LyricsOnline", true) && !lyricsFetching) {
        lyricsFetching = true;
        const std::string cache = home() + "/.cache/nexiloop/lyrics/" + slug(artist + "-" + title) + ".lrc";
        const std::string url = "https://lrclib.net/api/get?artist_name=" + urlEncode(artist) +
                                "&track_name=" + urlEncode(title) +
                                (lengthMs > 0 ? "&duration=" + std::to_string(lengthMs / 1000) : "");
        runAsync({"curl", "-fsS", "--max-time", "10", "-A",
                  "nexiloopOS-island/1.0 (+https://github.com/PupppyLoverr/Infi-AI)", url},
                 [this, cache, key, lengthMs](int code, std::string out) {
                     lyricsFetching = false;
                     const auto v = json::Value::parse(out);
                     if (code != 0 || !v)
                         return;
                     std::string text = (*v)["syncedLyrics"].toString();
                     if (text.empty())
                         text = (*v)["plainLyrics"].toString();
                     if (text.empty())
                         return;
                     writeFileAtomic(cache, text);
                     CF_INFO(cfIslandData) << "LRCLIB lyrics cached: " << cache;
                     if (key == lyricsTrack) {
                         lyricLines = text.find('[') != std::string::npos ? parseLrc(text) : spacePlainLyrics(text, lengthMs);
                         lyricsSource = "lrclib";
                         island->refresh();
                     }
                 });
    }
    return lyricLines;
}

// ---- Calendar ---------------------------------------------------------------

static std::string calendarRoot()
{
    const char *x = getenv("XDG_DATA_HOME");
    return (x && *x ? std::string(x) : home() + "/.local/share") + "/cutefish-calendar/calendars";
}

std::vector<CalendarEvent> Services::events(time_t from, time_t to)
{
    // G3/G4: the island asks every second (the countdown) and every frame (the cards) for
    // different ranges. The folders are looked at no more than every 2 s, and the files are
    // parsed once for a window around today (or the range asked, when wider); each call then
    // takes its range from that.
    const auto now = std::chrono::steady_clock::now();
    if (calendarStamp < 0 || now - calendarScanAt > std::chrono::seconds(2)) {
        calendarScanAt = now;
        long long stamp = 0;
        std::error_code ec;
        calendarFiles.clear();
        for (const auto &dir : fs::directory_iterator(calendarRoot(), ec)) {
            if (!dir.is_directory(ec) || dir.path().filename().string().starts_with('.'))
                continue;
            stamp += mtimeOf(dir.path().string()) + mtimeOf(dir.path().string() + "/color");
            for (const auto &f : fs::directory_iterator(dir.path(), ec)) {
                if (f.path().extension() == ".ics") {
                    stamp += mtimeOf(f.path().string());
                    calendarFiles.push_back({dir.path().filename().string(), f.path().string()});
                }
            }
        }
        if (stamp != calendarSeen) {
            calendarSeen = stamp;
            calendarStamp = -1; // reparse
        }
    }
    if (calendarStamp < 0 || from < calendarFrom || to > calendarTo) {
        const time_t wall = time(nullptr);
        calendarStamp = calendarSeen;
        calendarFrom = std::min(from, wall - 2 * 86400);
        calendarTo = std::max(to, wall + 40 * 86400);
        calendarCache.clear();
        calendarInfo.clear();
        for (const auto &[cal, path] : calendarFiles) {
            if (!calendarInfo.count(cal)) {
                const std::string dir = calendarRoot() + "/" + cal;
                std::string name = readFile(dir + "/displayname", 256);
                std::string color = readFile(dir + "/color", 16);
                uint32_t rgb = 0x006FFA;
                if (color.size() >= 7 && color[0] == '#')
                    rgb = uint32_t(strtoul(color.substr(1, 6).c_str(), nullptr, 16));
                calendarInfo[cal] = {name.empty() ? cal : name, rgb};
            }
            for (CalendarEvent &e : parseIcs(readFile(path), calendarFrom, calendarTo)) {
                e.calendar = calendarInfo[cal].first;
                e.color = calendarInfo[cal].second;
                calendarCache.push_back(std::move(e));
            }
        }
        std::sort(calendarCache.begin(), calendarCache.end(),
                  [](const CalendarEvent &a, const CalendarEvent &b) { return a.start < b.start; });
    }
    // As parseIcs picks occurrences: starting by `to` and ending after `from`.
    std::vector<CalendarEvent> out;
    for (const CalendarEvent &e : calendarCache)
        if (e.start <= to && e.end > from)
            out.push_back(e);
    return out;
}

std::string Services::defaultCalendarDir()
{
    std::error_code ec;
    std::vector<std::string> dirs;
    for (const auto &dir : fs::directory_iterator(calendarRoot(), ec))
        if (dir.is_directory(ec) && !dir.path().filename().string().starts_with('.') &&
            !exists(dir.path().string() + "/.feed"))
            dirs.push_back(dir.path().string());
    std::sort(dirs.begin(), dirs.end());
    if (dirs.empty()) {
        const std::string d = calendarRoot() + "/personal";
        fs::create_directories(d, ec);
        writeFileAtomic(d + "/displayname", "Personal");
        writeFileAtomic(d + "/color", "#006FFA");
        return d;
    }
    return dirs.front();
}

bool Services::addEvent(const std::string &title, time_t start, time_t end)
{
    char uid[64];
    snprintf(uid, sizeof uid, "island-%lld-%d", (long long)time(nullptr), rand() % 100000);
    const bool ok = writeFileAtomic(defaultCalendarDir() + "/" + uid + ".ics", writeIcs(uid, title, start, end));
    calendarStamp = -1;
    return ok;
}

// ---- Weather ---------------------------------------------------------------

Weather Services::weather()
{
    const auto now = std::chrono::steady_clock::now();
    if (weatherAt.time_since_epoch().count() != 0 && now - weatherAt < std::chrono::seconds(5))
        return weatherCache;
    weatherAt = now;
    const char *x = getenv("XDG_CACHE_HOME");
    const std::string path = (x && *x ? std::string(x) : home() + "/.cache") + "/nexiloop/weather.json";
    const long long m = mtimeOf(path);
    if (m != weatherStamp) {
        weatherStamp = m;
        weatherCache = m < 0 ? Weather {} : parseWeather(readFile(path));
    }
    return weatherCache;
}

// ---- Pomodoro --------------------------------------------------------------

int Services::Pomodoro::remaining() const
{
    if (!running)
        return length();
    const auto left = std::chrono::duration_cast<std::chrono::seconds>(endsAt - std::chrono::steady_clock::now());
    return std::max(0, int(left.count()));
}

void Services::startPomodoro()
{
    pomodoro.running = true;
    pomodoro.endsAt = std::chrono::steady_clock::now() + std::chrono::seconds(pomodoro.length());
    island->setActivity({"timer", mmss(pomodoro.remaining()), pomodoro.breakMode ? "Break" : "Focus", 0xFF9F0A, 1});
}

void Services::stopPomodoro()
{
    pomodoro.running = false;
    island->clearActivity("timer");
}

void Services::tickPomodoro()
{
    if (!pomodoro.running)
        return;
    const int left = pomodoro.remaining();
    island->setActivity({"timer", mmss(left), pomodoro.breakMode ? "Break" : "Focus", 0xFF9F0A,
                         double(left) / std::max(1, pomodoro.length())});
    if (left > 0)
        return;
    const bool wasBreak = pomodoro.breakMode;
    if (pomodoro.sound && exists("/usr/share/sounds/freedesktop/stereo/complete.oga"))
        runAsync({"pw-play", "/usr/share/sounds/freedesktop/stereo/complete.oga"});
    runAsync({"notify-send", "-a", "Pomodoro", "-i", "alarm-symbolic", wasBreak ? "Break is over" : "Focus session done",
              wasBreak ? "Time to focus again." : "Take a break."});
    pomodoro.running = false;
    pomodoro.breakMode = !wasBreak;
    if (!wasBreak && pomodoro.autoBreak)
        startPomodoro();
    else
        island->clearActivity("timer");
}

// ---- Shelf -----------------------------------------------------------------

static std::string shelfFile()
{
    return home() + "/.local/share/nexiloop/shelf.json";
}

static std::vector<std::string> shelfPaths()
{
    std::vector<std::string> out;
    const auto v = json::Value::parse(readFile(shelfFile()));
    if (v && v->isObject() && (*v)["items"].isArray())
        for (const json::Value &item : (*v)["items"].toArray())
            if (item.isString())
                out.push_back(item.toString());
    return out;
}

static void writeShelf(const std::vector<std::string> &paths)
{
    json::Value::Array items;
    for (const std::string &p : paths)
        items.push_back(json::Value(p));
    json::Value root = json::Value::object();
    root.insert("version", json::Value(1));
    root.insert("items", json::Value(std::move(items)));
    const auto old = json::Value::parse(readFile(shelfFile()));
    if (old && (*old)["pinned"].isArray())
        root.insert("pinned", (*old)["pinned"]);
    writeFileAtomic(shelfFile(), root.serialize(false));
}

// Picture size from the file's header: PNG IHDR or the first JPEG SOF.
static std::string pictureDims(const std::string &path)
{
    const std::string head = readFile(path, 256 << 10);
    if (head.size() > 24 && head.compare(1, 3, "PNG") == 0) {
        const auto be = [&](size_t i) {
            return uint32_t(uint8_t(head[i])) << 24 | uint32_t(uint8_t(head[i + 1])) << 16 |
                   uint32_t(uint8_t(head[i + 2])) << 8 | uint32_t(uint8_t(head[i + 3]));
        };
        return std::to_string(be(16)) + "x" + std::to_string(be(20));
    }
    if (head.size() > 4 && uint8_t(head[0]) == 0xFF && uint8_t(head[1]) == 0xD8) {
        size_t i = 2;
        while (i + 9 < head.size()) {
            if (uint8_t(head[i]) != 0xFF) {
                ++i;
                continue;
            }
            const uint8_t marker = uint8_t(head[i + 1]);
            const size_t len = size_t(uint8_t(head[i + 2])) << 8 | uint8_t(head[i + 3]);
            if (marker >= 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC) {
                const int h = uint8_t(head[i + 5]) << 8 | uint8_t(head[i + 6]);
                const int w = uint8_t(head[i + 7]) << 8 | uint8_t(head[i + 8]);
                return std::to_string(w) + "x" + std::to_string(h);
            }
            i += 2 + len;
        }
    }
    return {};
}

std::vector<ShelfItem> Services::shelf()
{
    const long long m = mtimeOf(shelfFile());
    if (m == shelfStamp)
        return shelfCache;
    shelfStamp = m;
    shelfCache.clear();
    std::error_code ec;
    for (const std::string &p : shelfPaths()) {
        if (!fs::exists(p, ec))
            continue;
        ShelfItem item;
        item.path = p;
        item.folder = fs::is_directory(p, ec);
        if (item.folder) {
            for (const auto &e : fs::recursive_directory_iterator(p, ec))
                if (e.is_regular_file(ec))
                    item.size += e.file_size(ec);
        } else {
            item.size = fs::file_size(p, ec);
            const std::string ext = fs::path(p).extension().string();
            if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".JPG" || ext == ".PNG")
                item.dims = pictureDims(p);
        }
        shelfCache.push_back(std::move(item));
    }
    return shelfCache;
}

void Services::shelfAdd(const std::vector<std::string> &add)
{
    std::vector<std::string> paths = shelfPaths();
    for (const std::string &p : add)
        if (!p.empty() && std::find(paths.begin(), paths.end(), p) == paths.end())
            paths.push_back(p);
    writeShelf(paths);
    shelfStamp = -1;
    island->refresh();
}

void Services::shelfRemove(const std::vector<std::string> &remove)
{
    std::vector<std::string> paths = shelfPaths();
    std::erase_if(paths, [&](const std::string &p) { return std::find(remove.begin(), remove.end(), p) != remove.end(); });
    writeShelf(paths);
    shelfStamp = -1;
    island->refresh();
}

void Services::shelfClear()
{
    writeShelf({});
    shelfStamp = -1;
    island->refresh();
}

// A ZIP archive (deflate) of the files, folders walked.
static bool writeZip(const std::string &out, const std::vector<std::string> &inputs)
{
    std::ofstream z(out, std::ios::binary | std::ios::trunc);
    if (!z)
        return false;
    struct Entry {
        std::string name;
        uint32_t crc, csize, usize, offset;
    };
    std::vector<Entry> entries;
    const auto le16 = [&](std::string &s, uint16_t v) { s += char(v & 255), s += char(v >> 8); };
    const auto le32 = [&](std::string &s, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            s += char((v >> (8 * i)) & 255);
    };
    uint32_t offset = 0;
    const auto add = [&](const std::string &path, const std::string &name) {
        const std::string data = readFile(path, size_t(1) << 31);
        uLongf bound = compressBound(uLong(data.size()));
        std::string comp(bound, '\0');
        z_stream st {};
        deflateInit2(&st, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
        st.next_in = (Bytef *)data.data();
        st.avail_in = uInt(data.size());
        st.next_out = (Bytef *)comp.data();
        st.avail_out = uInt(comp.size());
        deflate(&st, Z_FINISH);
        comp.resize(st.total_out);
        deflateEnd(&st);
        const uint32_t crc = uint32_t(crc32(0, (const Bytef *)data.data(), uInt(data.size())));
        std::string h;
        le32(h, 0x04034b50);
        le16(h, 20), le16(h, 0x0800), le16(h, 8), le16(h, 0), le16(h, 0x21);
        le32(h, crc), le32(h, uint32_t(comp.size())), le32(h, uint32_t(data.size()));
        le16(h, uint16_t(name.size())), le16(h, 0);
        h += name;
        z << h << comp;
        entries.push_back({name, crc, uint32_t(comp.size()), uint32_t(data.size()), offset});
        offset += uint32_t(h.size() + comp.size());
    };
    std::error_code ec;
    for (const std::string &in : inputs) {
        const fs::path base = fs::path(in).parent_path();
        if (fs::is_directory(in, ec)) {
            for (const auto &e : fs::recursive_directory_iterator(in, ec))
                if (e.is_regular_file(ec))
                    add(e.path().string(), fs::relative(e.path(), base, ec).string());
        } else {
            add(in, fs::path(in).filename().string());
        }
    }
    std::string cd;
    for (const Entry &e : entries) {
        le32(cd, 0x02014b50);
        le16(cd, 20), le16(cd, 20), le16(cd, 0x0800), le16(cd, 8), le16(cd, 0), le16(cd, 0x21);
        le32(cd, e.crc), le32(cd, e.csize), le32(cd, e.usize);
        le16(cd, uint16_t(e.name.size())), le16(cd, 0), le16(cd, 0), le16(cd, 0), le16(cd, 0);
        le32(cd, 0), le32(cd, e.offset);
        cd += e.name;
    }
    std::string end;
    le32(end, 0x06054b50);
    le16(end, 0), le16(end, 0), le16(end, uint16_t(entries.size())), le16(end, uint16_t(entries.size()));
    le32(end, uint32_t(cd.size())), le32(end, offset), le16(end, 0);
    z << cd << end;
    return bool(z);
}

static std::string uniquePath(const fs::path &dir, const std::string &stem, const std::string &ext)
{
    std::error_code ec;
    for (int i = 0; i < 1000; ++i) {
        const fs::path p = dir / (stem + (i ? " " + std::to_string(i + 1) : "") + ext);
        if (!fs::exists(p, ec))
            return p.string();
    }
    return (dir / (stem + ext)).string();
}

void Services::shelfZip(const std::vector<std::string> &paths)
{
    if (paths.empty())
        return;
    const std::vector<std::string> list = paths;
    const fs::path dir = fs::path(list.front()).parent_path();
    const std::string out = uniquePath(dir, list.size() == 1 ? fs::path(list.front()).stem().string() : "Archive", ".zip");
    if (list.size() == 1 && fs::path(list.front()).extension() == ".zip") {
        // Unzip into a folder beside it.
        const std::string folder = uniquePath(dir, fs::path(list.front()).stem().string(), "");
        runAsync({"unzip", "-q", list.front(), "-d", folder}, [this, folder](int code, std::string) {
            if (code == 0) {
                shelfAdd({folder});
                island->toast("Expanded " + fs::path(folder).filename().string(), "");
            } else {
                island->toast("Could not expand the archive", "", "danger-triangle-bold");
            }
        });
        return;
    }
    uintmax_t before = 0;
    std::error_code ec;
    for (const std::string &p : list)
        before += fs::is_directory(p, ec) ? 0 : fs::file_size(p, ec);
    if (!writeZip(out, list)) {
        island->toast("Could not write " + fs::path(out).filename().string(), "", "danger-triangle-bold");
        return;
    }
    shelfAdd({out});
    island->toast("Zipped " + fs::path(out).filename().string(), humanBytes(double(fs::file_size(out, ec))));
}

void Services::shelfCompress(const std::vector<std::string> &paths)
{
    for (const std::string &p : paths) {
        const std::string ext = [&] {
            std::string e = fs::path(p).extension().string();
            std::transform(e.begin(), e.end(), e.begin(), ::tolower);
            return e;
        }();
        std::error_code ec;
        const uintmax_t before = fs::file_size(p, ec);
        const std::string name = fs::path(p).filename().string();
        const bool keep = nexiloop::Config::instance().flag("Island/ShelfKeepOriginals", false);
        const std::string tmp = p + ".shrink" + ext;
        std::vector<std::string> cmd;
        if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp") {
            if (!onPath("convert")) {
                island->toast("Photo compression needs ImageMagick", "", "danger-triangle-bold");
                continue;
            }
            cmd = {"convert", p, "-resize", "2560x2560>", "-quality", "72", "-strip", tmp};
        } else if (ext == ".pdf") {
            if (!onPath("gs")) {
                island->toast("PDF compression isn't installed", "Settings › Notch › On-demand components",
                              "danger-triangle-bold");
                continue;
            }
            cmd = {"gs", "-q", "-dNOPAUSE", "-dBATCH", "-dSAFER", "-sDEVICE=pdfwrite", "-dPDFSETTINGS=/ebook",
                   "-sOutputFile=" + tmp, p};
        } else {
            island->toast("Only photos and PDFs can be compressed", name, "danger-triangle-bold");
            continue;
        }
        runAsync(cmd, [this, p, tmp, name, before, keep, ext](int code, std::string) {
            std::error_code e2;
            const uintmax_t after = fs::file_size(tmp, e2);
            if (code != 0 || e2 || after == 0) {
                fs::remove(tmp, e2);
                island->toast("Could not compress " + name, "", "danger-triangle-bold");
                return;
            }
            if (after >= before) {
                fs::remove(tmp, e2);
                island->toast(name + " is already small", humanBytes(double(before)));
                return;
            }
            if (keep) {
                const fs::path orig = fs::path(p).parent_path() / (fs::path(p).stem().string() + " (original)" + ext);
                fs::rename(p, orig, e2);
            }
            fs::rename(tmp, p, e2);
            shelfStamp = -1;
            const int pct = int(std::lround(100.0 * (double(after) - double(before)) / double(before)));
            island->toast("Compressed " + name,
                          humanBytes(double(before)) + " → " + humanBytes(double(after)) + " (" + std::to_string(pct) + "%)");
        });
    }
}

void Services::shelfNewFolder(const std::vector<std::string> &paths)
{
    if (paths.empty())
        return;
    const fs::path dir = fs::path(paths.front()).parent_path();
    const std::string folder = uniquePath(dir, "Shelf Folder", "");
    std::error_code ec;
    fs::create_directories(folder, ec);
    for (const std::string &p : paths)
        fs::copy(p, fs::path(folder) / fs::path(p).filename(), fs::copy_options::recursive, ec);
    std::vector<std::string> list = shelfPaths();
    std::erase_if(list, [&](const std::string &p) { return std::find(paths.begin(), paths.end(), p) != paths.end(); });
    list.push_back(folder);
    writeShelf(list);
    shelfStamp = -1;
    island->toast("New folder with " + std::to_string(paths.size()) + (paths.size() == 1 ? " item" : " items"),
                  fs::path(folder).filename().string(), "add-folder-linear");
}

void Services::shelfPin(const std::string &folder)
{
    auto v = json::Value::parse(readFile(shelfFile()));
    json::Value root = v && v->isObject() ? *v : json::Value::object();
    json::Value::Array pinned = root["pinned"].isArray() ? root["pinned"].toArray() : json::Value::Array {};
    pinned.push_back(json::Value(folder));
    root.insert("pinned", json::Value(std::move(pinned)));
    writeFileAtomic(shelfFile(), root.serialize(false));
}

std::vector<std::string> Services::trackedFolders()
{
    std::vector<std::string> out;
    std::stringstream ss(nexiloop::Config::instance().value("Island/ShelfTracked", ""));
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (item.starts_with("~/"))
            item = home() + item.substr(1);
        if (!item.empty())
            out.push_back(item);
    }
    return out;
}

void Services::scanTracked()
{
    std::error_code ec;
    std::vector<std::string> added;
    for (const std::string &dir : trackedFolders()) {
        const long long m = mtimeOf(dir);
        auto it = trackedSeen.find(dir);
        if (it == trackedSeen.end()) {
            trackedSeen[dir] = m; // only files from now on
            continue;
        }
        if (m == it->second)
            continue;
        const long long since = it->second;
        it->second = m;
        for (const auto &e : fs::directory_iterator(dir, ec)) {
            const std::string name = e.path().filename().string();
            if (name.starts_with('.') || name.ends_with(".part") || name.ends_with(".crdownload"))
                continue;
            if (mtimeOf(e.path().string()) > since)
                added.push_back(e.path().string());
        }
    }
    if (!added.empty()) {
        pulse = added;
        shelfAdd(added);
    }
}

// ---- Clipboard pins ---------------------------------------------------------

static std::string pinsFile()
{
    return home() + "/.local/share/nexiloop/clipboard-pins.json";
}

std::vector<std::string> Services::pins()
{
    std::vector<std::string> out;
    const auto v = json::Value::parse(readFile(pinsFile()));
    if (v && v->isArray())
        for (const json::Value &x : v->toArray())
            out.push_back(x.toString());
    return out;
}

void Services::togglePin(const std::string &text)
{
    std::vector<std::string> list = pins();
    auto it = std::find(list.begin(), list.end(), text);
    if (it != list.end())
        list.erase(it);
    else
        list.insert(list.begin(), text);
    json::Value::Array arr;
    for (const std::string &s : list)
        arr.push_back(json::Value(s));
    writeFileAtomic(pinsFile(), json::Value(std::move(arr)).serialize());
}

// ---- Notes -----------------------------------------------------------------

std::string Services::notePath()
{
    return home() + "/Notes/Quick Note.md";
}

void Services::saveNote()
{
    writeFileAtomic(notePath(), noteText);
}

// ---- System ----------------------------------------------------------------

void Services::sampleStats()
{
    std::ifstream st("/proc/stat");
    std::string cpu;
    unsigned long long v[10] = {};
    st >> cpu;
    for (auto &x : v)
        st >> x;
    const unsigned long long idle = v[3] + v[4];
    unsigned long long total = 0;
    for (int i = 0; i < 8; ++i)
        total += v[i];
    if (cpuTotal && total > cpuTotal)
        stats.cpu = 1.0 - double(idle - cpuIdle) / double(total - cpuTotal);
    cpuIdle = idle;
    cpuTotal = total;
    std::ifstream mi("/proc/meminfo");
    std::string key;
    double value;
    std::string unit;
    double memTotal = 0, memAvail = 0, swapTotal = 0, swapFree = 0;
    while (mi >> key >> value >> unit) {
        if (key == "MemTotal:")
            memTotal = value;
        else if (key == "MemAvailable:")
            memAvail = value;
        else if (key == "SwapTotal:")
            swapTotal = value;
        else if (key == "SwapFree:")
            swapFree = value;
    }
    stats.memTotal = memTotal * 1024;
    stats.mem = memTotal > memAvail ? (memTotal - memAvail) * 1024 : 0; // bytes in use, as the pages read it
    stats.swap = swapTotal > 0 ? 1 - swapFree / swapTotal : 0;
    stats.temp = -1;
    std::error_code ec;
    for (const auto &z : fs::directory_iterator("/sys/class/thermal", ec)) {
        if (!z.path().filename().string().starts_with("thermal_zone"))
            continue;
        const std::string t = readFile(z.path().string() + "/temp", 32);
        if (!t.empty())
            stats.temp = std::max(stats.temp, atof(t.c_str()) / 1000.0);
    }
    stats.gpu = -1;
    for (const auto &c : fs::directory_iterator("/sys/class/drm", ec)) {
        const std::string b = readFile(c.path().string() + "/device/gpu_busy_percent", 16);
        if (!b.empty())
            stats.gpu = atof(b.c_str()) / 100.0;
    }
}

// ---- Storage ---------------------------------------------------------------

void Services::measureStorage(bool force)
{
    struct statvfs s {};
    if (statvfs("/", &s) == 0) {
        storage.total = double(s.f_blocks) * double(s.f_frsize);
        storage.avail = double(s.f_bavail) * double(s.f_frsize);
        storage.used = storage.total - double(s.f_bfree) * double(s.f_frsize);
    }
    const auto now = std::chrono::steady_clock::now();
    if (storageMeasuring || (!force && storage.measured && now - storage.at < std::chrono::minutes(2)))
        return;
    storageMeasuring = true;
    const std::string h = home();
    runAsync({"du", "-sb", "--", h + "/.cache", h + "/.cache/thumbnails", h + "/.local/share/Trash",
              "/var/cache/apt/archives"},
             [this, h](int, std::string out) {
                 std::stringstream ss(out);
                 double bytes;
                 std::string path;
                 storage.caches = storage.thumbnails = storage.trash = storage.apt = 0;
                 while (ss >> bytes && std::getline(ss >> std::ws, path)) {
                     if (path == h + "/.cache")
                         storage.caches = bytes;
                     else if (path == h + "/.cache/thumbnails")
                         storage.thumbnails = bytes;
                     else if (path == h + "/.local/share/Trash")
                         storage.trash = bytes;
                     else if (path == "/var/cache/apt/archives")
                         storage.apt = bytes;
                 }
                 runAsync({"dpkg-query", "-W", "-f=${Installed-Size}\n"}, [this](int, std::string sizes) {
                     std::stringstream s2(sizes);
                     double kb, sum = 0;
                     while (s2 >> kb)
                         sum += kb;
                     storage.apps = sum * 1024;
                     storage.measured = true;
                     storage.at = std::chrono::steady_clock::now();
                     storageMeasuring = false;
                     island->refresh();
                 });
             });
}

// ---- Audio -----------------------------------------------------------------

void Services::refreshAudio()
{
    if (audioLoading)
        return;
    audioLoading = true;
    runAsync({"pw-dump"}, [this](int code, std::string out) {
        audioLoading = false;
        audioAt = std::chrono::steady_clock::now();
        if (code == 0)
            audio = parsePwDump(out);
        island->refresh();
    });
}

void Services::setNodeVolume(uint32_t id, double volume)
{
    char v[16];
    snprintf(v, sizeof v, "%.2f", std::clamp(volume, 0.0, 1.5));
    for (AudioNode &n : audio)
        if (n.id == id)
            n.volume = volume;
    runAsync({"wpctl", "set-volume", std::to_string(id), v});
}

void Services::setDefault(uint32_t id)
{
    runAsync({"wpctl", "set-default", std::to_string(id)}, [this](int, std::string) { refreshAudio(); });
}

// ---- AI usage ---------------------------------------------------------------

static std::string aiFile()
{
    return home() + "/.cache/nexiloop/ai-usage.json";
}

std::vector<AiProvider> Services::ai()
{
    const long long m = mtimeOf(aiFile());
    if (m != aiStamp || aiCache.empty()) {
        aiStamp = m;
        aiCache = m < 0 ? std::vector<AiProvider> {} : parseAiUsage(readFile(aiFile()));
        // No report yet (the probe has not run): what is signed in here, read only from presence.
        if (aiCache.empty()) {
            const std::string h = home();
            const auto present = [&](std::initializer_list<std::string> files, const char *bin) {
                for (const std::string &f : files)
                    if (exists(f))
                        return true;
                return onPath(bin);
            };
            const char *cfg = getenv("XDG_CONFIG_HOME");
            const std::string config = cfg && *cfg ? cfg : h + "/.config";
            struct P {
                const char *id, *name;
                bool here;
            } list[] = {
                {"claude", "Claude", present({h + "/.claude/.credentials.json"}, "claude")},
                {"codex", "Codex", present({h + "/.codex/auth.json"}, "codex")},
                {"cursor", "Cursor", present({config + "/Cursor/User/globalStorage/state.vscdb", h + "/.config/cursor/auth.json"}, "cursor-agent")},
                {"gemini", "Gemini", present({h + "/.gemini/oauth_creds.json"}, "gemini")},
                {"grok", "Grok", present({h + "/.grok/auth.json"}, "grok")},
            };
            for (const P &p : list) {
                AiProvider a;
                a.id = p.id;
                a.name = p.name;
                a.state = p.here ? "unavailable" : "not-signed-in";
                if (p.here)
                    a.note = "Checking…";
                aiCache.push_back(a);
            }
        }
    }
    std::vector<AiProvider> out;
    std::stringstream ss(nexiloop::Config::instance().value("Island/AIProviders", "claude,codex,cursor,gemini,grok"));
    std::string id;
    while (std::getline(ss, id, ','))
        for (const AiProvider &a : aiCache)
            if (a.id == id)
                out.push_back(a);
    return out;
}

void Services::refreshAi(bool force)
{
    const auto now = std::chrono::steady_clock::now();
    const int minutes = std::max(1, int(nexiloop::Config::instance().number("Island/AIRefreshMinutes", 5)));
    if (aiRunning || (!force && aiAt.time_since_epoch().count() && now - aiAt < std::chrono::minutes(minutes)))
        return;
    aiAt = now;
    if (!onPath("nexiloop-ai-usage"))
        return;
    aiRunning = true;
    runAsync({"nexiloop-ai-usage", "--write"}, [this](int, std::string) {
        aiRunning = false;
        aiStamp = -1;
        island->refresh();
    });
}

// ---- On-demand components ---------------------------------------------------

bool Services::componentInstalled(const std::string &c)
{
    if (c == "ocr")
        return onPath("tesseract");
    if (c == "segment")
        return exists("/usr/share/nexiloop/models/u2netp.onnx") && onPath("nexiloop-segment");
    if (c == "pdfshrink")
        return onPath("gs");
    return false;
}

void Services::installComponent(const std::string &c)
{
    if (busy)
        return;
    busy = true;
    busyWhat = "Installing " + c + "…";
    island->toast(busyWhat, "", "restart-linear");
    runAsync({"pkexec", "/usr/lib/nexiloop/ondemand-install", c}, [this, c](int code, std::string) {
        busy = false;
        island->toast(code == 0 ? "Installed " + c : "Could not install " + c, "",
                      code == 0 ? "check-circle-bold" : "danger-triangle-bold");
    });
}

} // namespace cutefish::shell::island
