// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/scene/decoration_scene.h"

#include <algorithm>
#include <cmath>
#include <fstream>

#ifndef NEXILOOP_SCENE_HEADLESS_TEST
#include "ui/painter.h"
#include "ui/path.h"
#endif

namespace cutefish::shell {

namespace {

bool containsExecutableField(const std::string &text)
{
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return lower.find("\"script\"") != std::string::npos
           || lower.find("\"qml\"") != std::string::npos
           || lower.find("\"exec\"") != std::string::npos
           || lower.find("javascript:") != std::string::npos
           || lower.find("eval(") != std::string::npos;
}

#ifndef NEXILOOP_SCENE_HEADLESS_TEST
void paintConiferRidge(ui::Painter &painter, const ui::RectF &bounds, double ridgeH,
                       int count, double phaseShift, double swayOffset, ui::Color foliageColor)
{
    const double baseY = bounds.y + bounds.height;
    const double step = bounds.width / std::max(1, count);

    // Subtle forest floor band connecting trunks smoothly across the viewport bottom.
    const double floorH = std::max(8.0, ridgeH * 0.10);
    painter.fillRect({bounds.x, baseY - floorH, bounds.width, floorH}, foliageColor);

    const ui::Color trunkColor {
            uint8_t(std::max(0, int(foliageColor.r) - 2)),
            uint8_t(std::max(0, int(foliageColor.g) - 4)),
            uint8_t(std::max(0, int(foliageColor.b) - 2)),
            foliageColor.a,
    };

    for (int i = -1; i <= count + 1; ++i) {
        const double seed = double(i) * 1.618 + phaseShift;
        const double variation = 0.54 + 0.46 * std::abs(std::sin(seed));
        const double treeH = ridgeH * variation;
        const double treeW = step * (1.28 + 0.34 * std::abs(std::cos(seed * 1.3)));
        const double cx = bounds.x + (i + 0.5) * step + std::sin(seed * 2.1) * (step * 0.22);

        // Slender trunk anchoring the lower boughs to the ridge floor.
        const double trunkH = treeH * 0.22;
        const double trunkW = std::max(3.0, treeW * 0.11);
        painter.fillRect({cx - trunkW * 0.5, baseY - trunkH, trunkW, trunkH}, trunkColor);

        // Four stacked triangular conifer bough tiers tapering to a sharp needle crown.
        static constexpr int kTiers = 4;
        static constexpr double kWidthRatios[kTiers] = {0.50, 0.41, 0.31, 0.20};
        static constexpr double kBotFracs[kTiers] = {0.16, 0.38, 0.58, 0.77};
        static constexpr double kTopFracs[kTiers] = {0.48, 0.68, 0.85, 1.00};

        ui::Path crown;
        for (int t = 0; t < kTiers; ++t) {
            const double sway = swayOffset * (0.25 + 0.22 * t);
            const double apexY = baseY - treeH * kTopFracs[t];
            const double botY = baseY - treeH * kBotFracs[t];
            const double halfW = treeW * kWidthRatios[t];
            crown.moveTo(cx + sway, apexY);
            crown.lineTo(cx - halfW + sway * 0.35, botY);
            crown.lineTo(cx + halfW + sway * 0.35, botY);
            crown.close();
        }
        painter.fillPath(crown, foliageColor);
    }
}
#endif

} // namespace

bool DecorationScene::loadFromFile(const std::string &path)
{
    std::ifstream ifs(path);
    if (!ifs) {
        clear();
        return false;
    }
    std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    return loadFromJson(body);
}

bool DecorationScene::loadFromJson(const std::string &jsonText)
{
    clear();
    if (jsonText.find("nexiloop.scene.v1") == std::string::npos)
        return false;
    if (containsExecutableField(jsonText))
        return false;

    m_id = jsonText.find("\"forest\"") != std::string::npos ? "forest"
         : jsonText.find("\"aurora\"") != std::string::npos ? "aurora"
                                                           : "custom";

    if (jsonText.find("\"gradient\"") != std::string::npos) {
        SceneLayer grad;
        grad.type = SceneLayer::Type::Gradient;
        grad.primary = ui::Color {6, 17, 13, 215};
        grad.secondary = ui::Color {16, 42, 30, 225};
        m_layers.push_back(grad);
    }
    if (jsonText.find("\"mist\"") != std::string::npos) {
        SceneLayer mist;
        mist.type = SceneLayer::Type::Mist;
        mist.primary = ui::Color {38, 92, 68, 48};
        mist.count = 3;
        mist.speed = 11.0;
        m_layers.push_back(mist);
    }
    if (jsonText.find("\"silhouette\"") != std::string::npos) {
        SceneLayer ridge;
        ridge.type = SceneLayer::Type::Silhouette;
        ridge.primary = ui::Color {5, 13, 9, 240};
        ridge.secondary = ui::Color {11, 28, 20, 205};
        ridge.count = 20;
        ridge.heightFraction = 0.31;
        m_layers.push_back(ridge);
    }
    if (jsonText.find("\"particles\"") != std::string::npos) {
        SceneLayer fireflies;
        fireflies.type = SceneLayer::Type::Particles;
        fireflies.primary = ui::Color {216, 255, 138, 224};
        fireflies.secondary = ui::Color {98, 212, 110, 96};
        fireflies.count = 26;
        fireflies.speed = 15.0;
        m_layers.push_back(fireflies);
    }
    return !m_layers.empty();
}

void DecorationScene::clear()
{
    m_id.clear();
    m_layers.clear();
}

void DecorationScene::paint(ui::Painter &painter, const ui::RectF &bounds, double timeSeconds) const
{
#ifdef NEXILOOP_SCENE_HEADLESS_TEST
    (void)painter;
    (void)bounds;
    (void)timeSeconds;
    return;
#else
    if (m_layers.empty() || bounds.width <= 0 || bounds.height <= 0)
        return;

    for (const SceneLayer &layer : m_layers) {
        switch (layer.type) {
        case SceneLayer::Type::Gradient:
            painter.fillRoundedRect(bounds, 0,
                                    ui::LinearGradient::vertical(bounds, layer.primary, layer.secondary));
            break;
        case SceneLayer::Type::Mist: {
            for (int i = 0; i < layer.count; ++i) {
                const double y = bounds.y + bounds.height * (0.56 + 0.11 * i);
                const double span = bounds.width * 0.78;
                const double drift = std::fmod(timeSeconds * layer.speed * (0.65 + 0.22 * i), span);
                const ui::RectF band {bounds.x - bounds.width * 0.20 + drift * 0.35, y, span, 44.0};
                painter.fillRoundedRect(band, 22.0, layer.primary);
            }
            break;
        }
        case SceneLayer::Type::Silhouette: {
            const double ridgeH = bounds.height * layer.heightFraction;
            const double sway = std::sin(timeSeconds * 0.7) * 1.5;
            // Distant misty pine line followed by darker foreground conifers.
            paintConiferRidge(painter, bounds, ridgeH * 0.84, std::max(14, layer.count - 3),
                              0.37, sway * 0.6, layer.secondary);
            paintConiferRidge(painter, bounds, ridgeH, std::max(16, layer.count),
                              1.19, sway, layer.primary);
            break;
        }
        case SceneLayer::Type::Particles: {
            for (int i = 0; i < layer.count; ++i) {
                const double phase = double(i) * 0.83 + timeSeconds * 0.9;
                const double px = bounds.x
                        + std::fmod(double(i) * 97.0 + timeSeconds * layer.speed * 0.35, bounds.width);
                const double py = bounds.y
                        + bounds.height * (0.24 + 0.62 * std::abs(std::sin(double(i) * 1.9 + timeSeconds * 0.22)));
                const double pulse = 0.35 + 0.65 * (0.5 + 0.5 * std::sin(phase));
                const ui::Color glow = layer.secondary.withAlpha(pulse * 0.45);
                const ui::Color core = layer.primary.withAlpha(pulse);
                painter.fillEllipse({px - 5.0, py - 5.0, 10.0, 10.0}, glow);
                painter.fillEllipse({px - 2.0, py - 2.0, 4.0, 4.0}, core);
            }
            break;
        }
        }
    }
#endif
}

} // namespace cutefish::shell
