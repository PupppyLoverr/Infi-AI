// Hi-Fi: the page that plays sound or video, as an MPRIS player (org.mpris.MediaPlayer2.hifi), so
// the notch's music widget and media keys control it. The player appears while a page has media
// and goes when none has.
#pragma once
#include <memory>
#include <string>

#include "base/dbus.h"

namespace hifi {

class Mpris
{
public:
    Mpris();
    ~Mpris();
    // From App::media; call whenever it changes.
    void update();

private:
    void publish();
    void withdraw();
    cutefish::base::dbus::VariantMap metadata() const;

    std::unique_ptr<cutefish::base::dbus::Object> m_root;
    std::unique_ptr<cutefish::base::dbus::Object> m_player;
    bool m_named = false;
    // What was announced last, to send PropertiesChanged only for changes.
    std::string m_status, m_track;
    bool m_hadMedia = false;
    double m_position = 0;
};

} // namespace hifi
