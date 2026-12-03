// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "shell/menubar/mpris.h"

#include <algorithm>

#include "base/strings.h"

namespace cutefish::shell {

namespace dbus = base::dbus;

static constexpr const char *kPrefix = "org.mpris.MediaPlayer2.";
static constexpr const char *kPath = "/org/mpris/MediaPlayer2";
static constexpr const char *kRootInterface = "org.mpris.MediaPlayer2";
static constexpr const char *kPlayerInterface = "org.mpris.MediaPlayer2.Player";

static std::string stringOf(const dbus::VariantMap &properties, const char *name);

MprisPlayer::MprisPlayer(dbus::Connection *bus, std::string service)
    : m_bus(bus)
    , m_service(std::move(service))
    , m_root(bus, m_service, kPath, kRootInterface)
    , m_player(bus, m_service, kPath, kPlayerInterface)
    , m_trackList(bus, m_service, kPath, "org.mpris.MediaPlayer2.TrackList")
    , m_sender(bus, m_service)
{
    if (m_bus) {
        dbus::MatchRule rule;
        rule.sender = m_service;
        rule.path = kPath;
        rule.interface = "org.freedesktop.DBus.Properties";
        rule.member = "PropertiesChanged";
        m_matches.push_back(m_bus->subscribe(rule, [this](const dbus::Message &message) {
            std::string interface;
            dbus::VariantMap changed;
            std::vector<std::string> invalidated;
            if (!m_sender.accepts(message) || !message.read(interface, changed, invalidated))
                return;
            if (interface != kRootInterface && interface != kPlayerInterface)
                return;
            apply(interface, changed);
            if (!invalidated.empty())
                load(interface);
        }));
    }
    load(kRootInterface);
    load(kPlayerInterface);
}

MprisPlayer::~MprisPlayer() = default;

void MprisPlayer::load(const std::string &interface)
{
    const dbus::Proxy &proxy = interface == kRootInterface ? m_root : m_player;
    m_calls.track([&](std::function<void()> finished) {
        return proxy.getAllAsync([this, interface, finished](const dbus::Reply &reply) {
            if (interface == kRootInterface)
                m_rootReady = true;
            else
                m_playerReady = true;
            apply(interface, reply.value<dbus::VariantMap>().value_or(dbus::VariantMap()));
            finished();
        });
    });
}

void MprisPlayer::apply(const std::string &interface, const dbus::VariantMap &properties)
{
    const bool root = interface == kRootInterface;
    dbus::VariantMap &stored = root ? m_rootProperties : m_playerProperties;
    const PlaybackStatus status = playbackStatus();
    const int64_t position = positionUs();
    bool positioned = false, newTrack = false;
    for (const auto &[name, value] : properties) {
        stored[name] = value;
        if (!root && name == "Metadata") {
            newTrack = stringOf(value.value<dbus::VariantMap>(), "xesam:url") != url() ||
                       m_metadata.empty();
            m_metadata = value.value<dbus::VariantMap>();
        }
        if (!root && name == "Position") {
            if (auto v = value.get<int64_t>())
                m_positionUs = *v;
            else if (auto u = value.get<uint64_t>())
                m_positionUs = int64_t(*u);
            m_positionAt = std::chrono::steady_clock::now();
            positioned = true;
        }
    }
    if (!root && !positioned) {
        // Re-base so a pause stops the clock and a new track starts at zero.
        m_positionUs = newTrack ? 0 : position;
        m_positionAt = std::chrono::steady_clock::now();
    }
    changed();
    if (playbackStatus() != status)
        playbackStatusChanged();
}

static std::string stringOf(const dbus::VariantMap &properties, const char *name)
{
    const auto it = properties.find(name);
    return it == properties.end() ? std::string() : it->second.value<std::string>();
}

static bool flagOf(const dbus::VariantMap &properties, const char *name, bool fallback)
{
    const auto it = properties.find(name);
    return it == properties.end() ? fallback : it->second.value<bool>(fallback);
}

std::string MprisPlayer::identity() const
{
    return stringOf(m_rootProperties, "Identity");
}

MprisPlayer::PlaybackStatus MprisPlayer::playbackStatus() const
{
    const std::string status = stringOf(m_playerProperties, "PlaybackStatus");
    if (status == "Playing")
        return PlaybackStatus::Playing;
    if (status == "Paused")
        return PlaybackStatus::Paused;
    return PlaybackStatus::Stopped;
}

bool MprisPlayer::playerFlag(const char *name, bool fallback) const
{
    return flagOf(m_playerProperties, name, fallback);
}

bool MprisPlayer::canControl() const
{
    return playerFlag("CanControl");
}

bool MprisPlayer::canGoNext() const
{
    return playerFlag("CanGoNext");
}

bool MprisPlayer::canGoPrevious() const
{
    return playerFlag("CanGoPrevious");
}

bool MprisPlayer::canPlay() const
{
    return playerFlag("CanPlay");
}

bool MprisPlayer::canPause() const
{
    return playerFlag("CanPause");
}

std::string MprisPlayer::title() const
{
    return stringOf(m_metadata, "xesam:title");
}

std::string MprisPlayer::artist() const
{
    const auto it = m_metadata.find("xesam:artist");
    if (it == m_metadata.end())
        return {};
    // A list by the spec; some players send one string.
    if (auto artists = it->second.get<std::vector<std::string>>())
        return base::strings::join(*artists, ", ");
    return it->second.value<std::string>();
}

std::string MprisPlayer::artUrl() const
{
    return stringOf(m_metadata, "mpris:artUrl");
}

std::string MprisPlayer::url() const
{
    return stringOf(m_metadata, "xesam:url");
}

int64_t MprisPlayer::lengthUs() const
{
    const auto it = m_metadata.find("mpris:length");
    if (it == m_metadata.end())
        return 0;
    if (auto v = it->second.get<int64_t>())
        return *v;
    if (auto u = it->second.get<uint64_t>())
        return int64_t(*u);
    return 0;
}

int64_t MprisPlayer::positionUs() const
{
    if (playbackStatus() != PlaybackStatus::Playing)
        return m_positionUs;
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - m_positionAt);
    const int64_t now = m_positionUs + elapsed.count();
    const int64_t length = lengthUs();
    return length > 0 ? std::min(now, length) : now;
}

void MprisPlayer::refresh()
{
    load(kPlayerInterface);
}

void MprisPlayer::callPlayer(const char *method)
{
    if (canControl())
        m_player.send(method);
}

void MprisPlayer::play()
{
    callPlayer("Play");
}

void MprisPlayer::pause()
{
    callPlayer("Pause");
}

void MprisPlayer::playPause()
{
    callPlayer("PlayPause");
}

void MprisPlayer::stop()
{
    callPlayer("Stop");
}

void MprisPlayer::next()
{
    callPlayer("Next");
}

void MprisPlayer::previous()
{
    callPlayer("Previous");
}

bool MprisPlayer::shuffle() const
{
    return playerFlag("Shuffle");
}

bool MprisPlayer::hasShuffle() const
{
    return m_playerProperties.count("Shuffle") > 0;
}

std::string MprisPlayer::loopStatus() const
{
    return stringOf(m_playerProperties, "LoopStatus");
}

double MprisPlayer::volume() const
{
    const auto it = m_playerProperties.find("Volume");
    return it == m_playerProperties.end() ? -1.0 : it->second.value<double>(-1.0);
}

std::string MprisPlayer::trackId() const
{
    const auto it = m_metadata.find("mpris:trackid");
    if (it == m_metadata.end())
        return {};
    if (auto path = it->second.get<dbus::ObjectPath>())
        return path->path;
    return it->second.value<std::string>();
}

void MprisPlayer::setShuffle(bool on)
{
    m_player.setPropertyAsync("Shuffle", dbus::Variant(on), [](const dbus::Reply &) {});
}

void MprisPlayer::setLoopStatus(const std::string &status)
{
    m_player.setPropertyAsync("LoopStatus", dbus::Variant(status), [](const dbus::Reply &) {});
}

void MprisPlayer::setVolume(double volume)
{
    m_player.setPropertyAsync("Volume", dbus::Variant(std::clamp(volume, 0.0, 1.0)), [](const dbus::Reply &) {});
}

void MprisPlayer::setPosition(int64_t positionUs)
{
    const std::string id = trackId();
    if (id.empty() || !canControl())
        return;
    m_player.send("SetPosition", dbus::ObjectPath {id}, positionUs);
    m_positionUs = positionUs;
    m_positionAt = std::chrono::steady_clock::now();
    changed();
}

bool MprisPlayer::hasTrackList() const
{
    return flagOf(m_rootProperties, "HasTrackList", false);
}

void MprisPlayer::loadQueue()
{
    if (!hasTrackList()) {
        m_queue.clear();
        return;
    }
    m_trackList.getPropertyAsync("Tracks", [this](const dbus::Reply &reply) {
        const auto value = reply.value<dbus::Variant>();
        const auto tracks = value ? value->get<std::vector<dbus::ObjectPath>>() : std::nullopt;
        if (!tracks)
            return;
        m_trackList.callAsync("GetTracksMetadata", [this](const dbus::Reply &r) {
            const auto list = r.value<std::vector<dbus::VariantMap>>();
            if (!list)
                return;
            m_queue.clear();
            for (const dbus::VariantMap &m : *list) {
                QueueItem item;
                if (auto it = m.find("mpris:trackid"); it != m.end()) {
                    if (auto p = it->second.get<dbus::ObjectPath>())
                        item.id = p->path;
                }
                item.title = stringOf(m, "xesam:title");
                if (auto it = m.find("xesam:artist"); it != m.end()) {
                    if (auto artists = it->second.get<std::vector<std::string>>())
                        item.artist = base::strings::join(*artists, ", ");
                    else
                        item.artist = it->second.value<std::string>();
                }
                item.artUrl = stringOf(m, "mpris:artUrl");
                m_queue.push_back(std::move(item));
            }
            changed();
        }, *tracks);
    });
}

void MprisPlayer::goTo(const std::string &trackId)
{
    if (!trackId.empty())
        m_trackList.send("GoTo", dbus::ObjectPath {trackId});
}

void MprisPlayer::raise()
{
    m_root.send("Raise");
}

static bool playing(const MprisPlayer &player)
{
    return player.playbackStatus() == MprisPlayer::PlaybackStatus::Playing;
}

MprisManager::MprisManager(dbus::Connection *bus)
    : m_bus(bus)
{
    if (!m_bus)
        return;

    dbus::MatchRule rule;
    rule.sender = "org.freedesktop.DBus";
    rule.path = "/org/freedesktop/DBus";
    rule.interface = "org.freedesktop.DBus";
    rule.member = "NameOwnerChanged";
    m_nameOwnerChanged = m_bus->subscribe(rule, [this](const dbus::Message &message) {
        std::string name, oldOwner, newOwner;
        if (!message.read(name, oldOwner, newOwner) || !name.starts_with(kPrefix))
            return;
        if (oldOwner.empty())
            add(name);
        else if (newOwner.empty())
            remove(name);
    });

    const dbus::Proxy daemon(m_bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus");
    m_calls.track([&](std::function<void()> finished) {
        return daemon.callAsync("ListNames", [this, finished](const dbus::Reply &reply) {
            for (const std::string &name : reply.value<std::vector<std::string>>().value_or(std::vector<std::string>())) {
                if (name.starts_with(kPrefix))
                    add(name);
            }
            finished();
        });
    });
}

MprisManager::~MprisManager() = default;

std::string MprisManager::currentService() const
{
    return m_current ? m_current->service() : std::string();
}

std::vector<std::string> MprisManager::availableServices() const
{
    std::vector<const Entry *> others;
    for (const Entry &entry : m_entries) {
        if (entry.player != m_current)
            others.push_back(&entry);
    }
    std::sort(others.begin(), others.end(), [](const Entry *a, const Entry *b) { return a->active > b->active; });

    std::vector<std::string> services;
    if (present(m_current))
        services.push_back(m_current->service());
    for (const Entry *entry : others)
        services.push_back(entry->player->service());
    return services;
}

MprisManager::Entry *MprisManager::entry(const std::string &service)
{
    const auto found = std::find_if(m_entries.begin(), m_entries.end(),
                                    [&service](const Entry &entry) { return entry.player->service() == service; });
    return found == m_entries.end() ? nullptr : &*found;
}

bool MprisManager::present(const std::shared_ptr<MprisPlayer> &player) const
{
    return player && std::any_of(m_entries.begin(), m_entries.end(),
                                 [&player](const Entry &entry) { return entry.player == player; });
}

void MprisManager::add(const std::string &service)
{
    if (Entry *known = entry(service)) {
        known->active = ++m_clock;
        return;
    }

    Entry added;
    added.player = std::make_shared<MprisPlayer>(m_bus, service);
    added.active = ++m_clock;
    added.statusChanged = added.player->playbackStatusChanged.connect([this, service] { statusChanged(service); });
    m_entries.push_back(std::move(added));

    if (!m_current || !playing(*m_current))
        show(m_entries.back().player);
}

void MprisManager::remove(const std::string &service)
{
    std::erase_if(m_entries, [&service](const Entry &entry) { return entry.player->service() == service; });
    if (m_current && m_current->service() == service)
        show(choose());
}

void MprisManager::statusChanged(const std::string &service)
{
    Entry *changed = entry(service);
    if (!changed)
        return;

    if (playing(*changed->player))
        changed->active = ++m_clock;
    show(choose());
}

std::shared_ptr<MprisPlayer> MprisManager::choose() const
{
    if (present(m_current) && playing(*m_current))
        return m_current;

    const Entry *latestPlaying = nullptr;
    const Entry *latest = nullptr;
    for (const Entry &entry : m_entries) {
        if (playing(*entry.player) && (!latestPlaying || entry.active > latestPlaying->active))
            latestPlaying = &entry;
        if (!latest || entry.active > latest->active)
            latest = &entry;
    }

    if (latestPlaying)
        return latestPlaying->player;
    if (present(m_current))
        return m_current;
    return latest ? latest->player : nullptr;
}

void MprisManager::show(std::shared_ptr<MprisPlayer> player)
{
    if (player == m_current)
        return;

    m_current = std::move(player);
    m_currentSubscription = m_current ? m_current->changed.connect([this] { currentPlayerChanged(); })
                                      : base::Subscription();
    currentChanged();
}

} // namespace cutefish::shell
