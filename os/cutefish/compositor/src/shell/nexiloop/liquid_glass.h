// Copyright 2026 nexiloopOS contributors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CUTEFISH_SHELL_NEXILOOP_LIQUID_GLASS_H_
#define CUTEFISH_SHELL_NEXILOOP_LIQUID_GLASS_H_

#include <string>

#include "render/glass.h"
#include "ui/geometry.h"

namespace cutefish::ui {
class Painter;
}

namespace cutefish::shell::nexiloop {

// The three nexiloop materials (Settings > Appearance > Material).
enum class Material {
    Normal,  // Cutefish's own glass, untouched.
    Acrylic, // Frosted: wide blur, no lens, denser body.
    Glass,   // Liquid Glass: light body, 1.4 px bright rim, vibrancy, lens edge.
};

// Liquid Glass design tokens, in one place so the shell, the toolkit apps'
// theme (through nexiloop-settingsd) and the audit probe agree.
struct GlassTokens {
    static constexpr double kRimWidth = 1.4;
    static constexpr double kVibrancy = 1.45;      // backdrop saturation
    static constexpr double kDefaultLevel = 0.5;   // the audited glass target
    static constexpr double kLevelTolerance = 0.05;
    static constexpr double kSpecular = 0.32;
    static constexpr double kSheen = 0.10;
};

Material material(const std::string &surface = {});
std::string materialName(Material material);
// 0 (opaque body) to 1 (clear); Appearance/GlassLevel, default 0.5.
double glassLevel();

// The Liquid Glass dials (Settings > Appearance), each 0..1 in shell.conf [Appearance]. The defaults
// reproduce GlassTokens exactly: Rim=1 -> 1.4 px lit edge, Vibrancy=0.5 -> 1.45 saturation,
// Specular=0.5 -> 0.32 lip intensity.
struct GlassDials {
    double rim = 1.0;
    double vibrancy = 0.5;
    double specular = 0.5;
};
GlassDials glassDials();
// The menu bar's first item: the nL mark ("nexiloop", default) or the user's picture ("avatar"),
// shell.conf [MenuBar] Logo.
bool menuBarShowsAvatar();

// Applies the selected material to Cutefish glass parameters. `tintAlpha` is
// what the surface asked for; Glass lightens it by the level so the body
// stays light whatever the surface's own tint.
render::GlassParams applyMaterial(render::GlassParams glass, const std::string &surface = {});

// The body opacity Glass ends up with for a requested alpha, the audited
// quantity: transmission = 1 - body.
double glassBodyAlpha(double requestedAlpha, double level);

// Text drawn in shell views (Inter, the nexiloop UI font; the toolkit falls
// back through fontconfig when it is missing).
enum class Align { Left, Center, Right };
class TextDrawer
{
public:
    static double draw(ui::Painter &painter, const std::string &text, const ui::RectF &box, double pointSize,
                       bool bold, ui::Color color, Align align = Align::Left);
    static double width(const std::string &text, double pointSize, bool bold, double scale = 1);
};

} // namespace cutefish::shell::nexiloop

#endif
