// The App Store's model on the UI thread: the catalog, what is installed, updates, the install
// queue (with progress on the dock icon and in a notification), images fetched from the network
// and ratings.
#pragma once

#include "catalog.h"

#include "base/dbus.h"
#include "base/process.h"
#include "base/signal.h"

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace store {

enum class JobKind { Install, Remove, UpdateAll };

struct Job
{
    std::string key; // the app's key; "updates" for update-all
    JobKind kind = JobKind::Install;
    std::string name;
    Source source = Source::Flathub;
    std::vector<std::string> refs; // flatpak refs or packages
    bool system = false;
    int percent = -1; // -1 while waiting in the queue
    std::string status;
};

struct UpdateItem
{
    std::string name;
    std::string detail; // "1.2 → 1.3"
    Source source = Source::Flathub;
    std::string ref; // flatpak ref or package
    bool system = false;
    std::string appKey; // the catalog entry, when there is one
};

struct Rating
{
    double average = 0; // 0-5
    int total = 0;
};

class Store
{
public:
    explicit Store(cutefish::base::dbus::Connection* bus);
    ~Store();

    // Loads the cached catalog, then refreshes the sources in the background.
    void start();

    std::shared_ptr<const Catalog> catalog() const { return m_catalog; }
    bool isLoading() const { return m_loading; }
    const std::string& loadingText() const { return m_loadingText; }

    bool isInstalled(const App& app) const;
    std::string installedVersion(const App& app) const;
    std::vector<const App*> installedApps() const;
    // Installed Flatpak apps the catalog does not know (sideloaded, other remotes).
    size_t installedCount() const;

    const Job* job(const std::string& key) const;
    bool busy() const { return !m_queue.empty(); }
    void install(const App& app);
    void remove(const App& app);
    void launch(const App& app);
    void cancel(const std::string& key);

    const std::vector<UpdateItem>& updates() const { return m_updates; }
    bool checkingUpdates() const { return m_checkingUpdates; }
    void checkUpdates();
    void updateAll();

    std::optional<Rating> rating(const App& app) const;
    // Higher for apps more people rated well; ranks search and the category lists.
    int popularity(const App& app) const;

    // A local path for an icon or screenshot: the file itself, or the cached download of a URL
    // ("" while it downloads; imageReady fires with the URL when it lands).
    std::string image(const std::string& source);

    cutefish::base::Signal<> catalogChanged;
    cutefish::base::Signal<> installedChanged;
    cutefish::base::Signal<const std::string&> jobChanged;
    cutefish::base::Signal<> updatesChanged;
    cutefish::base::Signal<const std::string&> imageReady;
    cutefish::base::Signal<const std::string&> failed;

    static std::string cacheDir();
    // The one store of the process; worker threads reach it through posted tasks.
    static Store* s_current;

private:
    void loadCatalog(bool rebuildIfStale);
    void refreshFlathub();
    void refreshInstalled();
    void loadRatings();
    void next();
    void runFlatpak(Job job);
    void runApt(const std::vector<std::string>& arguments);
    void finished(bool ok, const std::string& error);
    void flatpakFinished(bool ok, const std::string& error);
    void progress(int percent, const std::string& status);
    void publishProgress();
    void notify(bool final, bool ok, const std::string& error);
    void startDownloads();

    cutefish::base::dbus::Connection* m_bus;
    std::shared_ptr<const Catalog> m_catalog;
    std::shared_ptr<const Catalog> m_previous;
    bool m_loading = true;
    std::string m_loadingText;
    bool m_flathubRefreshed = false;

    struct FlatpakApp
    {
        std::string version;
        bool system = false;
        std::string ref;
    };
    std::unordered_map<std::string, FlatpakApp> m_flatpaks; // by app id
    std::unordered_map<std::string, std::string> m_packages; // dpkg, by package

    std::deque<Job> m_queue;
    std::unique_ptr<cutefish::base::Process> m_apt;
    std::shared_ptr<std::atomic<bool>> m_cancel;
    std::string m_aptOutput;
    // After update-all's Flatpak part: the packages apt upgrades.
    bool m_aptStage = false;

    std::vector<UpdateItem> m_updates;
    bool m_checkingUpdates = false;

    std::unordered_map<std::string, Rating> m_ratings;

    // Image downloads.
    std::deque<std::string> m_pending;
    std::set<std::string> m_requested;
    std::map<std::string, std::unique_ptr<cutefish::base::Process>> m_downloads;

    // Progress out: the dock's LauncherEntry and one notification, replaced as it goes.
    uint32_t m_notification = 0;
    cutefish::base::dbus::PendingCall m_notifyCall;
    bool m_notifyBusy = false;
    int m_notifiedPercent = -100;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

} // namespace store
