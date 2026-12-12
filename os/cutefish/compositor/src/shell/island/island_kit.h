// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Drawing kit shared by the notch and the lock's media scene: the design
// tokens (master plan §5.1), text at any weight with tabular figures, Solar
// icons, continuous-corner shapes, rings, album art with a capped cache, and
// springs.

#ifndef CUTEFISH_SHELL_ISLAND_ISLAND_KIT_H_
#define CUTEFISH_SHELL_ISLAND_ISLAND_KIT_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "ui/geometry.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/raster_image.h"

namespace cutefish::shell::island {

namespace tok {
inline constexpr ui::Color black = ui::Color::rgb(0x000000);
inline constexpr ui::Color white = ui::Color::rgb(0xFFFFFF);
inline constexpr ui::Color text = ui::Color::rgb(0xF5F5F7);
inline constexpr ui::Color textLight = ui::Color::rgb(0x1D1D1F);
inline constexpr ui::Color control = ui::Color::rgb(0x2C2C2E);
inline constexpr ui::Color controlActive = ui::Color::rgb(0x3A3A3C);
inline constexpr ui::Color pillTrack = ui::Color::rgb(0x1D1D1F);
inline constexpr ui::Color scrubTrack = ui::Color::rgb(0x2A2A2A);
inline constexpr ui::Color scrubFill = ui::Color::rgb(0x8B8B8B);
inline constexpr ui::Color red = ui::Color::rgb(0xF93E42);
inline constexpr ui::Color redMuted = ui::Color::rgb(0x8A252D);
inline constexpr ui::Color indigo = ui::Color::rgb(0x797BF9);
inline constexpr ui::Color orange = ui::Color::rgb(0xFB8A02);
inline constexpr ui::Color blue = ui::Color::rgb(0x006FFA);
inline constexpr ui::Color purple = ui::Color::rgb(0xBF5AF2);
inline constexpr ui::Color selectBlue = ui::Color::rgb(0x0A84FF);
inline constexpr ui::Color tileBlue = ui::Color::rgb(0x0091FF);
inline constexpr ui::Color green = ui::Color::rgb(0x30D158);
inline constexpr ui::Color ring = ui::Color::rgb(0x26CE53);
inline constexpr ui::Color amber = ui::Color::rgb(0xFF9F0A);
inline constexpr ui::Color teal = ui::Color::rgb(0x66E1C4);
inline constexpr ui::Color tealBg = ui::Color::rgb(0x1E4541);
inline constexpr ui::Color coral = ui::Color::rgb(0xFF6B5E);
inline constexpr ui::Color toastBg = ui::Color {41, 46, 53, 235};
inline constexpr ui::Color rim = ui::Color {255, 255, 255, 20};
} // namespace tok

enum class Align { Left, Center, Right };

// The notch's look on top of its material (Settings > Notch > Theme). The defaults draw the notch
// exactly as it was before there were themes.
struct Theme {
    ui::Color accent = tok::selectBlue; // Island/Accent: a name or #RRGGBB
    bool accented = false;              // an accent was chosen
    ui::Color tint = tok::black;        // Island/Tint: the body colour under the material
    bool glow = false;                  // Island/Glow: an accent glow around the open notch
    std::string corners = "squircle";   // Island/Corners: squircle, soft, sharp
    std::string icons = "auto";         // Island/Icons: auto (as drawn), linear, bold
    std::string idleSize = "regular";   // Island/IdleSize: small, regular, large
};
Theme theme();

// Text in the interface font (Appearance/Font, Inter) at a weight (100-900)
// with optional tabular figures; one line, elided at the box's right.
// Returns the drawn width.
double text(ui::Painter &p, const std::string &s, const ui::RectF &box, double size, int weight, ui::Color color,
            Align align = Align::Left, bool tabular = false);
// Whether any of the rect lies inside the painter's clip (a partial repaint skips the rest).
bool visible(const ui::Painter &p, const ui::RectF &r);
double textWidth(const std::string &s, double size, int weight, bool tabular = false);
// The size (from `size` down to `minSize` in half points) at which the text fits the width.
double fittedSize(const std::string &s, double width, double size, double minSize, int weight, bool tabular = false);
// text() at fittedSize(): a label shrinks a little before it is elided ("Text Capture", not "Text Ca…").
double fitText(ui::Painter &p, const std::string &s, const ui::RectF &box, double size, double minSize, int weight,
               ui::Color color, Align align = Align::Left, bool tabular = false);
// Drops the laid-out text (the island collapsed).
void releaseText();
// The text broken into lines at most width wide (at word breaks), at most maxLines of them.
std::vector<std::string> wrap(const std::string &text, double width, double size, int weight, size_t maxLines);

// A Solar icon (assets/icons/solar/<name>.svg) tinted into the rect.
void icon(ui::Painter &p, const std::string &name, const ui::RectF &rect, ui::Color color);
std::string iconPath(const std::string &name);

// A rounded rectangle with continuous (squircle) corners.
ui::Path squircle(const ui::RectF &r, double radius);
// The island body flush with the top edge: concave ears of `ears` radius at
// both top corners, convex `radius` corners at the bottom.
ui::Path earedBody(const ui::RectF &r, double radius, double ears);
// An arc ring: track then the fraction, from twelve o'clock clockwise.
void ringArc(ui::Painter &p, ui::PointF centre, double radius, double width, double fraction, ui::Color fill,
             ui::Color track);
void dashedRoundedRect(ui::Painter &p, const ui::RectF &r, double radius, ui::Color color, double dash = 5);
// A spinner of 8 dots at the phase (0..1).
void spinner(ui::Painter &p, ui::PointF centre, double radius, double phase, ui::Color color);

// Pictures from files, scaled to at most maxSide px, cached by path in a bounded pool (the
// notch's 8 MB, the lock's 24 MB; oldest out first). Decoded on the thread pool: null until the
// picture lands (picturesLoaded() then fires on the loop) or when unreadable.
enum class PicturePool { Notch, Lock };
const ui::RasterImage *picture(const std::string &path, int maxSide = 512, PicturePool pool = PicturePool::Notch);
// The three dominant colours of a picture (k-means on 24x24), dark first; not valid until computed.
struct Palette {
    ui::Color a, b, c;
    bool valid = false;
};
Palette palette(const std::string &path);
// A blurred, darkened copy of the picture for an ambient backdrop.
const ui::RasterImage *blurredPicture(const std::string &path, int side = 96,
                                      PicturePool pool = PicturePool::Notch);
// Fires on the loop each time a picture or palette decoded off the loop lands.
base::Signal<> &picturesLoaded();
// Frees a pool (the island collapsed, the lock went away); decodes in flight are dropped.
void releasePictures(PicturePool pool);
size_t pictureBytes(PicturePool pool);
// Draws the image covering the rect (centre-cropped), optionally zoomed.
void drawCover(ui::Painter &p, const ui::RasterImage &image, const ui::RectF &rect, double zoom = 1,
               ui::PointF pan = {});

// G3 profiling (NEXILOOP_ISLAND_TIMING or ~/.cache/nexiloop/island-timing): a scope's time is
// noted as name=ms and the notes go out with the frame's island-timing line.
bool timingEnabled();
class TimingScope
{
public:
    explicit TimingScope(const char *name);
    ~TimingScope();

private:
    const char *m_name;
    std::chrono::steady_clock::time_point m_at;
};
std::string takeTimingNotes();

// A damped spring (response s, damping ratio) from 0 to 1 at time t seconds.
double spring(double t, double response, double damping);
// Whether "reduce motion" is on (Accessibility/ReduceMotion).
bool reduceMotion();

} // namespace cutefish::shell::island

#endif
