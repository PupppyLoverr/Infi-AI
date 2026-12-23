// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/dock/dock_model.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "base/application_bundle.h"
#include "base/i18n.h"
#include "base/mime_database.h"
#include "base/settings.h"
#include "shell/common/app_launcher.h"
#include "shell/common/file_thread.h"
#include "shell/common/running_applications.h"
#include "shell/common/task_manager.h"
#include "shell/common/task_windows.h"
#include "shell/common/text_match.h"

using cutefish::i18n::tr;

namespace cutefish::shell {

namespace {

// nexiloop: an app unpacked outside the package system (/opt/zen, ~/Applications/…) has no
// desktop entry and no theme icon under its app id, so the Dock showed a blank tile. Its own
// icon is looked for beside its executable: Firefox-based browsers (Zen, Floorp, LibreWolf…)
// keep it in browser/chrome/icons/default, Electron and most tarballs at the top or in icons/.
std::string bundledIcon(int64_t pid, const std::string &appId)
{
    namespace fs = std::filesystem;
    if (pid <= 0)
        return {};
    std::error_code error;
    const fs::path exe = fs::read_symlink("/proc/" + std::to_string(pid) + "/exe", error);
    if (error || exe.empty())
        return {};
    const std::string path = exe.string();
    if (path.starts_with("/usr/") || path.starts_with("/bin/") || path.starts_with("/sbin/"))
        return {};
    const fs::path dir = exe.parent_path();
    const std::string name = exe.filename().string();
    const std::vector<fs::path> candidates {
            dir / "browser/chrome/icons/default/default128.png",
            dir / "browser/chrome/icons/default/default64.png",
            dir / "chrome/icons/default/default128.png",
            dir / (appId + ".svg"), dir / (appId + ".png"),
            dir / (name + ".svg"), dir / (name + ".png"),
            dir / "icon.svg", dir / "icon.png",
            dir / "icons" / (appId + ".png"), dir / "icons/128x128.png", dir / "icons/icon.png",
            dir / "resources/app/icon.png", dir / "resources/icon.png",
            dir.parent_path() / "share/icons/hicolor/128x128/apps" / (appId + ".png"),
    };
    for (const fs::path &candidate : candidates) {
        if (fs::is_regular_file(candidate, error))
            return candidate.string();
    }
    return {};
}

} // namespace

namespace pinned_applications {

static constexpr const char *kKey = "Dock/Pinned";

// nexiloop: the Dock's terminal is the one chosen in Settings > Default Apps
// (~/.config/nexiloop/default-apps.conf, terminal=<desktop id>); nexiloop Terminal when unset.
static std::string defaultTerminal()
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    const std::string dir = config && *config ? std::string(config) : std::string(home ? home : "/tmp") + "/.config";
    std::string id;
    if (FILE *f = fopen((dir + "/nexiloop/default-apps.conf").c_str(), "r")) {
        char line[512];
        while (fgets(line, sizeof line, f)) {
            std::string l(line);
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' '))
                l.pop_back();
            if (l.rfind("terminal=", 0) == 0)
                id = l.substr(9);
        }
        fclose(f);
    }
    if (id.size() > 8 && id.compare(id.size() - 8, 8, ".desktop") == 0)
        id.resize(id.size() - 8);
    if (id.empty())
        id = std::filesystem::exists("/usr/share/applications/nexiloop-terminal.desktop") ? "nexiloop-terminal"
                                                                                          : "cutefish-terminal";
    return id;
}

static std::string defaultSettings()
{
    return std::filesystem::exists("/usr/share/applications/cupertino-settings.desktop") ? "cupertino-settings"
                                                                                         : "cutefish-settings";
}

static void useDefaultTerminal(std::vector<std::string> &ids)
{
    const std::string terminal = defaultTerminal();
    const std::string settingsApp = defaultSettings();
    std::vector<std::string> deduped;
    deduped.reserve(ids.size());
    for (std::string &id : ids) {
        if (id == "cutefish-terminal" || id == "nexiloop-terminal")
            id = terminal;
        else if (id == "cutefish-settings" || id == "cupertino-settings")
            id = settingsApp;
        if (std::find(deduped.begin(), deduped.end(), id) == deduped.end())
            deduped.push_back(id);
    }
    ids = std::move(deduped);
}

const std::vector<std::string> &defaults()
{
    static std::vector<std::string> list;
    list = {
            "cutefish-filemanager", "cutefish-terminal",     "nexiloop-ask",        "nexiloop-store",  "cutefish-settings",
            "cutefish-calculator",  "cutefish-debinstaller", "cutefish-screenshot", "cutefish-videoplayer",
    };
    useDefaultTerminal(list);
    return list;
}

std::optional<std::vector<std::string>> load(const std::string &path)
{
    const base::Settings settings(path);
    if (!settings.contains(kKey))
        return std::nullopt;
    std::vector<std::string> ids = settings.stringListValue(kKey);
    useDefaultTerminal(ids);
    return ids;
}

void save(const std::string &path, const std::vector<std::string> &desktopIds)
{
    writeSettings(path, [desktopIds](base::Settings &settings) { settings.setValue(kKey, desktopIds); });
}

} // namespace pinned_applications

static std::string absolutePath(const std::string &path)
{
    std::error_code error;
    return std::filesystem::absolute(path, error).lexically_normal().string();
}

DockModel::DockModel(TaskManager &tasks, ApplicationLauncher &launcher, std::string pinsPath,
                     RunningApplications *running)
    : m_tasks(tasks)
    , m_windows(tasks.taskWindows())
    , m_applications(tasks.applicationSource())
    , m_launcher(launcher)
    , m_running(running)
    , m_pinsPath(std::move(pinsPath))
{
    m_installedTimer.setSingleShot(true);
    m_installedTimer.onTimeout = [this] { checkInstalled(); };

    m_subscriptions.push_back(m_tasks.readyChanged.connect([this] { load(); }));
    m_subscriptions.push_back(
            m_tasks.applicationAdded.connect([this](const std::string &a) { syncApplication(a); }));
    m_subscriptions.push_back(
            m_tasks.applicationRemoved.connect([this](const std::string &a) { syncApplication(a); }));
    m_subscriptions.push_back(
            m_tasks.applicationChanged.connect([this](const std::string &a) { syncApplication(a); }));
    m_subscriptions.push_back(m_windows.activeWindowChanged.connect([this](uint64_t id) { onActiveChanged(id); }));
    if (m_running) {
        m_subscriptions.push_back(
                m_running->changed.connect([this](const std::string &a) { syncApplication(a); }));
    }
    // The task manager was connected first, so windows match a new scan before
    // the pins do.
    m_subscriptions.push_back(m_applications.changed.connect([this] { onApplicationsChanged(); }));

    m_pinsJob = runOnFileThread([path = m_pinsPath] { return pinned_applications::load(path); },
                                [this](std::optional<std::vector<std::string>> saved) {
                                    m_savedPins = std::move(saved);
                                    load();
                                });
}

DockModel::~DockModel() = default;

int DockModel::indexOf(const std::string &id) const
{
    for (size_t row = 0; row < m_items.size(); ++row) {
        if (m_items[row]->id == id)
            return int(row);
    }
    return -1;
}

int DockModel::rowOf(const DockItem *item) const
{
    for (size_t row = 0; row < m_items.size(); ++row) {
        if (m_items[row].get() == item)
            return int(row);
    }
    return -1;
}

DockItem *DockModel::findById(const std::string &id) const
{
    const int row = indexOf(id);
    return row < 0 ? nullptr : m_items[size_t(row)].get();
}

DockItem *DockModel::findByWindow(uint64_t window) const
{
    for (const auto &item : m_items) {
        if (std::find(item->windows.begin(), item->windows.end(), window) != item->windows.end())
            return item.get();
    }
    return nullptr;
}

DockItem *DockModel::findByDesktop(const std::string &desktopFile, DesktopEntryPtr *entry) const
{
    DesktopEntryPtr found = m_applications.byPath(desktopFile);
    if (!found)
        found = m_applications.byId(desktopFile);
    if (entry)
        *entry = found;
    if (found)
        return findById(found->id);

    if (!desktopFile.empty()) {
        const std::string path = absolutePath(desktopFile);
        for (const auto &item : m_items) {
            if (!item->desktopPath.empty() && absolutePath(item->desktopPath) == path)
                return item.get();
        }
    }
    return findById(desktopFile);
}

static bool isBundle(const DockItem &item)
{
    return !base::bundle::bundlePath(item.desktopPath).empty();
}

static void showMissingBundle(DockItem *item)
{
    item->uninstalled = true;
    item->missing = true;
}

void DockModel::updateFromEntry(DockItem *item, const base::DesktopEntry &entry) const
{
    item->id = entry.id;
    if (!entry.icon.empty())
        item->iconName = entry.icon;
    else if (entry.bundle)
        item->iconName = "application-x-executable";
    if (!entry.name.empty())
        item->visibleName = entry.name;
    item->desktopPath = entry.path;
    // A bundle outside ~/Applications is not listed, yet it runs.
    if (entry.shouldShow() || entry.bundle) {
        item->uninstalled = false;
        item->missing = false;
    }
}

void DockModel::changed(DockItem *item)
{
    const int row = rowOf(item);
    if (row >= 0) {
        dataChanged(row, row);
        sectionsChanged();
    }
}

int DockModel::pinnedCount() const
{
    return int(std::count_if(m_items.begin(), m_items.end(),
                             [](const auto &item) { return item->fixed || item->isPinned; }));
}

int DockModel::firstMovableRow() const
{
    int row = 0;
    while (row < count() && m_items[size_t(row)]->fixed)
        ++row;
    return row;
}

void DockModel::addItem(const std::string &desktopFile)
{
    insert(desktopFile, count());
}

void DockModel::removeItem(const std::string &desktopFile)
{
    if (DockItem *item = findByDesktop(desktopFile))
        unPin(item->id);
}

bool DockModel::isDesktopPinned(const std::string &desktopFile) const
{
    const DockItem *item = findByDesktop(desktopFile);
    return item && item->isPinned;
}

int DockModel::desktopRow(const std::string &desktopFile)
{
    DesktopEntryPtr entry;
    DockItem *item = findByDesktop(desktopFile, &entry);
    if (item && entry) {
        updateFromEntry(item, *entry);
        changed(item);
    }
    return rowOf(item);
}

void DockModel::clicked(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item)
        return;

    if (item->id != kLaunchpadId && hideLaunchpad)
        hideLaunchpad();

    if (item->windows.empty()) {
        if (stillLaunching(*item, std::chrono::steady_clock::now()))
            return;
        if (openNewInstance(item->id))
            if (DockItem *started = findById(id))
                started->launchedAt = std::chrono::steady_clock::now();
    } else if (unhide(item)) {
        if (item->currentActive >= item->windows.size())
            item->currentActive = 0;
        m_windows.activate(item->windows[item->currentActive]);
    } else if (item->windows.size() > 1) {
        if (++item->currentActive == item->windows.size())
            item->currentActive = 0;
        m_windows.activate(item->windows[item->currentActive]);
    } else {
        m_windows.activate(item->windows.front());
    }
}

void DockModel::raiseWindow(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item || item->windows.empty())
        return;
    if (item->currentActive >= item->windows.size())
        item->currentActive = 0;
    if (hideLaunchpad)
        hideLaunchpad();
    unhide(item);
    m_windows.activate(item->windows[item->currentActive]);
}

std::vector<DockModel::WindowInfo> DockModel::windows(const std::string &id) const
{
    std::vector<WindowInfo> list;
    const DockItem *item = findById(id);
    if (!item)
        return list;
    const uint64_t active = m_windows.activeWindow();
    for (uint64_t window : item->windows) {
        const TaskWindow *client = m_windows.window(window);
        const std::string title = client ? client->title : std::string();
        list.push_back({window, title.empty() ? item->visibleName : title, window == active});
    }
    return list;
}

std::shared_ptr<compositor::MenuModel> DockModel::dockMenu(const std::string &id) const
{
    const DockItem *item = findById(id);
    if (!item)
        return nullptr;
    for (uint64_t window : item->windows) {
        const TaskWindow *client = m_windows.window(window);
        if (client && client->dockMenu)
            return client->dockMenu;
    }
    return nullptr;
}

void DockModel::activateWindow(uint64_t window)
{
    DockItem *item = findByWindow(window);
    if (!item)
        return;
    if (hideLaunchpad)
        hideLaunchpad();
    item->currentActive = size_t(std::find(item->windows.begin(), item->windows.end(), window) - item->windows.begin());
    m_windows.activate(window);
}

bool DockModel::unhide(DockItem *item)
{
    bool wasHidden = false;
    for (uint64_t window : item->windows) {
        const TaskWindow *client = m_windows.window(window);
        if (!client || !client->hidden)
            continue;
        m_windows.setHidden(window, false);
        wasHidden = true;
    }
    return wasHidden;
}

bool DockModel::openNewInstance(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item)
        return false;

    if (item->id == kLaunchpadId) {
        if (toggleLaunchpad)
            toggleLaunchpad();
        return true;
    }

    if (hideLaunchpad)
        hideLaunchpad();

    // Without a desktop entry there is no command: a client's app id could name
    // a program it wrote.
    const DesktopEntryPtr entry = m_applications.byId(item->id);
    if (!entry && item->missing) {
        base::DesktopEntry bundle;
        bundle.id = item->desktopPath;
        m_launcher.launch(bundle);
    } else if (entry && entry->bundle && entry->exec.empty()) {
        ApplicationLauncher::openInFileManager(entry->path);
    } else if (entry) {
        m_launcher.launch(*entry);
    } else {
        return false;
    }
    if (launched && !item->running && (!entry || entry->startupNotify))
        launched(item->id);
    return true;
}

void DockModel::quit(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item)
        return;

    if (item->windows.empty()) {
        if (item->running && m_running)
            m_running->quit(item->id);
        return;
    }

    std::vector<std::string> quitIds;
    bool anyProcess = false;
    for (uint64_t window : std::vector<uint64_t>(item->windows)) {
        const TaskWindow *client = m_windows.window(window);
        if (!client)
            continue;
        anyProcess |= client->pid != 0;
        const std::string appId = toLower(client->appId);
        if (!appId.empty()) {
            if (std::find(quitIds.begin(), quitIds.end(), appId) != quitIds.end())
                continue;
            quitIds.push_back(appId);
        }
        m_windows.quitApplication(window);
    }

    if (anyProcess)
        return;
    std::string runtimeId;
    if (const DesktopEntryPtr entry = m_applications.byPath(item->desktopPath))
        runtimeId = entry->id;
    if (runtimeId.empty())
        return;
    auto timer = std::make_unique<base::Timer>();
    base::Timer *raw = timer.get();
    raw->setSingleShot(true);
    raw->onTimeout = [this, runtimeId, id] {
        const DockItem *current = findById(id);
        if (!current || current->windows.empty())
            m_launcher.quitApplication(runtimeId);
    };
    raw->start(kQuitGrace);
    // Timers that went off are dropped here, never from their own callback.
    std::erase_if(m_quitTimers, [](const auto &timer) { return !timer->isActive(); });
    m_quitTimers.push_back(std::move(timer));
}

void DockModel::pin(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item || item->fixed || item->isPinned)
        return;
    pinAt(rowOf(item), pinnedCount());
}

void DockModel::unPin(const std::string &id)
{
    DockItem *item = findById(id);
    if (!item || item->fixed || !item->isPinned)
        return;
    unPinAt(rowOf(item), pinnedCount() - 1);
}

void DockModel::unPinAt(int from, int row)
{
    if (from < firstMovableRow() || from >= count())
        return;

    DockItem *item = m_items[size_t(from)].get();
    item->isPinned = false;
    if (!item->running) {
        m_items.erase(m_items.begin() + from);
        rowsRemoved(from, 1);
        sectionsChanged();
    } else {
        moveItem(from, std::clamp(row, pinnedCount(), count() - 1));
        changed(item);
    }
    savePins();
}

static bool listsType(const std::vector<std::string> &listed, const std::string &type)
{
    for (const std::string &entry : listed) {
        if (entry == type || base::mime::inherits(type, entry))
            return true;
        if (entry.ends_with("/*") && type.starts_with(std::string_view(entry).substr(0, entry.size() - 1)))
            return true;
    }
    return false;
}

bool DockModel::opensFiles(const std::string &id, const std::vector<std::string> &mimeTypes) const
{
    const DockItem *item = findById(id);
    const DesktopEntryPtr entry = item ? m_applications.byId(item->id) : nullptr;
    if (!entry || entry->exec.empty() || mimeTypes.empty())
        return false;
    return std::ranges::all_of(mimeTypes, [&](const std::string &type) { return listsType(entry->mimeTypes, type); });
}

bool DockModel::openFiles(const std::string &id, const std::vector<std::string> &paths)
{
    const DockItem *item = findById(id);
    const DesktopEntryPtr entry = item ? m_applications.byId(item->id) : nullptr;
    if (!entry || entry->exec.empty() || paths.empty())
        return false;
    if (hideLaunchpad)
        hideLaunchpad();
    m_launcher.launch(*entry, paths);
    return true;
}

bool DockModel::dropApplication(const std::string &id, int row, bool pinned)
{
    DockItem *item = findById(id);
    if (!item || item->fixed || (item->isPinned && !pinned))
        return false;

    const int from = rowOf(item);
    const int to = from < row ? row - 1 : row;
    if (pinned) {
        if (item->desktopPath.empty())
            return false;
        pinAt(from, to);
    } else {
        moveItem(from, std::clamp(to, pinnedCount(), count() - 1));
        savePins();
    }
    return true;
}

bool DockModel::pinAt(int from, int row)
{
    if (from < firstMovableRow() || from >= count())
        return false;
    DockItem *item = m_items[size_t(from)].get();
    if (item->desktopPath.empty() || item->uninstalled)
        return false;

    const int end = pinnedCount() - (item->isPinned ? 1 : 0);
    item->isPinned = true;
    moveItem(from, std::clamp(row, firstMovableRow(), std::max(firstMovableRow(), end)));
    changed(item);
    savePins();
    return true;
}

void DockModel::move(int from, int to, bool commit)
{
    if (from < firstMovableRow() || from >= count() || to < firstMovableRow() || to >= count())
        return;

    const int boundary = pinnedCount();
    const bool pinned = m_items[size_t(from)]->isPinned;
    if (pinned != (to < boundary)) {
        if (commit && !pinned)
            pinAt(from, to);
        return;
    }
    moveItem(from, to);
}

void DockModel::moveItem(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= count() || to >= count())
        return;
    if (m_items[size_t(from)]->fixed || m_items[size_t(to)]->fixed)
        return;
    auto item = std::move(m_items[size_t(from)]);
    m_items.erase(m_items.begin() + from);
    m_items.insert(m_items.begin() + to, std::move(item));
    rowMoved(from, to);
    sectionsChanged();
}

bool DockModel::insert(const std::string &desktopFile, int row, int existingRow)
{
    DesktopEntryPtr entry;
    DockItem *existing = findByDesktop(desktopFile, &entry);
    if (existingRow >= 0) {
        if (existingRow < firstMovableRow() || existingRow >= count())
            return false;
        existing = m_items[size_t(existingRow)].get();
    }

    row = std::clamp(row, firstMovableRow(), std::max(firstMovableRow(), pinnedCount()));
    if (existing) {
        if (entry)
            updateFromEntry(existing, *entry);
        const int from = rowOf(existing);
        return pinAt(from, from < row ? row - 1 : row);
    }
    if (!entry)
        return false;

    auto item = std::make_unique<DockItem>();
    updateFromEntry(item.get(), *entry);
    item->isPinned = true;
    m_items.insert(m_items.begin() + row, std::move(item));
    rowsInserted(row, 1);
    sectionsChanged();
    savePins();
    return true;
}

std::string DockModel::iconNameForWindow(uint64_t window) const
{
    if (const DockItem *item = findByWindow(window))
        return item->iconName;
    const TaskWindow *client = m_windows.window(window);
    return client ? toLower(client->appId) : std::string();
}

std::string DockModel::appIdForWindow(uint64_t window) const
{
    const DockItem *item = findByWindow(window);
    return item ? item->id : std::string();
}

void DockModel::load()
{
    if (m_loaded || !m_tasks.isReady() || !m_savedPins)
        return;

    m_loaded = true;
    loadPins(*m_savedPins);
    for (const std::string &application : std::vector<std::string>(m_tasks.applications()))
        syncApplication(application);
    if (m_running) {
        for (const std::string &application : m_running->applications())
            syncApplication(application);
    }

    // Saved pins are checked at once; later changes may be an upgrade in
    // progress.
    checkInstalled();
    loaded();
}

void DockModel::retranslate()
{
    if (DockItem *launchpad = findById(kLaunchpadId)) {
        launchpad->visibleName = tr("Apps");
        changed(launchpad);
    }
}

void DockModel::loadPins(const std::optional<std::vector<std::string>> &saved)
{
    auto launchpad = std::make_unique<DockItem>();
    launchpad->id = kLaunchpadId;
    launchpad->iconName = kLaunchpadId;
    launchpad->visibleName = tr("Apps");
    launchpad->fixed = true;

    std::vector<std::unique_ptr<DockItem>> items;
    items.push_back(std::move(launchpad));
    const std::vector<std::string> &ids = saved ? *saved : pinned_applications::defaults();
    for (const std::string &id : ids) {
        const DesktopEntryPtr entry = m_applications.byId(id);
        const bool listed = std::any_of(items.begin(), items.end(), [&id](const auto &item) { return item->id == id; });
        const std::string bundle = base::bundle::bundlePath(id);
        if ((!entry && bundle.empty()) || listed)
            continue;
        auto item = std::make_unique<DockItem>();
        if (entry) {
            updateFromEntry(item.get(), *entry);
        } else {
            item->id = bundle;
            item->desktopPath = bundle;
            item->visibleName = std::filesystem::path(bundle).stem().string();
            showMissingBundle(item.get());
        }
        item->isPinned = true;
        items.push_back(std::move(item));
    }

    const int first = count();
    const int added = int(items.size());
    for (auto &item : items)
        m_items.push_back(std::move(item));
    rowsInserted(first, added);
    sectionsChanged();

    if (saved && size_t(added - 1) < saved->size())
        savePins();
}

void DockModel::savePins()
{
    std::vector<std::string> ids;
    for (const auto &item : m_items) {
        if (item->isPinned)
            ids.push_back(item->id);
    }
    pinned_applications::save(m_pinsPath, ids);
}

void DockModel::onApplicationsChanged()
{
    if (!m_loaded || m_applications.isLoading())
        return;

    for (const auto &item : m_items) {
        if (item->fixed)
            continue;
        if (item->windows.empty()) {
            if (const DesktopEntryPtr entry = m_applications.byId(item->id))
                updateFromEntry(item.get(), *entry);
        }
        changed(item.get());
    }

    m_installedTimer.start(kUninstallGrace);
}

void DockModel::checkInstalled()
{
    if (m_applications.isLoading())
        return;

    const std::vector<std::string> desktops = base::DesktopEntry::currentDesktops();
    for (int row = count() - 1; row >= 0; --row) {
        DockItem *item = m_items[size_t(row)].get();
        if (item->fixed || item->desktopPath.empty())
            continue;

        DesktopEntryPtr entry = m_applications.byPath(item->desktopPath);
        if (!entry)
            entry = m_applications.byId(item->id);
        const bool bundle = isBundle(*item);
        const bool uninstalled = !entry || (!entry->bundle && !entry->shouldShow(desktops));
        if (item->uninstalled == uninstalled)
            continue;

        if (bundle && item->isPinned) {
            if (uninstalled)
                showMissingBundle(item);
            else
                updateFromEntry(item, *entry);
            changed(item);
            continue;
        }
        item->uninstalled = uninstalled;
        if (uninstalled && item->isPinned)
            unPinAt(row, pinnedCount() - 1);
        else
            changed(item);
    }
}

void DockModel::syncApplication(const std::string &application)
{
    if (!m_loaded)
        return;

    const std::vector<uint64_t> windows = m_tasks.windows(application);
    DockItem *item = findById(application);
    const bool runsWithoutWindows = windows.empty() && m_running && m_running->showsInDock(application);

    if (windows.empty() && !runsWithoutWindows) {
        if (!item || item->fixed)
            return;
        if (item->isPinned) {
            item->windows.clear();
            item->running = false;
            item->currentActive = 0;
            item->isActive = false;
            changed(item);
            return;
        }
        const int row = rowOf(item);
        m_items.erase(m_items.begin() + row);
        rowsRemoved(row, 1);
        sectionsChanged();
        return;
    }

    std::unique_ptr<DockItem> created;
    if (!item) {
        created = std::make_unique<DockItem>();
        created->id = application;
        item = created.get();
    }

    item->windows = windows;
    item->running = true;
    const uint64_t active = m_windows.activeWindow();
    const auto activeIt = std::find(windows.begin(), windows.end(), active);
    item->isActive = activeIt != windows.end();
    if (item->isActive)
        item->currentActive = size_t(activeIt - windows.begin());
    else if (item->currentActive >= windows.size())
        item->currentActive = 0;

    DesktopEntryPtr entry = m_tasks.entry(application);
    if (!entry && runsWithoutWindows)
        entry = m_running->entry(application);
    if (entry) {
        updateFromEntry(item, *entry);
    } else if (runsWithoutWindows) {
        if (item->visibleName.empty())
            item->visibleName = application;
        if (item->iconName.empty())
            item->iconName = toLower(application);
    } else if (item->desktopPath.empty()) {
        const TaskWindow *client = m_windows.window(windows.front());
        const std::string title = client ? client->title : std::string();
        item->visibleName = title.empty() ? application : title;
        const std::string bundled = client ? bundledIcon(client->pid, toLower(application)) : std::string();
        item->iconName = bundled.empty() ? toLower(application) : bundled;
        // nexiloop: an app with no desktop entry (a tarball in /opt such as Zen) also gets one made
        // for it, so it can be kept in the Dock and shows in Launchpad.
        adoptOrphan(item, client ? client->pid : 0);
    }

    if (!created) {
        changed(item);
        return;
    }
    m_items.push_back(std::move(created));
    rowsInserted(count() - 1, 1);
    sectionsChanged();
}

namespace {

namespace fs = std::filesystem;

std::string userApplicationsDir()
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    return (data && *data ? std::string(data) : std::string(home ? home : "/tmp") + "/.local/share") + "/applications";
}

// The best icon file shipped beside a program: Firefox-family browsers keep theirs under
// browser/chrome/icons/default; otherwise the largest PNG/SVG named like the app or "icon",
// "logo" or "default" within three levels.
std::string findBundledIcon(const fs::path &dir, const std::string &appId)
{
    std::error_code ec;
    for (const char *size : {"default128.png", "default256.png", "default64.png", "default48.png"}) {
        const fs::path p = dir / "browser/chrome/icons/default" / size;
        if (fs::exists(p, ec))
            return p.string();
    }
    std::string best;
    long bestScore = -1;
    fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
    int visited = 0;
    for (; it != end && !ec && visited < 20000; it.increment(ec), ++visited) {
        if (it.depth() > 3) {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec))
            continue;
        const std::string ext = it->path().extension().string();
        if (ext != ".png" && ext != ".svg")
            continue;
        std::string name = it->path().filename().string();
        std::transform(name.begin(), name.end(), name.begin(), ::tolower);
        const bool named = name.find(appId) != std::string::npos || name.find("icon") != std::string::npos
                || name.find("logo") != std::string::npos || name.find("default") != std::string::npos;
        if (!named)
            continue;
        long score = ext == ".svg" ? 1000 : 0;
        for (int px : {512, 256, 128, 64, 48, 32})
            if (name.find(std::to_string(px)) != std::string::npos || it->path().string().find(std::to_string(px) + "x") != std::string::npos) {
                score += px;
                break;
            }
        if (score > bestScore) {
            bestScore = score;
            best = it->path().string();
        }
    }
    return best;
}

} // namespace

void DockModel::adoptOrphan(DockItem *item, int64_t pid)
{
    const std::string appId = toLower(item->id);
    if (pid <= 0 || appId.empty() || appId.find_first_of("/ \t\n") != std::string::npos
        || std::find(m_adopted.begin(), m_adopted.end(), appId) != m_adopted.end())
        return;
    m_adopted.push_back(appId);
    std::error_code ec;
    const fs::path exe = fs::read_symlink("/proc/" + std::to_string(pid) + "/exe", ec);
    // Programs under /usr come from packages, which bring their own entries (a missing match
    // there is a naming problem, not an orphan).
    if (ec || exe.empty() || exe.string().rfind("/usr/", 0) == 0)
        return;
    const std::string desktopFile = userApplicationsDir() + "/" + appId + ".desktop";
    if (fs::exists(desktopFile, ec))
        return;
    std::string name = item->id;
    if (!name.empty())
        name[0] = char(::toupper(name[0]));
    std::thread([exe, appId, name, desktopFile] {
        std::error_code ec;
        fs::path program = exe;
        // A Firefox-style launcher (zen next to zen-bin) starts the app properly.
        const std::string stem = exe.filename().string();
        if (stem.size() > 4 && stem.compare(stem.size() - 4, 4, "-bin") == 0) {
            const fs::path launcher = exe.parent_path() / stem.substr(0, stem.size() - 4);
            if (fs::exists(launcher, ec))
                program = launcher;
        }
        const std::string icon = findBundledIcon(exe.parent_path(), appId);
        fs::create_directories(fs::path(desktopFile).parent_path(), ec);
        FILE *f = fopen((desktopFile + ".part").c_str(), "w");
        if (!f)
            return;
        fprintf(f, "[Desktop Entry]\nType=Application\nName=%s\nExec=%s %%u\nIcon=%s\nStartupWMClass=%s\n"
                   "Terminal=false\nCategories=Utility;\nX-Nexiloop-Generated=true\n",
                name.c_str(), program.string().c_str(), icon.empty() ? appId.c_str() : icon.c_str(), appId.c_str());
        fclose(f);
        fs::rename(desktopFile + ".part", desktopFile, ec);
        std::fprintf(stderr, "dock: made %s for %s (icon %s)\n", desktopFile.c_str(), program.c_str(), icon.c_str());
    }).detach();
}

std::string DockModel::revealPath(const std::string &id) const
{
    const DockItem *item = findById(id);
    if (!item)
        return {};
    std::error_code ec;
    if (const DesktopEntryPtr entry = m_applications.byId(item->id)) {
        const std::vector<std::string> command = entry->command();
        if (!command.empty() && !command.front().empty() && command.front()[0] == '/'
            && command.front().rfind("/usr/", 0) != 0) {
            const fs::path program = fs::canonical(command.front(), ec);
            if (!ec)
                return program.parent_path().string();
        }
    }
    if (!item->desktopPath.empty())
        return fs::path(item->desktopPath).parent_path().string();
    for (uint64_t window : item->windows) {
        const TaskWindow *client = m_windows.window(window);
        if (!client || client->pid <= 0)
            continue;
        const fs::path exe = fs::read_symlink("/proc/" + std::to_string(client->pid) + "/exe", ec);
        if (!ec)
            return exe.parent_path().string();
    }
    return {};
}

void DockModel::onActiveChanged(uint64_t window)
{
    for (size_t row = 0; row < m_items.size(); ++row) {
        DockItem *item = m_items[row].get();
        const auto it = std::find(item->windows.begin(), item->windows.end(), window);
        const bool active = it != item->windows.end();
        if (active)
            item->currentActive = size_t(it - item->windows.begin());
        if (item->isActive == active)
            continue;
        item->isActive = active;
        dataChanged(int(row), int(row));
    }
}

} // namespace cutefish::shell
