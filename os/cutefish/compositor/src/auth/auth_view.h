// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_AUTH_AUTH_VIEW_H
#define CUTEFISH_AUTH_AUTH_VIEW_H

#include "shell/island/island_data.h"

#include <chrono>
#include <string>
#include <cstdint>
#include <ctime>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "base/geometry.h"
#include "base/signal.h"
#include "base/timer.h"
#include "ui/view.h"

namespace cutefish::ui {
class Animation;
class ColumnLayout;
class Window;
} // namespace cutefish::ui

namespace cutefish::auth {

class AuthController;
class ChoiceMenu;
class ErrorLabel;
class HintLabel;
class PasswordField;
class RaisedLabel;
class UserGrid;
class UnlockPrompt;
class UserNameField;
class UserView;

// nexiloop: what the lock's Lyrics and Playing Next layouts show, from the shell's MPRIS player.
struct LockMedia
{
    bool present = false;
    bool playing = false;
    std::string title, artist, player, url;
    int64_t positionUs = 0;
    int64_t lengthUs = 0;
    // nexiloop lock v2 (L01-L14): what the notch knows about the track, so the lock shows the same.
    std::string art;               // a local picture; empty for none
    bool shuffle = false;
    std::string loop;              // None, Track, Playlist; empty when the player has none
    double volume = -1;            // 0..1; -1 when there is no volume to show
    bool canSeek = false;
    std::vector<shell::island::LyricLine> lyrics;
    std::string lyricsSource;      // file, cache, lrclib, none
    std::string queueHeading;
    struct Row
    {
        std::string title, artist, art;
        bool current = false;
    };
    std::vector<Row> queue;
    std::string output;            // the audio output's name, for the corner button
    // The notch's Pomodoro (L14), shown on the lock while it runs.
    bool pomodoroRunning = false;
    bool pomodoroBreak = false;
    int pomodoroRemaining = 0;     // seconds
    int pomodoroLength = 0;
    // When the source was read; the lock moves the position on from it while playing.
    std::chrono::steady_clock::time_point at = std::chrono::steady_clock::now();
};
// Set by the shell; the lock asks it about once a second while one of the media layouts shows
// (the source re-reads the player now and then, as MPRIS does not signal Position).
void setLockMediaSource(std::function<LockMedia()> source);
// The lock's media controls: play, prev, next, shuffle, loop, volume <0..1>, seek <us>, output.
void setLockMediaControl(std::function<void(const std::string &command, double value)> control);

struct LyricLine
{
    int64_t atUs = 0;
    std::string text;
};
// [mm:ss.xx] lines of an LRC file, sorted by time; lines with several stamps repeat; plain
// lines (no stamp) are kept in order with no time when there are no stamps at all.
std::vector<LyricLine> parseLyrics(const std::string &text);
// The line being sung at the position: the last one that started; 0 before the first.
size_t currentLyric(const std::vector<LyricLine> &lines, int64_t positionUs);
// The local path of a file:// URL, percent-decoded; empty for other schemes.
std::string localPathOfUrl(const std::string &url);
// nexiloop: a [Lock] option of Settings > Lock Screen: the user's own, or on the login screen
// what the picked user published.
std::string lockScreenOption(const std::string &key, const std::string &fallback);
// The lyrics beside a local track: <name>.lrc, then <name>.txt.
std::vector<LyricLine> lyricsForTrack(const std::string &url);
// The media files after the track in its folder, by name, at most count of them.
std::vector<std::string> playingNextInFolder(const std::string &url, size_t count);

class LockMediaScene;
class LockDepthLayer;

class AuthScreen final : public ui::View
{
public:
    AuthScreen(ui::Window *window, AuthController *controller);
    ~AuthScreen() override;

    // The clock only ticks while blocked, so an unseen panel never wakes the compositor.
    void setBlocked(bool blocked);
    void setKeyboardFocused(bool focused);
    void focusPassword();
    // Brings out the password field the reader's prompt holds back; any key
    // asks for it.
    void revealPassword();
    // A hint under the field, where a failure otherwise shows.
    void setCapsLock(bool on);
    // The failure or hint showing under the field; empty when none.
    std::string message() const;

    // In panel coordinates; it moves with the shake.
    base::RectF fieldBounds() const;
    double fieldOpacity() const;
    // Seconds since the epoch.
    void setClockForTesting(std::time_t now);

protected:
    void layout() override;
    void childrenLaidOut() override;

private:
    void tick();
    void placeClock();
    void retranslate();
    void updateFingerprint();
    void closeMenus(ui::PointF position);
    bool canSwitchUser() const;
    void updateSwappable();
    void setPickerOpen(bool open);
    void updatePicker();

    ui::Window *m_window;
    AuthController *m_controller;
    base::Timer m_clockTimer;
    std::vector<base::Subscription> m_subscriptions;
    std::optional<std::time_t> m_fixedClock;
    bool m_blocked = false;
    bool m_capsLock = false;
    ui::View *m_card = nullptr;
    void updateMessage();
    std::string m_layout = "classic";
    // nexiloop lock v2: the music scene (L01-L14) while a track is loaded.
    bool mediaLayout() const { return m_layout == "full-art" || m_layout == "lyrics" || m_layout == "playing-next"; }
    void updateMedia();
    void placeMedia();
    base::Timer m_mediaTimer;
    // Frees the lock's picture pool a while after the unlock (the fade-out still draws it).
    base::Timer m_releaseTimer;
    std::string m_mediaUrl;
    std::vector<shell::island::LyricLine> m_localLyrics; // .lrc beside the track, when the shell has none
    std::string m_mediaOverride;                         // picked with the layout pill, until unlocked
    LockMediaScene *m_scene = nullptr;
    LockDepthLayer *m_depth = nullptr;
    RaisedLabel *m_date = nullptr;
    // nexiloop: battery, weather, the next reminder and what plays, on one line by the clock.
    RaisedLabel *m_glance = nullptr;
    RaisedLabel *m_time = nullptr;
    ui::ColumnLayout *m_pod = nullptr;
    UserView *m_user = nullptr;
    UserNameField *m_userName = nullptr;
    PasswordField *m_password = nullptr;
    HintLabel *m_fingerprint = nullptr;
    bool m_passwordRevealed = false;
    UnlockPrompt *m_unlock = nullptr;
    ErrorLabel *m_error = nullptr;
    ChoiceMenu *m_sessions = nullptr;
    UserGrid *m_picker = nullptr;
    std::unique_ptr<ui::Animation> m_pickerFade;
    bool m_pickerOpen = false;
    double m_pickerProgress = 0;
    double m_pickerFrom = 0;
};

} // namespace cutefish::auth

#endif // CUTEFISH_AUTH_AUTH_VIEW_H
