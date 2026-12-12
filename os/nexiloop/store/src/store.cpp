#include "store.h"

#include "apt.h"
#include "flatpak.h"
#include "worker_command.h"

#include "base/desktop_entry.h"
#include "base/event_loop.h"
#include "base/json.h"

#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;
using namespace cutefish;

namespace store {

static constexpr const char* kDesktopId = "nexiloop-store.desktop";
static constexpr const char* kFlatpakRepo = "/usr/share/nexiloop-store/flathub.flatpakrepo";
static constexpr int kMaxDownloads = 6;

static bool trace()
{
    static const bool on = std::getenv("NEXILOOP_STORE_TRACE") != nullptr;
    return on;
}

static long long ageSeconds(const std::string& path)
{
    struct stat st;
    if (::stat(path.c_str(), &st) != 0)
        return -1;
    return (long long)std::time(nullptr) - st.st_mtim.tv_sec;
}

std::string Store::cacheDir()
{
    const char* xdg = std::getenv("XDG_CACHE_HOME");
    const char* home = std::getenv("HOME");
    return (xdg && *xdg ? std::string(xdg) : std::string(home ? home : "/tmp") + "/.cache") + "/nexiloop-store";
}

// Runs `work` on its own thread and `done` with its result back on this loop, unless the store
// is gone by then.
template<typename Work, typename Done>
static void inThread(const std::shared_ptr<char>& alive, Work work, Done done)
{
    base::LoopHandle loop = base::EventLoop::current()->handle();
    std::weak_ptr<char> guard = alive;
    std::thread([loop, guard, work = std::move(work), done = std::move(done)]() mutable {
        auto result = std::make_shared<decltype(work())>(work());
        loop.post([guard, result, done = std::move(done)]() mutable {
            if (guard.lock())
                done(std::move(*result));
        });
    }).detach();
}

Store::Store(base::dbus::Connection* bus)
    : m_bus(bus)
{
    s_current = this;
}

Store::~Store()
{
    if (m_cancel)
        *m_cancel = true;
    if (s_current == this)
        s_current = nullptr;
}

void Store::start()
{
    m_loadingText = "Loading apps…";
    std::error_code ec;
    fs::create_directories(cacheDir(), ec);
    loadCatalog(true);
    refreshInstalled();
    loadRatings();
}

void Store::loadCatalog(bool rebuildIfStale)
{
    const std::string dir = cacheDir();
    struct Result
    {
        std::shared_ptr<const Catalog> cached;
        std::shared_ptr<const Catalog> fresh;
    };
    // First what the cache holds (milliseconds), then a rebuild when the sources changed.
    inThread(m_alive, [dir] {
        auto t0 = std::chrono::steady_clock::now();
        std::shared_ptr<const Catalog> cached(Catalog::load(dir).release());
        if (trace())
            std::fprintf(stderr, "nexiloop-store: cache %zu apps in %lld ms\n", cached ? cached->size() : 0,
                         (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        return cached;
    }, [this, dir, rebuildIfStale](std::shared_ptr<const Catalog> cached) {
        if (cached && cached->size()) {
            m_catalog = cached;
            m_loading = false;
            catalogChanged();
        }
        if (!rebuildIfStale)
            return;
        const std::string stamp = cached ? cached->stamp() : std::string();
        inThread(m_alive, [dir, stamp] {
            SourceFiles sources = SourceFiles::discover(dir + "/deb-icons");
            std::shared_ptr<const Catalog> fresh;
            if (sources.stamp() != stamp && (!sources.flathub.empty() || !sources.debian.empty())) {
                auto t0 = std::chrono::steady_clock::now();
                if (Catalog::build(sources, dir))
                    fresh.reset(Catalog::load(dir).release());
                if (trace())
                    std::fprintf(stderr, "nexiloop-store: rebuilt %zu apps in %lld ms\n", fresh ? fresh->size() : 0,
                                 (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
            }
            return fresh;
        }, [this](std::shared_ptr<const Catalog> fresh) {
            if (fresh && fresh->size()) {
                m_catalog = fresh;
                m_loading = false;
                catalogChanged();
            }
            if (!m_flathubRefreshed)
                refreshFlathub();
            else if (!m_catalog) {
                m_loading = false;
                m_loadingText = "No apps found. Check your connection and try again.";
                catalogChanged();
            }
        });
    });
}

void Store::refreshFlathub()
{
    m_flathubRefreshed = true;
    if (!flatpak::available()) {
        m_loading = false;
        m_loadingText = "No local catalog. Install Flatpak or refresh Debian metadata.";
        catalogChanged();
        return;
    }
    if (!m_catalog)
        m_loadingText = "Downloading the Flathub catalog…";
    catalogChanged();
    const char* home = std::getenv("HOME");
    const std::string userXml = std::string(home ? home : "") + "/.local/share/flatpak/appstream/flathub/";
    inThread(m_alive, [userXml] {
        std::string error;
        flatpak::ensureUserRemote(kFlatpakRepo, &error);
        // Refreshed every six hours.
        long long age = -1;
        for (const char* arch : {"x86_64", "aarch64"})
            if (long long a = ageSeconds(userXml + arch + "/active/appstream.xml.gz"); a >= 0)
                age = a;
        bool changed = false;
        if (age < 0 || age > 6 * 3600) {
            changed = flatpak::updateAppstream("flathub", &error);
            if (!changed)
                std::fprintf(stderr, "nexiloop-store: Flathub metadata: %s\n", error.c_str());
        }
        return std::make_pair(changed, error);
    }, [this](std::pair<bool, std::string> result) {
        if (result.first) {
            loadCatalog(true);
        } else if (!m_catalog) {
            m_loading = false;
            m_loadingText = result.second.empty() ? "No apps found." : "Could not reach Flathub: " + result.second;
            catalogChanged();
        }
    });
}

void Store::refreshInstalled()
{
    using Result = std::pair<std::vector<flatpak::Installed>, std::unordered_map<std::string, std::string>>;
    inThread(m_alive, [] {
        return Result(flatpak::listInstalled(), apt::installedPackages());
    }, [this](Result r) {
        m_flatpaks.clear();
        for (const flatpak::Installed& i : r.first)
            m_flatpaks[i.id] = {i.version, i.system, i.ref};
        m_packages = std::move(r.second);
        installedChanged();
    });
}

void Store::loadRatings()
{
    const std::string path = cacheDir() + "/ratings.json";
    inThread(m_alive, [path] {
        std::unordered_map<std::string, Rating> out;
        const long long age = ageSeconds(path);
        if (age < 0 || age > 7 * 86400) {
            if (workerCommand({"/usr/bin/curl", "-sfL", "--max-time", "60", "-o", path + ".part",
                               "https://odrs.gnome.org/1.0/reviews/api/ratings"}))
                std::rename((path + ".part").c_str(), path.c_str());
            else if (age < 0)
                return out;
        }
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        const auto json = base::json::Value::parse(ss.str());
        if (!json || !json->isObject())
            return out;
        for (const auto& [id, v] : json->toObject()) {
            if (!v.isObject())
                continue;
            int total = 0;
            double sum = 0;
            for (int s = 0; s <= 5; ++s) {
                const int n = int(v["star" + std::to_string(s)].toInt());
                total += n;
                sum += s * n;
            }
            // star0 is "no stars given"; leave it out of the mean.
            const int rated = total - int(v["star0"].toInt());
            if (rated <= 0)
                continue;
            std::string key = id;
            if (key.ends_with(".desktop"))
                key.resize(key.size() - 8);
            out[lowered(key)] = {sum / rated, rated};
        }
        return out;
    }, [this](std::unordered_map<std::string, Rating> ratings) {
        m_ratings = std::move(ratings);
        if (!m_ratings.empty())
            catalogChanged();
    });
}

std::optional<Rating> Store::rating(const App& app) const
{
    auto look = [&](std::string id) -> std::optional<Rating> {
        if (id.ends_with(".desktop"))
            id.resize(id.size() - 8);
        const auto it = m_ratings.find(lowered(id));
        if (it == m_ratings.end())
            return std::nullopt;
        return it->second;
    };
    if (auto r = look(app.id))
        return r;
    if (!app.desktopId.empty())
        return look(app.desktopId);
    return std::nullopt;
}

int Store::popularity(const App& app) const
{
    const auto r = rating(app);
    if (!r)
        return 0;
    return int(std::log2(1.0 + r->total) * 6 * std::clamp(r->average / 4.0, 0.25, 1.25));
}

bool Store::isInstalled(const App& app) const
{
    if (app.source == Source::Flathub)
        return m_flatpaks.count(app.packageName()) != 0;
    return m_packages.count(app.ref) != 0;
}

std::string Store::installedVersion(const App& app) const
{
    if (app.source == Source::Flathub) {
        const auto it = m_flatpaks.find(app.packageName());
        return it == m_flatpaks.end() ? std::string() : it->second.version;
    }
    const auto it = m_packages.find(app.ref);
    return it == m_packages.end() ? std::string() : it->second;
}

std::vector<const App*> Store::installedApps() const
{
    std::vector<const App*> out;
    if (!m_catalog)
        return out;
    for (const App& app : m_catalog->apps())
        if (isInstalled(app))
            out.push_back(&app);
    std::sort(out.begin(), out.end(), [](const App* a, const App* b) { return lowered(a->name) < lowered(b->name); });
    return out;
}

size_t Store::installedCount() const
{
    return installedApps().size();
}

const Job* Store::job(const std::string& key) const
{
    for (const Job& j : m_queue)
        if (j.key == key)
            return &j;
    return nullptr;
}

void Store::install(const App& app)
{
    if (job(app.key()))
        return;
    Job j;
    j.key = app.key();
    j.kind = JobKind::Install;
    j.name = app.name;
    j.source = app.source;
    j.refs = {app.ref};
    m_queue.push_back(j);
    jobChanged(j.key);
    if (m_queue.size() == 1)
        next();
    else
        publishProgress();
}

void Store::remove(const App& app)
{
    if (job(app.key()))
        return;
    Job j;
    j.key = app.key();
    j.kind = JobKind::Remove;
    j.name = app.name;
    j.source = app.source;
    if (app.source == Source::Flathub) {
        const auto it = m_flatpaks.find(app.packageName());
        j.refs = {it != m_flatpaks.end() && !it->second.ref.empty() ? it->second.ref : app.ref};
        j.system = it != m_flatpaks.end() && it->second.system;
    } else {
        j.refs = {app.ref};
    }
    m_queue.push_back(j);
    jobChanged(j.key);
    if (m_queue.size() == 1)
        next();
}

void Store::cancel(const std::string& key)
{
    for (auto it = m_queue.begin(); it != m_queue.end(); ++it) {
        if (it->key != key)
            continue;
        if (it == m_queue.begin()) {
            // Running: Flatpak stops at its next progress tick; apt's helper is left to finish
            // dpkg's work (stopping dpkg half-way breaks the system).
            if (m_cancel)
                *m_cancel = true;
        } else {
            m_queue.erase(it);
            jobChanged(key);
            publishProgress();
        }
        return;
    }
}

void Store::launch(const App& app)
{
    if (app.source == Source::Flathub) {
        base::Process::startDetached("flatpak", {"run", app.packageName()});
        return;
    }
    // A Debian app: its desktop entry's command.
    std::vector<std::string> dirs = {"/usr/share/applications/", "/usr/local/share/applications/"};
    for (const std::string& dir : dirs) {
        const std::string path = dir + app.desktopId;
        std::ifstream in(path);
        if (!in)
            continue;
        std::stringstream ss;
        ss << in.rdbuf();
        const auto entry = base::DesktopEntry::parse(app.desktopId, path, ss.str());
        if (!entry)
            continue;
        std::vector<std::string> command = entry->command();
        if (command.empty())
            continue;
        const std::string program = command.front();
        command.erase(command.begin());
        base::Process::startDetached(program, command);
        return;
    }
    // No entry under that name: the package's own binary, by its name.
    base::Process::startDetached(app.ref, {});
}

void Store::next()
{
    if (m_queue.empty()) {
        publishProgress();
        return;
    }
    Job& j = m_queue.front();
    m_aptStage = false;
    j.percent = 0;
    if (j.kind == JobKind::Refresh) {
        runApt({"refresh"});
        return;
    }
    j.status = j.kind == JobKind::Remove ? "Removing…" : "Preparing…";
    m_notifiedPercent = -100;
    m_cancel = std::make_shared<std::atomic<bool>>(false);
    jobChanged(j.key);
    publishProgress();
    notify(false, true, {});
    if (j.kind == JobKind::UpdateAll) {
        runFlatpak(j);
        return;
    }
    if (j.source == Source::Flathub) {
        runFlatpak(j);
    } else {
        std::vector<std::string> args = {j.kind == JobKind::Remove ? "remove" : "install"};
        args.insert(args.end(), j.refs.begin(), j.refs.end());
        runApt(args);
    }
}

void Store::runFlatpak(Job j)
{
    base::LoopHandle loop = base::EventLoop::current()->handle();
    std::weak_ptr<char> guard = m_alive;
    std::shared_ptr<std::atomic<bool>> cancel = m_cancel;
    // Update-all: the user's refs, then the system's (Flatpak asks polkit for those).
    std::vector<UpdateItem> updates = m_updates;
    std::thread([loop, guard, cancel, j, updates] {
        std::string error;
        bool ok = true;
        auto post = [&](int percent, const std::string& status) {
            loop.post([guard, percent, status] {
                if (!guard.lock())
                    return;
                if (auto* store = Store::s_current)
                    store->progress(percent, status);
            });
        };
        if (j.kind == JobKind::UpdateAll) {
            std::vector<std::string> user, system;
            for (const UpdateItem& u : updates) {
                if (u.source != Source::Flathub)
                    continue;
                (u.system ? system : user).push_back(u.ref);
            }
            const int parts = int(!user.empty()) + int(!system.empty());
            int done = 0;
            for (bool sys : {false, true}) {
                const auto& refs = sys ? system : user;
                if (refs.empty() || !ok)
                    continue;
                ok = flatpak::run(flatpak::Op::Update, refs, sys, {}, [&](int p, const std::string& s) {
                    post((done * 100 + p) / std::max(1, parts) * 4 / 5, s);
                }, cancel.get(), &error);
                ++done;
            }
        } else {
            ok = flatpak::run(j.kind == JobKind::Remove ? flatpak::Op::Remove : flatpak::Op::Install, j.refs, j.system,
                              "flathub", post, cancel.get(), &error);
        }
        if (cancel->load() && !ok)
            error = "Cancelled.";
        loop.post([guard, ok, error] {
            if (!guard.lock())
                return;
            if (auto* store = Store::s_current)
                store->flatpakFinished(ok, error);
        });
    }).detach();
}

void Store::flatpakFinished(bool ok, const std::string& error)
{
    if (m_queue.empty())
        return;
    Job& j = m_queue.front();
    if (j.kind == JobKind::UpdateAll && ok) {
        std::vector<std::string> args = {"upgrade"};
        bool any = false;
        for (const UpdateItem& u : m_updates)
            any = any || u.source == Source::Debian;
        if (any) {
            m_aptStage = true;
            runApt(args);
            return;
        }
    }
    finished(ok, error);
}

void Store::runApt(const std::vector<std::string>& arguments)
{
    m_apt = std::make_unique<base::Process>();
    m_aptOutput.clear();
    std::vector<std::string> args = {apt::kHelper};
    args.insert(args.end(), arguments.begin(), arguments.end());
    m_apt->onStandardOutput = [this](std::string_view data) {
        m_aptOutput += data;
        size_t nl;
        while ((nl = m_aptOutput.find('\n')) != std::string::npos) {
            const std::string line = m_aptOutput.substr(0, nl);
            m_aptOutput.erase(0, nl + 1);
            std::string status;
            int p = apt::progressOf(line, &status);
            if (p < 0)
                continue;
            if (m_aptStage)
                p = 80 + p / 5;
            progress(p, status);
        }
    };
    m_apt->onFinished = [this](int code, bool crashed) {
        std::string error;
        if (crashed || code != 0) {
            // pkexec: 126 = the prompt was dismissed, 127 = not authorised.
            if (code == 126 || code == 127)
                error = "Authentication was cancelled.";
            else {
                error = m_apt->standardError();
                const size_t e = error.rfind("E: ");
                error = e != std::string::npos ? error.substr(e + 3) : "apt failed (exit " + std::to_string(code) + ").";
                while (!error.empty() && (error.back() == '\n' || error.back() == ' '))
                    error.pop_back();
            }
        }
        base::EventLoop::current()->post([this, ok = error.empty(), error] { finished(ok, error); });
    };
    if (!m_apt->start("pkexec", args))
        finished(false, "Could not start pkexec.");
    else if (!m_queue.empty())
        progress(1, "Waiting for your password…");
}

void Store::progress(int percent, const std::string& status)
{
    if (m_queue.empty())
        return;
    Job& j = m_queue.front();
    j.percent = std::clamp(percent, 0, 100);
    if (!status.empty())
        j.status = status;
    jobChanged(j.key);
    publishProgress();
    if (j.kind != JobKind::Refresh && std::abs(j.percent - m_notifiedPercent) >= 5)
        notify(false, true, {});
}

void Store::finished(bool ok, const std::string& error)
{
    if (m_queue.empty())
        return;
    if (m_queue.front().kind == JobKind::Refresh) {
        m_queue.pop_front();
        m_apt.reset();
        jobChanged("refresh");
        if (!ok)
            failed("Couldn’t refresh Debian: " + error);
        else {
            loadCatalog(true);
            checkUpdates();
        }
        next();
        return;
    }
    notify(true, ok, error);
    const Job j = m_queue.front();
    m_queue.pop_front();
    m_apt.reset();
    jobChanged(j.key);
    if (!ok)
        failed((j.kind == JobKind::Remove ? "Couldn’t remove " : j.kind == JobKind::UpdateAll ? "Couldn’t update" : "Couldn’t install ")
               + (j.kind == JobKind::UpdateAll ? std::string() : j.name) + (error.empty() ? "" : ": " + error));
    refreshInstalled();
    if (j.kind == JobKind::UpdateAll || ok)
        checkUpdates();
    next();
}

void Store::publishProgress()
{
    if (!m_bus)
        return;
    base::dbus::VariantMap props;
    const bool running = !m_queue.empty() && m_queue.front().percent >= 0;
    props["progress"] = base::dbus::Variant(running ? m_queue.front().percent / 100.0 : 0.0);
    props["progress-visible"] = base::dbus::Variant(running);
    props["count"] = base::dbus::Variant(int64_t(m_queue.size()));
    props["count-visible"] = base::dbus::Variant(m_queue.size() > 1);
    m_bus->emitSignal("/com/canonical/unity/launcherentry/nexiloop_store", "com.canonical.Unity.LauncherEntry", "Update",
                      std::string("application://") + kDesktopId, props);
}

void Store::notify(bool final, bool ok, const std::string& error)
{
    if (!m_bus || m_queue.empty())
        return;
    const Job& j = m_queue.front();
    if (!final && m_notifyBusy)
        return;
    std::string summary, body;
    const bool update = j.kind == JobKind::UpdateAll;
    if (!final) {
        summary = update ? "Updating apps" : (j.kind == JobKind::Remove ? "Removing " : "Installing ") + j.name;
        body = std::to_string(std::max(0, j.percent)) + "%" + (j.status.empty() ? "" : " · " + j.status);
        m_notifiedPercent = j.percent;
    } else if (ok) {
        summary = update ? "Apps are up to date" : j.name + (j.kind == JobKind::Remove ? " was removed" : " is ready");
        body = update ? "Every update is installed." : j.kind == JobKind::Remove ? "" : "Installed from " + std::string(sourceName(j.source)) + ".";
    } else {
        summary = update ? "Updates didn’t finish" : (j.kind == JobKind::Remove ? "Couldn’t remove " : "Couldn’t install ") + j.name;
        body = error;
    }
    base::dbus::VariantMap hints;
    hints["desktop-entry"] = base::dbus::Variant(std::string("nexiloop-store"));
    if (!final) {
        hints["value"] = base::dbus::Variant(int32_t(std::max(0, j.percent)));
        hints["transient"] = base::dbus::Variant(true);
    }
    base::dbus::Proxy server(m_bus, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                             "org.freedesktop.Notifications");
    m_notifyBusy = true;
    const uint32_t replaces = m_notification;
    if (final)
        m_notification = 0;
    std::weak_ptr<char> guard = m_alive;
    m_notifyCall = server.callAsync(
            "Notify",
            [this, guard, final](const base::dbus::Reply& reply) {
                if (!guard.lock())
                    return;
                m_notifyBusy = false;
                uint32_t id = 0;
                if (!final && reply.read(id))
                    m_notification = id;
            },
            std::string("App Store"), replaces, std::string("nexiloop-store"), summary, body, std::vector<std::string> {},
            hints, int32_t(final ? 6000 : 0));
}

void Store::refreshSources()
{
    if (busy() || m_checkingUpdates)
        return;
    Job refresh;
    refresh.key = "refresh";
    refresh.kind = JobKind::Refresh;
    m_queue.push_back(refresh);
    next();
}

void Store::checkUpdates()
{
    if (m_checkingUpdates)
        return;
    m_checkingUpdates = true;
    updatesChanged();
    using Result = std::pair<std::vector<flatpak::Installed>, std::vector<apt::Upgrade>>;
    inThread(m_alive, [] {
        return Result(flatpak::listUpdates(), apt::upgradable());
    }, [this](Result r) {
        m_checkingUpdates = false;
        m_updates.clear();
        for (const flatpak::Installed& i : r.first) {
            UpdateItem u;
            u.source = Source::Flathub;
            u.ref = i.ref;
            u.system = i.system;
            u.name = !i.name.empty() ? i.name : i.id;
            u.detail = i.ref.starts_with("runtime/") ? "Runtime" : (i.version.empty() ? "Flathub" : "Flathub · " + i.version);
            if (m_catalog)
                if (const App* a = m_catalog->find(Source::Flathub, i.id)) {
                    u.appKey = a->key();
                    u.name = a->name;
                }
            m_updates.push_back(std::move(u));
        }
        for (const apt::Upgrade& p : r.second) {
            UpdateItem u;
            u.source = Source::Debian;
            u.ref = p.package;
            u.name = p.package;
            u.detail = p.from + " → " + p.to;
            u.system = true;
            if (m_catalog)
                if (const App* a = m_catalog->find(Source::Debian, p.package)) {
                    u.appKey = a->key();
                    u.name = a->name;
                }
            m_updates.push_back(std::move(u));
        }
        // Apps first, then runtimes and system packages.
        std::stable_sort(m_updates.begin(), m_updates.end(),
                         [](const UpdateItem& a, const UpdateItem& b) { return !a.appKey.empty() && b.appKey.empty(); });
        updatesChanged();
    });
}

void Store::updateAll()
{
    if (job("updates") || m_updates.empty())
        return;
    Job j;
    j.key = "updates";
    j.kind = JobKind::UpdateAll;
    j.name = "Updates";
    m_queue.push_back(j);
    jobChanged(j.key);
    if (m_queue.size() == 1)
        next();
}

std::string Store::image(const std::string& source)
{
    if (source.empty() || source.front() == '/')
        return source;
    if (!source.starts_with("https://") && !source.starts_with("http://"))
        return {};
    const std::string dir = cacheDir() + "/images";
    std::string ext = fs::path(source).extension().string();
    if (ext.size() > 5 || ext.empty())
        ext = ".img";
    char name[32];
    std::snprintf(name, sizeof name, "%016zx", std::hash<std::string> {}(source));
    const std::string path = dir + "/" + name + ext;
    struct stat st;
    if (::stat(path.c_str(), &st) == 0 && st.st_size > 0)
        return path;
    if (!m_requested.insert(source).second)
        return {};
    m_pending.push_back(source);
    startDownloads();
    return {};
}

void Store::startDownloads()
{
    const std::string dir = cacheDir() + "/images";
    std::error_code ec;
    fs::create_directories(dir, ec);
    while (!m_pending.empty() && int(m_downloads.size()) < kMaxDownloads) {
        // Newest first: what the page just asked for.
        const std::string url = m_pending.back();
        m_pending.pop_back();
        std::string ext = fs::path(url).extension().string();
        if (ext.size() > 5 || ext.empty())
            ext = ".img";
        char name[32];
        std::snprintf(name, sizeof name, "%016zx", std::hash<std::string> {}(url));
        const std::string path = dir + "/" + name + ext;
        auto process = std::make_unique<base::Process>();
        base::Process* p = process.get();
        p->onFinished = [this, url, path](int code, bool) {
            const bool ok = code == 0 && std::rename((path + ".part").c_str(), path.c_str()) == 0;
            base::EventLoop::current()->post([this, url, ok] {
                m_downloads.erase(url);
                if (ok)
                    imageReady(url);
                else
                    m_requested.erase(url);
                startDownloads();
            });
        };
        if (p->start("curl", {"-sfL", "--max-time", "40", "-o", path + ".part", url}))
            m_downloads[url] = std::move(process);
    }
}

Store* Store::s_current = nullptr;

} // namespace store
