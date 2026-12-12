// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "base/geometry.h"
#include "render/cpu_texture.h"

namespace cutefish::render {

// Pixels a CPU draw writes: 0xAARRGGBB premultiplied, rows top-down.
struct CpuTarget {
    uint32_t *pixels = nullptr;
    base::Size size;
    size_t stride = 0; // In pixels.
    uint32_t *row(int y) const { return pixels + size_t(y) * stride; }
};

// shaders/rounded_clip.glsl on the CPU: the clips and outline the GL renderer
// uploads as uniforms, in the same units (target pixels of the pass, before
// the output's transform), and the same coverage for every pixel.
class CpuClip
{
public:
    struct Shape {
        float x = 0;
        float y = 0;
        float width = 0;
        float height = 0;
        float rx = 0;
        float ry = 0;
        bool excluded = false;
        // Where coverage is 1 and 0 for certain, from the corner extent.
        float innerLeft = 0, innerTop = 0, innerRight = 0, innerBottom = 0;
        float outerLeft = 0, outerTop = 0, outerRight = 0, outerBottom = 0;
    };
    // `count` above 16 fails closed, as the shader does.
    int count = 0;
    std::vector<Shape> clips;
    bool outline = false;
    Shape outlineShape;
    float outlineWidth = 0;
    // glViewport, with y from the top of the target.
    float viewport[4] = {};
    uint32_t transform = 0;
    bool continuous = false;

    bool active() const { return count > 0 || outline; }
    // Precomputes the fast bounds; call after changing a shape.
    void prepare();
    // At the pixel whose centre is (x + 0.5, y + 0.5) in target pixels.
    float coverage(int x, int y) const;
    // Coverage of `count` pixels of row `y` from `x0`; false when every one is 1.
    bool coverageSpan(int y, int x0, int count, float *out) const;

    // roundedCoverage() of the shader, in the units of `p`.
    float roundedCoverage(float px, float py, const Shape &shape, float inset) const;
    float roundedDistance(float px, float py, float x, float y, float w, float h, float rx, float ry) const;

private:
    float tangentCoverage(float px, float py, const Shape &shape, float inset, float pixelSize) const;
    void cornerExtent(float rx, float ry, float hw, float hh, float &ex, float &ey) const;
    float shapeCoverage(float px, float py, const Shape &shape, float inset) const;
    bool m_simple = true;
};

// How a fragment lands on the target, as the GL renderer's blend states do.
enum class CpuBlend {
    // GL_ONE, GL_ONE_MINUS_SRC_ALPHA.
    SourceOver,
    // Blending off.
    Replace,
    // glBlendColor(k, k, k, 1) with GL_CONSTANT_COLOR, GL_ZERO: the colour
    // scaled by k, alpha kept, replacing.
    Scale,
    // GL_ZERO, GL_SRC_COLOR for colour and GL_ZERO, GL_ONE for alpha: the
    // target's colour times the fragment's, its alpha kept.
    MultiplyTarget,
    // GL_ZERO, GL_ONE_MINUS_SRC_ALPHA: the target faded by the fragment's alpha.
    EraseBySourceAlpha,
};

// A parallelogram in target pixels, corners in triangle-strip order: top
// left, top right, bottom left, bottom right (the fourth is implied).
struct CpuQuad {
    base::PointF corners[4];
};

// Where a pixel centre lies in a quad: s from the first corner to the second,
// t from the first to the third, both 0 to 1 inside.
struct QuadCoordinates {
    float s = 0;
    float t = 0;
    // Per pixel to the right.
    float ds = 0;
    float dt = 0;
};

// Fragments of one span, premultiplied, before the clip's coverage.
using FragmentSpan = void (*)(void *context, int y, int x0, int count, const QuadCoordinates &start, Rgba *out);

class CpuRaster
{
public:
    CpuTarget target;
    // Pixels a draw may touch: the scissor of a partial repaint, the pass.
    base::Rect bounds;
    CpuClip clip;

    // Rasterizes `quad` as GL fills its two triangles: pixels whose centre is
    // inside, top and left edges included.
    template <typename Shade> void draw(const CpuQuad &quad, CpuBlend blend, float constant, Shade &&shade)
    {
        struct Context {
            Shade *shade;
        } context {&shade};
        drawSpans(quad, blend, constant,
                  [](void *data, int y, int x0, int count, const QuadCoordinates &start, Rgba *out) {
                      (*static_cast<Context *>(data)->shade)(y, x0, count, start, out);
                  },
                  &context);
    }

    // `pixel` premultiplied, over `rect` of whole target pixels.
    void fillRect(const base::Rect &rect, uint32_t pixel, CpuBlend blend);

    // A texture drawn texel for pixel: `rect` in target pixels, its top left
    // reading texel `origin`. `alpha` scales it; `opaque` reads alpha 1.
    void blit(const CpuTexture &texture, const base::Rect &rect, const base::Point &origin, float alpha,
              bool opaque, CpuBlend blend);

    void drawSpans(const CpuQuad &quad, CpuBlend blend, float constant, FragmentSpan shade, void *context);

    // The pixels of row `y` the quad covers, as [x0, x1), and the quad's
    // coordinates at x0; false when none.
    static bool span(const CpuQuad &quad, int y, int left, int right, int &x0, int &x1, QuadCoordinates &at);

private:
    void blendSpan(uint32_t *out, int count, const Rgba *in, const float *coverage, CpuBlend blend,
                   float constant);
    std::vector<Rgba> m_colors;
    std::vector<float> m_coverage;
};

} // namespace cutefish::render
