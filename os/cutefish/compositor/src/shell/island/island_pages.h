// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The notch's pages and the services they read (master plan §6): every value
// comes from the device, or the page says honestly that there is none.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_PAGES_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_PAGES_H_

#include <chrono>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "shell/island/island_data.h"
#include "ui/geometry.h"
#include "ui/painter.h"

namespace cutefish::base {
class Process;
}
namespace cutefish::ui {
struct DragSource;
}

namespace cutefish::shell {
class Island;
}

namespace cutefish::shell::island {

// A command run in the background; its output is handed back on the loop.
void runAsync(const std::vector<std::string> &command, std::function<void(int code, std::string out)> done = {},
              const std::string &input = {});
std::string home();
std::string readFile(const std::string &path, size_t max = 4 << 20);
bool writeFileAtomic(const std::string &path, const std::string &data);

struct ShelfItem {
    std::string path;
    bool folder = false;
    uintmax_t size = 0;
    std::string dims; // "2560x1440" for pictures
};

struct QueueRow {
    std::string title, artist, art, id;
    bool current = false;
};
struct QueueList {
    std::string heading = "Up Next";
    std::vector<QueueRow> rows;
};

// Everything the pages share, refreshed lazily.
struct Services {
    explicit Services(Island *island);
    ~Services();
    Island *island;

    // Media.
    std::string artPath();               // local file for the current track's art (or "" for none)
    std::vector<LyricLine> &lyrics();    // for the current track; fetched once
    // The player's queue when it shares one (MPRIS TrackList), otherwise the folder the track
    // plays from, in the order a folder playlist runs; empty with nothing playing.
    QueueList queue();
    QueueList loadQueue();
    std::string queueKey;
    std::chrono::steady_clock::time_point queueAt;
    QueueList queueCache;
    std::string lyricsTrack;             // the key the lyrics are for
    bool lyricsFetching = false;
    std::vector<LyricLine> lyricLines;
    std::string lyricsSource;            // file, cache, lrclib, none
    std::map<std::string, std::string> artFetched; // https art url -> cache path

    // Calendar.
    std::vector<CalendarEvent> events(time_t from, time_t to);
    std::string defaultCalendarDir();
    bool addEvent(const std::string &title, time_t start, time_t end);
    long long calendarStamp = -1, calendarSeen = -1;
    std::chrono::steady_clock::time_point calendarScanAt;
    std::vector<std::pair<std::string, std::string>> calendarFiles; // calendar, .ics path
    std::vector<CalendarEvent> calendarCache;
    time_t calendarFrom = 0, calendarTo = 0;
    std::map<std::string, std::pair<std::string, uint32_t>> calendarInfo;

    // Weather.
    Weather weather();
    long long weatherStamp = -1;
    std::chrono::steady_clock::time_point weatherAt;
    Weather weatherCache;

    // Pomodoro.
    struct Pomodoro {
        bool running = false;
        bool breakMode = false;
        int focusMinutes = 25, breakMinutes = 5;
        bool sound = true, autoBreak = true;
        std::chrono::steady_clock::time_point endsAt;
        int remaining() const; // seconds
        int length() const { return (breakMode ? breakMinutes : focusMinutes) * 60; }
    } pomodoro;
    void startPomodoro();
    void stopPomodoro();
    void tickPomodoro();

    // Shelf (~/.local/share/nexiloop/shelf.json, shared with Files' Collect).
    std::vector<ShelfItem> shelf();
    void shelfAdd(const std::vector<std::string> &paths);
    void shelfRemove(const std::vector<std::string> &paths);
    void shelfClear();
    void shelfZip(const std::vector<std::string> &paths);
    void shelfCompress(const std::vector<std::string> &paths);
    void shelfNewFolder(const std::vector<std::string> &paths);
    void shelfPin(const std::string &folder);
    std::vector<std::string> trackedFolders();
    void scanTracked();
    std::map<std::string, long long> trackedSeen;
    long long shelfStamp = -1;
    std::vector<ShelfItem> shelfCache;
    std::vector<std::string> pulse; // paths added by a tracked folder recently

    // Clipboard (pins and favourites live beside the shell's history).
    std::vector<std::string> pins();
    void togglePin(const std::string &text);
    bool incognito = false;

    // Notes (~/Notes/*.md).
    std::string notePath();
    std::string noteText;
    void saveNote();

    // System.
    struct Stats {
        double cpu = 0, mem = 0, memTotal = 0, temp = -1, gpu = -1;
        double swap = 0;
    } stats;
    void sampleStats();
    unsigned long long cpuIdle = 0, cpuTotal = 0;

    // Storage.
    struct Storage {
        double total = 0, used = 0, avail = 0;
        double caches = 0, trash = 0, apt = 0, apps = 0, thumbnails = 0;
        bool measured = false;
        std::chrono::steady_clock::time_point at;
    } storage;
    void measureStorage(bool force = false);
    bool storageMeasuring = false;

    // Audio (PipeWire via pw-dump; set with wpctl).
    std::vector<AudioNode> audio;
    void refreshAudio();
    std::chrono::steady_clock::time_point audioAt;
    bool audioLoading = false;
    void setNodeVolume(uint32_t id, double volume);
    void setDefault(uint32_t id);

    // AI usage (written by nexiloop-ai-usage from the CLIs signed in here).
    std::vector<AiProvider> ai();
    void refreshAi(bool force = false);
    long long aiStamp = -1;
    std::vector<AiProvider> aiCache;
    std::chrono::steady_clock::time_point aiAt;
    bool aiRunning = false;

    // Bluetooth / AirPods: the last connected audio device and its battery.
    struct Headset {
        std::string name;
        int single = -1;
        AirPodsBattery pods;
    } headset;

    // On-demand components.
    bool componentInstalled(const std::string &component);
    void installComponent(const std::string &component);

    // Text Capture and Remover results.
    std::string lastCapture;
    std::string lastCutout;
    bool busy = false;
    std::string busyWhat;

    std::vector<std::unique_ptr<base::Process>> processes;
};

// One page of the expanded island.
class Page
{
public:
    virtual ~Page() = default;
    // The body's size for this page (§5.2).
    virtual ui::SizeF size(Island &island) = 0;
    virtual void paint(ui::Painter &p, const ui::RectF &body, Island &island) = 0;
    // Body-local points; true when handled.
    virtual bool press(ui::PointF, Island &) { return false; }
    virtual void move(ui::PointF, Island &) {}
    virtual void release(ui::PointF, Island &) {}
    virtual bool rightPress(ui::PointF, Island &) { return false; }
    virtual bool scroll(double, Island &) { return false; }
    virtual bool key(uint32_t, const std::string &, Island &) { return false; }
    virtual bool wantsKeyboard(Island &) { return false; }
    // expand("page:arg") hands the arg here (media:lyrics, media:queue, media:output).
    virtual void open(const std::string &) {}
    // Animates (equaliser, spinner, marquee, running timer): frames at 30 Hz while shown.
    virtual bool animating(Island &) { return false; }
    // G3: while animating, the parts (body-local) that change frame to frame; the frame then
    // repaints only these. Empty repaints the whole page.
    virtual std::vector<ui::RectF> liveRects(Island &) { return {}; }
    // A widget page: the tab pill shows its icon as the 4th tab, and a close circle.
    virtual std::string widgetIcon() const { return {}; }
    // A drag the page starts (shelf drag-out); empty mimeTypes for none.
    virtual bool dragStart(ui::PointF, Island &, ui::DragSource &) { return false; }
    virtual bool accepts(const std::vector<std::string> &) { return false; }
    // The pressable target under the pointer (body-local), -1 for none: the view repaints when
    // it changes so the target lights up (hover state).
    virtual int hoverTarget(ui::PointF, Island &) { return -1; }
    virtual void dropped(const std::vector<std::string> &paths, ui::PointF, Island &) { (void)paths; }
};

std::unique_ptr<Page> makePage(const std::string &name);
std::unique_ptr<Page> makeIntelligencePage();
// island_widgets.cpp: battery, network, timer, worldclock, reminders, downloads, controls, markets,
// calculator. Null / false for any other name.
std::unique_ptr<Page> makeWidgetPage(const std::string &name);
bool paintWidgetCard(const std::string &id, ui::Painter &p, const ui::RectF &r, Island &island);
bool widgetCardAnimates(const std::string &id);
// Once a second from the island's tick: the countdown runs with its page closed.
void tickWidgets(Island &island);
// Writes Section/Key=value into the nexiloop shell config.
void setIslandConfig(const std::string &key, const std::string &value);
// The colour a widget's tile is drawn in (Island/WidgetColors, Island/Tint.<id>).
uint32_t widgetTint(const std::string &id, uint32_t fallback);
// The widgets a dashboard column can hold and the catalogue (ref-06's 11 + ours).
struct CatalogEntry {
    std::string id, name, icon, page;
    uint32_t tint;
};
const std::vector<CatalogEntry> &catalog();
// Draws a dashboard card for the widget (ref-05 columns) into r.
void paintCard(const std::string &id, ui::Painter &p, const ui::RectF &r, Island &island);
bool pressCard(const std::string &id, ui::PointF pt, const ui::RectF &r, Island &island);

// Shared pieces.
void paintEqualiser(ui::Painter &p, const ui::RectF &r, bool playing, ui::Color color);
void paintArt(ui::Painter &p, const ui::RectF &r, double radius, Island &island);
// The playing track's accent (from its cover's palette; coral with no cover or a grey one), for
// the equaliser and the compact activity, as the Dynamic Island tints its waveform.
ui::Color musicAccent(Island &island);
void paintTransport(ui::Painter &p, double y, const ui::RectF &body, Island &island, std::vector<ui::RectF> &hits);

} // namespace cutefish::shell::island

#endif
