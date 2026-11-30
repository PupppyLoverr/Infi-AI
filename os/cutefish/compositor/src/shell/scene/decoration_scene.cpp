// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "shell/scene/decoration_scene.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#ifndef NEXILOOP_SCENE_HEADLESS_TEST
#include "ui/painter.h"
#endif

namespace cutefish::shell {

namespace {

bool containsExecutableField(const std::string &text)
{
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return lower.find("\"script\"") != std::string::npos || lower.find("\"qml\"") != std::string::npos
           || lower.find("\"exec\"") != std::string::npos || lower.find("javascript:") != std::string::npos;
}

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

    m_id = jsonText.find("\"forest\"") != std::string::npos ? "forest" : "custom";

    if (jsonText.find("\"gradient\"") != std::string::npos) {
        SceneLayer grad;
        grad.type = SceneLayer::Type::Gradient;
        grad.primary = ui::Color {7, 18, 14, 210};
        grad.secondary = ui::Color {13, 34, 25, 220};
        m_layers.push_back(grad);
    }
    if (jsonText.find("\"mist\"") != std::string::npos) {
        SceneLayer mist;
        mist.type = SceneLayer::Type::Mist;
        mist.primary = ui::Color {30, 77, 58, 56};
        mist.count = 3;
        mist.speed = 12.0;
        m_layers.push_back(mist);
    }
    if (jsonText.find("\"silhouette\"") != std::string::npos) {
        SceneLayer ridge;
        ridge.type = SceneLayer::Type::Silhouette;
        ridge.primary = ui::Color {5, 13, 9, 232};
        ridge.heightFraction = 0.28;
        m_layers.push_back(ridge);
    }
    if (jsonText.find("\"particles\"") != std::string::npos) {
        SceneLayer fireflies;
        fireflies.type = SceneLayer::Type::Particles;
        fireflies.primary = ui::Color {216, 255, 138, 220};
        fireflies.secondary = ui::Color {98, 212, 110, 96};
        fireflies.count = 24;
        fireflies.speed = 16.0;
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
            painter.fillRect(bounds, layer.primary);
            break;
        case SceneLayer::Type::Mist: {
            for (int i = 0; i < layer.count; ++i) {
                const double y = bounds.y + bounds.height * (0.58 + 0.11 * i);
                const double drift = std::fmod(timeSeconds * layer.speed * (0.7 + 0.2 * i), bounds.width);
                const ui::RectF band {bounds.x - bounds.width * 0.15 + drift * 0.2, y, bounds.width * 0.72, 42.0};
                painter.fillRoundedRect(band, 21.0, layer.primary);
            }
            break;
        }
        case SceneLayer::Type::Silhouette: {
            const double baseY = bounds.y + bounds.height;
            const double ridgeH = bounds.height * layer.heightFraction;
            const int peaks = 18;
            const double step = bounds.width / peaks;
            for (int i = 0; i < peaks; ++i) {
                const double h = ridgeH * (0.55 + 0.45 * std::abs(std::sin(double(i) * 1.37 + 0.4)));
                const ui::RectF tree {bounds.x + i * step - step * 0.2, baseY - h, step * 1.4, h};
                painter.fillRoundedRect(tree, step * 0.35, layer.primary);
            }
            break;
        }
        case SceneLayer::Type::Particles: {
            for (int i = 0; i < layer.count; ++i) {
                const double phase = double(i) * 0.83 + timeSeconds * 0.9;
                const double px = bounds.x + std::fmod(double(i) * 97.0 + timeSeconds * layer.speed * 0.35, bounds.width);
                const double py = bounds.y + bounds.height * (0.25 + 0.60 * std::abs(std::sin(double(i) * 1.9 + timeSeconds * 0.22)));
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
