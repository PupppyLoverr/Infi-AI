// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "render/cpu_backdrop.h"

#include <algorithm>
#include <cmath>

#include "render/damage.h"
#include "render/rounded_shape.h"
#include "render/scoped_value.h"
#include "base/geometry.h"
#include "ui/geometry_conversions.h"

namespace cutefish::render {

namespace {

// GLSL's clamp(), which unlike std::clamp() takes any bounds.
inline float clampf(float value, float low, float high)
{
    return std::min(std::max(value, low), high);
}

inline float mixf(float a, float b, float t)
{
    return a + (b - a) * t;
}

inline float smoothstep(float edge0, float edge1, float x)
{
    const float t = clampf((x - edge0) / (edge1 - edge0), 0, 1);
    return t * t * (3 - 2 * t);
}

inline float signf(float value)
{
    return value > 0 ? 1.0f : value < 0 ? -1.0f : 0.0f;
}

struct Vec2 {
    float x = 0;
    float y = 0;
};

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;

    Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3 &o) const { return {x * o.x, y * o.y, z * o.z}; }
};

inline float dot(const Vec3 &a, const Vec3 &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 normalize(const Vec3 &v)
{
    const float length = std::sqrt(dot(v, v));
    return length > 0 ? v * (1 / length) : v;
}

inline Vec3 splat(float value)
{
    return {value, value, value};
}

inline Vec3 clamp3(const Vec3 &v, float low, float high)
{
    return {clampf(v.x, low, high), clampf(v.y, low, high), clampf(v.z, low, high)};
}

inline Vec3 max3(const Vec3 &v, float low)
{
    return {std::max(v.x, low), std::max(v.y, low), std::max(v.z, low)};
}

inline Vec3 mix3(const Vec3 &a, const Vec3 &b, float t)
{
    return a + (b - a) * t;
}

const Vec3 kLuma {0.2126f, 0.7152f, 0.0722f};

// The rounded-rectangle helpers of rounded_clip.glsl.
struct Rounding {
    bool continuous = false;

    Vec2 cornerExtent(float radius, float halfWidth, float halfHeight) const
    {
        const float factor = continuous ? 1.5f : 1.0f;
        return {clampf(radius * factor, 0, halfWidth), clampf(radius * factor, 0, halfHeight)};
    }

    // Outward gradient of the corner's distance field at q = corner / r.
    Vec2 cornerNormal(Vec2 q, Vec2 r) const
    {
        Vec2 n = continuous ? Vec2 {q.x * q.x / r.x, q.y * q.y / r.y} : Vec2 {q.x / r.x, q.y / r.y};
        const float length = std::sqrt(n.x * n.x + n.y * n.y);
        return length > 0 ? Vec2 {n.x / length, n.y / length} : n;
    }

    // roundedDistance() of a rectangle centred on the origin.
    float distance(Vec2 p, Vec2 half, float radius) const
    {
        const Vec2 r = cornerExtent(radius, half.x, half.y);
        const Vec2 edge {std::abs(p.x) - half.x, std::abs(p.y) - half.y};
        const Vec2 d {edge.x + r.x, edge.y + r.y};
        if (std::min(r.x, r.y) <= 0 || std::min(d.x, d.y) <= 0)
            return std::max(edge.x, edge.y);
        const Vec2 q {d.x / r.x, d.y / r.y};
        if (!continuous) {
            const float l = std::sqrt(q.x * q.x + q.y * q.y);
            const float gx = q.x / r.x;
            const float gy = q.y / r.y;
            return (l - 1) * l / std::sqrt(gx * gx + gy * gy);
        }
        const float l = std::cbrt(q.x * q.x * q.x + q.y * q.y * q.y);
        const float gx = q.x * q.x / r.x;
        const float gy = q.y * q.y / r.y;
        return (l - 1) * l * l / std::sqrt(gx * gx + gy * gy);
    }
};

Rgba sampleClamped(const CpuTexture &texture, float u, float v, const float clamp[4])
{
    return sampleBilinear(texture.pixels(), texture.size(), texture.stride(), clampf(u, clamp[0], clamp[2]),
                          clampf(v, clamp[1], clamp[3]));
}

// blur_mask_fragment_shader's shade().
struct MaskShader {
    const CpuTexture *texture = nullptr;
    float clamp[4] = {};
    float sampleRect[4] = {};
    float size[2] = {};
    float radius = 0;
    float opacity = 1;
    const CpuTexture *shape = nullptr;
    bool hasShape = false;
    Rgba fillTint;
    float fillMode = 0;
    float fillColor[4] = {};
    int auraCount = 0;
    float auraSpread = 0;
    float auraRects[24 * 4] = {};
    float auraParams[24 * 2] = {};

    static float lum(const Vec3 &c) { return c.x * 0.3f + c.y * 0.59f + c.z * 0.11f; }

    static Vec3 clipColor(Vec3 c)
    {
        const float l = lum(c);
        const float n = std::min({c.x, c.y, c.z});
        const float x = std::max({c.x, c.y, c.z});
        if (n < 0)
            c = splat(l) + (c - splat(l)) * (l / std::max(l - n, 1e-5f));
        if (x > 1)
            c = splat(l) + (c - splat(l)) * ((1 - l) / std::max(x - l, 1e-5f));
        return c;
    }

    static Vec3 setLum(const Vec3 &c, float l) { return clipColor(c + splat(l - lum(c))); }

    static float sat(const Vec3 &c) { return std::max({c.x, c.y, c.z}) - std::min({c.x, c.y, c.z}); }

    static Vec3 setSat(const Vec3 &c, float s)
    {
        const float n = std::min({c.x, c.y, c.z});
        const float x = std::max({c.x, c.y, c.z});
        return x > n ? (c - splat(n)) * (s / (x - n)) : Vec3 {};
    }

    static float softLight(float b, float s)
    {
        const float d = b <= 0.25f ? ((16 * b - 12) * b + 4) * b : std::sqrt(b);
        return s <= 0.5f ? b - (1 - 2 * s) * b * (1 - b) : b + (2 * s - 1) * (d - b);
    }

    static float hardLight(float b, float s) { return s <= 0.5f ? b * 2 * s : 1 - (1 - b) * (1 - (2 * s - 1)); }

    static float dodge(float b, float s) { return b == 0 ? 0 : (s >= 1 ? 1 : std::min(1.0f, b / (1 - s))); }

    static float burn(float b, float s) { return b >= 1 ? 1 : (s <= 0 ? 0 : 1 - std::min(1.0f, (1 - b) / s)); }

    // B(backdrop, source) of the separable and non-separable modes.
    static Vec3 blend(const Vec3 &b, const Vec3 &s, float mode)
    {
        if (mode < 1.5f)
            return s;
        if (mode < 2.5f)
            return b * s;
        if (mode < 3.5f)
            return b + s - b * s;
        if (mode < 4.5f)
            return {hardLight(s.x, b.x), hardLight(s.y, b.y), hardLight(s.z, b.z)};
        if (mode < 5.5f)
            return {std::min(b.x, s.x), std::min(b.y, s.y), std::min(b.z, s.z)};
        if (mode < 6.5f)
            return {std::max(b.x, s.x), std::max(b.y, s.y), std::max(b.z, s.z)};
        if (mode < 7.5f)
            return {dodge(b.x, s.x), dodge(b.y, s.y), dodge(b.z, s.z)};
        if (mode < 8.5f)
            return {burn(b.x, s.x), burn(b.y, s.y), burn(b.z, s.z)};
        if (mode < 9.5f)
            return {hardLight(b.x, s.x), hardLight(b.y, s.y), hardLight(b.z, s.z)};
        if (mode < 10.5f)
            return {softLight(b.x, s.x), softLight(b.y, s.y), softLight(b.z, s.z)};
        if (mode < 11.5f)
            return {std::abs(b.x - s.x), std::abs(b.y - s.y), std::abs(b.z - s.z)};
        if (mode < 12.5f)
            return b + s - b * s * 2;
        if (mode < 13.5f)
            return setLum(setSat(s, sat(b)), lum(b));
        if (mode < 14.5f)
            return setLum(setSat(b, sat(s)), lum(b));
        if (mode < 15.5f)
            return setLum(s, lum(b));
        return setLum(b, lum(s));
    }

    static float itemDistance(float px, float py, const float *rect, float radius)
    {
        const float hx = rect[2] * 0.5f;
        const float hy = rect[3] * 0.5f;
        const float r = clampf(radius, 0, std::min(hx, hy));
        const float dx = std::abs(px - rect[0] - hx) - (hx - r);
        const float dy = std::abs(py - rect[1] - hy) - (hy - r);
        const float ox = std::max(dx, 0.0f);
        const float oy = std::max(dy, 0.0f);
        return std::sqrt(ox * ox + oy * oy) + std::min(std::max(dx, dy), 0.0f) - r;
    }

    Rgba operator()(float s, float t) const
    {
        float mask;
        if (auraCount > 0 && auraSpread > 0) {
            const float px = s * size[0];
            const float py = t * size[1];
            mask = 0;
            for (int i = 0; i < auraCount; ++i) {
                const float d = itemDistance(px, py, auraRects + 4 * i, auraParams[2 * i]);
                const float k = smoothstep(0, auraSpread, auraSpread - d);
                mask = std::max(mask, k * k * auraParams[2 * i + 1]);
            }
        } else if (hasShape) {
            mask = shape ? sampleBilinear(shape->pixels(), shape->size(), shape->stride(), s, t).a : 1.0f;
        } else {
            const float px = s * size[0];
            const float py = t * size[1];
            const float dx = std::abs(px - size[0] * 0.5f) - (size[0] * 0.5f - radius);
            const float dy = std::abs(py - size[1] * 0.5f) - (size[1] * 0.5f - radius);
            const float ox = std::max(dx, 0.0f);
            const float oy = std::max(dy, 0.0f);
            const float distance = std::sqrt(ox * ox + oy * oy) + std::min(std::max(dx, dy), 0.0f) - radius;
            mask = clampf(0.5f - distance, 0, 1);
        }
        if (mask <= 0)
            return {};
        const float u = sampleRect[0] + s * sampleRect[2];
        const float v = sampleRect[1] + t * sampleRect[3];
        Rgba color = sampleClamped(*texture, u, v, clamp);
        if (fillMode > 0.5f) {
            color = fillTint + color * (1 - fillTint.a);
            const Vec3 backdrop = color.a > 0 ? Vec3 {color.r / color.a, color.g / color.a, color.b / color.a} : Vec3 {};
            const Vec3 fill {fillColor[0], fillColor[1], fillColor[2]};
            const Vec3 mixed = fill * (1 - color.a) + blend(backdrop, fill, fillMode) * color.a;
            const float alpha = fillColor[3];
            color = {alpha * mixed.x + (1 - alpha) * color.r, alpha * mixed.y + (1 - alpha) * color.g,
                     alpha * mixed.z + (1 - alpha) * color.b, alpha + color.a * (1 - alpha)};
        } else if (fillTint.a > 0) {
            color = fillTint + color * (1 - fillTint.a);
        }
        return color * (mask * opacity);
    }
};

// glass_fragment_shader's shade().
struct GlassShader {
    const CpuTexture *texture = nullptr;
    Rounding rounding;
    float sampleRect[4] = {};
    float size[2] = {};
    float coverage[2] = {};
    float backdropSize[2] = {};
    float radius = 0;
    float bevel = 0;
    float depth = 0;
    float eta = 1;
    float profile = 2;
    float displacement = 0;
    float chroma = 0;
    Vec3 light;
    Vec3 specular;
    float ambient[2] = {};
    float saturation = 1;
    float rim[2] = {};
    float tint[4] = {};
    float opacity = 1;
    float lens[4] = {};
    const CpuTexture *shape = nullptr;
    bool hasShape = false;

    float roundRect(Vec2 p, Vec2 half, float r) const { return rounding.distance(p, half, r); }

    // Superellipse surface: flat on top, rolling off to nothing over one band.
    float height(float sd, float band) const
    {
        const float t = clampf(-sd / band, 0, 1);
        const float n = std::max(profile, 1.01f);
        return std::pow(std::max(1 - std::pow(1 - t, n), 0.0f), 1 / n) * depth;
    }

    Vec2 outwardAt(Vec2 p, Vec2 half, float r) const
    {
        const Vec2 extent = rounding.cornerExtent(r, half.x, half.y);
        const Vec2 edge {std::abs(p.x) - half.x, std::abs(p.y) - half.y};
        const Vec2 q {edge.x + extent.x, edge.y + extent.y};
        if (std::min(extent.x, extent.y) <= 0 || std::min(q.x, q.y) <= 0)
            return edge.x > edge.y ? Vec2 {signf(p.x), 0} : Vec2 {0, signf(p.y)};
        const Vec2 normal = rounding.cornerNormal({q.x / extent.x, q.y / extent.y}, extent);
        return {signf(p.x) * normal.x, signf(p.y) * normal.y};
    }

    Vec3 normalAt(Vec2 p, Vec2 half, float r, float band) const
    {
        const Vec2 outward = outwardAt(p, half, r);
        const float slope = height(roundRect({p.x + outward.x, p.y + outward.y}, half, r), band)
                - height(roundRect(p, half, r), band);
        const float limit = depth / std::max(band * 0.7f, 1.0f);
        const float clamped = clampf(slope, -limit, limit);
        return normalize({-outward.x * clamped, -outward.y * clamped, 1});
    }

    // A shape reaching past the lens continues its nearest edge.
    Vec2 insideLens(Vec2 p, Vec2 half, float r) const
    {
        const float sd = roundRect(p, half, r);
        if (sd <= 0)
            return p;
        const Vec2 outward = outwardAt(p, half, r);
        return {p.x - outward.x * (sd + 0.5f), p.y - outward.y * (sd + 0.5f)};
    }

    Vec2 lensOffset(Vec2 p, Vec2 half, float r, float band) const
    {
        p = insideLens(p, half, r);
        const Vec3 normal = normalAt(p, half, r, band);
        // refract(vec3(0, 0, -1), normal, eta)
        const Vec3 incident {0, 0, -1};
        const float cosine = dot(normal, incident);
        const float k = 1 - eta * eta * (1 - cosine * cosine);
        if (k < 0)
            return {};
        const Vec3 ray = incident * eta - normal * (eta * cosine + std::sqrt(k));
        if (std::sqrt(dot(ray, ray)) < 0.0001f)
            return {};
        const float z = std::max(-ray.z, 0.45f);
        return {ray.x / z * displacement, ray.y / z * displacement};
    }

    Vec3 backdrop(float u, float v) const
    {
        const Rgba color = sampleBilinear(texture->pixels(), texture->size(), texture->stride(), u, v);
        return {color.r, color.g, color.b};
    }

    Vec3 backdropAt(float u, float v, Vec2 margin) const
    {
        return backdrop(clampf(u, margin.x, 1 - margin.x), clampf(v, margin.y, 1 - margin.y));
    }

    Vec3 refractedAt(Vec2 p, Vec2 offset, Vec2 half, float r, float band, Vec2 uv, Vec2 texel, Vec2 margin) const
    {
        Vec2 bend = lensOffset({p.x + offset.x, p.y + offset.y}, half, r, band);
        const float reach = std::min(coverage[0], coverage[1]) * 0.35f;
        const float length = std::sqrt(bend.x * bend.x + bend.y * bend.y);
        if (length > reach)
            bend = {bend.x / length * reach, bend.y / length * reach};
        const Vec2 duv {bend.x / coverage[0], bend.y / coverage[1]};
        const Vec2 at {uv.x + offset.x * texel.x, uv.y + offset.y * texel.y};
        if (chroma <= 0)
            return backdropAt(at.x + duv.x, at.y + duv.y, margin);
        return {backdropAt(at.x + duv.x * (1 + chroma), at.y + duv.y * (1 + chroma), margin).x,
                backdropAt(at.x + duv.x, at.y + duv.y, margin).y,
                backdropAt(at.x + duv.x * (1 - chroma), at.y + duv.y * (1 - chroma), margin).z};
    }

    Rgba operator()(float s, float t) const
    {
        static constexpr Vec2 kOffsets[4] = {{0.375f, -0.125f}, {0.125f, 0.375f}, {-0.375f, 0.125f}, {-0.125f, -0.375f}};
        float mask = 1;
        if (hasShape) {
            mask = shape ? sampleBilinear(shape->pixels(), shape->size(), shape->stride(), s, t).a : 1.0f;
            if (mask <= 0)
                return {};
        }
        const Vec2 half {lens[2] * 0.5f, lens[3] * 0.5f};
        const Vec2 p {s * size[0] - lens[0] - half.x, t * size[1] - lens[1] - half.y};
        const float r = clampf(radius, 0, std::min(half.x, half.y));
        const float sd = roundRect(p, half, r);
        // The roll-off band is bounded so the glass cannot keep curving towards the
        // middle of a large surface.
        const float band = clampf(bevel > 0 ? bevel : r, 1, std::min(half.x, half.y));

        const Vec2 uv {sampleRect[0] + s * sampleRect[2], sampleRect[1] + t * sampleRect[3]};
        // Bilinear filtering must not reach past what was captured.
        const Vec2 margin {1.2f / backdropSize[0], 1.2f / backdropSize[1]};
        const float spread = mixf(0.75f, 2.5f, clampf(1 + sd / band, 0, 1));
        const Vec2 texel {spread / coverage[0], spread / coverage[1]};
        const auto footprint = [&] {
            Vec3 sum;
            for (const Vec2 &offset : kOffsets)
                sum = sum + backdropAt(uv.x + offset.x * texel.x, uv.y + offset.y * texel.y, margin);
            return sum * 0.25f;
        };
        Vec3 refracted;
        if (std::abs(displacement) < 0.0001f) {
            if (backdropSize[0] < coverage[0] * 0.99f || backdropSize[1] < coverage[1] * 0.99f)
                refracted = backdropAt(uv.x, uv.y, margin);
            else
                refracted = footprint();
        } else if (sd < -(band + 3)) {
            // Well inside the bevel the surface is flat: every ray goes
            // straight through, so nothing bends.
            refracted = footprint();
        } else {
            for (const Vec2 &offset : kOffsets)
                refracted = refracted + refractedAt(p, offset, half, r, band, uv, texel, margin);
            refracted = refracted * 0.25f;
        }

        const float luma = dot(refracted, kLuma);
        refracted = max3(mix3(splat(luma), refracted, saturation), 0);
        Vec3 color = mix3(refracted, {tint[0], tint[1], tint[2]}, tint[3]);
        if (ambient[0] > 0) {
            const float occluded = 1 - smoothstep(0, std::max(ambient[1], 0.001f), -sd);
            color = color * (1 - occluded * ambient[0]);
        }

        if (specular.x > 0 || specular.z > 0) {
            const Vec3 normal = sd < -(band + 2) ? Vec3 {0, 0, 1} : normalAt(insideLens(p, half, r), half, r, band);
            // reflect(-uLight, normal)
            const Vec3 incident = light * -1;
            const Vec3 reflected = incident - normal * (2 * dot(normal, incident));
            const float shine = std::pow(std::max(reflected.z, 0.0f), std::max(specular.y, 1.0f)) * specular.x;
            const float sheen = std::pow(std::max(dot(normal, light), 0.0f), 1.65f) * specular.z;
            // Screen blend, so light over a bright backdrop brightens towards white
            // instead of blowing out.
            const Vec3 lit = splat(shine + sheen);
            color = color + lit - color * lit;
            const float peak = std::max({color.x, color.y, color.z});
            if (peak > 1)
                color = color * (1 / peak);
        }

        if (rim[0] > 0) {
            const Vec2 outward = outwardAt(insideLens(p, half, r), half, r);
            // Surface-local y grows downwards, so the top faces -y.
            const float lit = std::abs(outward.y) * mixf(1.0f, 0.35f, 0.5f + 0.5f * outward.y);
            const float inset = -sd;
            const float litWidth = std::max(0.75f * rim[1], 1.0f);
            const float shadeWidth = std::max(0.5f * rim[1], 1.0f);
            const float litStart = shadeWidth;
            const float hairline =
                    clampf(std::min(inset + 0.5f, litStart + litWidth) - std::max(inset - 0.5f, litStart), 0, 1);
            const float glow = std::exp(-std::max(inset - litStart - litWidth, 0.0f) / (1.7f * rim[1]))
                    * clampf(inset + 0.5f - litStart, 0, 1);
            const float headroom = 1 - smoothstep(0.88f, 1.0f, dot(color, kLuma));
            color = color + splat(rim[0] * lit * headroom * 0.075f * glow);
            const float line = rim[0] * lit * 0.43f * hairline;
            color = splat(1) - (splat(1) - color) * (1 - line);
            const float shade = (0.3f + 0.7f * outward.x * outward.x)
                    * (1 - smoothstep(shadeWidth - 0.5f, shadeWidth + 0.5f, inset));
            color = mix3(color, color * (1 - 0.1f * rim[0]) - splat(0.05f * rim[0]), shade);
            color = clamp3(color, 0, 1);
        }

        color = max3(color, 0);
        const float alpha = mask * opacity;
        return {color.x * alpha, color.y * alpha, color.z * alpha, alpha};
    }

    void setMaterial(const GlassParams &glass, const base::Size &coverageSize, const base::Size &reduced, double scale)
    {
        coverage[0] = float(coverageSize.width());
        coverage[1] = float(coverageSize.height());
        backdropSize[0] = float(reduced.width());
        backdropSize[1] = float(reduced.height());
        bevel = std::max(glass.bevel, 0.0f) * float(scale);
        depth = std::max(glass.depth, 0.0f) * float(scale);
        eta = 1.0f / std::max(glass.ior, 1.001f);
        profile = std::max(glass.profile, 1.01f);
        displacement = glass.displacement * float(scale);
        chroma = std::clamp(glass.chroma, 0.0f, 1.0f);
        const float angle = float(glass.lightAngle * M_PI / 180.0);
        light = normalize({std::cos(angle), std::sin(angle), 0.38f});
        specular = {std::max(glass.specularIntensity, 0.0f), std::max(glass.shininess, 1.0f),
                    std::max(glass.sheen, 0.0f)};
        ambient[0] = std::clamp(glass.ambientOcclusion, 0.0f, 1.0f);
        ambient[1] = std::max(glass.ambientOcclusionRadius, 0.001f) * float(scale);
        saturation = std::max(glass.saturation, 0.0f);
        rim[0] = std::clamp(glass.rim, 0.0f, 1.0f);
        rim[1] = std::max(1.0f, float(scale));
        tint[0] = glass.tintRed;
        tint[1] = glass.tintGreen;
        tint[2] = glass.tintBlue;
        tint[3] = std::clamp(glass.tintAlpha, 0.0f, 1.0f);
    }
};

// `rect` of a source's device pixels in its own, rows top-down, as
// BackdropSource::framebufferRect() places it before turning it bottom-up.
base::Rect physicalRect(const CpuRenderer::Source &source, const base::Rect &rect)
{
    const base::Size layout = source.oriented();
    const base::Rect r = rect.translated(-source.offset.toPoint());
    base::Rect turned = r;
    switch (source.transform) {
    case 1:
        turned = base::Rect(r.y(), layout.width() - r.x() - r.width(), r.height(), r.width());
        break;
    case 2:
        turned = base::Rect(layout.width() - r.x() - r.width(), layout.height() - r.y() - r.height(), r.width(),
                            r.height());
        break;
    case 3:
        turned = base::Rect(layout.height() - r.y() - r.height(), r.x(), r.height(), r.width());
        break;
    default:
        break;
    }
    return turned.translated(source.viewport.topLeft());
}

// Bilinear at (x, y) in pixel-centre units of `pixels`: texels outside `area`
// repeat its edge when `clampEdges`, and are transparent otherwise.
Rgba sampleArea(const CpuTarget &pixels, const base::Rect &area, double x, double y, bool clampEdges, bool opaque)
{
    const int x0 = int(std::floor(x));
    const int y0 = int(std::floor(y));
    const float fx = float(x - x0);
    const float fy = float(y - y0);
    const auto fetch = [&](int px, int py) -> Rgba {
        if (clampEdges) {
            px = std::clamp(px, area.left(), area.right() - 1);
            py = std::clamp(py, area.top(), area.bottom() - 1);
        } else if (px < area.left() || px >= area.right() || py < area.top() || py >= area.bottom()) {
            return {};
        }
        uint32_t pixel = pixels.row(py)[px];
        if (opaque)
            pixel |= 0xff000000u;
        return unpackPixel(pixel);
    };
    const Rgba top = fetch(x0, y0) * (1 - fx) + fetch(x0 + 1, y0) * fx;
    const Rgba bottom = fetch(x0, y0 + 1) * (1 - fx) + fetch(x0 + 1, y0 + 1) * fx;
    return top * (1 - fy) + bottom * fy;
}

Rgba over(const Rgba &source, const Rgba &target)
{
    const float keep = 1 - source.a;
    return {source.r + target.r * keep, source.g + target.g * keep, source.b + target.b * keep,
            source.a + target.a * keep};
}

// Allocates `texture` at `size` unless it already is; true when it was.
bool ensure(std::unique_ptr<CpuTexture> &texture, const base::Size &size)
{
    if (texture && texture->size() == size)
        return false;
    texture = std::make_unique<CpuTexture>(size);
    texture->label = "glass";
    return true;
}

} // namespace

void CpuBackdropFilter::resetTextures()
{
    m_opaque.reset();
    m_scratch.clear();
    m_masks.clear();
    m_kept.clear();
    m_mayHoldUnshown = false;
}

void CpuBackdropFilter::frameEnded()
{
    ++m_frame;
    const auto stale = [this](const auto &entry) {
        return m_frame - entry.used > kUnusedFrames;
    };
    m_scratch.remove_if(stale);
    m_masks.remove_if(stale);
    if (m_kept.remove_if(stale))
        m_mayHoldUnshown = true;
}

void CpuBackdropFilter::releaseUnshown()
{
    const auto unshown = [this](const auto &entry) {
        return isUnshown(entry.users);
    };
    m_scratch.remove_if(unshown);
    m_masks.remove_if(unshown);
    m_mayHoldUnshown = false;
}

bool CpuBackdropFilter::hasKept(const User &user) const
{
    return std::any_of(m_kept.begin(), m_kept.end(), [&](const Kept &entry) {
        return entry.scope == user.scope && entry.owner == user.owner;
    });
}

void CpuBackdropFilter::addUser(Users &users, const User &user) const
{
    if (users.anonymous)
        return;
    if (!user.scope || !user.owner) {
        users.anonymous = true;
        users.users.clear();
        return;
    }
    std::erase_if(users.users, [&](const User &other) {
        return other != user && !hasKept(other);
    });
    if (std::find(users.users.begin(), users.users.end(), user) == users.users.end())
        users.users.push_back(user);
}

bool CpuBackdropFilter::isUnshown(const Users &users) const
{
    return !users.anonymous && std::none_of(users.users.begin(), users.users.end(), [this](const User &user) {
        return hasKept(user);
    });
}

bool CpuBackdropFilter::keeps(uint64_t scope, uint64_t owner) const
{
    return std::any_of(m_kept.begin(), m_kept.end(), [&](const Kept &entry) {
        return entry.scope == scope && entry.owner == owner && entry.result && entry.changed.isEmpty();
    });
}

std::optional<base::Rect> CpuBackdropFilter::keptChange(uint64_t scope, uint64_t owner) const
{
    for (const Kept &entry : m_kept) {
        if (entry.scope == scope && entry.owner == owner && entry.result && !entry.drawn
            && !entry.coverage.isEmpty())
            return entry.changed;
    }
    return std::nullopt;
}

void CpuBackdropFilter::beginPass(uint64_t scope, const std::vector<KeptBackdrop> &fresh)
{
    const auto find = [&](uint64_t owner) {
        return std::find_if(fresh.begin(), fresh.end(), [&](const KeptBackdrop &backdrop) {
            return backdrop.owner == owner;
        });
    };
    // A result whose redo the last pass never drew is out of date.
    if (m_kept.remove_if([&](const Kept &entry) {
            return entry.scope == scope && (find(entry.owner) == fresh.end() || !entry.changed.isEmpty());
        }))
        m_mayHoldUnshown = true;
    for (Kept &entry : m_kept) {
        if (entry.scope != scope)
            continue;
        entry.changed = find(entry.owner)->changed;
        entry.drawn = false;
        entry.used = m_frame;
    }
}

CpuBackdropFilter::Scratch &CpuBackdropFilter::scratch(const User &user, const base::Size &coverage,
                                                       const base::Size &size, bool exact)
{
    auto found = std::find_if(m_scratch.begin(), m_scratch.end(), [&](const Scratch &entry) {
        return entry.coverage == coverage && entry.size == size;
    });
    // A plain blur takes the smallest set it fits in, so overview windows share
    // a few sets.
    if (coverage.isEmpty() && !exact) {
        for (auto entry = m_scratch.begin(); entry != m_scratch.end(); ++entry) {
            if (!entry->coverage.isEmpty() || entry->size.width() < size.width()
                || entry->size.height() < size.height())
                continue;
            if (found == m_scratch.end()
                || entry->size.width() * entry->size.height() < found->size.width() * found->size.height())
                found = entry;
        }
    }
    if (found == m_scratch.end()) {
        if (m_scratch.size() == kCachedSizes)
            m_scratch.pop_back();
        m_scratch.push_front({coverage, size});
    } else {
        m_scratch.splice(m_scratch.begin(), m_scratch, found);
    }
    m_scratch.front().used = m_frame;
    addUser(m_scratch.front().users, user);
    return m_scratch.front();
}

const CpuTexture *CpuBackdropFilter::mask(CpuRenderer &renderer, const User &user, const ui::Path &shape,
                                          const ShapeRaster &raster)
{
    auto found = std::find_if(m_masks.begin(), m_masks.end(), [&](const Mask &entry) {
        return entry.raster == raster && entry.shape == shape;
    });
    if (found == m_masks.end()) {
        const ui::Bitmap image = rasterizeShape(shape, raster);
        std::unique_ptr<Texture> texture =
                renderer.createTexture(image.size(), image.constBits(), int(image.stride()), PixelFormat::Rgba8888);
        if (!texture)
            return nullptr;
        texture->label = "glass mask";
        if (m_masks.size() == kCachedSizes)
            m_masks.pop_back();
        m_masks.push_front({shape, raster, 0, std::unique_ptr<CpuTexture>(static_cast<CpuTexture *>(texture.release()))});
    } else {
        m_masks.splice(m_masks.begin(), m_masks, found);
    }
    m_masks.front().used = m_frame;
    addUser(m_masks.front().users, user);
    return m_masks.front().texture.get();
}

void CpuBackdropFilter::captureBackdrop(const std::vector<Source> &sources, CpuTexture &into,
                                        const base::Rect &coverage, const base::Size &reduced,
                                        const base::Rect &texels) const
{
    const base::Rect written = texels.intersected(base::Rect(base::Point(), reduced))
                                       .intersected(base::Rect(base::Point(), into.size()));
    if (written.isEmpty() || coverage.isEmpty())
        return;
    for (int y = written.top(); y < written.bottom(); ++y)
        std::fill(into.row(y) + written.left(), into.row(y) + written.right(), 0u);
    // Device pixels per texel.
    const double sx = double(coverage.width()) / reduced.width();
    const double sy = double(coverage.height()) / reduced.height();
    const bool exact = reduced == coverage.size();
    for (size_t i = 0; i < sources.size(); ++i) {
        const Source &source = sources[i];
        const base::Rect area = coverage.intersected(base::Rect(source.offset.toPoint(), source.oriented()));
        if (area.isEmpty() || !source.pixels.pixels)
            continue;
        if (source.texture && !source.transform) {
            // A pass being rendered: what it holds so far, drawn over.
            const CpuTexture &texture = *source.texture;
            const base::RectF content = texture.contentPixels.isEmpty()
                    ? base::RectF(base::PointF(), base::SizeF(texture.size()))
                    : texture.contentPixels;
            const base::RectF target((source.offset.x() + content.x() - coverage.x()) / sx,
                                     (source.offset.y() + content.y() - coverage.y()) / sy, content.width() / sx,
                                     content.height() / sy);
            const bool opaque = texture.drawsOpaque();
            for (int y = written.top(); y < written.bottom(); ++y) {
                const double cy = y + 0.5;
                if (cy < target.top() || cy >= target.bottom())
                    continue;
                const double dy = coverage.y() + cy * sy;
                uint32_t *out = into.row(y);
                for (int x = written.left(); x < written.right(); ++x) {
                    const double cx = x + 0.5;
                    if (cx < target.left() || cx >= target.right())
                        continue;
                    const double dx = coverage.x() + cx * sx;
                    Rgba sample = sampleTexture(texture, float((dx - source.offset.x()) / texture.size().width()),
                                                float((dy - source.offset.y()) / texture.size().height()));
                    if (opaque) {
                        sample.a = 1;
                        out[x] = packPixel(sample);
                    } else {
                        out[x] = packPixel(over(sample, unpackPixel(out[x])));
                    }
                }
            }
            continue;
        }
        const base::Rect physical =
                physicalRect(source, area).intersected(base::Rect(base::Point(), source.pixels.size));
        if (physical.isEmpty())
            continue;
        // The outermost pass covers the whole coverage, read as a copy of it is;
        // a nested one is transparent past what it has.
        const bool first = i == 0;
        const base::Point origin = source.offset.toPoint();
        if (first && exact && !source.transform && source.offset == base::PointF(origin)) {
            for (int y = written.top(); y < written.bottom(); ++y) {
                const int py = coverage.y() + y - origin.y() + source.viewport.y();
                if (py < physical.top() || py >= physical.bottom())
                    continue;
                const uint32_t *in = source.pixels.row(py);
                uint32_t *out = into.row(y);
                for (int x = written.left(); x < written.right(); ++x) {
                    const int px = std::clamp(coverage.x() + x - origin.x() + source.viewport.x(), physical.left(),
                                              physical.right() - 1);
                    out[x] = source.opaque ? in[px] | 0xff000000u : in[px];
                }
            }
            continue;
        }
        for (int y = written.top(); y < written.bottom(); ++y) {
            const double dy = coverage.y() + (y + 0.5) * sy;
            uint32_t *out = into.row(y);
            for (int x = written.left(); x < written.right(); ++x) {
                const double dx = coverage.x() + (x + 0.5) * sx;
                const base::PointF at = source.physical(base::PointF(dx, dy));
                const Rgba sample =
                        sampleArea(source.pixels, physical, at.x() - 0.5, at.y() - 0.5, first, source.opaque);
                out[x] = first ? packPixel(sample) : packPixel(over(sample, unpackPixel(out[x])));
            }
        }
    }
}

void CpuBackdropFilter::draw(CpuRenderer &renderer, const base::RectF &exactLens, int radius,
                             const base::Rect &clip, const GlassParams &glass, double scale, const ui::Path &shape,
                             const std::vector<Source> &sources, uint64_t scope, uint64_t owner,
                             const std::vector<BackdropItem> &items)
{
    if (sources.empty())
        return;
    const Source &target = sources.back();
    const base::Rect lens = exactLens.toEnclosingRect();
    const bool shaped = !shape.isEmpty();
    // A shaped glass draws over its whole outline, with the lens inside it.
    const base::Rect bounds = glass.enabled && shaped
            ? lens.united(ui::toBase(shape.boundingRect()).scaled(scale).toEnclosingRect())
            : lens;
    if (bounds.isEmpty() || !bounds.intersects(clip))
        return;

    // Sample beyond the mask; the sigma floor keeps the one-tap case finite.
    const float sigma = (glass.enabled ? std::max(glass.blurSigma, 0.05f) : std::max(glass.plainSigma, 0.05f))
            * float(scale);
    const float quality = backdropQuality(glass, scale);
    const base::Rect output(sources.front().offset.toPoint(), sources.front().oriented());
    const base::Rect visibleBounds = bounds.intersected(clip).intersected(output);
    if (visibleBounds.isEmpty())
        return;
    // Sized for the widest rounding of a fractional origin, so a moving lens
    // keeps one set of scratch textures.
    base::Size captured = visibleBounds.size();
    if (scale != std::floor(scale)) {
        base::RectF exact = exactLens;
        if (bounds != lens)
            exact = exact.united(ui::toBase(shape.boundingRect()).scaled(scale));
        captured = captured.expandedTo(
                base::Size(int(std::ceil(exact.width())) + 1, int(std::ceil(exact.height())) + 1));
    }
    const float support =
            glass.enabled ? float(kBackdropBlurSupport) : std::min(3 * glass.plainSigma, float(kBackdropBlurSupport));
    const int halo = base::ceilToInt(support * scale);
    // Moved inside the output rather than cut by its edge, so its size and
    // scratch textures stay the same near the edge.
    base::Rect coverage(visibleBounds.topLeft() - base::Point(halo, halo), captured + base::Size(2 * halo, 2 * halo));
    coverage.moveLeft(std::clamp(coverage.left(), output.left(),
                                 std::max(output.left(), output.right() - coverage.width())));
    coverage.moveTop(std::clamp(coverage.top(), output.top(),
                                std::max(output.top(), output.bottom() - coverage.height())));
    coverage = coverage.intersected(output);
    if (coverage.isEmpty())
        return;
    const std::optional<Color> opaque = glass.ignoresOpaqueBackdrop ? std::nullopt : opaqueBackdrop();
    // Wide enough that the glass's sampling margin stays inside it.
    const base::Size reduced = opaque
            ? base::Size(kOpaqueSide, kOpaqueSide)
            : base::Size(std::max(1, int(std::ceil(coverage.width() * quality))),
                         std::max(1, int(std::ceil(coverage.height() * quality))));
    const base::Rect reducedBounds(base::Point(), reduced);

    const base::Rect targetRect(target.offset.toPoint(), target.oriented());
    base::Rect scissor = physicalRect(target, clip.intersected(targetRect));
    if (renderer.m_pass.scissor)
        scissor = scissor.intersected(*renderer.m_pass.scissor);
    // Outside a partial repaint the blur would only be scissored away.
    if (scissor.intersected(physicalRect(target, bounds)).isEmpty())
        return;

    // An opaque backdrop keeps nothing, so what it hid is captured afresh once it goes.
    const User user = opaque ? User {} : User {scope, owner};
    if (opaque && scope && owner && m_kept.remove_if([&](const Kept &entry) {
            return entry.scope == scope && entry.owner == owner;
        }))
        m_mayHoldUnshown = true;
    Kept *kept = nullptr;
    if (user.scope && user.owner) {
        const auto found = std::find_if(m_kept.begin(), m_kept.end(), [&](const Kept &entry) {
            return entry.scope == scope && entry.owner == owner;
        });
        if (found == m_kept.end()) {
            m_kept.push_front({scope, owner});
            kept = &m_kept.front();
        } else if (!found->drawn) {
            kept = &*found;
        }
        if (kept) {
            kept->drawn = true;
            kept->used = m_frame;
        }
    }
    const bool reused = kept && kept->result && kept->coverage == coverage && kept->reduced == reduced
            && kept->sigma == sigma;
    const float maxScaledSigma = sigma
            * std::max(float(reduced.width()) / coverage.width(), float(reduced.height()) / coverage.height());
    const int kernelReach = std::clamp(int(std::ceil(3.5f * maxScaledSigma)), 0, kGaussianMaxReach);
    // Past the kernel's taps, a texel each for linear sampling and rounding out.
    base::Rect redo;
    if (reused && !kept->changed.isEmpty()) {
        const base::RectF changed(base::PointF(kept->changed.topLeft()) * scale,
                                  base::SizeF(kept->changed.size()) * scale);
        const double sx = double(reduced.width()) / coverage.width();
        const double sy = double(reduced.height()) / coverage.height();
        const int reach = kernelReach + 2;
        redo = base::Rect::fromEdges(int(std::floor((changed.left() - coverage.left()) * sx)) - reach,
                                     int(std::floor((changed.top() - coverage.top()) * sy)) - reach,
                                     int(std::ceil((changed.right() - coverage.left()) * sx)) + reach,
                                     int(std::ceil((changed.bottom() - coverage.top()) * sy)) + reach)
                       .intersected(reducedBounds);
    }
    const bool redoing = !redo.isEmpty();
    // Sized up to a step so a shrinking plain blur's textures last a whole
    // move; glass keeps exact sizes.
    const auto stepUp = [](int value) {
        return (value + kScratchStep - 1) / kScratchStep * kScratchStep;
    };
    Scratch *textures = nullptr;
    // A redo writes into the kept result, so it filters through textures of its size.
    if (redoing && !glass.enabled)
        textures = &scratch(user, base::Size(), kept->allocated, true);
    else if (!opaque && (!reused || redoing))
        textures = glass.enabled
                ? &scratch(user, coverage.size(), reduced)
                : &scratch(user, base::Size(), base::Size(stepUp(reduced.width()), stepUp(reduced.height())));
    const base::Size allocated = reused ? kept->allocated : textures ? textures->size : reduced;
    const base::SizeF used(double(reduced.width()) / allocated.width(),
                           double(reduced.height()) / allocated.height());

    std::unique_ptr<CpuTexture> &result = opaque ? m_opaque : kept ? kept->result : textures->result;
    if (opaque && (!m_opaque || m_opaqueColor != *opaque)) {
        const Rgba color {std::clamp(opaque->r, 0.0f, 1.0f), std::clamp(opaque->g, 0.0f, 1.0f),
                          std::clamp(opaque->b, 0.0f, 1.0f), 1.0f};
        m_opaque = std::make_unique<CpuTexture>(reduced);
        m_opaque->fill(packPixel(color));
        m_opaqueColor = *opaque;
    }
    // A redo reads the captured texels the kernel reaches past what it writes,
    // across and down, the horizontal pass covering the rows the vertical reads.
    const base::Rect sampledTexels = redoing
            ? redo.adjusted(-kernelReach - 1, -kernelReach - 1, kernelReach + 1, kernelReach + 1)
                      .intersected(reducedBounds)
            : base::Rect();
    if (!opaque && (!reused || redoing)) {
        const bool fresh = ensure(textures->source, allocated);
        captureBackdrop(sources, *textures->source, coverage, reduced,
                        redoing && !fresh ? sampledTexels : reducedBounds);
    }

    // Outside a `repaint` in texels, a result of the same size keeps what it holds.
    const auto filter = [&](const CpuTexture &input, std::unique_ptr<CpuTexture> &into, bool horizontal,
                            const base::Rect &repaint) {
        const bool fresh = ensure(into, allocated);
        const float scaledSigma = sigma
                * (horizontal ? float(reduced.width()) / coverage.width()
                              : float(reduced.height()) / coverage.height());
        cpuGaussianPass(input, *into, repaint.isEmpty() || fresh ? reducedBounds : repaint, reducedBounds,
                        scaledSigma, kGaussianMaxReach, horizontal);
    };
    if (redoing) {
        // The vertical pass reads the horizontal one's rows the kernel reaches.
        const base::Rect rows = redo.adjusted(0, -kernelReach, 0, kernelReach).intersected(reducedBounds);
        kept->coverage = base::Rect();
        filter(*textures->source, textures->temp, true, rows);
        filter(*textures->temp, result, false, redo);
        kept->coverage = coverage;
    } else if (!opaque && !reused) {
        if (kept)
            kept->coverage = base::Rect();
        filter(*textures->source, textures->temp, true, {});
        filter(*textures->temp, result, false, {});
        if (kept) {
            kept->coverage = coverage;
            kept->reduced = reduced;
            kept->allocated = allocated;
            kept->sigma = sigma;
        }
    }
    if (kept)
        kept->changed = base::Rect();
    if (!result)
        return;
    result->label = "glass";

    // The draws over the pass: SourceOver, under the clips and the scissor.
    ScopedValue restoreClips(renderer.m_roundedClips);
    const std::vector<RoundedShape> clips = renderer.m_roundedClips;
    const float u = float(used.width());
    const float v = float(used.height());
    const auto sampleRect = [&](const base::RectF &rect, float *out) {
        out[0] = float((rect.x() - coverage.x()) / coverage.width() * u);
        out[1] = float((rect.y() - coverage.y()) / coverage.height() * v);
        out[2] = float(rect.width() / coverage.width() * u);
        out[3] = float(rect.height() / coverage.height() * v);
    };
    // Texel centres of the reduced part, as setGaussianClamp() keeps them.
    const float clampRect[4] = {0.5f / allocated.width(), 0.5f / allocated.height(),
                                (reduced.width() - 0.5f) / allocated.width(),
                                (reduced.height() - 0.5f) / allocated.height()};
    const auto rasterFor = [&](const base::Rect &limit, bool circular) {
        CpuRaster raster = renderer.raster();
        raster.bounds = raster.bounds.intersected(limit);
        if (circular && raster.clip.continuous) {
            raster.clip.continuous = false;
            raster.clip.prepare();
        }
        return raster;
    };
    const auto drawRect = [&](CpuRaster &raster, const base::RectF &rect, const auto &shade) {
        if (raster.bounds.isEmpty())
            return;
        const CpuQuad quad = renderer.deviceQuad({rect.topLeft(), rect.topRight(), rect.bottomLeft(), rect.bottomRight()});
        raster.draw(quad, CpuBlend::SourceOver, 0,
                    [&](int, int, int count, const QuadCoordinates &start, Rgba *out) {
                        float s = start.s;
                        float t = start.t;
                        for (int i = 0; i < count; ++i) {
                            out[i] = shade(s, t);
                            s += start.ds;
                            t += start.dt;
                        }
                    });
    };

    MaskShader plain;
    plain.texture = result.get();
    std::copy(clampRect, clampRect + 4, plain.clamp);
    plain.fillTint = {glass.fillTint[0], glass.fillTint[1], glass.fillTint[2], glass.fillTint[3]};
    plain.fillMode = float(glass.fillMode);
    std::copy(glass.fillColor, glass.fillColor + 4, plain.fillColor);
    GlassShader lensShader;
    lensShader.texture = result.get();
    lensShader.rounding.continuous = continuousCorners();
    if (glass.enabled)
        lensShader.setMaterial(glass, coverage.size(), reduced, scale);

    if (!items.empty()) {
        const float auraSpread = float(glass.auraSpread * scale);
        if (auraSpread > 0.0f && !opaque) {
            MaskShader aura;
            aura.texture = result.get();
            std::copy(clampRect, clampRect + 4, aura.clamp);
            for (const BackdropItem &item : items) {
                if (aura.auraCount >= 24)
                    break;
                const float opacity = std::clamp(item.opacity, 0.0f, 1.0f);
                if (opacity <= 0.001f || item.rect.isEmpty())
                    continue;
                const base::RectF visible = item.clip.isEmpty() ? item.rect : item.rect.intersected(item.clip);
                if (visible.isEmpty())
                    continue;
                const double itemRadius = std::clamp(item.radius, 0.0, std::min(visible.width(), visible.height()) * 0.5);
                float *rect = aura.auraRects + 4 * aura.auraCount;
                rect[0] = float(visible.x() - bounds.x());
                rect[1] = float(visible.y() - bounds.y());
                rect[2] = float(visible.width());
                rect[3] = float(visible.height());
                aura.auraParams[2 * aura.auraCount] = float(itemRadius);
                aura.auraParams[2 * aura.auraCount + 1] = opacity;
                ++aura.auraCount;
            }
            if (aura.auraCount > 0) {
                renderer.m_roundedClips = clips;
                sampleRect(base::RectF(bounds), aura.sampleRect);
                aura.size[0] = float(bounds.width());
                aura.size[1] = float(bounds.height());
                aura.radius = 0;
                aura.opacity = std::clamp(glass.opacity, 0.0f, 1.0f);
                const float ta = std::clamp(glass.auraTint[3], 0.0f, 1.0f);
                aura.fillTint = {glass.auraTint[0] * ta, glass.auraTint[1] * ta, glass.auraTint[2] * ta, ta};
                aura.auraSpread = auraSpread;
                CpuRaster raster = rasterFor(scissor, false);
                drawRect(raster, base::RectF(bounds), aura);
                // The GL renderer leaves the aura's fill on the program the
                // plain items draw with next.
                plain.fillTint = aura.fillTint;
                plain.fillMode = 0;
                std::fill(plain.fillColor, plain.fillColor + 4, 0.0f);
            }
        }
        for (const BackdropItem &item : items) {
            const float opacity = std::clamp(glass.opacity * item.opacity, 0.0f, 1.0f);
            if (opacity <= 0.001f || item.rect.isEmpty())
                continue;
            base::Rect itemScissor = scissor;
            if (!item.clip.isEmpty())
                itemScissor = itemScissor.intersected(
                        physicalRect(target, item.clip.toEnclosingRect().intersected(targetRect)));
            if (itemScissor.intersected(physicalRect(target, item.rect.toEnclosingRect())).isEmpty())
                continue;
            const double itemRadius = std::clamp(item.radius, 0.0, std::min(item.rect.width(), item.rect.height()) * 0.5);
            renderer.m_roundedClips = clips;
            if (glass.enabled)
                renderer.m_roundedClips.push_back({item.rect, itemRadius});
            CpuRaster raster = rasterFor(itemScissor, item.circular);
            if (glass.enabled) {
                GlassShader shader = lensShader;
                shader.rounding.continuous = raster.clip.continuous && continuousCorners();
                if (item.circular)
                    shader.rounding.continuous = false;
                sampleRect(item.rect, shader.sampleRect);
                shader.size[0] = float(item.rect.width());
                shader.size[1] = float(item.rect.height());
                shader.radius = float(itemRadius);
                shader.opacity = opacity;
                shader.lens[0] = 0;
                shader.lens[1] = 0;
                shader.lens[2] = float(item.rect.width());
                shader.lens[3] = float(item.rect.height());
                drawRect(raster, item.rect, shader);
            } else {
                MaskShader shader = plain;
                sampleRect(item.rect, shader.sampleRect);
                shader.size[0] = float(item.rect.width());
                shader.size[1] = float(item.rect.height());
                shader.radius = float(itemRadius);
                shader.opacity = opacity;
                drawRect(raster, item.rect, shader);
            }
        }
        return;
    }

    renderer.m_roundedClips = clips;
    if (glass.enabled && !shaped)
        renderer.m_roundedClips.push_back(
                {base::RectF(bounds), double(std::clamp(radius, 0, std::min(bounds.width(), bounds.height()) / 2))});
    CpuRaster raster = rasterFor(scissor, false);
    const float lensRadius = float(std::clamp(radius, 0, std::min(lens.width(), lens.height()) / 2));
    const float opacity = std::clamp(glass.opacity, 0.0f, 1.0f);
    const CpuTexture *shapeMask = nullptr;
    if (shaped) {
        const base::PointF origin = ui::toBase(shape.boundingRect()).topLeft();
        shapeMask = mask(renderer, user, shape.translated(-origin.x(), -origin.y()),
                         {scale, origin * scale - base::PointF(bounds.topLeft()), bounds.size()});
    }
    if (glass.enabled) {
        GlassShader shader = lensShader;
        sampleRect(base::RectF(bounds), shader.sampleRect);
        shader.size[0] = float(bounds.width());
        shader.size[1] = float(bounds.height());
        shader.radius = lensRadius;
        shader.opacity = opacity;
        shader.lens[0] = float(lens.x() - bounds.x());
        shader.lens[1] = float(lens.y() - bounds.y());
        shader.lens[2] = float(lens.width());
        shader.lens[3] = float(lens.height());
        shader.hasShape = shaped;
        shader.shape = shapeMask;
        drawRect(raster, base::RectF(bounds), shader);
    } else {
        MaskShader shader = plain;
        sampleRect(base::RectF(bounds), shader.sampleRect);
        shader.size[0] = float(bounds.width());
        shader.size[1] = float(bounds.height());
        shader.radius = lensRadius;
        shader.opacity = opacity;
        shader.hasShape = shaped;
        shader.shape = shapeMask;
        drawRect(raster, base::RectF(bounds), shader);
    }
}

} // namespace cutefish::render
