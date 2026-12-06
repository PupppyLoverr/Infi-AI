// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "render/cpu_renderer.h"
#include "render/damage.h"

namespace cutefish::render {

namespace {

// As DropShadow: twice Skia's kMaxLinearBlurSigma, past which a lobe is
// blurred on a halved copy.
constexpr float kMaxShadowSigma = 8;
// Past this reach a pass is three box blurs rather than a kernel of 2 * reach + 1 taps.
constexpr int kDirectReach = 10;
constexpr int kWeightBits = 16;

struct Kernel {
    // Taps each side of a direct kernel.
    int reach = 0;
    // Fixed point, 0..reach, summing to 1 << kWeightBits over -reach..reach.
    std::vector<uint32_t> weights;
    // The box blurs' radii, when it has them.
    bool boxed = false;
    int boxes[3] = {};

    // How far a texel reads each way.
    int extent() const { return boxed ? boxes[0] + boxes[1] + boxes[2] : reach; }
};

// Box widths whose three passes have the variance of `sigma`: odd, the narrower
// first.
void boxRadii(float sigma, int radii[3])
{
    const double variance = double(sigma) * sigma;
    const double ideal = std::sqrt(12.0 * variance / 3 + 1);
    int lower = int(std::floor(ideal));
    if (lower % 2 == 0)
        --lower;
    lower = std::max(lower, 1);
    const int upper = lower + 2;
    const double split = (12.0 * variance - 3.0 * lower * lower - 12.0 * lower - 9) / (-4.0 * lower - 4);
    const int narrow = int(std::lround(split));
    for (int i = 0; i < 3; ++i)
        radii[i] = ((i < narrow ? lower : upper) - 1) / 2;
}

// setGaussianKernel()'s weights, or the boxes standing in for them.
Kernel makeKernel(float sigma, int reach)
{
    Kernel kernel;
    reach = std::clamp(reach, 0, kGaussianMaxReach);
    if (sigma > 0)
        reach = std::min(reach, int(std::ceil(3.5f * sigma)));
    if (sigma > 0 && reach > kDirectReach) {
        // The boxes match the variance of the kernel GL actually samples,
        // which the reach cuts short once sigma nears it.
        double sum = 0, moment = 0;
        for (int i = -reach; i <= reach; ++i) {
            const double weight = std::exp(-double(i) * i / (2.0 * sigma * sigma));
            sum += weight;
            moment += weight * i * i;
        }
        // Kept within the reach, which is what a partial redo reads past what
        // it writes.
        float fitted = float(std::sqrt(moment / sum));
        for (;;) {
            boxRadii(fitted, kernel.boxes);
            if (kernel.boxes[0] + kernel.boxes[1] + kernel.boxes[2] <= reach || fitted < 1)
                break;
            fitted *= 0.97f;
        }
        kernel.boxed = true;
        kernel.reach = reach;
        return kernel;
    }
    std::vector<float> weights(size_t(reach) + 1);
    float total = 0;
    for (int i = 0; i <= reach; ++i) {
        weights[i] = sigma > 0 ? std::exp(-float(i * i) / (2 * sigma * sigma)) : (i == 0 ? 1.0f : 0.0f);
        total += weights[i] * (i == 0 ? 1 : 2);
    }
    kernel.reach = reach;
    kernel.weights.resize(weights.size());
    uint32_t sides = 0;
    for (int i = 1; i <= reach; ++i) {
        kernel.weights[i] = uint32_t(std::lround(weights[i] / total * float(1 << kWeightBits)));
        sides += 2 * kernel.weights[i];
    }
    // The centre takes the rounding, so a flat colour stays exactly as it is.
    kernel.weights[0] = (1u << kWeightBits) - std::min(sides, 1u << kWeightBits);
    return kernel;
}

// `count` texels from `x0` of a line whose reads clamp to [first, last].
class LineFilter
{
public:
    explicit LineFilter(const Kernel &kernel)
        : m_kernel(kernel)
    {
    }

    void run(const uint32_t *in, int first, int last, int x0, int count, uint32_t *out)
    {
        if (m_kernel.boxed)
            boxes(in, first, last, x0, count, out);
        else
            direct(in, first, last, x0, count, out);
    }

private:
    void direct(const uint32_t *in, int first, int last, int x0, int count, uint32_t *out)
    {
        const int reach = m_kernel.reach;
        m_line.resize(size_t(count) + 2 * size_t(reach));
        for (int j = 0; j < int(m_line.size()); ++j)
            m_line[j] = in[std::clamp(x0 - reach + j, first, last)];
        const uint32_t *weights = m_kernel.weights.data();
        constexpr uint32_t half = 1u << (kWeightBits - 1);
        for (int i = 0; i < count; ++i) {
            const uint32_t *centre = m_line.data() + i + reach;
            uint32_t a = 0, r = 0, g = 0, b = 0;
            const auto add = [&](uint32_t pixel, uint32_t weight) {
                a += weight * (pixel >> 24);
                r += weight * ((pixel >> 16) & 0xff);
                g += weight * ((pixel >> 8) & 0xff);
                b += weight * (pixel & 0xff);
            };
            add(centre[0], weights[0]);
            for (int k = 1; k <= reach; ++k) {
                add(centre[-k], weights[k]);
                add(centre[k], weights[k]);
            }
            out[i] = std::min((a + half) >> kWeightBits, 255u) << 24 | std::min((r + half) >> kWeightBits, 255u) << 16
                    | std::min((g + half) >> kWeightBits, 255u) << 8 | std::min((b + half) >> kWeightBits, 255u);
        }
    }

    // Channels carry eight fractional bits between the passes, so their
    // rounding does not add up.
    void boxes(const uint32_t *in, int first, int last, int x0, int count, uint32_t *out)
    {
        const int extent = m_kernel.extent();
        const int length = count + 2 * extent;
        m_a.resize(size_t(length) * 4);
        m_b.resize(size_t(length) * 4);
        for (int j = 0; j < length; ++j) {
            const uint32_t pixel = in[std::clamp(x0 - extent + j, first, last)];
            int32_t *channels = m_a.data() + size_t(j) * 4;
            channels[0] = int32_t(pixel >> 24) << 8;
            channels[1] = int32_t((pixel >> 16) & 0xff) << 8;
            channels[2] = int32_t((pixel >> 8) & 0xff) << 8;
            channels[3] = int32_t(pixel & 0xff) << 8;
        }
        int size = length;
        int32_t *from = m_a.data();
        int32_t *to = m_b.data();
        for (int pass = 0; pass < 3; ++pass) {
            const int radius = m_kernel.boxes[pass];
            const int width = 2 * radius + 1;
            const int produced = size - 2 * radius;
            int32_t sum[4] = {};
            for (int j = 0; j < width; ++j) {
                for (int c = 0; c < 4; ++c)
                    sum[c] += from[size_t(j) * 4 + c];
            }
            for (int i = 0; i < produced; ++i) {
                for (int c = 0; c < 4; ++c)
                    to[size_t(i) * 4 + c] = (sum[c] + width / 2) / width;
                if (i + 1 < produced) {
                    for (int c = 0; c < 4; ++c)
                        sum[c] += from[size_t(i + width) * 4 + c] - from[size_t(i) * 4 + c];
                }
            }
            size = produced;
            std::swap(from, to);
        }
        for (int i = 0; i < count; ++i) {
            const int32_t *channels = from + size_t(i) * 4;
            const auto byte = [](int32_t value) {
                return uint32_t(std::clamp((value + 128) >> 8, 0, 255));
            };
            out[i] = byte(channels[0]) << 24 | byte(channels[1]) << 16 | byte(channels[2]) << 8 | byte(channels[3]);
        }
    }

    const Kernel &m_kernel;
    std::vector<uint32_t> m_line;
    std::vector<int32_t> m_a;
    std::vector<int32_t> m_b;
};

// A copy half the size, each texel the average of the four it covers. Columns
// pair from the left and rows from the bottom, as a GL texture laid bottom-up
// halves; the odd one out at the edge is doubled, as edge clamping does.
std::unique_ptr<CpuTexture> halved(const CpuTexture &source)
{
    const base::Size size = source.size();
    const base::Size half((size.width() + 1) / 2, (size.height() + 1) / 2);
    auto result = std::make_unique<CpuTexture>(half);
    result->label = "shadow";
    for (int k = 0; k < half.height(); ++k) {
        const int lower = size.height() - 2 * (half.height() - 1 - k) - 1;
        const uint32_t *rows[2] = {source.row(std::max(lower - 1, 0)), source.row(lower)};
        uint32_t *out = result->row(k);
        for (int x = 0; x < half.width(); ++x) {
            const int left = 2 * x;
            const int right = std::min(left + 1, size.width() - 1);
            const uint32_t pixels[4] = {rows[0][left], rows[0][right], rows[1][left], rows[1][right]};
            uint32_t value = 0;
            for (int shift = 0; shift < 32; shift += 8) {
                uint32_t sum = 2;
                for (uint32_t pixel : pixels)
                    sum += (pixel >> shift) & 0xff;
                value |= (sum >> 2) << shift;
            }
            out[x] = value;
        }
    }
    return result;
}

Rgba sourceOver(const Rgba &source, const Rgba &target)
{
    const float keep = 1 - source.a;
    return {source.r + target.r * keep, source.g + target.g * keep, source.b + target.b * keep,
            source.a + target.a * keep};
}

} // namespace

void cpuGaussianPass(const CpuTexture &input, CpuTexture &output, const base::Rect &texels,
                     const base::Rect &clampTexels, float sigma, int reach, bool horizontal)
{
    const base::Rect written = texels.intersected(base::Rect(base::Point(), output.size()));
    const base::Rect limits = clampTexels.intersected(base::Rect(base::Point(), input.size()));
    if (written.isEmpty() || limits.isEmpty())
        return;
    const Kernel kernel = makeKernel(sigma, reach);
    LineFilter filter(kernel);
    if (horizontal) {
        for (int y = written.top(); y < written.bottom(); ++y) {
            const uint32_t *in = input.row(std::clamp(y, limits.top(), limits.bottom() - 1));
            filter.run(in, limits.left(), limits.right() - 1, written.left(), written.width(),
                       output.row(y) + written.left());
        }
        return;
    }
    // Columns are turned into lines, the rows a texel reads and no more.
    const int extent = kernel.extent();
    const int lowest = std::clamp(written.top() - extent, limits.top(), limits.bottom() - 1);
    const int highest = std::clamp(written.bottom() - 1 + extent, limits.top(), limits.bottom() - 1);
    const int length = highest - lowest + 1;
    std::vector<uint32_t> column(static_cast<size_t>(length));
    std::vector<uint32_t> filtered(static_cast<size_t>(written.height()));
    for (int x = written.left(); x < written.right(); ++x) {
        const int from = std::clamp(x, limits.left(), limits.right() - 1);
        for (int j = 0; j < length; ++j)
            column[j] = input.row(lowest + j)[from];
        filter.run(column.data(), 0, length - 1, written.top() - lowest, written.height(), filtered.data());
        for (int i = 0; i < written.height(); ++i)
            output.row(written.top() + i)[x] = filtered[i];
    }
}

std::unique_ptr<CpuTexture> cpuDropShadow(const CpuTexture &caster, const base::Size &size,
                                          const std::vector<ShadowLobe> &lobes)
{
    if (size.isEmpty() || caster.size().isEmpty())
        return nullptr;
    std::vector<std::unique_ptr<CpuTexture>> halves;
    const auto level = [&](size_t index) -> const CpuTexture & {
        return index == 0 ? caster : *halves[index - 1];
    };
    struct Blurred {
        std::unique_ptr<CpuTexture> texture;
        int factor = 1;
        base::Point offset;
        float opacity = 0;
    };
    std::vector<Blurred> blurred;
    for (const ShadowLobe &lobe : lobes) {
        if (lobe.opacity <= 0)
            continue;
        size_t index = 0;
        float sigma = std::max(lobe.sigma, 0.0f);
        while (sigma > kMaxShadowSigma) {
            sigma /= 2;
            ++index;
        }
        while (halves.size() < index)
            halves.push_back(halved(level(halves.size())));
        const CpuTexture &source = level(index);
        const base::Rect all(base::Point(), source.size());
        // Truncated at three sigma, which is what the caller's margins allow for.
        const int reach = int(std::ceil(3 * sigma));
        CpuTexture across(source.size());
        auto down = std::make_unique<CpuTexture>(source.size());
        cpuGaussianPass(source, across, all, all, sigma, reach, true);
        cpuGaussianPass(across, *down, all, all, sigma, reach, false);
        blurred.push_back({std::move(down), 1 << index, lobe.offset, lobe.opacity});
    }

    auto result = std::make_unique<CpuTexture>(size);
    result->label = "shadow";
    for (const Blurred &lobe : blurred) {
        const CpuTexture &texture = *lobe.texture;
        const base::Size covered(texture.size().width() * lobe.factor, texture.size().height() * lobe.factor);
        // Its bottom edge on the image's, moved by the offset, as GL lays the
        // halved rows from the bottom.
        const base::Rect quad(lobe.offset.x(), lobe.offset.y() + size.height() - covered.height(), covered.width(),
                              covered.height());
        const base::Rect drawn = quad.intersected(base::Rect(base::Point(), size));
        for (int y = drawn.top(); y < drawn.bottom(); ++y) {
            uint32_t *out = result->row(y);
            const float v = (float(y - quad.top()) + 0.5f) / float(covered.height());
            for (int x = drawn.left(); x < drawn.right(); ++x) {
                Rgba sample;
                if (lobe.factor == 1) {
                    sample = unpackPixel(texture.row(y - quad.top())[x - quad.left()]);
                } else {
                    const float u = (float(x - quad.left()) + 0.5f) / float(covered.width());
                    sample = sampleBilinear(texture.pixels(), texture.size(), texture.stride(), u, v);
                }
                // A fragment is clamped before it blends.
                Rgba fragment = sample * lobe.opacity;
                fragment = {std::min(fragment.r, 1.0f), std::min(fragment.g, 1.0f), std::min(fragment.b, 1.0f),
                            std::min(fragment.a, 1.0f)};
                out[x] = packPixel(sourceOver(fragment, unpackPixel(out[x])));
            }
        }
    }
    // The outer blur style: nothing of the shadow shows where the caster is.
    const bool sameSize = caster.size() == size;
    for (int y = 0; y < size.height(); ++y) {
        uint32_t *out = result->row(y);
        for (int x = 0; x < size.width(); ++x) {
            if (!out[x])
                continue;
            float alpha;
            if (sameSize) {
                alpha = float(caster.row(y)[x] >> 24) / 255.0f;
            } else {
                alpha = sampleBilinear(caster.pixels(), caster.size(), caster.stride(),
                                       (float(x) + 0.5f) / float(size.width()),
                                       (float(y) + 0.5f) / float(size.height()))
                                .a;
            }
            if (alpha > 0)
                out[x] = packPixel(unpackPixel(out[x]) * (1 - alpha));
        }
    }
    return result;
}

} // namespace cutefish::render
