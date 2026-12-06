// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "render/cpu_raster.h"

#include <algorithm>
#include <cmath>

namespace cutefish::render {

namespace {

// round(x / 255) for x in [0, 255 * 255].
inline uint32_t div255(uint32_t x)
{
    x += 128;
    return (x + (x >> 8)) >> 8;
}

inline uint32_t channel(uint32_t pixel, int shift)
{
    return (pixel >> shift) & 0xffu;
}

// GL_ONE, GL_ONE_MINUS_SRC_ALPHA on 8-bit channels, clamped as GL clamps.
inline uint32_t sourceOver(uint32_t source, uint32_t target)
{
    const uint32_t inverse = 255 - (source >> 24);
    if (inverse == 0)
        return source;
    if (inverse == 255)
        return target;
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const uint32_t value = channel(source, shift) + div255(channel(target, shift) * inverse);
        result |= std::min(value, 255u) << shift;
    }
    return result;
}

inline uint32_t scaled(uint32_t pixel, uint32_t factor)
{
    if (factor >= 255)
        return pixel;
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8)
        result |= div255(channel(pixel, shift) * factor) << shift;
    return result;
}

inline float clampUnit(float value)
{
    return value < 0 ? 0 : value > 1 ? 1 : value;
}

// The interval of x (pixel centre) where 0 <= f0 + k * x < 1.
inline bool unitInterval(double f0, double k, double &low, double &high)
{
    if (k == 0) {
        // Ties on the edge are left to the fill rule.
        if (f0 < -1e-9 || f0 > 1 + 1e-9)
            return false;
        low = -1e30;
        high = 1e30;
        return true;
    }
    const double a = -f0 / k;
    const double b = (1 - f0) / k;
    low = std::min(a, b);
    high = std::max(a, b);
    return true;
}

} // namespace

void CpuClip::cornerExtent(float rx, float ry, float hw, float hh, float &ex, float &ey) const
{
    const float factor = continuous ? 1.5f : 1.0f;
    ex = std::clamp(rx * factor, 0.0f, std::max(hw, 0.0f));
    ey = std::clamp(ry * factor, 0.0f, std::max(hh, 0.0f));
}

void CpuClip::prepare()
{
    const auto prepareShape = [this](Shape &shape) {
        const float hw = shape.width * 0.5f;
        const float hh = shape.height * 0.5f;
        float ex = 0, ey = 0;
        cornerExtent(shape.rx, shape.ry, hw, hh, ex, ey);
        // Inside both: the straight part of an edge at least a pixel and a bit
        // away, where roundedCoverage() is exactly 1.
        const float marginX = std::max(ex, 1.01f);
        const float marginY = std::max(ey, 1.01f);
        shape.innerLeft = shape.x + marginX;
        shape.innerRight = shape.x + shape.width - marginX;
        shape.innerTop = shape.y + marginY;
        shape.innerBottom = shape.y + shape.height - marginY;
        // Two pixels outside its bounds nothing is covered.
        shape.outerLeft = shape.x - 2;
        shape.outerRight = shape.x + shape.width + 2;
        shape.outerTop = shape.y - 2;
        shape.outerBottom = shape.y + shape.height + 2;
    };
    for (Shape &shape : clips)
        prepareShape(shape);
    prepareShape(outlineShape);
}

float CpuClip::roundedDistance(float px, float py, float x, float y, float w, float h, float rx,
                               float ry) const
{
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    float ex = 0, ey = 0;
    cornerExtent(rx, ry, hw, hh, ex, ey);
    const float edgeX = std::abs(px - x - hw) - hw;
    const float edgeY = std::abs(py - y - hh) - hh;
    const float dx = edgeX + ex;
    const float dy = edgeY + ey;
    if (std::min(ex, ey) <= 0 || std::min(dx, dy) <= 0)
        return std::max(edgeX, edgeY);
    const float qx = dx / ex;
    const float qy = dy / ey;
    if (!continuous) {
        const float l = std::sqrt(qx * qx + qy * qy);
        const float gx = qx / ex;
        const float gy = qy / ey;
        return (l - 1) * l / std::sqrt(gx * gx + gy * gy);
    }
    const float l = std::cbrt(qx * qx * qx + qy * qy * qy);
    const float gx = qx * qx / ex;
    const float gy = qy * qy / ey;
    return (l - 1) * l * l / std::sqrt(gx * gx + gy * gy);
}

float CpuClip::tangentCoverage(float px, float py, const Shape &shape, float inset, float pixelSize) const
{
    const float hw = shape.width * 0.5f;
    const float hh = shape.height * 0.5f;
    float ex = 0, ey = 0;
    cornerExtent(shape.rx, shape.ry, hw, hh, ex, ey);
    const float edgeX = std::abs(px - shape.x - hw) - hw;
    const float edgeY = std::abs(py - shape.y - hh) - hh;
    const float cornerX = edgeX + ex;
    const float cornerY = edgeY + ey;
    float nx = edgeX > edgeY ? 1.0f : 0.0f;
    float ny = edgeX > edgeY ? 0.0f : 1.0f;
    if (std::min(ex, ey) > 0 && std::min(cornerX, cornerY) > 0) {
        const float qx = cornerX / ex;
        const float qy = cornerY / ey;
        if (continuous) {
            nx = qx * qx / ex;
            ny = qy * qy / ey;
        } else {
            nx = qx / ex;
            ny = qy / ey;
        }
        const float length = std::sqrt(nx * nx + ny * ny);
        if (length > 0) {
            nx /= length;
            ny /= length;
        }
    }
    const float t = -roundedDistance(px, py, shape.x, shape.y, shape.width, shape.height, shape.rx, shape.ry) - inset;
    const float extentX = std::abs(nx) * (0.5f * pixelSize);
    const float extentY = std::abs(ny) * (0.5f * pixelSize);
    const float a = std::max(extentX, extentY);
    const float b = std::min(extentX, extentY);
    if (b < 0.001f)
        return clampUnit(0.5f + t / (2.0f * a));
    const float u = std::abs(t);
    if (u >= a + b)
        return t > 0 ? 1.0f : 0.0f;
    if (u <= a - b)
        return 0.5f + t / (2.0f * a);
    const float tail = (a + b - u) * (a + b - u) / (8.0f * a * b);
    return t > 0 ? 1.0f - tail : tail;
}

float CpuClip::roundedCoverage(float px, float py, const Shape &shape, float inset) const
{
    const float distance =
            roundedDistance(px, py, shape.x, shape.y, shape.width, shape.height, shape.rx, shape.ry) + inset;
    if (distance < -1.0f)
        return 1.0f;
    if (distance > 1.0f)
        return 0.0f;
    const float hw = shape.width * 0.5f;
    const float hh = shape.height * 0.5f;
    float ex = 0, ey = 0;
    cornerExtent(shape.rx, shape.ry, hw, hh, ex, ey);
    const float cornerX = std::abs(px - shape.x - hw) - hw + ex;
    const float cornerY = std::abs(py - shape.y - hh) - hh + ey;
    if (std::min(ex, ey) <= 0 || std::min(cornerX, cornerY) < -0.5f)
        return tangentCoverage(px, py, shape, inset, 1.0f);
    return 0.25f
            * (tangentCoverage(px - 0.25f, py - 0.25f, shape, inset, 0.5f)
               + tangentCoverage(px + 0.25f, py - 0.25f, shape, inset, 0.5f)
               + tangentCoverage(px - 0.25f, py + 0.25f, shape, inset, 0.5f)
               + tangentCoverage(px + 0.25f, py + 0.25f, shape, inset, 0.5f));
}

// The coverage of a shape with no inset, skipping the exact work where it is
// certainly 1 or 0.
float CpuClip::shapeCoverage(float px, float py, const Shape &shape, float inset) const
{
    if (inset == 0) {
        if (px <= shape.outerLeft || px >= shape.outerRight || py <= shape.outerTop || py >= shape.outerBottom)
            return 0.0f;
        const bool insideX = px >= shape.x + 1.01f && px <= shape.x + shape.width - 1.01f;
        const bool insideY = py >= shape.y + 1.01f && py <= shape.y + shape.height - 1.01f;
        if ((insideX && py >= shape.innerTop && py <= shape.innerBottom)
            || (insideY && px >= shape.innerLeft && px <= shape.innerRight))
            return 1.0f;
    }
    return roundedCoverage(px, py, shape, inset);
}

float CpuClip::coverage(int x, int y) const
{
    if (count <= 0 && !outline)
        return 1.0f;
    if (count > 16)
        return 0.0f;
    float px = float(x) + 0.5f - viewport[0];
    float py = float(y) + 0.5f - viewport[1];
    const float width = viewport[2];
    const float height = viewport[3];
    if (transform == 1) {
        const float nx = height - py;
        py = px;
        px = nx;
    } else if (transform == 2) {
        px = width - px;
        py = height - py;
    } else if (transform == 3) {
        const float nx = py;
        py = width - px;
        px = nx;
    }
    float result = 1.0f;
    for (const Shape &shape : clips) {
        const float c = shapeCoverage(px, py, shape, 0);
        result = std::min(result, shape.excluded ? 1.0f - c : c);
        if (result <= 0)
            return 0.0f;
    }
    if (outline) {
        const float outer = shapeCoverage(px, py, outlineShape, 0);
        const float inner = roundedCoverage(px, py, outlineShape, outlineWidth);
        result = std::min(result, outer - inner);
    }
    return result;
}

bool CpuClip::coverageSpan(int y, int x0, int count, float *out) const
{
    if (!active()) {
        return false;
    }
    for (int i = 0; i < count; ++i)
        out[i] = coverage(x0 + i, y);
    return true;
}

namespace {

// llvmpipe decides coverage on vertices snapped to 1/256 of a pixel, so a
// pixel centre on an edge that float maths puts a hair away still ties.
constexpr double kSubpixel = 256;

inline base::PointF snapped(const base::PointF &point)
{
    return {std::round(point.x() * kSubpixel) / kSubpixel, std::round(point.y() * kSubpixel) / kSubpixel};
}

// s and t of a parallelogram along row y, as a function of the pixel centre x.
struct RowParameters {
    double s0, ds, t0, dt;
    double gsx, gsy, gtx, gty; // gradients of s and t in device space
};

inline bool rowParameters(const base::PointF &origin, const base::PointF &one, const base::PointF &two, int y,
                          RowParameters &out)
{
    const double e1x = one.x() - origin.x();
    const double e1y = one.y() - origin.y();
    const double e2x = two.x() - origin.x();
    const double e2y = two.y() - origin.y();
    const double det = e1x * e2y - e1y * e2x;
    if (std::abs(det) < 1e-12)
        return false;
    const double cy = double(y) + 0.5 - origin.y();
    out.s0 = (-origin.x() * e2y - cy * e2x) / det;
    out.t0 = (e1x * cy + e1y * origin.x()) / det;
    out.ds = e2y / det;
    out.dt = -e1y / det;
    out.gsx = e2y / det;
    out.gsy = -e2x / det;
    out.gtx = -e1y / det;
    out.gty = e1x / det;
    return true;
}

} // namespace

bool CpuRaster::span(const CpuQuad &quad, int y, int left, int right, int &x0, int &x1, QuadCoordinates &at)
{
    RowParameters coverage, mapping;
    if (!rowParameters(snapped(quad.corners[0]), snapped(quad.corners[1]), snapped(quad.corners[2]), y, coverage)
        || !rowParameters(quad.corners[0], quad.corners[1], quad.corners[2], y, mapping))
        return false;
    double sLow, sHigh, tLow, tHigh;
    if (!unitInterval(coverage.s0, coverage.ds, sLow, sHigh) || !unitInterval(coverage.t0, coverage.dt, tLow, tHigh))
        return false;
    const double low = std::max(sLow, tLow);
    const double high = std::min(sHigh, tHigh);
    if (low > high)
        return false;
    // GL's fill rule, as llvmpipe applies it: a pixel centre exactly on an
    // edge belongs to the quad when the edge faces left, or faces straight
    // down; so the left and bottom edges of an upright rectangle are in and
    // the top and right ones out. Each edge is tested by its outward normal
    // in device space (y down): -grad(s) for s = 0, +grad(s) for s = 1.
    const auto owns = [](double nx, double ny) {
        constexpr double kFlat = 1e-12;
        return nx < -kFlat || (std::abs(nx) <= kFlat && ny > 0);
    };
    const bool sLowIn = owns(-coverage.gsx, -coverage.gsy), sHighIn = owns(coverage.gsx, coverage.gsy);
    const bool tLowIn = owns(-coverage.gtx, -coverage.gty), tHighIn = owns(coverage.gtx, coverage.gty);
    // Snapped corners make a tie exact up to rounding in the division.
    constexpr double kEdge = 1e-9;
    const auto within = [&](double v, bool lowIn, bool highIn) {
        const bool aboveLow = lowIn ? v >= -kEdge : v > kEdge;
        const bool belowHigh = highIn ? v <= 1 + kEdge : v < 1 - kEdge;
        return aboveLow && belowHigh;
    };
    const auto inside = [&](int x) {
        const double c = double(x) + 0.5;
        return within(coverage.s0 + coverage.ds * c, sLowIn, sHighIn)
                && within(coverage.t0 + coverage.dt * c, tLowIn, tHighIn);
    };
    int first = int(std::max(double(left), std::floor(low - 0.5) - 1));
    int last = int(std::min(double(right), std::ceil(high - 0.5) + 2));
    first = std::max(first, left);
    last = std::min(last, right);
    while (first < last && !inside(first))
        ++first;
    while (last > first && !inside(last - 1))
        --last;
    if (first >= last)
        return false;
    x0 = first;
    x1 = last;
    const double c = double(first) + 0.5;
    at.s = float(mapping.s0 + mapping.ds * c);
    at.t = float(mapping.t0 + mapping.dt * c);
    at.ds = float(mapping.ds);
    at.dt = float(mapping.dt);
    return true;
}

void CpuRaster::drawSpans(const CpuQuad &quad, CpuBlend blend, float constant, FragmentSpan shade, void *context)
{
    const base::Rect area = bounds.intersected(base::Rect(base::Point(), target.size));
    if (area.isEmpty() || !target.pixels)
        return;
    double top = quad.corners[0].y(), bottom = top;
    for (const base::PointF &corner : quad.corners) {
        top = std::min(top, corner.y());
        bottom = std::max(bottom, corner.y());
    }
    // The fourth corner of a parallelogram.
    const base::PointF fourth = quad.corners[1] + quad.corners[2] - quad.corners[0];
    top = std::min(top, fourth.y());
    bottom = std::max(bottom, fourth.y());
    const int y0 = std::max(area.top(), int(std::floor(top - 0.5)));
    const int y1 = std::min(area.bottom(), int(std::ceil(bottom + 0.5)));
    for (int y = y0; y < y1; ++y) {
        int x0 = 0, x1 = 0;
        QuadCoordinates at;
        if (!span(quad, y, area.left(), area.right(), x0, x1, at))
            continue;
        const int count = x1 - x0;
        if (int(m_colors.size()) < count) {
            m_colors.resize(size_t(count));
            m_coverage.resize(size_t(count));
        }
        shade(context, y, x0, count, at, m_colors.data());
        const bool covered = clip.coverageSpan(y, x0, count, m_coverage.data());
        blendSpan(target.row(y) + x0, count, m_colors.data(), covered ? m_coverage.data() : nullptr, blend,
                  constant);
    }
}

void CpuRaster::blendSpan(uint32_t *out, int count, const Rgba *in, const float *coverage, CpuBlend blend,
                          float constant)
{
    for (int i = 0; i < count; ++i) {
        Rgba c = in[i];
        if (coverage) {
            const float k = coverage[i];
            if (k <= 0) {
                if (blend == CpuBlend::Replace || blend == CpuBlend::Scale)
                    out[i] = 0;
                continue;
            }
            c = c * k;
        }
        switch (blend) {
        case CpuBlend::SourceOver: {
            if (c.a <= 0 && c.r <= 0 && c.g <= 0 && c.b <= 0)
                break;
            const Rgba d = unpackPixel(out[i]);
            const float inverse = 1 - clampUnit(c.a);
            out[i] = packPixel({c.r + d.r * inverse, c.g + d.g * inverse, c.b + d.b * inverse, c.a + d.a * inverse});
            break;
        }
        case CpuBlend::Replace:
            out[i] = packPixel(c);
            break;
        case CpuBlend::Scale:
            out[i] = packPixel({c.r * constant, c.g * constant, c.b * constant, c.a});
            break;
        case CpuBlend::MultiplyTarget: {
            const Rgba d = unpackPixel(out[i]);
            out[i] = packPixel({d.r * c.r, d.g * c.g, d.b * c.b, d.a});
            break;
        }
        case CpuBlend::EraseBySourceAlpha: {
            const Rgba d = unpackPixel(out[i]);
            out[i] = packPixel(d * (1 - clampUnit(c.a)));
            break;
        }
        }
    }
}

void CpuRaster::fillRect(const base::Rect &rect, uint32_t pixel, CpuBlend blend)
{
    const base::Rect area = rect.intersected(bounds).intersected(base::Rect(base::Point(), target.size));
    if (area.isEmpty() || !target.pixels)
        return;
    std::vector<float> coverage;
    if (clip.active())
        coverage.resize(size_t(area.width()));
    for (int y = area.top(); y < area.bottom(); ++y) {
        uint32_t *out = target.row(y) + area.left();
        if (clip.active()) {
            clip.coverageSpan(y, area.left(), area.width(), coverage.data());
            for (int i = 0; i < area.width(); ++i) {
                const float k = coverage[size_t(i)];
                if (k >= 1) {
                    out[i] = blend == CpuBlend::Replace ? pixel : sourceOver(pixel, out[i]);
                } else if (blend == CpuBlend::Replace) {
                    out[i] = scaled(pixel, uint32_t(k * 255.0f + 0.5f));
                } else if (k > 0) {
                    out[i] = sourceOver(packPixel(unpackPixel(pixel) * k), out[i]);
                }
            }
            continue;
        }
        if (blend == CpuBlend::Replace || (pixel >> 24) == 255) {
            std::fill_n(out, area.width(), pixel);
        } else {
            for (int i = 0; i < area.width(); ++i)
                out[i] = sourceOver(pixel, out[i]);
        }
    }
}

void CpuRaster::blit(const CpuTexture &texture, const base::Rect &rect, const base::Point &origin, float alpha,
                     bool opaque, CpuBlend blend)
{
    base::Rect area = rect.intersected(bounds).intersected(base::Rect(base::Point(), target.size));
    // Only texels that exist.
    area = area.intersected(base::Rect(rect.topLeft() - origin, texture.size()));
    if (area.isEmpty() || !target.pixels)
        return;
    const uint32_t factor = uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    const uint32_t opaqueBits = opaque ? 0xff000000u : 0;
    std::vector<float> coverage;
    if (clip.active())
        coverage.resize(size_t(area.width()));
    for (int y = area.top(); y < area.bottom(); ++y) {
        uint32_t *out = target.row(y) + area.left();
        const uint32_t *in = texture.row(y - rect.top() + origin.y()) + (area.left() - rect.left() + origin.x());
        const bool covered = clip.active() && clip.coverageSpan(y, area.left(), area.width(), coverage.data());
        for (int i = 0; i < area.width(); ++i) {
            uint32_t source = in[i] | opaqueBits;
            float k = covered ? coverage[size_t(i)] : 1.0f;
            if (k <= 0) {
                if (blend == CpuBlend::Replace)
                    out[i] = 0;
                continue;
            }
            if (k < 1 || (factor < 255 && blend != CpuBlend::Scale)) {
                // As the shader: the texel times alpha times coverage, rounded once.
                const Rgba c = unpackPixel(source) * ((blend == CpuBlend::Scale ? 1.0f : alpha) * k);
                if (blend == CpuBlend::Replace) {
                    out[i] = packPixel(c);
                } else if (blend == CpuBlend::Scale) {
                    out[i] = packPixel({c.r * alpha, c.g * alpha, c.b * alpha, c.a});
                } else {
                    const Rgba d = unpackPixel(out[i]);
                    const float inverse = 1 - clampUnit(c.a);
                    out[i] = packPixel(
                            {c.r + d.r * inverse, c.g + d.g * inverse, c.b + d.b * inverse, c.a + d.a * inverse});
                }
                continue;
            }
            switch (blend) {
            case CpuBlend::Replace:
                out[i] = source;
                break;
            case CpuBlend::Scale:
                out[i] = (scaled(source, factor) & 0x00ffffffu) | (source & 0xff000000u);
                break;
            default:
                out[i] = sourceOver(source, out[i]);
                break;
            }
        }
    }
}

} // namespace cutefish::render
