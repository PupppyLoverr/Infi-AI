// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef CUTEFISH_SHELL_SCENE_DECORATION_SCENE_H_
#define CUTEFISH_SHELL_SCENE_DECORATION_SCENE_H_

#include <string>
#include <vector>

#include "ui/geometry.h"

namespace cutefish::ui {
class Painter;
}

namespace cutefish::shell {

// Declarative, sandboxed decoration scene ("nexiloop.scene.v1") rendered natively
// via Skia — zero QML, zero JS, zero executable code (§6.15).
struct SceneLayer {
    enum class Type {
        Gradient,
        Mist,
        Silhouette,
        Particles,
    };

    Type type = Type::Gradient;
    ui::Color primary {13, 34, 25, 255};
    ui::Color secondary {6, 16, 12, 255};
    double opacity = 0.85;
    int count = 16;
    double speed = 14.0;
    double heightFraction = 0.28;
};

class DecorationScene
{
public:
    bool loadFromFile(const std::string &path);
    bool loadFromJson(const std::string &jsonText);
    void clear();

    bool active() const { return !m_layers.empty(); }
    const std::string &id() const { return m_id; }
    const std::vector<SceneLayer> &layers() const { return m_layers; }

    void paint(ui::Painter &painter, const ui::RectF &bounds, double timeSeconds) const;

private:
    std::string m_id;
    std::vector<SceneLayer> m_layers;
};

} // namespace cutefish::shell

#endif // CUTEFISH_SHELL_SCENE_DECORATION_SCENE_H_
