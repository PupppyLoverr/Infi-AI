#include "mpris.h"

#include <cmath>
#include <vector>

#include "app.h"

namespace hifi {

namespace dbus = cutefish::base::dbus;

namespace {
constexpr const char* kName = "org.mpris.MediaPlayer2.hifi";
constexpr const char* kPath = "/org/mpris/MediaPlayer2";

std::string trackId(const App::Media& m)
{
    // A D-Bus object path: letters, digits and underscores only.
    std::string id = "/org/hifi/track/t" + std::to_string(m.tab) + "_";
    size_t h = std::hash<std::string>()(m.title + "\n" + m.artist);
    id += std::to_string(h % 100000000);
    return id;
}
} // namespace

Mpris::Mpris() = default;

Mpris::~Mpris() { withdraw(); }

dbus::VariantMap Mpris::metadata() const
{
    const App::Media& m = App::get().media;
    dbus::VariantMap md;
    md["mpris:trackid"] = dbus::Variant(dbus::ObjectPath {trackId(m)});
    md["xesam:title"] = dbus::Variant(m.title);
    if (!m.artist.empty())
        md["xesam:artist"] = dbus::Variant(std::vector<std::string> {m.artist});
    if (!m.album.empty())
        md["xesam:album"] = dbus::Variant(m.album);
    if (!m.art.empty())
        md["mpris:artUrl"] = dbus::Variant(m.art);
    if (m.duration > 0 && std::isfinite(m.duration))
        md["mpris:length"] = dbus::Variant(int64_t(m.duration * 1e6));
    if (const Tab* t = App::get().session.tab(m.tab))
        md["xesam:url"] = dbus::Variant(t->url);
    return md;
}

void Mpris::publish()
{
    dbus::Connection* bus = App::get().bus();
    if (!bus)
        return;
    if (!m_root) {
        m_root = std::make_unique<dbus::Object>(bus, kPath, "org.mpris.MediaPlayer2");
        m_root->addMethod("Raise", [] { App::get().mediaCommand("raise"); });
        m_root->addMethod("Quit", [] {});
        m_root->addProperty("CanQuit", [] { return false; });
        m_root->addProperty("CanRaise", [] { return true; });
        m_root->addProperty("HasTrackList", [] { return false; });
        m_root->addProperty("Identity", [] { return std::string("Hi-Fi"); });
        m_root->addProperty("DesktopEntry", [] { return std::string("hi-fi"); });
        m_root->addProperty("SupportedUriSchemes", [] { return std::vector<std::string> {"http", "https"}; });
        m_root->addProperty("SupportedMimeTypes", [] { return std::vector<std::string> {}; });
        m_root->publish();

        m_player = std::make_unique<dbus::Object>(bus, kPath, "org.mpris.MediaPlayer2.Player");
        m_player->addMethod("Play", [] { App::get().mediaCommand("play"); });
        m_player->addMethod("Pause", [] { App::get().mediaCommand("pause"); });
        m_player->addMethod("PlayPause", [] { App::get().mediaCommand("toggle"); });
        m_player->addMethod("Stop", [] { App::get().mediaCommand("pause"); });
        m_player->addMethod("Next", [] { App::get().mediaCommand("next"); });
        m_player->addMethod("Previous", [] { App::get().mediaCommand("previous"); });
        m_player->addMethod("Seek", [](int64_t offset) {
            const App::Media& m = App::get().media;
            App::get().mediaCommand("seek:" + std::to_string(std::max(0.0, m.position + double(offset) / 1e6)));
        });
        m_player->addMethod("SetPosition", [](dbus::ObjectPath, int64_t position) {
            App::get().mediaCommand("seek:" + std::to_string(std::max(0.0, double(position) / 1e6)));
        });
        m_player->addMethod("OpenUri", [](const std::string& uri) { App::get().mediaCommand("open:" + uri); });
        m_player->addProperty("PlaybackStatus", [] {
            const App::Media& m = App::get().media;
            return std::string(m.tab == 0 ? "Stopped" : m.playing ? "Playing" : "Paused");
        });
        m_player->addProperty("Metadata", [this] { return metadata(); });
        m_player->addProperty("Position", [] { return int64_t(App::get().media.position * 1e6); });
        m_player->addProperty("Volume", [] { return 1.0; });
        m_player->addProperty("Rate", [] { return 1.0; });
        m_player->addProperty("MinimumRate", [] { return 1.0; });
        m_player->addProperty("MaximumRate", [] { return 1.0; });
        m_player->addProperty("CanGoNext", [] { return true; });
        m_player->addProperty("CanGoPrevious", [] { return true; });
        m_player->addProperty("CanPlay", [] { return true; });
        m_player->addProperty("CanPause", [] { return true; });
        m_player->addProperty("CanSeek", [] { return App::get().media.duration > 0; });
        m_player->addProperty("CanControl", [] { return true; });
        m_player->addSignal("Seeked", "x", {"Position"});
        m_player->publish();
    }
    if (!m_named)
        m_named = bus->requestName(kName);
}

void Mpris::withdraw()
{
    if (m_named)
        if (dbus::Connection* bus = App::get().bus())
            bus->releaseName(kName);
    m_named = false;
}

void Mpris::update()
{
    const App::Media& m = App::get().media;
    const bool has = m.tab != 0;
    if (!has) {
        if (m_hadMedia)
            withdraw();
        m_hadMedia = false;
        return;
    }
    if (!m_named)
        publish();
    m_hadMedia = true;
    const std::string status = m.playing ? "Playing" : "Paused";
    const std::string track = trackId(m) + m.art + std::to_string(m.duration);
    std::vector<std::string> changed;
    if (status != m_status)
        changed.push_back("PlaybackStatus");
    if (track != m_track)
        changed.push_back("Metadata"), changed.push_back("CanSeek");
    // A jump (not the clock moving) is a seek.
    const double expected = m_position;
    if (std::abs(m.position - expected) > 3 && m_player)
        m_player->emitSignal("Seeked", int64_t(m.position * 1e6));
    m_position = m.position;
    m_status = status;
    m_track = track;
    if (!changed.empty() && m_player)
        m_player->emitPropertiesChanged(changed);
}

} // namespace hifi
