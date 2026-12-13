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
    // Defaults of the user-facing 0..1 knobs; at these the look is exactly
    // the audited tokens above.
    static constexpr double kDefaultRim = 1.0;      // x kRimWidth
    static constexpr double kDefaultVibrancy = 0.5; // saturation 1 + 0.9 * v = 1.45
    static constexpr double kDefaultSpecular = kSpecular;
};

// The glass knobs from shell.conf, read live (the file is reread when it
// changes):
//   [Appearance] Rim=0..1  Vibrancy=0..1  Specular=0..1
//   [MenuBar]    Logo=nexiloop|avatar
struct Look {
    double rim = GlassTokens::kDefaultRim;
    double vibrancy = GlassTokens::kDefaultVibrancy;
    double specular = GlassTokens::kDefaultSpecular;
    // nexiloop: how strong each material is, 0..1; at 0.5 the look is exactly the tokens above.
    //   [Appearance] GlassStrength=0..100  FrostStrength=0..100
    double glassStrength = 0.5;
    double frostStrength = 0.5;
    bool avatarMenu = false; // the menu bar's first item shows the user picture
};
Look look();

Material material(const std::string &surface = {});
std::string materialName(Material material);
// 0 (opaque body) to 1 (clear); Appearance/GlassLevel, default 0.5.
double glassLevel();

// Applies the selected material to Cutefish glass parameters. `tintAlpha` is
// what the surface asked for; Glass lightens it by the level so the body
// stays light whatever the surface's own tint.
render::GlassParams applyMaterial(render::GlassParams glass, const std::string &surface = {});
render::GlassParams applyMaterial(render::GlassParams glass, Material material);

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
