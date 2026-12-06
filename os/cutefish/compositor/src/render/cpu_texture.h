// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "base/geometry.h"
#include "base/region.h"
#include "render/texture.h"

namespace cutefish::render {

// Pixels for the renderer that draws with the CPU: 32-bit words 0xAARRGGBB,
// premultiplied (B, G, R, A bytes in memory, as DRM's ARGB8888 and wl_shm's
// ARGB8888 lay them), rows top-down. Every texture keeps this one layout, so
// drawing never converts; uploads do.
class CpuTexture : public Texture
{
public:
    // Owned pixels, cleared to transparent. `format` is what it reports, as a
    // GL texture reports the format it was uploaded in; the pixels are always
    // laid out as above.
    explicit CpuTexture(const base::Size &size, PixelFormat format = PixelFormat::Rgba8888);
    // Pixels it does not own: an output's buffer, read as a backdrop. `opaque`
    // drops the alpha byte, as a display without alpha has none.
    CpuTexture(uint32_t *pixels, const base::Size &size, size_t stride, bool opaque);
    CpuTexture(const CpuTexture &) = delete;
    CpuTexture &operator=(const CpuTexture &) = delete;
    ~CpuTexture() override;

    base::Size size() const override { return m_size; }
    PixelFormat format() const override { return m_format; }
    // Drawn with alpha 1 whatever its alpha bytes hold, as the GL renderer
    // draws an alpha-less format or one whose filler marked it opaque.
    bool drawsOpaque() const { return !pixelFormatHasAlpha(m_format) || contentOpaque; }
    // As GlTexture::contentPixels: the part a render into it filled.
    base::RectF contentPixels;

    uint32_t *pixels() { return m_pixels; }
    const uint32_t *pixels() const { return m_pixels; }
    // In pixels.
    size_t stride() const { return m_stride; }
    uint32_t *row(int y) { return m_pixels + size_t(y) * m_stride; }
    const uint32_t *row(int y) const { return m_pixels + size_t(y) * m_stride; }
    bool ownsPixels() const { return !m_owned.empty() || m_size.isEmpty(); }

    // Copies `rect` of `source` in, converting its format; false when the
    // format or size do not fit.
    bool upload(const uint8_t *source, int sourceStride, PixelFormat format, const base::Rect &rect);
    void fill(uint32_t pixel);

    // Halved levels for minification, made from level 0 (GL's
    // glGenerateMipmap); a render into the texture drops them.
    void generateMipmaps();
    void dropMipmaps();
    bool mipmapped() const { return !m_levels.empty(); }
    // The finest level to the coarsest one used; a negative one lifts the limit.
    void setMaxLevel(int level) { m_maxLevel = level; }
    int levelCount() const { return 1 + int(m_levels.size()); }
    int maxLevel() const;
    // Level 0 is the texture itself.
    const uint32_t *levelPixels(int level) const;
    base::Size levelSize(int level) const;
    size_t levelStride(int level) const;

    uint64_t bytes() const;

    struct Usage {
        struct Count {
            size_t textures = 0;
            uint64_t bytes = 0;
        };
        Count owned;
        Count bySize[5];
        std::vector<std::pair<const char *, Count>> byLabel;
        struct Large {
            base::Size size;
            bool mipmapped = false;
            const char *label = nullptr;
            uint64_t bytes = 0;
        };
        std::vector<Large> large;
    };
    // Every owned texture alive, for the debug service's memory report.
    static Usage usage();

private:
    struct Level {
        base::Size size;
        std::vector<uint32_t> pixels;
    };
    base::Size m_size;
    size_t m_stride = 0;
    uint32_t *m_pixels = nullptr;
    std::vector<uint32_t> m_owned;
    std::vector<Level> m_levels;
    int m_maxLevel = -1;
    PixelFormat m_format = PixelFormat::Rgba8888;
    CpuTexture *m_previous = nullptr;
    CpuTexture *m_next = nullptr;
};

// One channel set, premultiplied, 0 to 1.
struct Rgba {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 0;
    Rgba operator+(const Rgba &o) const { return {r + o.r, g + o.g, b + o.b, a + o.a}; }
    Rgba operator*(float s) const { return {r * s, g * s, b * s, a * s}; }
    Rgba &operator+=(const Rgba &o)
    {
        r += o.r;
        g += o.g;
        b += o.b;
        a += o.a;
        return *this;
    }
};

inline Rgba unpackPixel(uint32_t pixel)
{
    constexpr float k = 1.0f / 255.0f;
    return {float((pixel >> 16) & 0xff) * k, float((pixel >> 8) & 0xff) * k, float(pixel & 0xff) * k,
            float(pixel >> 24) * k};
}

// Rounded to the nearest of 256 steps, as an 8-bit GL framebuffer stores it.
inline uint32_t packPixel(const Rgba &color)
{
    const auto channel = [](float value) {
        value = value < 0 ? 0 : value > 1 ? 1 : value;
        return uint32_t(value * 255.0f + 0.5f);
    };
    return channel(color.a) << 24 | channel(color.r) << 16 | channel(color.g) << 8 | channel(color.b);
}

// GL_LINEAR with GL_CLAMP_TO_EDGE at texture coordinate (u, v) of one level.
Rgba sampleBilinear(const uint32_t *pixels, const base::Size &size, size_t stride, float u, float v);
// GL_LINEAR_MIPMAP_LINEAR at a level of detail of `lod` (log2 of texels per
// pixel); GL_LINEAR on level 0 when it has no smaller levels or lod <= 0.
// Alpha is not forced here; drawsOpaque() is the caller's.
Rgba sampleTexture(const CpuTexture &texture, float u, float v, float lod = 0);

} // namespace cutefish::render
