// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "render/cpu_texture.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cutefish::render {

namespace {

// Made and destroyed on the thread that draws, as GL textures are.
CpuTexture *s_firstTexture = nullptr;

inline uint32_t swapRedBlue(uint32_t pixel)
{
    return (pixel & 0xff00ff00u) | ((pixel >> 16) & 0xffu) | ((pixel & 0xffu) << 16);
}

} // namespace

CpuTexture::CpuTexture(const base::Size &size, PixelFormat format)
    : m_size(size)
    , m_stride(size_t(std::max(0, size.width())))
    , m_format(format)
{
    m_owned.assign(m_stride * size_t(std::max(0, size.height())), 0);
    m_pixels = m_owned.data();
    m_next = s_firstTexture;
    if (s_firstTexture)
        s_firstTexture->m_previous = this;
    s_firstTexture = this;
}

CpuTexture::CpuTexture(uint32_t *pixels, const base::Size &size, size_t stride, bool opaque)
    : m_size(size)
    , m_stride(stride)
    , m_pixels(pixels)
    , m_format(opaque ? PixelFormat::Bgrx8888 : PixelFormat::Bgra8888)
{
}

CpuTexture::~CpuTexture()
{
    if (m_owned.empty() && !m_previous && !m_next && s_firstTexture != this)
        return;
    if (m_previous)
        m_previous->m_next = m_next;
    else if (s_firstTexture == this)
        s_firstTexture = m_next;
    if (m_next)
        m_next->m_previous = m_previous;
}

bool CpuTexture::upload(const uint8_t *source, int sourceStride, PixelFormat format,
                        const base::Rect &rect)
{
    if (!source || sourceStride < m_size.width() * 4)
        return false;
    const base::Rect area = rect.intersected(base::Rect(base::Point(), m_size));
    if (area.isEmpty())
        return true;
    const bool swap = !pixelFormatIsBgr(format);
    const bool opaque = !pixelFormatHasAlpha(format);
    for (int y = area.top(); y < area.bottom(); ++y) {
        const auto *in = reinterpret_cast<const uint32_t *>(source + size_t(y) * sourceStride) + area.left();
        uint32_t *out = row(y) + area.left();
        const int count = area.width();
        if (!swap && !opaque) {
            std::memcpy(out, in, size_t(count) * 4);
        } else if (!swap) {
            for (int x = 0; x < count; ++x)
                out[x] = in[x] | 0xff000000u;
        } else if (!opaque) {
            for (int x = 0; x < count; ++x)
                out[x] = swapRedBlue(in[x]);
        } else {
            for (int x = 0; x < count; ++x)
                out[x] = swapRedBlue(in[x]) | 0xff000000u;
        }
    }
    dropMipmaps();
    return true;
}

void CpuTexture::fill(uint32_t pixel)
{
    for (int y = 0; y < m_size.height(); ++y)
        std::fill_n(row(y), m_size.width(), pixel);
    dropMipmaps();
}

void CpuTexture::generateMipmaps()
{
    if (!m_levels.empty() || m_size.isEmpty())
        return;
    base::Size size = m_size;
    const uint32_t *source = m_pixels;
    size_t sourceStride = m_stride;
    while (size.width() > 1 || size.height() > 1) {
        const base::Size next(std::max(1, size.width() / 2), std::max(1, size.height() / 2));
        Level level {next, std::vector<uint32_t>(size_t(next.width()) * next.height())};
        // A box of the two by two texels each covers, as glGenerateMipmap does
        // for even sizes; an odd last row or column folds into its neighbour.
        for (int y = 0; y < next.height(); ++y) {
            const int y0 = std::min(2 * y, size.height() - 1);
            const int y1 = std::min(2 * y + 1, size.height() - 1);
            const uint32_t *row0 = source + size_t(y0) * sourceStride;
            const uint32_t *row1 = source + size_t(y1) * sourceStride;
            uint32_t *out = level.pixels.data() + size_t(y) * next.width();
            for (int x = 0; x < next.width(); ++x) {
                const int x0 = std::min(2 * x, size.width() - 1);
                const int x1 = std::min(2 * x + 1, size.width() - 1);
                uint32_t result = 0;
                for (int shift = 0; shift < 32; shift += 8) {
                    const uint32_t sum = ((row0[x0] >> shift) & 0xff) + ((row0[x1] >> shift) & 0xff)
                            + ((row1[x0] >> shift) & 0xff) + ((row1[x1] >> shift) & 0xff);
                    result |= ((sum + 2) / 4) << shift;
                }
                out[x] = result;
            }
        }
        m_levels.push_back(std::move(level));
        size = next;
        source = m_levels.back().pixels.data();
        sourceStride = size_t(next.width());
    }
}

void CpuTexture::dropMipmaps()
{
    m_levels.clear();
    m_levels.shrink_to_fit();
}

int CpuTexture::maxLevel() const
{
    const int last = int(m_levels.size());
    return m_maxLevel < 0 ? last : std::min(m_maxLevel, last);
}

const uint32_t *CpuTexture::levelPixels(int level) const
{
    return level <= 0 ? m_pixels : m_levels[size_t(level - 1)].pixels.data();
}

base::Size CpuTexture::levelSize(int level) const
{
    return level <= 0 ? m_size : m_levels[size_t(level - 1)].size;
}

size_t CpuTexture::levelStride(int level) const
{
    return level <= 0 ? m_stride : size_t(m_levels[size_t(level - 1)].size.width());
}

uint64_t CpuTexture::bytes() const
{
    uint64_t total = uint64_t(m_owned.size()) * 4;
    for (const Level &level : m_levels)
        total += uint64_t(level.pixels.size()) * 4;
    return total;
}

CpuTexture::Usage CpuTexture::usage()
{
    static constexpr uint64_t kClassLimits[] = {64 << 10, 256 << 10, 1 << 20, 4 << 20};
    Usage usage;
    for (const CpuTexture *texture = s_firstTexture; texture; texture = texture->m_next) {
        const uint64_t bytes = texture->bytes();
        ++usage.owned.textures;
        usage.owned.bytes += bytes;
        const size_t sizeClass = size_t(std::count_if(std::begin(kClassLimits), std::end(kClassLimits),
                                                      [&](uint64_t limit) { return bytes >= limit; }));
        ++usage.bySize[sizeClass].textures;
        usage.bySize[sizeClass].bytes += bytes;
        auto label = std::find_if(usage.byLabel.begin(), usage.byLabel.end(), [&](const auto &entry) {
            return entry.first == texture->label
                    || (entry.first && texture->label && !std::strcmp(entry.first, texture->label));
        });
        if (label == usage.byLabel.end())
            label = usage.byLabel.insert(usage.byLabel.end(), {texture->label, {}});
        ++label->second.textures;
        label->second.bytes += bytes;
        if (bytes >= kClassLimits[3])
            usage.large.push_back({texture->m_size, texture->mipmapped(), texture->label, bytes});
    }
    return usage;
}

Rgba sampleBilinear(const uint32_t *pixels, const base::Size &size, size_t stride, float u, float v)
{
    const int width = size.width();
    const int height = size.height();
    if (width <= 0 || height <= 0)
        return {};
    // Texel centres sit at half-texel coordinates.
    const float x = u * float(width) - 0.5f;
    const float y = v * float(height) - 0.5f;
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    const float wx = x - fx;
    const float wy = y - fy;
    const int x0 = std::clamp(int(fx), 0, width - 1);
    const int x1 = std::clamp(int(fx) + 1, 0, width - 1);
    const int y0 = std::clamp(int(fy), 0, height - 1);
    const int y1 = std::clamp(int(fy) + 1, 0, height - 1);
    const uint32_t *row0 = pixels + size_t(y0) * stride;
    const uint32_t *row1 = pixels + size_t(y1) * stride;
    const Rgba a = unpackPixel(row0[x0]);
    const Rgba b = unpackPixel(row0[x1]);
    const Rgba c = unpackPixel(row1[x0]);
    const Rgba d = unpackPixel(row1[x1]);
    const Rgba top = a * (1 - wx) + b * wx;
    const Rgba bottom = c * (1 - wx) + d * wx;
    return top * (1 - wy) + bottom * wy;
}

Rgba sampleTexture(const CpuTexture &texture, float u, float v, float lod)
{
    if (lod <= 0 || !texture.mipmapped())
        return sampleBilinear(texture.pixels(), texture.size(), texture.stride(), u, v);
    const int last = texture.maxLevel();
    const float clamped = std::min(lod, float(last));
    const int level = std::min(int(clamped), last);
    const float blend = clamped - float(level);
    const Rgba fine = sampleBilinear(texture.levelPixels(level), texture.levelSize(level),
                                     texture.levelStride(level), u, v);
    if (blend <= 0 || level >= last)
        return fine;
    const Rgba coarse = sampleBilinear(texture.levelPixels(level + 1), texture.levelSize(level + 1),
                                       texture.levelStride(level + 1), u, v);
    return fine * (1 - blend) + coarse * blend;
}

} // namespace cutefish::render
