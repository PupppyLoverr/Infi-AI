// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "render/cpu_renderer.h"

#include <atomic>

#include <drm_fourcc.h>
#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>

#include "core/logging.h"
#include "render/cpu_backdrop.h"
#include "render/rounded_shape.h"
#include "render/scoped_value.h"

namespace cutefish::render {

namespace {

// As the color program writes uColor: premultiplied, rounded to 8 bits.
uint32_t premultiplied(const Color &color)
{
    return packPixel({color.r * color.a, color.g * color.a, color.b * color.a, color.a});
}

ui::Bitmap bitmapOf(const CpuTexture &texture)
{
    ui::Bitmap image(texture.size(), ui::Bitmap::Format::Argb32Premultiplied);
    if (image.isNull())
        return {};
    for (int y = 0; y < texture.size().height(); ++y)
        std::memcpy(image.scanLine(y), texture.row(y), size_t(texture.size().width()) * 4);
    return image;
}

class ReadyImage : public PendingImage
{
public:
    explicit ReadyImage(ui::Bitmap image)
        : m_image(std::move(image))
    {
    }

    ui::Bitmap take() override { return m_image; }

private:
    ui::Bitmap m_image;
};

inline bool nearInteger(double value, double tolerance = 1e-3)
{
    return std::abs(value - std::round(value)) < tolerance;
}

// The pixels of an axis-aligned quad whose centres it covers, left and bottom
// edges included as llvmpipe's fill rule has it; false for any other quad.
bool axisAlignedPixels(const CpuQuad &quad, base::Rect &pixels)
{
    const base::PointF &a = quad.corners[0];
    const base::PointF &b = quad.corners[1];
    const base::PointF &c = quad.corners[2];
    constexpr double kFlat = 1e-6;
    const bool upright = std::abs(b.y() - a.y()) < kFlat && std::abs(c.x() - a.x()) < kFlat;
    const bool turned = std::abs(b.x() - a.x()) < kFlat && std::abs(c.y() - a.y()) < kFlat;
    if (!upright && !turned)
        return false;
    // Snapped to 1/256 of a pixel like llvmpipe's vertices, so a tie that
    // float maths misses by a hair is still one.
    const auto snap = [](double v) {
        return std::round(v * 256) / 256;
    };
    const double left = snap(std::min({a.x(), b.x(), c.x()}));
    const double right = snap(std::max({a.x(), b.x(), c.x()}));
    const double top = snap(std::min({a.y(), b.y(), c.y()}));
    const double bottom = snap(std::max({a.y(), b.y(), c.y()}));
    const int x0 = int(std::ceil(left - 0.5));
    const int x1 = int(std::ceil(right - 0.5));
    const int y0 = int(std::floor(top + 0.5));
    const int y1 = int(std::floor(bottom + 0.5));
    pixels = base::Rect::fromEdges(x0, y0, std::max(x0, x1), std::max(y0, y1));
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// CpuRenderTarget

CpuRenderTarget::CpuRenderTarget(const base::Size &size, Allocate allocate, size_t maxBuffers, bool opaque)
    : m_size(size)
    , m_allocate(std::move(allocate))
    , m_maxBuffers(std::max<size_t>(1, maxBuffers))
    , m_opaque(opaque)
{
}

CpuRenderTarget::~CpuRenderTarget() = default;

namespace {

std::atomic<size_t> g_memoryBuffers {0};
std::atomic<uint64_t> g_memoryBytes {0};

// A buffer's pixels, counted while they live.
struct CountedPixels {
    explicit CountedPixels(size_t count)
        : pixels(count)
    {
        ++g_memoryBuffers;
        g_memoryBytes += count * sizeof(uint32_t);
    }

    ~CountedPixels()
    {
        --g_memoryBuffers;
        g_memoryBytes -= pixels.size() * sizeof(uint32_t);
    }

    std::vector<uint32_t> pixels;
};

} // namespace

CpuRenderTarget::MemoryUsage CpuRenderTarget::memoryUsage()
{
    return {g_memoryBuffers.load(), g_memoryBytes.load()};
}

CpuRenderTarget::Allocate CpuRenderTarget::memoryBuffers()
{
    return [](const base::Size &bufferSize) {
        auto memory = std::make_shared<CountedPixels>(size_t(std::max(0, bufferSize.width()))
                                                       * size_t(std::max(0, bufferSize.height())));
        auto buffer = std::make_shared<Buffer>();
        buffer->pixels = memory->pixels.data();
        buffer->stride = size_t(bufferSize.width());
        buffer->resource = memory;
        return buffer;
    };
}

std::unique_ptr<CpuRenderTarget> CpuRenderTarget::inMemory(const base::Size &size, size_t maxBuffers, bool opaque)
{
    return std::make_unique<CpuRenderTarget>(size, memoryBuffers(), maxBuffers, opaque);
}

bool CpuRenderTarget::beginFrame()
{
    m_damagePrepared = false;
    m_current.reset();
    // A frame that ended without anyone acquiring it would hold its buffer for good.
    if (m_front && !m_frontTaken)
        m_front->held = false;
    std::shared_ptr<Buffer> best;
    // The free buffer drawn most recently needs the least repainting.
    for (const auto &buffer : m_buffers) {
        if (!buffer->held && (!best || buffer->drawn > best->drawn))
            best = buffer;
    }
    if (!best && m_buffers.size() < m_maxBuffers && !m_size.isEmpty()) {
        best = m_allocate ? m_allocate(m_size) : nullptr;
        if (!best || !best->pixels || best->stride < size_t(m_size.width())) {
            CF_WARNING(cfRender) << "Cannot allocate a CPU render buffer of" << m_size;
            return false;
        }
        m_buffers.push_back(best);
    }
    if (!best)
        return false;
    m_current = std::move(best);
    return true;
}

int CpuRenderTarget::age() const
{
    if (!m_current || !m_current->drawn)
        return 0;
    return int(m_frames - m_current->drawn + 1);
}

base::Rect CpuRenderTarget::prepareDamage(const base::Region &damage, const std::vector<base::Rect> &samples,
                                          const OutputRenderContext &context)
{
    m_damagePrepared = true;
    const base::Rect full(base::Point(), size());
    const auto &old = m_damageContext;
    if (old.logicalViewport != context.logicalViewport || old.scale != context.scale
        || old.transform != context.transform || old.nativeContentRect != context.nativeContentRect) {
        m_damageValid = false;
        m_damageHistory.reset();
    }
    m_damageContext = context;
    int bufferAge = age();
    m_frameDamage = physicalDamage(damage, context, size());
    if (!m_damageValid) {
        bufferAge = 0;
        m_frameDamage = full;
    }
    // Repairing an old buffer must not turn unchanged content into future damage.
    return coverSamples(m_damageHistory.repair(m_frameDamage, bufferAge, full), samples, context, size());
}

bool CpuRenderTarget::swap()
{
    if (!m_current)
        return false;
    // A front nobody took would be held for good.
    if (m_front && !m_frontTaken)
        m_front->held = false;
    m_frontTaken = false;
    ++m_frames;
    m_current->drawn = m_frames;
    m_current->held = true;
    m_damageHistory.presented(m_damagePrepared ? m_frameDamage : base::Rect(base::Point(), size()));
    m_damageValid = true;
    m_front = std::move(m_current);
    return true;
}

void CpuRenderTarget::invalidate()
{
    m_damageHistory.reset();
    m_damageValid = false;
    // Whatever the buffer being drawn held is half overwritten now.
    if (m_current)
        m_current->drawn = 0;
}

std::shared_ptr<CpuRenderTarget::Buffer> CpuRenderTarget::takeFront()
{
    if (!m_front || m_frontTaken)
        return nullptr;
    m_frontTaken = true;
    return m_front;
}

// ---------------------------------------------------------------------------
// CpuRenderer

class CpuRenderer::PassScope
{
public:
    explicit PassScope(CpuRenderer &renderer)
        : m_renderer(renderer)
        , m_pass(renderer.m_pass)
        , m_sources(renderer.m_sources.size())
        , m_context(renderer.outputContext())
        , m_scale(renderer.rasterScale())
        , m_submission(renderer.presentationSubmission)
        , m_capturing(renderer.capturing)
        , m_backdropScope(std::exchange(renderer.backdropScope, 0))
        , m_paintClip(std::exchange(renderer.paintClip, std::nullopt))
    {
        renderer.presentationSubmission = nullptr;
    }

    ~PassScope()
    {
        m_renderer.m_pass = m_pass;
        m_renderer.m_sources.resize(m_sources);
        m_renderer.Renderer::setOutputContext(m_context);
        m_renderer.setRasterScale(m_scale);
        m_renderer.presentationSubmission = m_submission;
        m_renderer.capturing = m_capturing;
        m_renderer.backdropScope = m_backdropScope;
        m_renderer.paintClip = m_paintClip;
    }

    PassScope(const PassScope &) = delete;
    PassScope &operator=(const PassScope &) = delete;

private:
    CpuRenderer &m_renderer;
    Pass m_pass;
    size_t m_sources;
    OutputRenderContext m_context;
    double m_scale;
    PresentationSubmission *m_submission;
    bool m_capturing;
    uint64_t m_backdropScope;
    std::optional<base::Rect> m_paintClip;
};

CpuRenderer::CpuRenderer()
    : m_backdrop(std::make_unique<CpuBackdropFilter>())
{
}

CpuRenderer::~CpuRenderer()
{
    m_backdrop.reset();
    clearTextureCache();
}

void CpuRenderer::releaseTarget(RenderTarget *target)
{
    if (!target)
        return;
    if (target == m_current) {
        m_current = nullptr;
        m_pass = Pass();
        m_repaint.reset();
        paintClip.reset();
    }
    if (m_backdrop)
        m_backdrop->resetTextures();
    clearTextureCache();
}

void CpuRenderer::setOutputContext(OutputRenderContext context)
{
    Renderer::setOutputContext(std::move(context));
    if (m_current && m_current->current()) {
        // As the GL renderer restarts its frame: the viewport follows, the
        // repaint is dropped.
        const base::Rect content = outputContext().nativeContentRect.isEmpty()
                ? base::Rect(base::Point(), m_current->size())
                : outputContext().nativeContentRect;
        CpuRenderTarget::Buffer *buffer = m_current->current();
        m_pass = Pass();
        m_pass.target = {buffer->pixels, m_current->size(), buffer->stride};
        m_pass.viewport = content;
        m_pass.offset = outputContext().logicalViewport.topLeft();
        m_pass.opaque = m_current->opaque();
        m_repaint.reset();
        paintClip.reset();
    }
}

bool CpuRenderer::beginFrame(RenderTarget *target)
{
    auto *cpuTarget = static_cast<CpuRenderTarget *>(target);
    if (!cpuTarget || !cpuTarget->beginFrame())
        return false;
    m_current = cpuTarget;
    m_sources.clear();
    setOutputContext(outputContext());
    return true;
}

bool CpuRenderer::endFrame()
{
    if (!m_current)
        return false;
    const bool ok = m_current->swap();
    ++m_framesEnded;
    if (m_backdrop) {
        m_backdrop->frameEnded();
        if (m_backdrop->mayHoldUnshown())
            scheduleBackdropRelease();
    }
    m_repaint.reset();
    paintClip.reset();
    m_current = nullptr;
    m_pass = Pass();
    return ok;
}

void CpuRenderer::cancelFrame()
{
    m_repaint.reset();
    paintClip.reset();
    if (m_current)
        m_current->invalidate();
    m_current = nullptr;
    m_pass = Pass();
}

void CpuRenderer::invalidateFrame()
{
    if (m_current)
        m_current->invalidate();
}

void CpuRenderer::prepareDamage(const base::Region &damage, const std::vector<base::Rect> &samples)
{
    if (!m_current || capturing || m_current->damagePrepared())
        return;
    applyRepaint(m_current->prepareDamage(damage, samples, outputContext()));
}

bool CpuRenderer::repaints(const base::Rect &logical) const
{
    if (!m_current || capturing || !m_repaint)
        return true;
    return m_repaint->intersects(physicalDamage(logical, outputContext(), m_current->size()));
}

void CpuRenderer::applyRepaint(const base::Rect &repaint)
{
    m_repaint = repaint;
    paintClip = logicalRepaint(repaint, outputContext(), m_current->size());
    m_pass.scissor = repaint;
}

void CpuRenderer::scheduleBackdropRelease()
{
    if (!m_backdropRelease) {
        m_backdropRelease = std::make_unique<base::Timer>();
        m_backdropRelease->setSingleShot(true);
        m_backdropRelease->onTimeout = [this] {
            releaseUnshownBackdrops();
        };
    }
    if (m_backdropRelease->isActive())
        return;
    m_framesAtRelease = m_framesEnded;
    m_backdropRelease->start(m_backdropReleaseDelay);
}

void CpuRenderer::releaseUnshownBackdrops()
{
    if (!m_backdrop || !m_backdrop->mayHoldUnshown())
        return;
    // Frames drawn meanwhile restart the delay.
    if (m_current || m_framesEnded != m_framesAtRelease) {
        m_framesAtRelease = m_framesEnded;
        m_backdropRelease->start(m_backdropReleaseDelay);
        return;
    }
    m_backdrop->releaseUnshown();
}

void CpuRenderer::tintFrame(const ColorTransform &transform)
{
    if (!m_current || !m_current->current() || transform.isIdentity())
        return;
    // The whole target, as glViewport and no scissor give the GL renderer.
    const CpuTarget &target = m_pass.target;
    const float gains[3] = {transform.red, transform.green, transform.blue};
    uint8_t table[3][256];
    for (int channel = 0; channel < 3; ++channel) {
        for (int value = 0; value < 256; ++value)
            table[channel][value] = uint8_t(std::clamp(int(value * gains[channel] + 0.5f), 0, 255));
    }
    for (int y = 0; y < target.size.height(); ++y) {
        uint32_t *row = target.row(y);
        for (int x = 0; x < target.size.width(); ++x) {
            const uint32_t pixel = row[x];
            row[x] = (pixel & 0xff000000u) | uint32_t(table[0][(pixel >> 16) & 0xff]) << 16
                    | uint32_t(table[1][(pixel >> 8) & 0xff]) << 8 | table[2][pixel & 0xff];
        }
    }
}

std::shared_ptr<Texture> CpuRenderer::importFrame(const DmaBufAttributes &attributes)
{
    // Only one linear plane of 32-bit pixels can be read as it lies.
    if (attributes.planes.size() != 1 || attributes.size.isEmpty()
        || (attributes.modifier != DRM_FORMAT_MOD_LINEAR && attributes.modifier != DRM_FORMAT_MOD_INVALID)
        || (attributes.format != DRM_FORMAT_XRGB8888 && attributes.format != DRM_FORMAT_ARGB8888))
        return nullptr;
    const DmaBufPlane &plane = attributes.planes.front();
    const uint64_t stride = plane.stride;
    if (stride < uint64_t(attributes.size.width()) * 4)
        return nullptr;
    const size_t length = size_t(plane.offset + stride * uint64_t(attributes.size.height()));
    void *mapped = mmap(nullptr, length, PROT_READ, MAP_SHARED, plane.fd.get(), 0);
    if (mapped == MAP_FAILED) {
        CF_DEBUG(cfRender) << "Cannot map the frame left on the display:" << std::strerror(errno);
        return nullptr;
    }
    dma_buf_sync sync = {DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ};
    ioctl(plane.fd.get(), DMA_BUF_IOCTL_SYNC, &sync);
    const PixelFormat format =
            attributes.format == DRM_FORMAT_XRGB8888 ? PixelFormat::Bgrx8888 : PixelFormat::Bgra8888;
    auto texture = std::make_shared<CpuTexture>(attributes.size, format);
    const bool ok = texture->upload(static_cast<const uint8_t *>(mapped) + plane.offset, int(stride), format,
                                    base::Rect(base::Point(), attributes.size));
    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ;
    ioctl(plane.fd.get(), DMA_BUF_IOCTL_SYNC, &sync);
    munmap(mapped, length);
    if (!ok)
        return nullptr;
    texture->label = "carried frame";
    return texture;
}

base::PointF CpuRenderer::devicePoint(const base::PointF &logical) const
{
    const base::Rect &viewport = m_pass.viewport;
    const uint32_t transform = outputContext().transform;
    const bool quarterTurn = transform == 1 || transform == 3;
    const double width = (quarterTurn ? viewport.height() : viewport.width()) / rasterScale();
    const double height = (quarterTurn ? viewport.width() : viewport.height()) / rasterScale();
    if (width <= 0 || height <= 0)
        return {};
    const base::PointF point = logical - m_pass.offset;
    base::PointF normalized(point.x() / width, point.y() / height);
    switch (transform) {
    case 1:
        normalized = {normalized.y(), 1.0 - normalized.x()};
        break;
    case 2:
        normalized = {1.0 - normalized.x(), 1.0 - normalized.y()};
        break;
    case 3:
        normalized = {1.0 - normalized.y(), normalized.x()};
        break;
    default:
        break;
    }
    return {viewport.x() + normalized.x() * viewport.width(), viewport.y() + normalized.y() * viewport.height()};
}

CpuQuad CpuRenderer::deviceQuad(const std::array<base::PointF, 4> &logical) const
{
    CpuQuad quad;
    for (int i = 0; i < 4; ++i)
        quad.corners[i] = devicePoint(logical[i]);
    return quad;
}

base::Rect CpuRenderer::drawBounds() const
{
    base::Rect bounds = m_pass.viewport.intersected(base::Rect(base::Point(), m_pass.target.size));
    if (m_pass.scissor)
        bounds = bounds.intersected(*m_pass.scissor);
    return bounds;
}

void CpuRenderer::prepareClip(CpuRaster &raster) const
{
    CpuClip &clip = raster.clip;
    clip.clips.clear();
    const double scale = rasterScale();
    const auto device = [&](const RoundedShape &shape) {
        return base::RectF((shape.bounds.topLeft() - m_pass.offset) * scale, shape.bounds.size() * scale);
    };
    const size_t count = std::min(m_roundedClips.size(), size_t(16));
    for (size_t i = 0; i < count; ++i) {
        const RoundedShape &shape = m_roundedClips[i];
        const base::RectF rect = device(shape);
        if (shape.excluded && (rect.width() <= 0 || rect.height() <= 0))
            continue;
        CpuClip::Shape entry;
        entry.x = float(rect.x());
        entry.y = float(rect.y());
        entry.width = float(std::abs(rect.width()));
        entry.height = float(rect.height());
        entry.rx = float(shape.radius * shape.radiusScale.width() * scale);
        entry.ry = float(shape.radius * shape.radiusScale.height() * scale);
        entry.excluded = shape.excluded;
        clip.clips.push_back(entry);
    }
    clip.count = int(m_roundedClips.size() > 16 ? m_roundedClips.size() : clip.clips.size());
    clip.outline = m_outlineWidth > 0;
    if (clip.outline) {
        const base::RectF outline = device(m_outlineShape);
        clip.outlineShape = {};
        clip.outlineShape.x = float(outline.x());
        clip.outlineShape.y = float(outline.y());
        clip.outlineShape.width = float(outline.width());
        clip.outlineShape.height = float(outline.height());
        clip.outlineShape.rx = float(m_outlineShape.radius * m_outlineShape.radiusScale.width() * scale);
        clip.outlineShape.ry = float(m_outlineShape.radius * m_outlineShape.radiusScale.height() * scale);
        clip.outlineWidth = float(m_outlineWidth);
    }
    clip.viewport[0] = float(m_pass.viewport.x());
    clip.viewport[1] = float(m_pass.viewport.y());
    clip.viewport[2] = float(m_pass.viewport.width());
    clip.viewport[3] = float(m_pass.viewport.height());
    clip.transform = outputContext().transform;
    clip.continuous = continuousCorners();
    clip.prepare();
}

CpuRaster CpuRenderer::raster() const
{
    CpuRaster raster;
    raster.target = m_pass.target;
    raster.bounds = drawBounds();
    prepareClip(raster);
    return raster;
}

void CpuRenderer::clear(const Color &color)
{
    if (!m_pass.target.pixels)
        return;
    // glClear keeps to the scissor but not to the viewport, and takes the
    // colour as it is.
    base::Rect area(base::Point(), m_pass.target.size);
    if (m_pass.scissor)
        area = area.intersected(*m_pass.scissor);
    const uint32_t pixel = packPixel({color.r, color.g, color.b, color.a});
    for (int y = area.top(); y < area.bottom(); ++y)
        std::fill_n(m_pass.target.row(y) + area.left(), area.width(), pixel);
}

void CpuRenderer::fillRect(const base::Rect &rect, const Color &color)
{
    fillRectF(rect, color);
}

void CpuRenderer::fillRectF(const base::RectF &rect, const Color &color)
{
    fillColorRects({rect}, color);
}

void CpuRenderer::fillColorRects(std::initializer_list<base::RectF> rects, const Color &color)
{
    if (!m_current || !m_pass.target.pixels)
        return;
    const CpuBlend blend = color.a < 1.0f || !m_roundedClips.empty() || m_outlineWidth > 0 ? CpuBlend::SourceOver
                                                                                            : CpuBlend::Replace;
    const Rgba fill {color.r * color.a, color.g * color.a, color.b * color.a, color.a};
    const uint32_t pixel = premultiplied(color);
    CpuRaster target = raster();
    for (const base::RectF &rect : rects) {
        if (rect.isEmpty())
            continue;
        const CpuQuad quad = deviceQuad({rect.topLeft(), rect.topRight(), rect.bottomLeft(), rect.bottomRight()});
        base::Rect pixels;
        if (axisAlignedPixels(quad, pixels)) {
            target.fillRect(pixels, pixel, blend);
            continue;
        }
        target.draw(quad, blend, 1, [&](int, int, int count, const QuadCoordinates &, Rgba *out) {
            std::fill_n(out, count, fill);
        });
    }
}

void CpuRenderer::drawRoundedOutline(const RoundedShape &shape, const Color &color, double widthPx)
{
    if (widthPx <= 0)
        return;
    m_outlineShape = shape;
    m_outlineWidth = widthPx;
    const double fringe = 0.5 / rasterScale();
    const base::RectF bounds = shape.bounds.adjusted(-fringe, -fringe, fringe, fringe);
    const double bandX = std::min(bounds.width() / 2,
                                  std::max(shape.radius * shape.radiusScale.width(), widthPx / rasterScale())
                                          + 2 * fringe);
    const double bandY = std::min(bounds.height() / 2,
                                  std::max(shape.radius * shape.radiusScale.height(), widthPx / rasterScale())
                                          + 2 * fringe);
    // Strips only, so the window inside is not shaded.
    fillColorRects({{bounds.x(), bounds.y(), bounds.width(), bandY},
                    {bounds.x(), bounds.bottom() - bandY, bounds.width(), bandY},
                    {bounds.x(), bounds.y() + bandY, bandX, bounds.height() - 2 * bandY},
                    {bounds.right() - bandX, bounds.y() + bandY, bandX, bounds.height() - 2 * bandY}},
                   color);
    m_outlineWidth = 0;
}

void CpuRenderer::drawTexture(Texture *texture, const base::Rect &target, float alpha)
{
    drawTextureF(texture, target, alpha);
}

void CpuRenderer::drawTextureF(Texture *texture, const base::RectF &target, float alpha)
{
    drawTextureTransformed(texture, target, base::AffineTransform(), alpha);
}

void CpuRenderer::drawTextureTransformed(Texture *texture, const base::RectF &target,
                                         const base::AffineTransform &transform, float alpha)
{
    base::AffineTransform mapping;
    if (auto *cpu = dynamic_cast<CpuTexture *>(texture); cpu && !cpu->contentPixels.isEmpty()) {
        mapping.translate(cpu->contentPixels.x() / cpu->size().width(),
                          cpu->contentPixels.y() / cpu->size().height());
        mapping.scale(cpu->contentPixels.width() / cpu->size().width(),
                      cpu->contentPixels.height() / cpu->size().height());
    }
    drawTextureMappedF(texture, target, alpha, mapping, transform);
}

void CpuRenderer::drawTextureMapped(Texture *texture, const base::Rect &target, float alpha,
                                    const base::AffineTransform &mapping)
{
    base::RectF aligned;
    base::AffineTransform texelMapping;
    alignTextureDraw(texture, target, mapping, aligned, texelMapping);
    drawTextureMappedF(texture, aligned, alpha, texelMapping);
}

void CpuRenderer::drawTextureMappedRects(Texture *texture, const std::vector<MappedRect> &rects, float alpha)
{
    if (!m_current || !dynamic_cast<CpuTexture *>(texture))
        return;
    for (const MappedRect &rect : rects) {
        base::RectF aligned;
        base::AffineTransform texelMapping;
        alignTextureDraw(texture, rect.target, rect.mapping, aligned, texelMapping);
        if (!aligned.isEmpty())
            drawTextureMappedF(texture, aligned, alpha, texelMapping);
    }
}

void CpuRenderer::alignTextureDraw(const Texture *texture, const base::RectF &target,
                                   const base::AffineTransform &mapping, base::RectF &aligned,
                                   base::AffineTransform &texelMapping) const
{
    aligned = target;
    texelMapping = mapping;
    if (!texture || rasterScale() <= 0)
        return;
    const base::Size pixels = texture->size();
    const auto sourcePoint = [&](const base::PointF &point) {
        const base::PointF uv = mapping.map(point);
        return base::PointF(uv.x() * pixels.width(), uv.y() * pixels.height());
    };
    const base::PointF source = sourcePoint({0, 0});
    const base::PointF horizontal = sourcePoint({1, 0}) - source;
    const base::PointF vertical = sourcePoint({0, 1}) - source;
    const base::SizeF sourceSize(std::hypot(horizontal.x(), horizontal.y()), std::hypot(vertical.x(), vertical.y()));
    const base::Size deviceSize(base::roundToInt(target.width() * rasterScale()),
                                base::roundToInt(target.height() * rasterScale()));
    const auto equalPixel = [](double a, double b) {
        return std::abs(a - b) < 0.001;
    };
    // A device-pixel size need not be whole logical units, so the last row or
    // column is repeated or left out.
    const auto nearPixel = [&](double a, double b) {
        return equalPixel(a, std::round(a)) && std::abs(a - b) < 1.001;
    };
    if (nearPixel(sourceSize.width(), deviceSize.width()) && nearPixel(sourceSize.height(), deviceSize.height())
        && equalPixel(source.x(), std::round(source.x())) && equalPixel(source.y(), std::round(source.y()))) {
        if (!equalPixel(sourceSize.width(), deviceSize.width())
            || !equalPixel(sourceSize.height(), deviceSize.height()))
            texelMapping = base::AffineTransform::fromScale(deviceSize.width() / sourceSize.width(),
                                                            deviceSize.height() / sourceSize.height())
                    * mapping;
        // Keeps native-density texels on physical pixels.
        aligned = base::RectF(pixelAligned(target.topLeft()), base::SizeF(deviceSize) / rasterScale());
        return;
    }
    // Covers every physical pixel its edges touch, so adjacent surfaces leave
    // no partly covered row between them.
    if (mapping.m12() == 0 && mapping.m21() == 0 && target.width() > 0 && target.height() > 0) {
        const base::RectF outer = pixelsAround(target);
        const auto toTarget = base::AffineTransform(outer.width() / target.width(), 0, 0,
                                                    outer.height() / target.height(),
                                                    (outer.x() - target.x()) / target.width(),
                                                    (outer.y() - target.y()) / target.height());
        texelMapping = toTarget * mapping;
        aligned = outer;
    }
}

void CpuRenderer::drawTextureMappedF(Texture *texture, const base::RectF &target, float alpha,
                                     const base::AffineTransform &mapping, const base::AffineTransform &geometry)
{
    auto *cpu = dynamic_cast<CpuTexture *>(texture);
    if (!m_current || !cpu || target.isEmpty() || !m_pass.target.pixels)
        return;
    const CpuQuad quad = deviceQuad({geometry.map(target.topLeft()), geometry.map(target.topRight()),
                                     geometry.map(target.bottomLeft()), geometry.map(target.bottomRight())});
    // Matches the corner order; the image origin is top left.
    const base::PointF uv[3] = {mapping.map(base::PointF(0, 0)), mapping.map(base::PointF(1, 0)),
                                mapping.map(base::PointF(0, 1))};
    drawTextureQuad(*cpu, quad, uv, alpha);
}

void CpuRenderer::drawTextureQuad(const CpuTexture &texture, const CpuQuad &quad, const base::PointF uv[3],
                                  float alpha)
{
    const bool hasAlpha = !texture.drawsOpaque();
    // An opaque texture drawn whole replaces what is under it.
    const bool opaque = !hasAlpha && (alpha >= 1 || overwriteOpaque) && m_roundedClips.empty()
            && m_outlineWidth <= 0;
    // Scaled with alpha kept at 1: a blur reading alpha below 1 lets the sharp
    // backdrop through.
    const bool darkened = opaque && alpha < 1;
    const float shaderAlpha = darkened ? 1.0f : alpha;
    const CpuBlend blend = darkened ? CpuBlend::Scale : opaque ? CpuBlend::Replace : CpuBlend::SourceOver;
    CpuRaster target = raster();
    if (target.bounds.isEmpty())
        return;

    const base::Size size = texture.size();
    if (size.isEmpty())
        return;
    const base::PointF &c0 = quad.corners[0];
    const base::PointF e1 = quad.corners[1] - c0;
    const base::PointF e2 = quad.corners[2] - c0;
    // Texel for pixel: an upright quad on whole pixels whose pixel centres land
    // on texel centres samples each texel exactly once, with no filtering.
    constexpr double kFlat = 1e-6;
    if (std::abs(e1.y()) < kFlat && std::abs(e2.x()) < kFlat && e1.x() > 0.5 && e2.y() > 0.5
        && nearInteger(c0.x()) && nearInteger(c0.y()) && nearInteger(e1.x()) && nearInteger(e2.y())
        && std::abs(uv[1].y() - uv[0].y()) < 1e-7 && std::abs(uv[2].x() - uv[0].x()) < 1e-7) {
        const double texelsX = (uv[1].x() - uv[0].x()) * size.width() / e1.x();
        const double texelsY = (uv[2].y() - uv[0].y()) * size.height() / e2.y();
        const double originX = uv[0].x() * size.width();
        const double originY = uv[0].y() * size.height();
        if (std::abs(texelsX - 1) < 1e-4 && std::abs(texelsY - 1) < 1e-4 && nearInteger(originX)
            && nearInteger(originY)) {
            const base::Rect rect(int(std::round(c0.x())), int(std::round(c0.y())), int(std::round(e1.x())),
                                  int(std::round(e2.y())));
            const base::Point origin(int(std::round(originX)), int(std::round(originY)));
            if (darkened)
                target.blit(texture, rect, origin, alpha, true, CpuBlend::Scale);
            else
                target.blit(texture, rect, origin, shaderAlpha, !hasAlpha, blend);
            return;
        }
    }

    // Texture coordinates per unit of s and t across the quad.
    const base::PointF alongS = uv[1] - uv[0];
    const base::PointF alongT = uv[2] - uv[0];
    float lod = 0;
    if (texture.mipmapped()) {
        const double det = e1.x() * e2.y() - e1.y() * e2.x();
        if (std::abs(det) > 1e-12) {
            const double dsdx = e2.y() / det, dsdy = -e2.x() / det;
            const double dtdx = -e1.y() / det, dtdy = e1.x() / det;
            const double dudx = (dsdx * alongS.x() + dtdx * alongT.x()) * size.width();
            const double dvdx = (dsdx * alongS.y() + dtdx * alongT.y()) * size.height();
            const double dudy = (dsdy * alongS.x() + dtdy * alongT.x()) * size.width();
            const double dvdy = (dsdy * alongS.y() + dtdy * alongT.y()) * size.height();
            const double rho = std::max(std::hypot(dudx, dvdx), std::hypot(dudy, dvdy));
            lod = rho > 0 ? float(std::log2(rho)) : 0;
        }
    }
    const float u0 = float(uv[0].x()), v0 = float(uv[0].y());
    const float us = float(alongS.x()), vs = float(alongS.y());
    const float ut = float(alongT.x()), vt = float(alongT.y());
    const float scaleBy = darkened ? 1.0f : shaderAlpha;
    target.draw(quad, blend, alpha, [&](int, int, int count, const QuadCoordinates &at, Rgba *out) {
        float s = at.s, t = at.t;
        for (int i = 0; i < count; ++i, s += at.ds, t += at.dt) {
            Rgba texel = sampleTexture(texture, u0 + s * us + t * ut, v0 + s * vs + t * vt, lod);
            if (!hasAlpha)
                texel.a = 1;
            out[i] = texel * scaleBy;
        }
    });
}

void CpuRenderer::drawCrossFade(Texture *from, const base::RectF &fromTarget, Texture *to,
                                const base::RectF &toTarget, float blend, float alpha)
{
    auto *fromCpu = dynamic_cast<CpuTexture *>(from);
    auto *toCpu = dynamic_cast<CpuTexture *>(to);
    if (!m_current || !fromCpu || !toCpu || fromTarget.isEmpty() || toTarget.isEmpty()) {
        Renderer::drawCrossFade(from, fromTarget, to, toTarget, blend, alpha);
        return;
    }
    const base::RectF bounds = fromTarget.united(toTarget);
    if (bounds.isEmpty() || !m_pass.target.pixels)
        return;
    struct Layer {
        const CpuTexture *texture;
        float transform[4];
        float bounds[4];
        bool hasAlpha;
    };
    const auto layer = [&](const CpuTexture &texture, const base::RectF &target) {
        Layer result {&texture, {}, {}, !texture.drawsOpaque()};
        float cx = 0, cy = 0, cw = 1, ch = 1;
        if (!texture.contentPixels.isEmpty()) {
            cx = float(texture.contentPixels.x() / texture.size().width());
            cy = float(texture.contentPixels.y() / texture.size().height());
            cw = float(texture.contentPixels.width() / texture.size().width());
            ch = float(texture.contentPixels.height() / texture.size().height());
        }
        result.transform[0] = float(bounds.width() / target.width()) * cw;
        result.transform[1] = float(bounds.height() / target.height()) * ch;
        result.transform[2] = float((bounds.x() - target.x()) / target.width()) * cw + cx;
        result.transform[3] = float((bounds.y() - target.y()) / target.height()) * ch + cy;
        result.bounds[0] = cx;
        result.bounds[1] = cy;
        result.bounds[2] = cx + cw;
        result.bounds[3] = cy + ch;
        return result;
    };
    const Layer layers[2] = {layer(*fromCpu, fromTarget), layer(*toCpu, toTarget)};
    const float mix = std::clamp(blend, 0.0f, 1.0f);
    const auto sampleLayer = [](const Layer &layer, float s, float t) {
        const float u = s * layer.transform[0] + layer.transform[2];
        const float v = t * layer.transform[1] + layer.transform[3];
        // Ties on the bounds go the way llvmpipe's interpolation sends them:
        // out on the top and right edges, the ones its fill rule leaves out,
        // and in on the other two. Float maths misses a tie by a hair, so a
        // tie is anything within kTie.
        constexpr float kTie = 1e-5f;
        if (u < layer.bounds[0] - kTie || v < layer.bounds[1] + kTie || u > layer.bounds[2] - kTie
            || v > layer.bounds[3] + kTie)
            return Rgba();
        Rgba texel = sampleTexture(*layer.texture, u, v);
        if (!layer.hasAlpha)
            texel.a = 1;
        return texel;
    };
    CpuRaster target = raster();
    const CpuQuad quad =
            deviceQuad({bounds.topLeft(), bounds.topRight(), bounds.bottomLeft(), bounds.bottomRight()});
    target.draw(quad, CpuBlend::SourceOver, 1, [&](int, int, int count, const QuadCoordinates &at, Rgba *out) {
        float s = at.s, t = at.t;
        for (int i = 0; i < count; ++i, s += at.ds, t += at.dt) {
            const Rgba a = sampleLayer(layers[0], s, t);
            const Rgba b = sampleLayer(layers[1], s, t);
            out[i] = (a * (1 - mix) + b * mix) * alpha;
        }
    });
}

std::unique_ptr<Texture> CpuRenderer::createTexture(const base::Size &size, const uint8_t *pixels, int stride,
                                                    PixelFormat format)
{
    if (size.isEmpty())
        return nullptr;
    auto texture = std::make_unique<CpuTexture>(size, format);
    if (pixels && !texture->upload(pixels, stride, format, base::Rect(base::Point(), size)))
        return nullptr;
    return texture;
}

bool CpuRenderer::updateTexture(Texture *texture, const uint8_t *pixels, int stride, PixelFormat format)
{
    return updateTexture(texture, pixels, stride, format,
                         texture ? base::Rect(base::Point(), texture->size()) : base::Rect());
}

bool CpuRenderer::updateTexture(Texture *texture, const uint8_t *pixels, int stride, PixelFormat format,
                                const base::Region &damage)
{
    auto *cpu = dynamic_cast<CpuTexture *>(texture);
    if (!cpu || !pixels || !cpu->ownsPixels() || cpu->format() != format || stride < cpu->size().width() * 4)
        return false;
    const base::Region changed = damage.intersected(base::Rect(base::Point(), cpu->size()));
    for (const base::Rect &rect : changed) {
        if (!cpu->upload(pixels, stride, format, rect))
            return false;
    }
    return true;
}

bool CpuRenderer::renderToTexture(std::unique_ptr<Texture> &texture, const base::Rect &bounds,
                                  const std::function<void()> &paint)
{
    return renderToTexture(texture, bounds, base::Rect(), paint);
}

bool CpuRenderer::renderToTexture(std::unique_ptr<Texture> &texture, const base::Rect &bounds,
                                  const base::Rect &repaint, const std::function<void()> &paint)
{
    if (!m_current)
        return false;
    PassScope scope(*this);
    if (bounds.isEmpty())
        return false;
    const double scale = rasterScale();
    // Device pixels from the viewport's origin, which may fall inside a pixel
    // at a fractional scale.
    const base::PointF origin = outputContext().logicalViewport.topLeft();
    const base::RectF deviceBounds((base::PointF(bounds.topLeft()) - origin) * scale,
                                   base::SizeF(bounds.size()) * scale);
    const base::Rect coverage = deviceBounds.toEnclosingRect();
    // Sized for the largest rounding of a fractional origin, so a moving window
    // keeps its texture; the spare row and column stay clear.
    const bool fractional = scale != std::floor(scale);
    const base::Size allocation(int(std::ceil(bounds.width() * scale)) + fractional,
                                int(std::ceil(bounds.height() * scale)) + fractional);
    auto *target = dynamic_cast<CpuTexture *>(texture.get());
    // Only a texture of this size still holds what lies outside `repaint`.
    base::Rect scissor;
    if (!target || target->size() != allocation || !target->ownsPixels()) {
        texture = std::make_unique<CpuTexture>(allocation);
        target = static_cast<CpuTexture *>(texture.get());
    } else if (!repaint.isEmpty()) {
        scissor = base::RectF((base::PointF(repaint.topLeft()) - origin) * scale, base::SizeF(repaint.size()) * scale)
                          .toEnclosingRect()
                          .translated(-coverage.topLeft())
                          .intersected(base::Rect(base::Point(), allocation));
    }
    // The smaller levels would keep showing the previous contents.
    target->dropMipmaps();
    target->contentPixels = deviceBounds.translated(-base::PointF(coverage.topLeft()));
    m_sources.push_back(sourceOf(m_pass, outputContext().transform));
    auto context = outputContext();
    context.transform = 0;
    context.scale = scale;
    Renderer::setOutputContext(context);
    m_pass = Pass();
    m_pass.target = {target->pixels(), allocation, target->stride()};
    m_pass.viewport = base::Rect(base::Point(), allocation);
    m_pass.offset = origin + base::PointF(coverage.topLeft()) / scale;
    if (!scissor.isEmpty())
        m_pass.scissor = scissor;
    m_pass.texture = target;
    // The scissor rounds out at a fractional scale; a pixel more keeps what
    // reaches its edge.
    paintClip = scissor.isEmpty() ? bounds : bounds.intersected(repaint.adjusted(-1, -1, 1, 1));
    clear({0, 0, 0, 0});
    paint();
    return true;
}

std::unique_ptr<Texture> CpuRenderer::renderShadow(const base::Size &size, const std::vector<ShadowLobe> &lobes,
                                                   const std::function<void()> &paintCaster)
{
    if (!m_current || size.isEmpty())
        return nullptr;
    // A clip of the node being painted would cut into the caster.
    ScopedValue clips(m_roundedClips);
    m_roundedClips.clear();
    const double scale = rasterScale();
    setRasterScale(1);
    std::unique_ptr<Texture> caster;
    const bool painted = renderToTexture(caster, base::Rect(base::Point(), size), paintCaster);
    setRasterScale(scale);
    if (!painted || !caster)
        return nullptr;
    auto shadow = cpuDropShadow(*static_cast<CpuTexture *>(caster.get()), size, lobes);
    if (shadow)
        shadow->contentPixels = base::RectF(base::PointF(), base::SizeF(size));
    return shadow;
}

void CpuRenderer::enableTrilinearFiltering(Texture *texture)
{
    if (auto *cpu = dynamic_cast<CpuTexture *>(texture); m_current && cpu)
        cpu->generateMipmaps();
}

void CpuRenderer::limitMipmapLevel(Texture *texture, int level)
{
    if (auto *cpu = dynamic_cast<CpuTexture *>(texture); m_current && cpu && cpu->mipmapped())
        cpu->setMaxLevel(level < 0 ? -1 : level);
}

ui::Bitmap CpuRenderer::captureTexture(const OutputRenderContext &context, const base::Size &size,
                                       const std::function<void()> &paint)
{
    if (size.isEmpty())
        return {};
    PassScope scope(*this);
    CpuTexture texture(size);
    texture.label = "capture";
    Renderer::setOutputContext(context);
    // Letterboxed content keeps its place in the buffer, as on the display.
    const base::Rect content =
            context.nativeContentRect.isEmpty() ? base::Rect(base::Point(), size) : context.nativeContentRect;
    m_pass = Pass();
    m_pass.target = {texture.pixels(), size, texture.stride()};
    m_pass.viewport = content;
    m_pass.offset = context.logicalViewport.topLeft();
    capturing = true;
    clear({0, 0, 0, 0});
    paint();
    return bitmapOf(texture);
}

ui::Bitmap CpuRenderer::captureFrame(const std::function<void()> &paint)
{
    if (!m_current || m_pass.viewport.isEmpty())
        return {};
    return captureTexture(outputContext(), m_current->size(), paint);
}

ui::Bitmap CpuRenderer::captureImage(const OutputRenderContext &context, const base::Size &size,
                                     const std::function<void()> &paint)
{
    if (!m_current)
        return {};
    ScopedValue clips(m_roundedClips);
    m_roundedClips.clear();
    return captureTexture(context, size, paint);
}

std::shared_ptr<PendingImage> CpuRenderer::captureFrameLater(const std::function<void()> &paint)
{
    if (!m_current || m_pass.viewport.isEmpty())
        return nullptr;
    ui::Bitmap image = captureFrame(paint);
    return image.isNull() ? nullptr : std::make_shared<ReadyImage>(std::move(image));
}

std::shared_ptr<PendingImage> CpuRenderer::captureImageLater(const OutputRenderContext &context,
                                                             const base::Size &size,
                                                             const std::function<void()> &paint)
{
    if (!m_current)
        return nullptr;
    ui::Bitmap image = captureImage(context, size, paint);
    return image.isNull() ? nullptr : std::make_shared<ReadyImage>(std::move(image));
}

bool CpuRenderer::copyOutputFrame(const base::Size &size)
{
    if (!m_current || !capturing || size != m_current->size() || !m_current->current())
        return false;
    const CpuRenderTarget::Buffer *frame = m_current->current();
    if (m_pass.target.pixels == frame->pixels || m_pass.target.size != size)
        return false;
    // Rows land as a paint would have put them.
    for (int y = 0; y < size.height(); ++y)
        std::memcpy(m_pass.target.row(y), frame->pixels + size_t(y) * frame->stride, size_t(size.width()) * 4);
    return true;
}

ui::Bitmap CpuRenderer::renderToImage(const base::Size &size, const std::function<void()> &paint)
{
    if (!m_current)
        return {};
    ScopedValue clips(m_roundedClips);
    m_roundedClips.clear();
    PassScope scope(*this);
    if (size.isEmpty())
        return {};
    CpuTexture texture(size);
    texture.label = "image";
    m_sources.push_back(sourceOf(m_pass, outputContext().transform));
    auto context = outputContext();
    context.transform = 0;
    context.scale = 1;
    context.logicalViewport = base::Rect(base::Point(), size);
    context.nativeContentRect = base::Rect(base::Point(), size);
    Renderer::setOutputContext(context);
    m_pass = Pass();
    m_pass.target = {texture.pixels(), size, texture.stride()};
    m_pass.viewport = base::Rect(base::Point(), size);
    clear({0, 0, 0, 0});
    paint();
    return bitmapOf(texture);
}

base::PointF CpuRenderer::Source::physical(const base::PointF &device) const
{
    const base::PointF p = device - offset;
    const base::Size layout = oriented();
    base::PointF turned = p;
    switch (transform) {
    case 1:
        turned = {p.y(), layout.width() - p.x()};
        break;
    case 2:
        turned = {layout.width() - p.x(), layout.height() - p.y()};
        break;
    case 3:
        turned = {layout.height() - p.y(), p.x()};
        break;
    default:
        break;
    }
    return turned + base::PointF(viewport.topLeft());
}

CpuRenderer::Source CpuRenderer::sourceOf(const Pass &pass, uint32_t transform) const
{
    Source source;
    source.pixels = pass.target;
    source.viewport = pass.viewport;
    source.offset = pass.offset;
    source.transform = transform;
    source.opaque = pass.opaque;
    source.texture = pass.texture;
    return source;
}

std::vector<CpuRenderer::Source> CpuRenderer::backdropSources(double scale, uint32_t transform) const
{
    auto sources = m_sources;
    sources.push_back(sourceOf(m_pass, transform));
    for (auto &source : sources)
        source.offset = source.offset * scale;
    return sources;
}

bool CpuRenderer::keepsBackdrop(uint64_t scope, uint64_t owner) const
{
    return m_backdrop && m_backdrop->keeps(scope, owner);
}

std::optional<base::Rect> CpuRenderer::keptBackdropChange(uint64_t scope, uint64_t owner) const
{
    return m_backdrop ? m_backdrop->keptChange(scope, owner) : std::nullopt;
}

void CpuRenderer::beginBackdropPass(uint64_t scope, const std::vector<KeptBackdrop> &fresh)
{
    if (m_backdrop)
        m_backdrop->beginPass(scope, fresh);
}

void CpuRenderer::drawBackgroundBlur(const base::Rect &bounds, int radius, const base::Rect &clip,
                                     const GlassParams &glass, const ui::Path &shape, uint64_t owner)
{
    if (!m_current || !m_backdrop || !m_pass.target.pixels)
        return;
    const double scale = rasterScale();
    const auto coverage = [scale](const base::Rect &rect) {
        return base::RectF(base::PointF(rect.topLeft()) * scale, base::SizeF(rect.size()) * scale).toEnclosingRect();
    };
    ScopedValue clips(m_roundedClips);
    for (auto &rounded : m_roundedClips) {
        rounded.bounds = base::RectF(rounded.bounds.topLeft() * scale, rounded.bounds.size() * scale);
        rounded.radius *= scale;
    }
    const auto sources = backdropSources(scale, outputContext().transform);
    const base::PointF offset = m_pass.offset;
    // `clip` is the surface; its texture lands on physical pixels, so the body does too.
    const base::PointF snap = pixelAligned(clip.topLeft()) - base::PointF(clip.topLeft());
    struct Restore {
        CpuRenderer &renderer;
        base::PointF offset;
        double scale;
        ~Restore()
        {
            renderer.m_pass.offset = offset;
            renderer.setRasterScale(scale);
        }
    } restore {*this, offset, scale};
    m_pass.offset = offset * scale;
    setRasterScale(1);
    m_backdrop->draw(*this, base::RectF((bounds.topLeft() + snap) * scale, base::SizeF(bounds.size()) * scale),
                     base::roundToInt(radius * scale), coverage(clip), glass, scale,
                     shape.translated(snap.x(), snap.y()), sources, backdropScope, owner);
}

void CpuRenderer::drawBackgroundBlurItems(const base::Rect &bounds, const std::vector<BackdropItem> &items,
                                          const base::Rect &clip, const GlassParams &glass, uint64_t owner)
{
    if (!m_current || !m_backdrop || items.empty() || bounds.isEmpty() || !m_pass.target.pixels)
        return;
    const double scale = rasterScale();
    const auto coverage = [scale](const base::Rect &rect) {
        return base::RectF(base::PointF(rect.topLeft()) * scale, base::SizeF(rect.size()) * scale).toEnclosingRect();
    };
    ScopedValue clips(m_roundedClips);
    for (auto &rounded : m_roundedClips) {
        rounded.bounds = base::RectF(rounded.bounds.topLeft() * scale, rounded.bounds.size() * scale);
        rounded.radius *= scale;
    }
    const auto sources = backdropSources(scale, outputContext().transform);
    const base::PointF offset = m_pass.offset;
    const base::PointF snap = pixelAligned(clip.topLeft()) - base::PointF(clip.topLeft());
    std::vector<BackdropItem> deviceItems;
    deviceItems.reserve(items.size());
    for (const BackdropItem &item : items) {
        BackdropItem scaled;
        scaled.rect = base::RectF((item.rect.topLeft() + snap) * scale, item.rect.size() * scale);
        scaled.radius = item.radius * scale;
        scaled.opacity = item.opacity;
        scaled.circular = item.circular;
        if (!item.clip.isEmpty())
            scaled.clip = base::RectF((item.clip.topLeft() + snap) * scale, item.clip.size() * scale);
        deviceItems.push_back(scaled);
    }
    struct Restore {
        CpuRenderer &renderer;
        base::PointF offset;
        double scale;
        ~Restore()
        {
            renderer.m_pass.offset = offset;
            renderer.setRasterScale(scale);
        }
    } restore {*this, offset, scale};
    m_pass.offset = offset * scale;
    setRasterScale(1);
    m_backdrop->draw(*this, base::RectF((bounds.topLeft() + snap) * scale, base::SizeF(bounds.size()) * scale), 0,
                     coverage(clip), glass, scale, {}, sources, backdropScope, owner, deviceItems);
}

} // namespace cutefish::render
