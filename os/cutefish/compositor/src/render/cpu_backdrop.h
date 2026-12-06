// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#pragma once

#include <list>
#include <memory>
#include <optional>
#include <vector>

#include "render/cpu_renderer.h"
#include "render/cpu_texture.h"
#include "render/glass.h"
#include "render/renderer.h"
#include "render/shape_mask.h"
#include "base/geometry.h"
#include "ui/path.h"

namespace cutefish::render {

// BackdropFilter for the CPU renderer: the same capture, kept results, partial
// redos and caches, with the blur passes and the blur_mask and glass shaders
// run on the CPU.
class CpuBackdropFilter
{
public:
    using Source = CpuRenderer::Source;

    void resetTextures();
    void frameEnded();
    bool mayHoldUnshown() const { return m_mayHoldUnshown; }
    // Outside a frame.
    void releaseUnshown();
    struct Holding {
        size_t scratch = 0;
        size_t masks = 0;
        size_t kept = 0;
    };
    Holding holding() const { return {m_scratch.size(), m_masks.size(), m_kept.size()}; }
    bool keeps(uint64_t scope, uint64_t owner) const;
    // Nothing when that draw starts from scratch.
    std::optional<base::Rect> keptChange(uint64_t scope, uint64_t owner) const;
    // The blurs of `fresh` redraw what they kept, redone where their backdrop
    // changed; the others' results are dropped.
    void beginPass(uint64_t scope, const std::vector<KeptBackdrop> &fresh);
    // As BackdropFilter::draw(), into `renderer`'s current pass: `lens` is the
    // exact device rectangle, the renderer's clips are in device pixels and its
    // raster scale is 1.
    void draw(CpuRenderer &renderer, const base::RectF &lens, int radius, const base::Rect &clip,
              const GlassParams &glass, double scale, const ui::Path &shape, const std::vector<Source> &sources,
              uint64_t scope = 0, uint64_t owner = 0, const std::vector<BackdropItem> &items = {});

private:
    struct User {
        uint64_t scope = 0;
        uint64_t owner = 0;

        bool operator==(const User &) const = default;
    };

    // Users whose kept backdrops are gone are dropped as others come.
    struct Users {
        std::vector<User> users;
        bool anonymous = false;
    };

    // Kept per size, so blurs drawn in one frame do not reallocate each other's
    // textures.
    struct Scratch {
        // Empty for a plain blur, whose textures serve any coverage.
        base::Size coverage;
        base::Size size;
        uint64_t used = 0;
        std::unique_ptr<CpuTexture> source;
        std::unique_ptr<CpuTexture> temp;
        std::unique_ptr<CpuTexture> result;
        Users users;
    };
    // `shape` is relative to its own bounds, so a moving popup keeps its mask.
    struct Mask {
        ui::Path shape;
        ShapeRaster raster;
        uint64_t used = 0;
        std::unique_ptr<CpuTexture> texture;
        Users users;
    };

    struct Kept {
        uint64_t scope = 0;
        uint64_t owner = 0;
        base::Rect coverage;
        base::Size reduced;
        base::Size allocated;
        float sigma = 0;
        // Logical.
        base::Rect changed;
        // A surface drawn twice in one pass keeps only its first blur.
        bool drawn = false;
        uint64_t used = 0;
        std::unique_ptr<CpuTexture> result;
    };

    // A plain blur's set may be larger than `size`, unless `exact`.
    Scratch &scratch(const User &user, const base::Size &coverage, const base::Size &size, bool exact = false);
    // Writes `texels` of `into` (rows top-down) with the backdrop under
    // `coverage`, `reduced` texels for its pixels.
    void captureBackdrop(const std::vector<Source> &sources, CpuTexture &into, const base::Rect &coverage,
                         const base::Size &reduced, const base::Rect &texels) const;
    const CpuTexture *mask(CpuRenderer &renderer, const User &user, const ui::Path &shape,
                           const ShapeRaster &raster);
    bool hasKept(const User &user) const;
    void addUser(Users &users, const User &user) const;
    bool isUnshown(const Users &users) const;

    static constexpr size_t kCachedSizes = 8;
    static constexpr int kScratchStep = 64;
    static constexpr uint64_t kUnusedFrames = 60;
    static constexpr int kOpaqueSide = 8;
    uint64_t m_frame = 0;
    std::list<Scratch> m_scratch;
    std::list<Mask> m_masks;
    std::list<Kept> m_kept;
    bool m_mayHoldUnshown = false;
    std::unique_ptr<CpuTexture> m_opaque;
    Color m_opaqueColor;
};

} // namespace cutefish::render
