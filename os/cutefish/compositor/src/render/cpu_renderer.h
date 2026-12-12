// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "render/cpu_raster.h"
#include "render/cpu_texture.h"
#include "render/damage.h"
#include "render/output_renderer.h"
#include "base/region.h"
#include "base/timer.h"
#include "base/transform.h"

namespace cutefish::render {

class CpuBackdropFilter;

// A swap chain of buffers the CPU writes and a display scans out: dumb buffers
// on a KMS device, plain memory in tests. Buffers are made as frames need
// them, up to a limit, and each stays alive until its last holder lets go.
class CpuRenderTarget : public RenderTarget
{
public:
    struct Buffer {
        uint32_t *pixels = nullptr;
        // In pixels.
        size_t stride = 0;
        // Whatever the allocator ties to the pixels: a DRM framebuffer and its
        // mapping, or the memory itself.
        std::shared_ptr<void> resource;
        // The frame it last finished, 0 when it holds none.
        uint64_t drawn = 0;
        // On screen, queued for it, or between endFrame() and its acquisition.
        bool held = false;
    };
    using Allocate = std::function<std::shared_ptr<Buffer>(const base::Size &)>;

    // `opaque` targets have no alpha channel, as XRGB scanout buffers do, so
    // what is read back from them is opaque.
    CpuRenderTarget(const base::Size &size, Allocate allocate, size_t maxBuffers = 3, bool opaque = true);
    ~CpuRenderTarget() override;

    // Allocates buffers of plain memory.
    static Allocate memoryBuffers();

    // The plain-memory buffers alive: render targets' shadows.
    struct MemoryUsage {
        size_t buffers = 0;
        uint64_t bytes = 0;
    };
    static MemoryUsage memoryUsage();

    // Buffers of plain memory.
    static std::unique_ptr<CpuRenderTarget> inMemory(const base::Size &size, size_t maxBuffers = 3,
                                                     bool opaque = true);

    base::Size size() const override { return m_size; }

    bool opaque() const { return m_opaque; }

    // Picks the buffer a frame draws into; false when every one is held and no
    // more can be made.
    bool beginFrame();

    Buffer *current() const { return m_current.get(); }

    // As EGL's buffer age: 1 when it holds the last frame, 0 when unknown.
    int age() const;

    bool damagePrepared() const { return m_damagePrepared; }

    // What the frame last swapped changed, in target pixels: the damage given
    // to prepareDamage(), or all of it when none was.
    base::Rect frameDamage() const
    {
        return m_damagePrepared ? m_frameDamage : base::Rect(base::Point(), m_size);
    }

    base::Rect prepareDamage(const base::Region &damage, const std::vector<base::Rect> &samples,
                             const OutputRenderContext &context);
    // The drawn buffer becomes the front, held until acquired and released.
    bool swap();
    // A frame left half drawn: the next one repaints everything.
    void invalidate();

    // The last swapped buffer, once; the caller holds it until the display
    // lets it go, then clears `held`.
    std::shared_ptr<Buffer> takeFront();

    // The last swapped buffer, still held or not.
    const Buffer *front() const { return m_front.get(); }

    size_t bufferCount() const { return m_buffers.size(); }

private:
    base::Size m_size;
    Allocate m_allocate;
    size_t m_maxBuffers;
    bool m_opaque;
    std::vector<std::shared_ptr<Buffer>> m_buffers;
    std::shared_ptr<Buffer> m_current;
    std::shared_ptr<Buffer> m_front;
    bool m_frontTaken = false;
    uint64_t m_frames = 0;
    base::Rect m_frameDamage;
    bool m_damagePrepared = false;
    BufferDamageHistory m_damageHistory;
    OutputRenderContext m_damageContext;
    bool m_damageValid = false;
};

// Draws every frame with the CPU, into buffers a display scans out directly:
// for machines without a GPU, where the GL renderer would run a software
// rasterizer that holds a compiler, shader variants and a context per output.
// It follows the GL renderer's passes, clips, blending and blurs, so the two
// produce the same pixels within rounding.
class CpuRenderer : public OutputRenderer
{
public:
    CpuRenderer();
    ~CpuRenderer() override;

    void releaseTarget(RenderTarget *target) override;
    void invalidateFrame() override;
    void tintFrame(const ColorTransform &transform) override;
    std::shared_ptr<Texture> importFrame(const DmaBufAttributes &attributes) override;

    void setOutputContext(OutputRenderContext context) override;
    bool beginFrame(RenderTarget *target) override;
    bool endFrame() override;
    void cancelFrame() override;
    void prepareDamage(const base::Region &damage, const std::vector<base::Rect> &samples) override;
    bool repaints(const base::Rect &logical) const override;

    void clear(const Color &color) override;
    void fillRect(const base::Rect &rect, const Color &color) override;
    void fillRectF(const base::RectF &rect, const Color &color) override;
    void drawRoundedOutline(const RoundedShape &shape, const Color &color, double widthPx) override;
    void drawTexture(Texture *texture, const base::Rect &target, float alpha) override;
    void drawTextureF(Texture *texture, const base::RectF &target, float alpha) override;
    void drawCrossFade(Texture *from, const base::RectF &fromTarget, Texture *to, const base::RectF &toTarget,
                       float blend, float alpha) override;
    void drawTextureTransformed(Texture *texture, const base::RectF &target, const base::AffineTransform &transform,
                                float alpha) override;
    void drawTextureMapped(Texture *texture, const base::Rect &target, float alpha,
                           const base::AffineTransform &mapping) override;
    void drawTextureMappedRects(Texture *texture, const std::vector<MappedRect> &rects, float alpha) override;

    bool keepsBackdrop(uint64_t scope, uint64_t owner) const override;
    std::optional<base::Rect> keptBackdropChange(uint64_t scope, uint64_t owner) const override;
    void beginBackdropPass(uint64_t scope, const std::vector<KeptBackdrop> &fresh) override;
    void drawBackgroundBlur(const base::Rect &bounds, int radius, const base::Rect &clip,
                            const GlassParams &glass = {}, const ui::Path &shape = {},
                            uint64_t owner = 0) override;
    void drawBackgroundBlurItems(const base::Rect &bounds, const std::vector<BackdropItem> &items,
                                 const base::Rect &clip, const GlassParams &glass = {},
                                 uint64_t owner = 0) override;

    std::unique_ptr<Texture> createTexture(const base::Size &size, const uint8_t *pixels, int stride,
                                           PixelFormat format) override;
    bool updateTexture(Texture *texture, const uint8_t *pixels, int stride, PixelFormat format) override;
    bool updateTexture(Texture *texture, const uint8_t *pixels, int stride, PixelFormat format,
                       const base::Region &damage) override;
    using Renderer::createTexture;

    bool renderToTexture(std::unique_ptr<Texture> &texture, const base::Rect &bounds,
                         const std::function<void()> &paint) override;
    bool renderToTexture(std::unique_ptr<Texture> &texture, const base::Rect &bounds, const base::Rect &repaint,
                         const std::function<void()> &paint) override;
    std::unique_ptr<Texture> renderShadow(const base::Size &size, const std::vector<ShadowLobe> &lobes,
                                          const std::function<void()> &paintCaster) override;
    void enableTrilinearFiltering(Texture *texture) override;
    void limitMipmapLevel(Texture *texture, int level) override;

    ui::Bitmap captureFrame(const std::function<void()> &paint) override;
    ui::Bitmap captureImage(const OutputRenderContext &context, const base::Size &size,
                            const std::function<void()> &paint) override;
    std::shared_ptr<PendingImage> captureFrameLater(const std::function<void()> &paint) override;
    std::shared_ptr<PendingImage> captureImageLater(const OutputRenderContext &context, const base::Size &size,
                                                    const std::function<void()> &paint) override;
    bool copyOutputFrame(const base::Size &size) override;
    ui::Bitmap renderToImage(const base::Size &size, const std::function<void()> &paint) override;

    base::Size viewportSize() const override { return m_pass.viewport.size(); }

    // A pass's pixels as a blur reads them, outermost first.
    struct Source {
        CpuTarget pixels;
        // Where the pass draws in `pixels`, rows top-down.
        base::Rect viewport;
        // Of the viewport's top left, in device pixels.
        base::PointF offset;
        // The output's, 0 for an offscreen pass.
        uint32_t transform = 0;
        // Read with alpha 1, as a framebuffer without alpha bits is.
        bool opaque = false;
        // Set for an offscreen pass: the texture it renders into.
        const CpuTexture *texture = nullptr;

        base::Size oriented() const
        {
            return transform % 2 ? viewport.size().transposed() : viewport.size();
        }
        // A point of the pass in device pixels, in `pixels`.
        base::PointF physical(const base::PointF &device) const;
    };

    // How long an unshown blur keeps its textures, for tests.
    void setBackdropReleaseDelay(std::chrono::milliseconds delay) { m_backdropReleaseDelay = delay; }

private:
    friend class CpuBackdropFilter;
    friend class CpuRendererTestAccess;

    static constexpr std::chrono::seconds kBackdropReleaseDelay {5};

    struct Pass {
        CpuTarget target;
        // Where draws land, rows top-down: glViewport.
        base::Rect viewport;
        // The logical point at the viewport's top left.
        base::PointF offset;
        // glScissor, in target pixels.
        std::optional<base::Rect> scissor;
        // Set for an offscreen pass.
        CpuTexture *texture = nullptr;
        // The target has no alpha channel.
        bool opaque = false;
    };

    // Saves what a nested pass changes and puts it back.
    class PassScope;

    // Device pixel of a logical point, as the GL renderer's quadFor() maps it.
    base::PointF devicePoint(const base::PointF &logical) const;
    CpuQuad deviceQuad(const std::array<base::PointF, 4> &logical) const;
    // The clip stack and outline, as applyRoundedClip() uploads them.
    void prepareClip(CpuRaster &raster) const;
    CpuRaster raster() const;
    // Draws are limited to the viewport and the scissor.
    base::Rect drawBounds() const;

    void fillColorRects(std::initializer_list<base::RectF> rects, const Color &color);
    void alignTextureDraw(const Texture *texture, const base::RectF &target, const base::AffineTransform &mapping,
                          base::RectF &aligned, base::AffineTransform &texelMapping) const;
    void drawTextureMappedF(Texture *texture, const base::RectF &target, float alpha,
                            const base::AffineTransform &mapping,
                            const base::AffineTransform &geometry = base::AffineTransform());
    // `uv` are the texture coordinates at the quad's first three corners.
    void drawTextureQuad(const CpuTexture &texture, const CpuQuad &quad, const base::PointF uv[3], float alpha);

    ui::Bitmap captureTexture(const OutputRenderContext &context, const base::Size &size,
                              const std::function<void()> &paint);
    std::vector<Source> backdropSources(double scale, uint32_t transform) const;
    Source sourceOf(const Pass &pass, uint32_t transform) const;
    void applyRepaint(const base::Rect &repaint);
    void scheduleBackdropRelease();
    void releaseUnshownBackdrops();

    Pass m_pass;
    // The passes a nested one interrupted, outermost first.
    std::vector<Source> m_sources;
    CpuRenderTarget *m_current = nullptr;
    // The scissor of a partial repaint, in target pixels.
    std::optional<base::Rect> m_repaint;
    RoundedShape m_outlineShape;
    double m_outlineWidth = 0;
    std::unique_ptr<CpuBackdropFilter> m_backdrop;
    std::unique_ptr<base::Timer> m_backdropRelease;
    std::chrono::milliseconds m_backdropReleaseDelay = kBackdropReleaseDelay;
    uint64_t m_framesEnded = 0;
    uint64_t m_framesAtRelease = 0;
};

// The CPU drop shadow of `caster`, the coverage `size` pixels big: each lobe a
// Gaussian of it on a copy halved until its sigma fits, then the caster's own
// pixels erased, as DropShadow draws it with GL.
std::unique_ptr<CpuTexture> cpuDropShadow(const CpuTexture &caster, const base::Size &size,
                                          const std::vector<ShadowLobe> &lobes);

// A Gaussian along one axis, written to `texels` of `output` from `input`:
// `sigma` and `reach` in texels, reads clamped to `clampTexels`, as
// blur_fragment_shader with uClamp samples. A wide one is three box blurs,
// which stay within a level or two of it at a cost that does not grow with
// sigma.
void cpuGaussianPass(const CpuTexture &input, CpuTexture &output, const base::Rect &texels,
                     const base::Rect &clampTexels, float sigma, int reach, bool horizontal);

} // namespace cutefish::render
