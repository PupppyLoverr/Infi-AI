// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The lock screen's music scene (L01-L09, L14): the track's art full bleed
// over a blurred 1.3x fill with a vignette and bottom gradient, a slow Ken
// Burns drift, a glass controls cluster (title, artist, favourite, more,
// scrubber, shuffle, transport, repeat, volume), the Live Lyrics column with
// a word highlight, the Playing Next column, the ambient colour wash, the
// output button and the layout pill in the corners, and the notch's Pomodoro
// while it runs. It paints under the clock and the password pod.

#ifndef CUTEFISH_AUTH_LOCK_MEDIA_SCENE_H
#define CUTEFISH_AUTH_LOCK_MEDIA_SCENE_H

#include "auth/auth_view.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "ui/view.h"

namespace cutefish::auth {

class LockMediaScene final : public ui::View
{
public:
    LockMediaScene();
    ~LockMediaScene() override;

    // full-art, lyrics or playing-next.
    void setLayout(const std::string &layout);
    const std::string &layout() const { return m_layout; }
    void setMedia(LockMedia media);
    const LockMedia &media() const { return m_media; }
    // What shows while locked (L12): lyrics, the queue, the controls.
    void setPrivacy(bool lyrics, bool queue, bool controls);
    void setMotion(bool kenBurns) { m_kenBurns = kenBurns; }
    // L03 on or off ([Lock] Depth).
    void setDepthEnabled(bool on) { m_depthEnabled = on; }
    // Frames only run while the lock shows.
    void setActive(bool active);
    /// G2: frees the lock's pictures while the lock is hidden; paints after this fetch none until the next lock.
    void releasePictures();
    // Whether the art scene is drawn (media layout with a track), rather than only the Pomodoro.
    bool showsArt() const;
    // The column the cluster and the pod share: the whole width in Full Art, the left part otherwise.
    ui::RectF clusterColumn() const;
    // Where the cluster sits; the pod goes under it when revealed.
    void setPodTop(double y) { m_podTop = y; }
    void setPodRevealed(bool revealed);
    // The rectangle and zoom the art is drawn at, for the depth layer.
    ui::RectF artRect() const;
    double artZoom() const;
    ui::PointF artPan() const;
    // Where the Pomodoro capsule goes when the clock is centred (under it).
    void setPomodoroY(double y) { m_pomodoroY = y; }
    // The cutout of the subject for depth (L03), drawn over the clock by DepthLayer.
    const std::string &depthCutout() const { static const std::string none; return m_depthEnabled ? m_depthCutout : none; }
    // With a depth cutout the controls, corners and menu are drawn by the depth layer above the
    // cutout (the subject covers the clock, never the controls), not by this view.
    bool depthActive() const { return !m_picturesReleased && showsArt() && m_layout == "full-art" && !depthCutout().empty(); }
    void paintOverlay(ui::Painter &p);

    std::function<void(const std::string &layout)> onLayoutPicked;
    std::function<void()> onBackgroundPressed;

    bool acceptsPointer() const override { return showsArt() || m_media.pomodoroRunning; }
    void paint(ui::Painter &p) override;
    void pointerPress(const ui::PointerEvent &event) override;
    void pointerMove(const ui::PointerEvent &event) override;
    void pointerRelease(const ui::PointerEvent &event) override;
    bool scroll(const ui::ScrollEvent &event) override;

    // For tests: the position the scrubber shows, in microseconds.
    int64_t shownPositionUs() const;

private:
    void frame();
    void control(const std::string &command, double value = 0);
    void hit(const ui::RectF &r, std::function<void()> action);
    void paintBackdrop(ui::Painter &p, const ui::RectF &all);
    void paintCluster(ui::Painter &p, const ui::RectF &column);
    void paintLyrics(ui::Painter &p, const ui::RectF &column);
    void paintQueue(ui::Painter &p, const ui::RectF &column);
    void paintCorners(ui::Painter &p, const ui::RectF &all);
    void paintMenu(ui::Painter &p);
    void paintPomodoro(ui::Painter &p, const ui::RectF &all);
    void updateDepth();
    bool favourite() const;
    void toggleFavourite();
    double k() const;

    std::string m_layout = "full-art";
    LockMedia m_media;
    bool m_showLyrics = true, m_showQueue = true, m_showControls = true;
    bool m_kenBurns = false;
    bool m_depthEnabled = true;
    bool m_active = false;
    // Until the first lock: the scene made ahead of time while unlocked decodes no pictures.
    bool m_picturesReleased = true;
    bool m_podRevealed = false;
    double m_podTop = 0;
    base::Timer m_frame;
    std::chrono::steady_clock::time_point m_start = std::chrono::steady_clock::now();
    std::vector<std::pair<ui::RectF, std::function<void()>>> m_hits;
    enum class Drag { None, Scrub, Volume, Queue } m_drag = Drag::None;
    ui::RectF m_scrubRect, m_volumeRect;
    double m_dragValue = 0;
    double m_queueScroll = 0;
    bool m_menuOpen = false;
    ui::RectF m_menuAnchor;
    // Lyrics scroll: the line index shown and when it changed, for a 400 ms glide.
    int m_lyricLine = -1;
    double m_lyricFrom = 0, m_lyricTo = 0;
    std::chrono::steady_clock::time_point m_lyricAt;
    std::string m_depthFor, m_depthCutout;
    bool m_depthRunning = false;
    double m_pomodoroY = 0;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    base::Subscription m_picturesLoaded;
    std::string m_outputToast;
    std::chrono::steady_clock::time_point m_outputAt;
};

// Draws the depth cutout (L03) over the clock, matching the art's position.
class LockDepthLayer final : public ui::View
{
public:
    explicit LockDepthLayer(LockMediaScene *scene);
    void paint(ui::Painter &p) override;

private:
    LockMediaScene *m_scene;
    base::Subscription m_picturesLoaded;
};

// The shell's handler for the lock's media controls (setLockMediaControl).
std::function<void(const std::string &, double)> &lockMediaControl();
// "1:05", "-2:37".
std::string lockTime(int64_t us, bool negative = false);
// The favourite tracks list, ~/.local/share/nexiloop/favourites.txt ("artist\ttitle" lines).
std::string favouritesPath();

} // namespace cutefish::auth

#endif
