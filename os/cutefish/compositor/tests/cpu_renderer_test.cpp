// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// The CPU renderer draws what the GL one does: each scene is drawn by both and
// the pixels compared.

#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "egl_test_util.h"
#include "render/cpu_backdrop.h"
#include "render/cpu_renderer.h"
#include "render/rounded_shape.h"
#include "base/region.h"
#include "base/transform.h"
#include "ui/bitmap.h"
#include "ui/geometry_conversions.h"
#include "ui/path.h"

using namespace cutefish;
using namespace cutefish::render;

namespace cutefish::render {

class CpuRendererTestAccess
{
public:
    static CpuBackdropFilter::Holding holding(const CpuRenderer &renderer)
    {
        return renderer.m_backdrop ? renderer.m_backdrop->holding() : CpuBackdropFilter::Holding();
    }

    static bool releaseArmed(const CpuRenderer &renderer)
    {
        return renderer.m_backdropRelease && renderer.m_backdropRelease->isActive();
    }
};

} // namespace cutefish::render

namespace {

struct Difference {
    int largest = 0;
    // Pixels with a channel further off than the tolerance.
    int over = 0;
    int firstX = -1;
    int firstY = -1;
};

Difference compare(const ui::Bitmap &a, const ui::Bitmap &b, int tolerance)
{
    Difference difference;
    if (a.size() != b.size())
        return {255, a.width() * a.height(), 0, 0};
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const uint32_t p = a.pixel(x, y);
            const uint32_t q = b.pixel(x, y);
            int worst = 0;
            for (int shift = 0; shift < 32; shift += 8)
                worst = std::max(worst, std::abs(int((p >> shift) & 0xff) - int((q >> shift) & 0xff)));
            difference.largest = std::max(difference.largest, worst);
            if (worst > tolerance) {
                if (!difference.over) {
                    difference.firstX = x;
                    difference.firstY = y;
                }
                ++difference.over;
            }
        }
    }
    return difference;
}

std::string hex(uint32_t value)
{
    char text[16];
    std::snprintf(text, sizeof(text), "%08x", value);
    return text;
}

// One scene through both renderers, into captures of the output.
class Pair
{
public:
    Pair(const OutputRenderContext &context, const base::Size &physical)
        : m_context(context)
        , m_physical(physical)
    {
        gl = EglRendererTestAccess::create();
        if (!gl)
            return;
        const EGLint attributes[] = {EGL_WIDTH, physical.width(), EGL_HEIGHT, physical.height(), EGL_NONE};
        const auto surface = eglCreatePbufferSurface(gl->eglDisplay(), gl->eglConfig(), attributes);
        if (surface == EGL_NO_SURFACE)
            return;
        glTarget = std::make_unique<EglRenderTarget>(gl->eglDisplay(), surface, nullptr, physical);
        cpu = std::make_unique<CpuRenderer>();
        cpuTarget = CpuRenderTarget::inMemory(physical);
    }

    ~Pair()
    {
        if (gl && glTarget)
            gl->releaseTarget(glTarget.get());
        if (cpu && cpuTarget)
            cpu->releaseTarget(cpuTarget.get());
    }

    bool ready() const { return gl && glTarget && cpu && cpuTarget; }

    // Both frames, GL first.
    std::pair<ui::Bitmap, ui::Bitmap> capture(const std::function<void(Renderer &)> &paint)
    {
        std::pair<ui::Bitmap, ui::Bitmap> images;
        gl->setOutputContext(m_context);
        if (gl->beginFrame(glTarget.get())) {
            images.first = gl->captureFrame([&] {
                paint(*gl);
            });
            gl->endFrame();
        }
        cpu->setOutputContext(m_context);
        if (cpu->beginFrame(cpuTarget.get())) {
            images.second = cpu->captureFrame([&] {
                paint(*cpu);
            });
            cpu->endFrame();
            if (auto front = cpuTarget->takeFront())
                front->held = false;
        }
        return images;
    }

    std::unique_ptr<EglRenderer> gl;
    std::unique_ptr<EglRenderTarget> glTarget;
    std::unique_ptr<CpuRenderer> cpu;
    std::unique_ptr<CpuRenderTarget> cpuTarget;

private:
    OutputRenderContext m_context;
    base::Size m_physical;
};

void expectSame(const std::pair<ui::Bitmap, ui::Bitmap> &images, int tolerance, const char *name,
                int allowedOver = 0, int maxDifference = 255)
{
    ASSERT_FALSE(images.first.isNull()) << name;
    ASSERT_FALSE(images.second.isNull()) << name;
    const Difference difference = compare(images.first, images.second, tolerance);
    if (const char *directory = std::getenv("CUTEFISH_CPU_TEST_DIR")) {
        images.first.savePng(std::string(directory) + "/" + name + "-gl.png");
        images.second.savePng(std::string(directory) + "/" + name + "-cpu.png");
    }
    EXPECT_LE(difference.largest, maxDifference) << name;
    EXPECT_LE(difference.over, allowedOver)
            << name << ": largest difference " << difference.largest << ", first at " << difference.firstX << ","
            << difference.firstY << " gl " << hex(images.first.pixel(std::max(difference.firstX, 0), std::max(difference.firstY, 0)))
            << " cpu " << hex(images.second.pixel(std::max(difference.firstX, 0), std::max(difference.firstY, 0)));
    std::printf("%s: largest difference %d, %d pixels over %d\n", name, difference.largest, difference.over,
                tolerance);
}

void expectFiltered(const std::pair<ui::Bitmap, ui::Bitmap> &images, int tolerance, const char *name)
{
    // On arm64 llvmpipe, multistage filtering can round one 8-bit step
    // differently. Bound both the magnitude and the fraction of outliers.
    int allowedOver = 0;
#if defined(__aarch64__)
    allowedOver = (images.first.width() * images.first.height() + 999) / 1000;
#endif
    expectSame(images, tolerance, name, allowedOver, tolerance + 1);
}

// A pattern with every kind of edge: hard colour steps, a gradient, a
// translucent band.
std::vector<uint8_t> pattern(const base::Size &size, bool translucent)
{
    std::vector<uint8_t> pixels(size_t(size.width()) * size.height() * 4);
    for (int y = 0; y < size.height(); ++y) {
        for (int x = 0; x < size.width(); ++x) {
            uint8_t *p = &pixels[(size_t(y) * size.width() + x) * 4];
            const int a = translucent && y > size.height() / 2 ? 160 : 255;
            const int r = (x * 255) / std::max(1, size.width() - 1);
            const int g = ((x / 4 + y / 4) % 2) ? 220 : 30;
            const int b = (y * 255) / std::max(1, size.height() - 1);
            // Premultiplied, R, G, B, A in memory.
            p[0] = uint8_t(r * a / 255);
            p[1] = uint8_t(g * a / 255);
            p[2] = uint8_t(b * a / 255);
            p[3] = uint8_t(a);
        }
    }
    return pixels;
}

std::unique_ptr<Texture> patternTexture(Renderer &renderer, const base::Size &size, bool translucent,
                                        PixelFormat format = PixelFormat::Rgba8888)
{
    const auto pixels = pattern(size, translucent);
    return renderer.createTexture(size, pixels.data(), size.width() * 4, format);
}

void backdrop(Renderer &renderer, const base::Rect &area)
{
    renderer.clear({0.1f, 0.12f, 0.18f, 1});
    for (int i = 0; i < 6; ++i) {
        const int x = area.x() + i * area.width() / 6;
        renderer.fillRect({x, area.y(), area.width() / 12, area.height()},
                          {i % 2 ? 0.95f : 0.2f, i % 3 ? 0.4f : 0.9f, i % 2 ? 0.1f : 0.8f, 1});
    }
    renderer.fillRect({area.x(), area.y() + area.height() / 3, area.width(), area.height() / 6}, {1, 1, 1, 1});
}

} // namespace

class CpuRendererPixels : public testing::Test
{
protected:
    void SetUp() override { setContinuousCorners(false); }
    void TearDown() override { setContinuousCorners(false); }
};

TEST_F(CpuRendererPixels, FillsAndClips)
{
    const base::Size size(160, 120);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    for (const bool continuous : {false, true}) {
        setContinuousCorners(continuous);
        const auto images = pair.capture([](Renderer &renderer) {
            renderer.clear({0.2f, 0.3f, 0.4f, 1});
            renderer.fillRect({10, 10, 50, 30}, {1, 0, 0, 1});
            renderer.fillRect({30, 20, 50, 30}, {0, 1, 0, 0.5f});
            renderer.fillRectF({90.3, 10.6, 40.5, 20.25}, {1, 1, 0, 0.8f});
            renderer.pushRoundedClip({base::RectF(20, 60, 80, 50), 14});
            renderer.fillRect({0, 50, 160, 70}, {0.9f, 0.5f, 0.1f, 1});
            renderer.pushExcludedRoundedClip({base::RectF(40, 70, 30, 25), 8});
            renderer.fillRect({0, 50, 160, 70}, {0.1f, 0.2f, 0.9f, 0.7f});
            renderer.popRoundedClip();
            renderer.popRoundedClip();
            renderer.pushRoundedClip({base::RectF(110.5, 55.25, 40, 40), 20});
            renderer.fillRect({100, 50, 60, 60}, {1, 1, 1, 0.9f});
            renderer.popRoundedClip();
            renderer.drawRoundedOutline({base::RectF(8, 8, 60, 40), 10}, {1, 1, 1, 0.8f}, 1.5);
        });
        expectSame(images, 2, continuous ? "fills-continuous" : "fills");
    }
}

TEST_F(CpuRendererPixels, Textures)
{
    const base::Size size(200, 150);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    const auto images = pair.capture([](Renderer &renderer) {
        renderer.clear({0, 0, 0, 1});
        auto opaque = patternTexture(renderer, {37, 23}, false);
        auto translucent = patternTexture(renderer, {37, 23}, true);
        auto rgbx = patternTexture(renderer, {16, 16}, true, PixelFormat::Rgbx8888);
        renderer.drawTexture(opaque.get(), {5, 5, 37, 23}, 1);
        renderer.drawTexture(translucent.get(), {50, 5, 37, 23}, 0.6f);
        renderer.drawTexture(rgbx.get(), {95, 5, 16, 16}, 1);
        // Scaled and placed between pixels: filtered.
        renderer.drawTextureF(opaque.get(), {5.5, 40.25, 74, 46}, 1);
        renderer.drawTextureF(translucent.get(), {90.75, 40.5, 55.5, 34.5}, 0.8f);
        base::AffineTransform turn;
        turn.translate(160, 110);
        turn.rotate(25);
        turn.translate(-160, -110);
        renderer.drawTextureTransformed(translucent.get(), {130, 95, 60, 30}, turn, 0.9f);
        renderer.pushRoundedClip({base::RectF(10, 95, 100, 50), 12});
        renderer.drawTextureF(opaque.get(), {0, 90, 120, 60}, 1);
        renderer.popRoundedClip();
    });
    expectSame(images, 2, "textures");
}

TEST_F(CpuRendererPixels, MipmappedMinification)
{
    const base::Size size(96, 64);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    const auto images = pair.capture([](Renderer &renderer) {
        renderer.clear({0.5f, 0.5f, 0.5f, 1});
        auto texture = patternTexture(renderer, {128, 96}, false);
        renderer.enableTrilinearFiltering(texture.get());
        renderer.drawTextureF(texture.get(), {4, 4, 40, 30}, 1);
        renderer.drawTextureF(texture.get(), {50.5, 10.25, 21.5, 16}, 1);
    });
    expectSame(images, 3, "mipmaps");
}

TEST_F(CpuRendererPixels, CrossFade)
{
    const base::Size size(160, 120);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    for (const float blend : {0.0f, 0.35f, 1.0f}) {
        const auto images = pair.capture([&](Renderer &renderer) {
            renderer.clear({1, 1, 1, 1});
            auto from = patternTexture(renderer, {40, 30}, true);
            auto to = patternTexture(renderer, {64, 48}, false);
            renderer.pushRoundedClip({base::RectF(20, 15, 120, 90), 16});
            renderer.drawCrossFade(from.get(), {20, 15, 120, 90}, to.get(), {30.5, 20.5, 100, 75}, blend, 0.9f);
            renderer.popRoundedClip();
        });
        expectSame(images, 2, ("crossfade-" + std::to_string(int(blend * 100))).c_str());
    }
}

TEST_F(CpuRendererPixels, OutputTransformsAndFractionalScale)
{
    for (uint32_t transform = 0; transform < 4; ++transform) {
        const base::Rect logical(0, 0, 128, 80);
        const double scale = 1.5;
        const base::Size upright(192, 120);
        const base::Size physical = transform % 2 ? upright.transposed() : upright;
        Pair pair({"test", logical, physical, scale, transform, 1}, physical);
        ASSERT_TRUE(pair.ready());
        const auto images = pair.capture([](Renderer &renderer) {
            renderer.clear({0.1f, 0.1f, 0.1f, 1});
            renderer.fillRect({0, 0, 40, 20}, {1, 0, 0, 1});
            auto texture = patternTexture(renderer, {32, 24}, true);
            renderer.drawTexture(texture.get(), {50, 10, 32, 24}, 1);
            renderer.pushRoundedClip({base::RectF(10, 40, 60, 30), 9});
            renderer.fillRect({0, 30, 128, 50}, {0.2f, 0.6f, 1, 0.8f});
            renderer.popRoundedClip();
            renderer.drawTextureF(texture.get(), {80.5, 40.25, 40, 30}, 0.7f);
        });
        expectSame(images, 2, ("transform-" + std::to_string(transform)).c_str());
    }
}

TEST_F(CpuRendererPixels, NestedPasses)
{
    const base::Size size(150, 100);
    const base::Rect logical(0, 0, 120, 80);
    Pair pair({"test", logical, size, 1.25, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    const auto images = pair.capture([&](Renderer &renderer) {
        renderer.clear({0.3f, 0.3f, 0.3f, 1});
        std::unique_ptr<Texture> layer;
        ASSERT_TRUE(renderer.renderToTexture(layer, {10, 10, 70, 50}, [&] {
            renderer.fillRect({10, 10, 70, 50}, {0, 0.5f, 1, 1});
            renderer.pushRoundedClip({base::RectF(20, 20, 40, 30), 10});
            renderer.fillRect({10, 10, 70, 50}, {1, 1, 0, 0.75f});
            renderer.popRoundedClip();
        }));
        renderer.drawTextureF(layer.get(), {10, 10, 70, 50}, 0.85f);
        // A partial redo keeps the rest of the layer.
        ASSERT_TRUE(renderer.renderToTexture(layer, {10, 10, 70, 50}, {30, 30, 10, 10}, [&] {
            renderer.fillRect({10, 10, 70, 50}, {1, 0, 0, 1});
        }));
        renderer.drawTextureF(layer.get(), {40, 30, 70, 50}, 1);
    });
    expectSame(images, 2, "nested");
}

TEST_F(CpuRendererPixels, Shadows)
{
    const base::Size size(160, 120);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    const auto images = pair.capture([](Renderer &renderer) {
        renderer.clear({0.95f, 0.95f, 0.95f, 1});
        const std::vector<ShadowLobe> lobes = {{6, {0, 4}, 0.45f}, {21, {2, 10}, 0.3f}};
        auto shadow = renderer.renderShadow({141, 101}, lobes, [&] {
            renderer.pushRoundedClip({base::RectF(40, 30, 61, 41), 10});
            renderer.fillRect({40, 30, 61, 41}, {0, 0, 0, 1});
            renderer.popRoundedClip();
        });
        ASSERT_TRUE(shadow);
        renderer.drawTexture(shadow.get(), {5, 5, 141, 101}, 1);
    });
    expectFiltered(images, 2, "shadow");
}

TEST_F(CpuRendererPixels, PlainBlur)
{
    const base::Size size(200, 140);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    for (const float sigma : {4.0f, 30.0f}) {
        GlassParams params;
        params.plainSigma = sigma;
        params.fillTint[0] = 0.1f;
        params.fillTint[1] = 0.1f;
        params.fillTint[2] = 0.12f;
        params.fillTint[3] = 0.25f;
        const auto images = pair.capture([&](Renderer &renderer) {
            backdrop(renderer, base::Rect(size));
            renderer.drawBackgroundBlur({30, 25, 140, 90}, 18, base::Rect(size), params);
        });
        // Past a reach of 10 the CPU blurs with three boxes, a pixel or two
        // apart from the kernel where the gradient is steep.
        expectSame(images, sigma > 10 ? 4 : 3, ("blur-" + std::to_string(int(sigma))).c_str());
    }
}

TEST_F(CpuRendererPixels, BlurFillModes)
{
    const base::Size size(120, 80);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    for (const int mode : {2, 4, 10, 13, 16}) {
        GlassParams params;
        params.plainSigma = 3;
        params.fillMode = mode;
        params.fillColor[0] = 0.8f;
        params.fillColor[1] = 0.3f;
        params.fillColor[2] = 0.5f;
        params.fillColor[3] = 0.6f;
        const auto images = pair.capture([&](Renderer &renderer) {
            backdrop(renderer, base::Rect(size));
            renderer.drawBackgroundBlur({10, 10, 100, 60}, 10, base::Rect(size), params);
        });
        expectFiltered(images, 3, ("fill-mode-" + std::to_string(mode)).c_str());
    }
}

TEST_F(CpuRendererPixels, Glass)
{
    const base::Size size(320, 140);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    for (const bool continuous : {false, true}) {
        setContinuousCorners(continuous);
        GlassParams glass;
        glass.enabled = true;
        glass.blurSigma = 2;
        glass.displacement = 20;
        glass.chroma = 0.05f;
        glass.saturation = 1.3f;
        glass.specularIntensity = 0.4f;
        glass.sheen = 0.2f;
        glass.ambientOcclusion = 0.3f;
        glass.rim = 0.8f;
        glass.tintAlpha = 0.2f;
        const auto images = pair.capture([&](Renderer &renderer) {
            backdrop(renderer, base::Rect(size));
            renderer.drawBackgroundBlur({20, 20, 280, 90}, 26, base::Rect(size), glass);
        });
        expectSame(images, 4, continuous ? "glass-continuous" : "glass", int(size.width() * size.height() / 1000));
    }
}

TEST_F(CpuRendererPixels, ShapedGlassAndItems)
{
    const base::Size size(240, 160);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    GlassParams glass;
    glass.enabled = true;
    glass.displacement = 12;
    glass.auraSpread = 6;
    glass.auraTint[0] = 1;
    glass.auraTint[1] = 1;
    glass.auraTint[2] = 1;
    glass.auraTint[3] = 0.3f;
    const auto images = pair.capture([&](Renderer &renderer) {
        backdrop(renderer, base::Rect(size));
        ui::Path triangle;
        triangle.moveTo(20, 20);
        triangle.lineTo(110, 20);
        triangle.lineTo(65, 90);
        triangle.close();
        renderer.drawBackgroundBlur({20, 20, 90, 70}, 0, base::Rect(size), glass, triangle);
        std::vector<BackdropItem> items;
        items.push_back({base::RectF(130, 20, 90, 40), 20, 1, true, {}});
        items.push_back({base::RectF(130, 80, 90, 60), 12, 0.7f, false, base::RectF(130, 80, 60, 60)});
        renderer.drawBackgroundBlurItems({130, 20, 90, 120}, items, base::Rect(size), glass);
    });
    expectSame(images, 4, "glass-shapes", int(size.width() * size.height() / 1000));
}

TEST_F(CpuRendererPixels, BlurInsideANestedPass)
{
    const base::Size size(160, 120);
    Pair pair({"test", base::Rect(size), size, 1, 0, 1}, size);
    ASSERT_TRUE(pair.ready());
    GlassParams params;
    params.plainSigma = 5;
    const auto images = pair.capture([&](Renderer &renderer) {
        backdrop(renderer, base::Rect(size));
        std::unique_ptr<Texture> layer;
        ASSERT_TRUE(renderer.renderToTexture(layer, {20, 20, 120, 80}, [&] {
            renderer.fillRect({20, 20, 50, 80}, {0, 1, 0, 0.6f});
            renderer.drawBackgroundBlur({40, 30, 80, 60}, 12, {20, 20, 120, 80}, params);
        }));
        renderer.drawTexture(layer.get(), {20, 20, 120, 80}, 1);
    });
    expectSame(images, 3, "blur-nested");
}

TEST(CpuGaussian, BoxBlursStayCloseToTheKernel)
{
    // A hard step, blurred by the direct kernel and by the boxes that stand in
    // for it past its reach.
    const base::Size size(160, 4);
    CpuTexture step(size);
    for (int y = 0; y < size.height(); ++y)
        for (int x = 0; x < size.width(); ++x)
            step.row(y)[x] = x < 80 ? 0xff000000u : 0xffffffffu;
    for (const float sigma : {3.5f, 6.0f, 8.5f}) {
        CpuTexture boxed(size);
        cpuGaussianPass(step, boxed, base::Rect(size), base::Rect(size), sigma, kGaussianMaxReach, true);
        // The exact discrete Gaussian, as setGaussianKernel() weighs it.
        const int reach = std::min(kGaussianMaxReach, int(std::ceil(3.5f * sigma)));
        std::vector<double> weights(size_t(reach) + 1);
        double total = 0;
        for (int i = 0; i <= reach; ++i) {
            weights[i] = std::exp(-double(i * i) / (2.0 * sigma * sigma));
            total += weights[i] * (i ? 2 : 1);
        }
        int largest = 0;
        for (int x = 0; x < size.width(); ++x) {
            double value = 0;
            for (int k = -reach; k <= reach; ++k) {
                const int at = std::clamp(x + k, 0, size.width() - 1);
                value += weights[std::abs(k)] / total * (at < 80 ? 0 : 255);
            }
            const int got = int(boxed.row(0)[x] & 0xff);
            largest = std::max(largest, std::abs(got - int(std::lround(value))));
        }
        std::printf("sigma %.1f: boxes within %d of the kernel\n", sigma, largest);
        EXPECT_LE(largest, 4) << sigma;
    }
}

TEST(CpuRenderTarget, AgeAndHeldBuffers)
{
    auto target = CpuRenderTarget::inMemory({16, 8}, 3);
    ASSERT_TRUE(target->beginFrame());
    EXPECT_EQ(target->age(), 0);
    auto *first = target->current();
    ASSERT_TRUE(target->swap());
    auto front = target->takeFront();
    ASSERT_TRUE(front);
    EXPECT_EQ(front.get(), first);
    EXPECT_FALSE(target->takeFront()) << "a front is taken once";
    // The first is on screen, so the next frame draws into another.
    ASSERT_TRUE(target->beginFrame());
    EXPECT_NE(target->current(), first);
    EXPECT_EQ(target->age(), 0);
    ASSERT_TRUE(target->swap());
    auto second = target->takeFront();
    front->held = false;
    // The first is free again and the newest it can have: it holds the frame
    // before last.
    ASSERT_TRUE(target->beginFrame());
    EXPECT_EQ(target->current(), first);
    EXPECT_EQ(target->age(), 2);
    target->invalidate();
    EXPECT_EQ(target->age(), 0) << "an abandoned frame repaints everything";
    second->held = false;
}

TEST(CpuRenderTarget, AllHeldRefusesAFrame)
{
    auto target = CpuRenderTarget::inMemory({4, 4}, 2);
    std::vector<std::shared_ptr<CpuRenderTarget::Buffer>> shown;
    for (int i = 0; i < 2; ++i) {
        ASSERT_TRUE(target->beginFrame());
        ASSERT_TRUE(target->swap());
        shown.push_back(target->takeFront());
    }
    EXPECT_FALSE(target->beginFrame());
    shown.front()->held = false;
    EXPECT_TRUE(target->beginFrame());
}

TEST(CpuRenderer, DrawsIntoItsTargetAndRepaintsOnlyTheDamage)
{
    CpuRenderer renderer;
    const base::Size size(64, 48);
    auto target = CpuRenderTarget::inMemory(size, 2);
    renderer.setOutputContext({"test", base::Rect(size), size, 1, 0, 1});
    ASSERT_TRUE(renderer.beginFrame(target.get()));
    renderer.prepareDamage(base::Region(base::Rect(size)), {});
    renderer.clear({0, 0, 1, 1});
    ASSERT_TRUE(renderer.endFrame());
    auto first = target->takeFront();
    ASSERT_TRUE(first);
    EXPECT_EQ(first->pixels[0], 0xff0000ffu);
    // The first is still on screen, so the next buffer is new and all of it
    // is drawn.
    ASSERT_TRUE(renderer.beginFrame(target.get()));
    EXPECT_NE(target->current(), first.get());
    renderer.prepareDamage(base::Region(base::Rect(0, 0, 8, 8)), {});
    renderer.clear({1, 0, 0, 1});
    ASSERT_TRUE(renderer.endFrame());
    auto second = target->takeFront();
    EXPECT_EQ(second->pixels[size_t(40) * second->stride + 60], 0xffff0000u);
    // The second is shown and the first released: it comes back two frames
    // old, and only the damage of both is drawn.
    first->held = false;
    ASSERT_TRUE(renderer.beginFrame(target.get()));
    EXPECT_EQ(target->current(), first.get());
    renderer.prepareDamage(base::Region(base::Rect(0, 0, 8, 8)), {});
    renderer.clear({0, 1, 0, 1});
    ASSERT_TRUE(renderer.endFrame());
    auto third = target->takeFront();
    EXPECT_EQ(third->pixels[0], 0xff00ff00u);
    // Outside both frames' damage it still holds the first frame.
    EXPECT_EQ(third->pixels[size_t(40) * third->stride + 60], 0xff0000ffu);
    second->held = false;
    third->held = false;
}
