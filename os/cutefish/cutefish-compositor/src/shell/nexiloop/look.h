// SPDX-FileCopyrightText: 2026 nexiloopOS contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_LOOK_H_
#define CUTEFISH_SHELL_NEXILOOP_LOOK_H_

#include <string>
#include <string_view>

#include "base/signal.h"
#include "render/glass.h"

// nexiloopOS's Liquid Glass look, on top of Cutefish's glass renderer. One
// file, ~/.config/nexiloop/look.conf, chooses each surface's material and
// the glass's rim, vibrancy and highlight; Settings and agents write it and
// the shell follows it live.
//
//   [Look]
//   Material=glass          ; glass | acrylic | normal, for every surface
//   Rim=1.0                 ; 0..1, the lit edge (cutefish_surface_blur_v1 rim intensity)
//   Vibrancy=0.55           ; 0..1, saturation of what shows through
//   Specular=0.5            ; 0..1, the lit lip of the lens
//   [MenuBar]
//   Logo=nexiloop           ; nexiloop (the nL mark) | avatar (the user picture)
//   [Surfaces]
//   Dock=glass              ; per-surface override of Material
//   ControlCenter=glass
//   Popup=glass
//   Notch=normal
//   Widget=glass
namespace cutefish::shell::nexiloop {

enum class Surface { Dock, MenuBar, ControlCenter, Popup, Notch, Widget };
enum class Material { Normal, Acrylic, Glass };

struct Look
{
    Material material = Material::Glass;
    Material surfaces[6] = {Material::Glass, Material::Glass, Material::Glass,
                            Material::Glass, Material::Normal, Material::Glass};
    double rim = 1.0;
    double vibrancy = 0.55;
    double specular = 0.5;
    // The menu bar's first item shows the user picture instead of the nL mark.
    bool avatarMenu = false;
};

// The look now in force, read again when the file changes (checked at most
// twice a second).
const Look &look();
Material materialFor(Surface surface);

std::string lookPath();
Material parseMaterial(std::string_view text, Material fallback);
Look parseLook(const std::string &path);

// Turns Cutefish's glass for `surface` into nexiloop's material. Opaque
// backdrops (Cutefish's reduced-transparency mode) are left alone.
void applyLook(render::GlassParams &glass, Surface surface, bool dark);

// Writes `material` as [Look] Material and drops per-surface overrides of the
// glass surfaces, so every surface follows it (the notch keeps its own).
void setMaterial(Material material);
Material nextMaterial(Material material);
const char *materialName(Material material);

// Fires when look.conf changes (from Settings, an agent or setMaterial), on
// the main loop; the first call starts watching the file.
base::Signal<> &changed();

void setLookForTesting(const Look &look);

} // namespace cutefish::shell::nexiloop

#endif // CUTEFISH_SHELL_NEXILOOP_LOOK_H_
